// luban.agent.standbys: the agents of this system that another node of the owner's can go on with, and those of other nodes that can go on
// here (luban.standby). What one is, is sent by the command a person would give: `luban at <node> agent receive`; and it goes on here by
// another: `luban agent takeover <name>`. Where the two have a lease, one acts here only for so long after the other node was last reached.
export module luban.agent.standbys;

import std;
import luban.agent.system;
import luban.ipc.client;
import luban.standby;

export namespace luban {

class Standbys {
public:
    Standbys(Home home, Agents_system& system) : home_(std::move(home)), system_(system) {}

    // Now and then, by one thread.
    void        look();
    // Whether there is anything to see to, whoever else is there.
    bool        any() const { return any_; }
    // Why an agent does not act here now; nothing: it may. Asked first, it waits so long for what the other node says.
    std::string kept_back(std::string_view agent, std::chrono::milliseconds waits = {});
    // How that is with one, for whoever looks at it: `when` it was sent there last, why it was not, whether it is `held` still, and where it went on.
    Json        stands(std::string_view agent);
    // By the commands: that something came of one (`heard`), that it is to go on here (`takes`) or does so (`done`), and that one which is
    // here goes on without the other node, whatever that one does (`alone`).
    Answer      said(const Json& with);

private:
    using Clock = std::chrono::steady_clock;
    struct One {
        std::string                         to;
        std::optional<std::chrono::seconds> lease;
        std::optional<Moment>               reached;        // when what was last answered there was begun
        std::optional<Clock::time_point>    tried;          // when a try ended
        std::string                         why, print;     // why it came to nothing; of what is here now
        bool                                goes { false }, told { false };
    };
    void                             send(const std::string& agent, One one);
    std::expected<void, std::string> sends(const std::string& agent, const One& one, const Moment& began, Sent& sent);
    std::expected<void, std::string> comes_back(const std::string& agent, const std::function<std::expected<Json, std::string>(const std::string&, Json)>& ask, std::string_view keys, Sent& sent);
    // Where it is with one, by what is known now: it may act here, not for the time being, or no more.
    enum class May { act, not_now, no_more };
    May                              may(std::string_view agent, const Sent& sent) const;
    // What is kept of one, read and written by several threads.
    std::expected<void, std::string> keep(std::string_view agent, const std::function<void(Sent& sent)>& change);
    void                             hold(const std::string& agent, const agents::Run& run, May may, const Sent& sent);
    void                             take_over(const Held& one);
    void                             tell(std::string_view agent, std::string what);
    void                             begin(std::function<void()> work);

    Home                                       home_;
    Agents_system&                             system_;
    std::mutex                                 lock_;
    std::condition_variable                    news_;
    std::mutex                                 writing_;
    std::map<std::string, One, std::less<>>    all_;
    std::map<std::string, Clock::time_point, std::less<>> heard_, taken_;    // of those that can go on here: when last; and until when one is being taken up
    std::atomic<bool>                          any_ { false };
    std::vector<std::future<void>>             work_;    // of the thread that looks
};

}  // namespace luban

module :private;

import luban.agentsys.identity;
import luban.home.programs;
import mcpplibs.os.process;
import openas;

namespace luban {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;
using namespace std::chrono_literals;

constexpr auto kAgain = 20s, kRests = 30s;      // after a try that came to nothing; between two while its program is at work
constexpr auto kAsks  = 2min;                   // it is asked whether the agent went on there, where nothing else goes there
constexpr auto kMost  = 5min;                   // for one command, and for taking one up
constexpr std::string_view kKeyOnItsWay = ".key-on-its-way", kGiven = ".given";    // beneath the agent's directory

struct Ran {
    bool        well { false };
    std::string out, why;
};
// luban itself, as a person starts it.
Ran by_luban(const Home& home, std::vector<std::string> words, std::string_view input = {}) {
    words.push_back("--json");
    const auto command = command_of(Part::luban, std::move(words));
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.cwd      = home.root;
    how.own_unit = how.no_terminal = true;
    const auto done = os::process::run(how, os::process::bounds{.hard = kMost}, input);
    if (!done) return {false, {}, done.error().message()};
    if (done->timed_out) return {false, {}, "it took too long"};
    if (done->status.success()) return {true, done->out, {}};
    // The command there says it in JSON; and the one here, that did not come there, in words: what was not done, and beneath it why.
    std::string why;
    if (const auto said = Json::parse(done->out, nullptr, false); said.is_object())
        for (const auto& p : read_problems(said.value("why", Json::array()))) why += std::format("{}{} {}", why.empty() ? "" : "; ", p.where, p.what);
    for (const auto line : done->err | std::views::split('\n') | std::views::drop(1))
        if (std::string_view one {line}; why.empty() && one.find_first_not_of(' ') != one.npos) why = one.substr(one.find_first_not_of(' '));
    return {false, {}, why.empty() ? std::string{"it ended without a word"} : why};
}

}  // namespace

void Standbys::begin(std::function<void()> work) { work_.push_back(std::async(std::launch::async, std::move(work))); }

void Standbys::tell(std::string_view agent, std::string what) { system_.happened(agents::Weight::soon, "standby", std::format("agents/{}", agent), std::move(what)); }

// Under the lock.
Standbys::May Standbys::may(std::string_view agent, const Sent& sent) const {
    if (!sent.over.empty()) return May::no_more;
    const auto it = all_.find(agent);
    if (sent.to.empty() || !sent.lease || (it != all_.end() && it->second.reached ? *it->second.reached : Moment{sent.when, {}}).since() < *sent.lease) return May::act;
    return May::not_now;
}

std::expected<void, std::string> Standbys::keep(std::string_view agent, const std::function<void(Sent& sent)>& change) {
    const std::scoped_lock held{writing_};
    auto                   sent = read_sent(home_, agent);
    if (!sent) return std::unexpected(sent.error());
    change(*sent);
    return write_sent(home_, agent, *sent);
}

// Its run is still for the time being, and is what it was when the other node is reached again; and it ends where the agent went on there.
void Standbys::hold(const std::string& agent, const agents::Run& run, May may, const Sent& sent) {
    if (may == May::no_more) {
        // One that is held still is not let go on to end by itself.
        if (system_.ask("stop", {{"run", run.id}, {"grace", run.paused ? 0 : 5000}})) tell(agent, std::format("agent {} was stopped here: it goes on at {}, as {}", agent, sent.to, sent.over));
    } else if (may == May::not_now && !run.paused) {
        if (!keep(agent, [&](Sent& s) { s.held = run.id; }) || !system_.ask("pause", {{"run", run.id}}) || sent.held == run.id) return;
        tell(agent, std::format("agent {} is held still: {} was not reached for {} s, and may go on with it", agent, sent.to, sent.lease->count()));
    } else if (may == May::act && sent.held == run.id) {
        if (run.paused) static_cast<void>(system_.ask("resume", {{"run", run.id}}));
        static_cast<void>(keep(agent, [](Sent& s) { s.held = 0; }));
    }
}

std::string Standbys::kept_back(std::string_view agent, std::chrono::milliseconds waits) {
    const auto sent = read_sent(home_, agent);
    if (!sent) return std::format("does nothing now: whether it went on elsewhere is not known, {}", sent.error());
    if (sent->to.empty()) return {};
    std::unique_lock held{lock_};
    news_.wait_for(held, waits, [&] { const auto it = all_.find(agent); return it != all_.end() && it->second.tried; });
    const auto now = read_sent(home_, agent).value_or(*sent);
    const auto is  = may(agent, now);
    if (is == May::no_more) return std::format("goes on at {}, as {}", now.to, now.over);
    if (is == May::not_now) return std::format("does nothing now: {} was not reached for {} s, and may go on with it", now.to, now.lease->count());
    const auto it = all_.find(agent);
    return it != all_.end() && it->second.tried ? std::string{} : std::format("does nothing yet: {} is asked whether it went on there", now.to);
}

Json Standbys::stands(std::string_view agent) {
    const auto             sent = read_sent(home_, agent).value_or(Sent{});
    Json                   out  = Json::object();
    const std::scoped_lock held{lock_};
    const auto             it = all_.find(agent);
    if (!sent.print.empty()) out["when"] = sent.when;
    if (!sent.over.empty()) out["at"] = sent.to, out["over"] = sent.over;
    if (it != all_.end() && !it->second.why.empty()) out["why"] = it->second.why;
    if (may(agent, sent) == May::not_now) out["held"] = true;
    return out;
}

Answer Standbys::said(const Json& with) {
    const auto agent = with.value("agent", std::string{}), what = with.value("what", std::string{});
    if (!is_agents_name(agent)) return refused("what was said", "names no agent");
    std::unique_lock held{lock_};
    if (what == "done") return taken_.erase(agent), nothing();
    if (what == "takes") return taken_[agent] = Clock::now() + kMost, nothing();
    if (what == "heard") {
        // From when it is to go on here, no answer says that it goes on there.
        if (const auto it = taken_.find(agent); it != taken_.end() && Clock::now() < it->second) return refused(std::format("agent {}", agent), "is just being taken up here");
        heard_[agent] = Clock::now();
        any_          = true;
        return nothing();
    }
    if (what != "alone") return refused("what was said", std::format("is `{}`, which is not known here", what));
    if (const auto it = all_.find(agent); it != all_.end() && it->second.goes) return refused(std::format("agent {}", agent), "is just being sent there", "ask again in a moment");
    forget_sent(home_, agent);
    all_.erase(agent);
    return nothing();
}

void Standbys::look() {
    std::erase_if(work_, [](const std::future<void>& one) { return one.wait_for(0s) == std::future_status::ready; });

    // ── those that can go on elsewhere ──
    std::map<std::string, agents::Run> running;
    bool        some = false;
    std::vector<std::string> named;
    std::error_code none;
    for (const auto& dir : fs::directory_iterator{home_.agents(), none}) {
        const auto name = dir.path().filename().string();
        if (!is_agents_name(name)) continue;
        const auto is   = agentsys::identity_of({.root = home_.root, .person = home_.person_home}, name).value_or(std::nullopt);
        const auto sent = read_sent(home_, name);
        const auto to   = is && is->standby ? is->standby->at : std::string{};
        if (!is || !sent || (to.empty() && sent->to.empty())) continue;
        if (!std::exchange(some, true))
            for (const auto& r : system_.runs(false, {}).value_or(std::vector<agents::Run>{}))
                if (r.who.kind == openas::Kind::agent && !r.beside && !(r.asleep && sent->over.empty())) running[r.who.name] = r;
        named.push_back(name);
        const bool run = running.contains(name);
        if (run) {
            const auto is = [&] { const std::scoped_lock held{lock_}; return may(name, *sent); }();
            hold(name, running[name], is, *sent);
        }
        const std::scoped_lock held{lock_};
        auto& one = all_[name];
        one.to    = to;
        one.lease = is->standby ? is->standby->lease : std::nullopt;
        if (one.goes || !sent->over.empty()) continue;
        const auto since = one.tried ? Clock::now() - *one.tried : Clock::duration::max();
        if (!one.why.empty() && since < (sent->lease ? std::min<Clock::duration>(kAgain, *sent->lease / 6) : kAgain)) continue;
        const bool another = sent->to != to || sent->print.empty() || sent->lease != one.lease;
        const bool due     = !one.reached || one.reached->since() > std::min<std::chrono::milliseconds>(kAsks, one.lease ? *one.lease / 4 : std::chrono::seconds{kAsks});
        if (!another && !due && (since < kRests && run)) continue;
        if (!another && !due) {
            // Looked at as seldom as it is sent while it is at work.
            if (written_down(home_, name).print == sent->print) continue;
        }
        one.goes = true;
        begin([this, name, one] { send(name, one); });
    }

    // ── those that can go on here ──
    const auto        here = held_here(home_);
    std::vector<Held> begins;
    {
        const std::scoped_lock held{lock_};
        std::erase_if(all_, [&](const auto& one) { return !one.second.goes && !std::ranges::contains(named, one.first); });
        bool leases = false;
        for (const auto& one : here) {
            if (!one.lease) continue;
            leases = true;
            // While this was not there the other one may have been: it is given all its time again. And by the clock nobody sets.
            const auto last = heard_.try_emplace(one.agent, Clock::now()).first->second;
            if (const auto it = taken_.find(one.agent); it != taken_.end() && Clock::now() < it->second) continue;
            if (Clock::now() - last <= more_than(*one.lease)) continue;
            taken_[one.agent] = Clock::now() + kMost;
            begins.push_back(one);
        }
        any_ = !named.empty() || leases;
    }
    for (const auto& one : begins) begin([this, one] { take_over(one); });
}

void Standbys::send(const std::string& agent, One one) {
    const auto began = Moment::now();
    auto       sent  = read_sent(home_, agent).value_or(Sent{});
    const auto done  = sends(agent, one, began, sent);
    std::error_code none;
    fs::remove_all(home_.agents() / agent / kGiven, none);
    bool tells = false;
    {
        const std::scoped_lock held{lock_};
        auto& is = all_[agent];
        is.goes  = false;
        is.tried = Clock::now();
        is.why   = done ? std::string{} : done.error();
        if (done) is.reached = began;
        tells = !std::exchange(is.told, !done || !sent.over.empty()) && (!done || !sent.over.empty());
    }
    news_.notify_all();
    if (!tells) return;
    if (!sent.over.empty()) tell(agent, std::format("agent {} goes on at {}, as {}: what it did here since it was sent there last stays here, and it does nothing here any more", agent, sent.to, sent.over));
    else tell(agent, std::format("agent {} was not sent to its standby {}: {}", agent, one.to.empty() ? sent.to : one.to, done.error()));
}

std::expected<void, std::string> Standbys::sends(const std::string& agent, const One& one, const Moment& began, Sent& sent) {
    const auto no   = [](std::string why) { return std::unexpected(std::move(why)); };
    const auto line = [](const Answer& a) { return a ? std::string{} : a.error().empty() ? std::string{"nothing was said"} : std::format("{} {}", a.error().front().where, a.error().front().what); };
    const auto self = system_.ask("agent-history", {{"name", agent}, {"most", 0}});
    if (!self) return no(std::format("its self cannot be read: {} {}", self.error().front().where, self.error().front().what));
    const auto keys = system_.ask("agent-keys", {{"name", agent}});
    if (!keys) return no(std::format("{} {}", keys.error().front().where, keys.error().front().what));
    const auto node = system_.ask("node-who", Json::object());
    const auto is   = agentsys::identity_of({.root = home_.root, .person = home_.person_home}, agent).value_or(std::nullopt);
    const auto its_keys = keys->value("keys", std::string{});
    const Json head {{"agent", agent}, {"number", self->value("number", std::string{})}, {"from", node ? node->value("node", std::string{}) : std::string{}}, {"lease", one.lease.value_or(0s).count()}, {"is", is ? Json(to_json(*is)) : Json::object()}};
    const auto ask = [&](const std::string& at, Json with, const std::vector<std::pair<std::string, fs::path>>& files) -> std::expected<Json, std::string> {
        with.update(head);
        const auto all = packed(std::move(with), files);
        if (!all) return no(all.error());
        const auto ran = by_luban(home_, {"at", at, "agent", "receive"}, *all);
        if (!ran.well) return no(ran.why);
        auto answer = Json::parse(ran.out, nullptr, false);
        if (!answer.is_object()) return no("what it answered does not read");
        return answer;
    };

    // Another one from now on, or none: first the key comes back from where it was.
    if (!sent.to.empty() && sent.to != one.to)
        if (const auto back = comes_back(agent, [&](const std::string& at, Json with) { return ask(at, std::move(with), {}); }, its_keys, sent); !back || !sent.over.empty()) return back;
    if (one.to.empty()) return {};

    // Reached, or not: nothing goes there before that is known.
    const auto keep = [&] { return this->keep(agent, [&](Sent& s) { sent.held = s.held, s = sent; }); };
    const auto over = [&](const Json& answer) {
        if (!answer.contains("over")) return false;
        sent.to = one.to, sent.over = answer["over"].get<std::string>();
        return true;
    };
    const auto still = ask(one.to, {{"what", "still"}}, {});
    if (!still) return no(still.error());
    if (over(*still)) return keep();
    const auto now    = written_down(home_, agent);
    const auto on_way = home_.agents() / agent / kKeyOnItsWay;
    std::error_code none;
    if (still->value("took", false) && now.print == sent.print && sent.lease == one.lease && !fs::exists(on_way, none)) return sent.when = began.wall, keep();

    // What it is: its self, as it is given to anybody; the last its program wrote down; and once its next key.
    const auto given = home_.agents() / agent / kGiven;
    fs::remove_all(given, none);
    if (const auto done = system_.ask("agent-export", {{"name", agent}, {"to", plain(given.string())}}); !done) return no(std::format("{} {}", done.error().front().where, done.error().front().what));
    std::vector<std::pair<std::string, fs::path>> files;
    for (const auto& file : fs::recursive_directory_iterator{given, none})
        if (file.is_regular_file(none)) files.emplace_back("self/" + file.path().lexically_relative(given).generic_string(), file.path());
    files.append_range(now.sessions);
    // It is in a file here until it is there.
    if (!sent.key && !fs::exists(on_way, none)) {
        const auto out = system_.ask("key-out", {{"subject", keys->value("name", std::string{})}});
        if (!out) return no("its next key is not here: whoever has it can go on with the agent");
        if (const auto wrote = write_file(on_way, out->value("key", std::string{})); !wrote) {
            static_cast<void>(system_.ask("key-in", {{"keys", its_keys}, {"key", out->value("key", std::string{})}}));
            return no(wrote.error());
        }
    }
    if (fs::exists(on_way, none)) files.emplace_back("key", on_way);
    // It may have all this whether it says so or not, and go by it.
    sent = {one.to, true, {}, began.wall, sent.lease && one.lease ? std::min(sent.lease, one.lease) : sent.lease ? sent.lease : one.lease, {}};
    if (const auto wrote = keep(); !wrote) return no(wrote.error());
    const auto took = ask(one.to, {{"what", "all"}}, files);
    if (!took) return no(took.error());
    if (over(*took)) return keep();
    if (!took->value("took", false)) return no("its next key, which was sent there, is there no more");
    sent.print = now.print, sent.lease = one.lease;
    if (const auto wrote = keep(); !wrote) return no(wrote.error());
    fs::remove(on_way, none);
    return {};
}

std::expected<void, std::string> Standbys::comes_back(const std::string& agent, const std::function<std::expected<Json, std::string>(const std::string&, Json)>& ask, std::string_view keys, Sent& sent) {
    const auto on_way = home_.agents() / agent / kKeyOnItsWay;
    const auto back   = ask(sent.to, {{"what", "back"}});
    if (!back) return std::unexpected(std::format("its next key is at {} still: {}", sent.to, back.error()));
    if (back->contains("over")) return sent.over = (*back)["over"].get<std::string>(), keep(agent, [&](Sent& s) { s.over = sent.over; });
    auto key = back->value("key", std::string{});
    if (key.empty()) key = read_file(on_way).value_or(std::nullopt).value_or("");
    if (sent.key && key.empty()) return std::unexpected(std::format("its next key was sent to {}, and is there no more", sent.to));
    if (!key.empty())
        if (const auto in = system_.ask("key-in", {{"keys", keys}, {"key", key}}); !in) return std::unexpected(std::format("its next key was not taken back: {}", in.error().front().what));
    std::error_code none;
    forget_sent(home_, agent);
    fs::remove(on_way, none);
    const auto to = std::exchange(sent, {}).to;
    static_cast<void>(ask(to, {{"what", "end"}}));    // what stays there is of no use: it goes on there by itself no more
    return {};
}

// By the command a person would give here.
void Standbys::take_over(const Held& one) {
    const auto ran = by_luban(home_, {"agent", "takeover", one.agent});
    tell(one.agent, ran.well ? std::format("agent {} goes on here: nothing was heard of the node it was at for longer than its lease", one.agent)
                             : std::format("agent {} of another node cannot go on here: {}", one.agent, ran.why));
    const std::scoped_lock held{lock_};
    if (ran.well) taken_.erase(one.agent), heard_.erase(one.agent);    // else it is tried again after that time
}

}  // namespace luban
