// luban.run.manager: the one program that knows every run of a home. It is started by the first command that
// needs it and ends when nothing is left to watch. It runs no program itself: each run has a guard, which starts
// the program and waits for it, and which goes on when the manager ends. A manager started later reads the table,
// is found by the guards again, and is told what happened meanwhile.
//
// It answers at its own name for the person, and at a name of each run's for the programs in it. Which run is
// asking is which name it came by; what it asks for is held against its own run and those asked for beneath it.
export module luban.run.manager;

import std;
import luban.run.home;

export namespace luban::run {

// Until there is nothing to do. 0 as well where another one answers already; else why it cannot.
std::expected<void, std::string> manage(const Home& home);

}  // namespace luban::run

module :private;

import luban.run.asking;
import luban.run.choice;
import luban.run.first;
import luban.run.may;
import luban.run.places;
import luban.run.programs;
import luban.run.proxy;
import luban.run.record;
import luban.run.surroundings;
import luban.run.table;
import luban.run.terminal;
import luban.run.use;
import luban.journal;
import luban.subos.core;
import luban.subos.core.path;
import luban.xbus.node;
import luban.xbus.raw;
import luban.xbus.router;
import openas;
import openbus;
import openkal.types;
import openkal.process;
import mcpplibs.os.channel;
import mcpplibs.os.process;

namespace luban::run {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr auto kTick    = 500ms;    // between looks at the runs whose guard does not answer
constexpr auto kUnspoken = 10s;     // what a guard is given until it speaks
constexpr auto kIdle    = 5s;       // without a run and without a question
constexpr auto kGrace   = 5s;       // between asking a run to end and ending it
constexpr std::size_t kEnded = 200;    // runs that have ended and are still told of

// Of a run beneath, never of one's own.
constexpr std::string_view kOfWhoeverTakes[] = {"meet", "merge", "write", "decide"};

// What a program in a run asks for that does more than read, in openas's words.
struct Does {
    std::string_view asked, verb;
    openas::Effect   effect;
};
constexpr Does kDoes[] = {{"start", "run.start", openas::Effect::external},    {"stop", "run.stop", openas::Effect::irreversible},
                          {"pause", "run.pause", openas::Effect::reversible},  {"resume", "run.resume", openas::Effect::reversible},
                          {"merge", "run.take", openas::Effect::irreversible}, {"write", "run.take", openas::Effect::irreversible},
                          {"decide", "run.drop", openas::Effect::irreversible}, {"connect", "connect", openas::Effect::external}};

class Manager {
public:
    Manager(Home home, Table table)
        : home_(std::move(home)), table_(std::move(table)),
          router_({.root = xbus::host_root(), .listen = {name_in(home_.manager()), stream_in(home_.manager())}, .log = {},
                   .allow = [](const xbus::PeerInfo& peer, std::string_view, std::string_view path) {
                       // A program in a run reaches what is offered to that run, and nothing else.
                       return peer.scope.empty() || (path.starts_with(peer.scope) && path.substr(peer.scope.size()).starts_with('/'));
                   }}) {}

    std::expected<void, std::string> run();

private:
    // What this program has of a run beside its record.
    struct Held {
        std::optional<subos::Unit> unit;       // where a unit can be given to another program, its guard gave it
        bool                       guarded { false };
        Clock::time_point          patience { Clock::now() + kUnspoken };
        std::vector<std::string>   variables;    // of one whose guard was started here, until it takes them
        Proxies                    proxies;      // the person's, for a run whose environment names hosts
        Problems                   refused;      // why the luban in its environment did not start its program
        std::set<std::string>      reached;      // the hosts it was connected to, each written down once
        std::vector<xbus::Call>    waiting;      // whoever wants to be told of its end
    };
    using From = std::optional<RunId>;    // the run that asks; nothing: the person

    void offer(const std::string& prefix, From from);
    void attend(xbus::Call call, std::string_view verb, From from);
    Answer answer(std::string_view verb, const Json& with, From from, xbus::Call& call, bool& later, Handles& out);

    Answer begin(const Json& with, From from);
    Answer start(const Json& with, From from, Handles streams);
    Answer hold(const Json& with, Handles brought);
    Answer over(RunId id, const Json& with);
    Answer list(bool all, From from);
    Answer show(RunId id);
    Answer pause(RunId id, bool pause);
    Answer stop(RunId id, std::chrono::milliseconds grace);

    // The programs of luban's this one alone asks.
    struct Own {
        std::string_view name, called;
        std::expected<void, std::string> (*start)(const Home&);
    };
    Answer ask_own(const Own& own, std::string_view verb, const Json& with, Handles handles, Handles* brought);
    Answer connect(RunId id, const Json& with, Handles& out);

    // Of the files of runs.
    Answer versions(std::string_view verb, const Json& with, Handles handles = {}, Handles* brought = nullptr);
    Answer files(RunId id, Handles& out);
    Answer in_the_hands_of(RunId id, Handles& out);
    Problems from_what_is_held(const Record& above, const Record& record, Json& told, Handles& out);
    Answer open(RunId id, const Json& with, Handles& out);
    Answer about_files(std::string_view verb, RunId id, const Json& with, From from, Handles brought);
    Answer decide(RunId id, const Json& with);
    Answer git(RunId id, const Json& with, Handles streams);
    Answer still(RunId id, const std::function<Answer()>& what);
    std::expected<Record, Problems> with_branches(RunId id, bool to_change) const;
    std::optional<RunId>            owner_of(const Record& record, const std::string& at) const;

    std::expected<Record, Problems> admit(const Request& request, From from);
    Problems                        within_its_parents(const Record& parent, Choice& choice) const;
    std::expected<void, std::string> share_out(RunId id);
    std::optional<subos::Problem>   may_not(std::string_view asked, const Json& with, RunId from) const;
    std::expected<RunId, Problems>  meant(const Json& with, From from) const;
    std::expected<void, std::string> act(RunId id, std::string_view what);
    std::expected<os::process::process, std::string> own_program(std::vector<std::string> words, const Handles& streams,
                                                                 std::vector<std::pair<std::string, std::optional<std::string>>> variables = {}) const;
    Json use_of(RunId id);

    void later(std::function<void()> what);
    void open_door(RunId id);
    void look();
    void settle(RunId id, bool by_its_guard = false);
    void change(RunId id, const std::function<void(Record&)>& what);
    void finish(RunId id, const Ending& ending);
    void note(luban::journal::Kind kind, std::string_view what, const Record& record, Json more = Json::object()) const;
    bool idle();

    Home         home_;
    mutable std::mutex lock_;    // of the table and what is held; not held while a run is acted on
    Table        table_;
    std::map<RunId, Held> held_;
    xbus::Router router_;
    std::shared_ptr<xbus::Node> node_;
    std::atomic<bool>  over_ { false };
    std::atomic<int>   attending_ { 0 };
    std::atomic<RunId> attending_still_ { 0 };    // the run held for a moment now
    std::atomic<Clock::rep> asked_ { Clock::now().time_since_epoch().count() };
};

// ── what a guard is asked ────────────────────────────────────────────

std::string guard_of(RunId id) { return std::format("guard/{}", id); }

std::string text_of(const Problems& problems) {
    std::string out;
    for (const auto& p : problems) out += std::format("{}{} {}", out.empty() ? "" : "; ", p.where, p.what);
    return out;
}

// By this program's hand on the unit where it has one, which needs no guard; else by the guard's. Asking a
// program to end is the guard's alone: it started the program.
std::expected<void, std::string> Manager::act(RunId id, std::string_view what) {
    std::optional<subos::Unit> unit;
    {
        const std::scoped_lock held{lock_};
        if (const auto it = held_.find(id); it != held_.end()) unit = it->second.unit;
    }
    if (unit && what != "ask") {
        const auto done = what == "pause" ? unit->pause() : what == "resume" ? unit->resume() : unit->stop();
        if (!done) return std::unexpected(done.error().what);
        return {};
    }
    const auto said = node_->call(guard_of(id), Json{{"do", what}}.dump(), 10s);
    if (!said) return std::unexpected("its guard does not answer, and nothing else has a hand on its programs");
    if (const auto done = answer_of(*said | std::views::join | std::ranges::to<std::string>()); !done)
        return std::unexpected(text_of(done.error()));
    return {};
}

Json Manager::use_of(RunId id) {
    std::optional<subos::Unit> unit;
    {
        const std::scoped_lock held{lock_};
        const auto it = held_.find(id);
        if (it == held_.end()) return nullptr;
        unit = it->second.unit;
        if (!unit && !it->second.guarded) return nullptr;
    }
    if (!unit) {
        const auto said = node_->call(guard_of(id), Json{{"do", "use"}}.dump(), 2s);
        if (!said) return nullptr;
        return answer_of(*said | std::views::join | std::ranges::to<std::string>()).value_or(nullptr);
    }
    return use_json(*unit);
}

// ── the runs ─────────────────────────────────────────────────────────

void Manager::note(luban::journal::Kind kind, std::string_view what, const Record& r, Json more) const {
    Json fields {{"run", r.id}, {"actor", r.actor}, {"what", what}};
    if (r.parent) fields["parent"] = *r.parent;
    fields.update(more);
    luban::journal::append(home_.journal(), {.kind = kind, .ts = {}, .fields = std::move(fields)});
}

// Under the lock. A record that could not be written stays as this program knows it, and is written with the
// next change.
void Manager::change(RunId id, const std::function<void(Record&)>& what) {
    if (const auto written = table_.change(id, what); !written)
        luban::journal::append(home_.journal(), {.kind = luban::journal::Kind::Ops, .ts = {},
                                                 .fields = {{"run", id}, {"what", "not written"}, {"why", written.error()}}});
}

// Under the lock.
void Manager::finish(RunId id, const Ending& ending) {
    const auto* before = table_.find(id);
    if (!before || !before->active()) return;
    change(id, [&](Record& r) {
        if (!r.ending) r.ending = ending;
        r.happen(Happened::ended);
        r.over = now();
    });
    const auto& r = *table_.find(id);
    note(luban::journal::Kind::Lifecycle, "ended", r, {{"how", name_of(r.ending->how)}, {"status", r.ending->status}});
    router_.forget(name_in(home_.door(id)));
    std::error_code ignored;
    std::filesystem::remove_all(home_.door(id), ignored);
    // What an environment had of its own goes with the last run in it, and what the run was given of its parent's
    // limit is the parent's again.
    const auto owner = r.shares.value_or(id);
    if (std::ranges::none_of(table_.all() | std::views::values, [&](const Record& o) { return o.active() && o.shares.value_or(o.id) == owner; }))
        later([this, owner] { forget_own(home_, owner); });
    if (r.parent && r.environment.limits.memory_bytes) later([this, parent = *r.parent] { static_cast<void>(share_out(parent)); });
    const auto told = body_of(to_json(r));
    if (const auto it = held_.find(id); it != held_.end()) {
        for (auto& call : it->second.waiting) {
            call.reply(told);
            call.end();
        }
        held_.erase(it);
    }
}

void Manager::later(std::function<void()> what) {
    ++attending_;
    std::thread([this, what = std::move(what)] {
        what();
        --attending_;
    }).detach();
}

void Manager::open_door(RunId id) {
    std::error_code ignored;
    std::filesystem::create_directories(home_.door(id), ignored);
    const auto place = std::format("run/{}", id);
    if (const auto open = router_.listen(name_in(home_.door(id)), place); !open)
        luban::journal::append(home_.journal(), {.kind = luban::journal::Kind::Ops, .ts = {},
                                                 .fields = {{"run", id}, {"what", "no name"}, {"why", open.error()}}});
    offer(place + "/outside/", id);
}

// One whose guard does not answer, or says it is over: what is left of it is told by its unit, by the unit's
// reference, and by what its guard wrote down. What cannot be told is said to be so.
void Manager::settle(RunId id, bool by_its_guard) {
    std::optional<subos::Unit> unit;
    Record r;
    {
        const std::scoped_lock held{lock_};
        const auto* known = table_.find(id);
        if (!known || !known->active()) return;
        r = *known;
        if (const auto it = held_.find(id); it != held_.end()) unit = it->second.unit;
    }
    enum class Left { none, some, unknown } left = Left::unknown;
    if (unit) left = unit->empty() ? Left::none : Left::some;
    else if (!r.reference.empty()) {
        const auto seen = subos::observe(r.reference);
        left = !seen || *seen == subos::Seen::unknown || *seen == subos::Seen::unobservable ? Left::unknown
               : *seen == subos::Seen::empty                                                ? Left::none
                                                                                            : Left::some;
    } else if (!r.tried) left = Left::none;

    const auto ended = read_ending(home_, id);
    const std::scoped_lock held{lock_};
    const auto* known = table_.find(id);
    if (!known || !known->active()) return;
    if (const auto it = held_.find(id); !by_its_guard && it != held_.end() && it->second.guarded) return;    // it spoke meanwhile
    if (ended && !known->ending) change(id, [&](Record& r) { r.ending = ended->ending; });
    // A guard that wrote the end down and left nothing behind has answered for the unit as well.
    if (left == Left::unknown && ended && !ended->left) left = Left::none;
    if (left == Left::none) {
        const Ending none = r.tried || !r.reference.empty()
                                ? Ending{How::not_known, 0, {}}
                                : Ending{How::refused, 0, {{"its guard", "ended before it had started anything", {}}}};
        return finish(id, none);
    }
    if (left == Left::some) {
        if (known->state == State::lost) change(id, [](Record& r) { r.happen(Happened::found); });
        return;
    }
    if (known->state != State::lost) {
        change(id, [](Record& r) { r.happen(Happened::not_told); });
        note(luban::journal::Kind::Lifecycle, "lost", *table_.find(id));
    }
}

void Manager::look() {
    std::set<std::string> guards;
    if (const auto found = node_->resolve("guard/*", {}, 2s))
        for (const auto& g : *found) guards.insert(g.path);
    std::vector<RunId> unguarded;
    {
        const std::scoped_lock held{lock_};
        for (const auto& [id, record] : table_.all()) {
            if (!record.active()) continue;
            auto& h   = held_[id];
            h.guarded = guards.contains(std::format("{}/{}", node_->root(), guard_of(id)));
            if (h.guarded) h.patience = Clock::now() + 2s;    // one that goes is given a moment to come back
            else if (Clock::now() >= h.patience) unguarded.push_back(id);
        }
    }
    for (const auto id : unguarded) settle(id);
}

bool Manager::idle() {
    if (attending_ > 0) return false;
    if (Clock::now().time_since_epoch().count() - asked_ < std::chrono::duration_cast<Clock::duration>(kIdle).count()) return false;
    const std::scoped_lock held{lock_};
    return std::ranges::none_of(table_.all() | std::views::values,
                                [](const Record& r) { return r.active() && r.state != State::lost; });
}

// ── the questions ────────────────────────────────────────────────────

// The run a question is about: one there is, and of a run that asks, itself or one beneath it.
std::expected<RunId, Problems> Manager::meant(const Json& with, From from) const {
    const auto it = with.find("run");
    if (it == with.end() || !it->is_number_unsigned()) return refused("the question", "names no run");
    const auto id = it->get<RunId>();
    const std::scoped_lock held{lock_};
    const bool there = table_.find(id) && (!from || std::ranges::contains(table_.family(*from), id));
    if (!there) return refused(std::format("run {}", id), from ? "is not one of this run's" : "is not there");
    return id;
}

std::expected<Record, Problems> Manager::admit(const Request& request, From from) {
    std::unique_lock held{lock_};
    const Record* parent = from ? table_.find(*from) : nullptr;
    if (from && (!parent || parent->state == State::stopping || !parent->active()))
        return refused(std::format("run {}", *from), "is ending, and starts nothing new");
    const auto mine = from ? table_.family(*from) : std::vector<RunId>{};
    auto choice = choose(home_, request, {.id = table_.next(), .parent = parent, .run = [&](RunId id) {
        return !from || std::ranges::contains(mine, id) ? table_.find(id) : nullptr;
    }});
    if (!choice) return std::unexpected(std::move(choice.error()));
    if (choice->agent) {
        // One that has a name does one thing at a time.
        for (const auto& r : table_.all() | std::views::values) {
            const auto who = openas::parse(r.actor);
            if (r.active() && who && who->kind == openas::Kind::agent && who->name == *choice->agent)
                return refused(std::format("agent {}", *choice->agent), std::format("is at work already, in run {}", r.id));
        }
    }
    if (parent)
        if (auto more = within_its_parents(*parent, *choice); !more.empty()) return std::unexpected(std::move(more));
    choice->record.actor = actor_of(*choice, request, parent);
    choice->record.asked = now();
    const auto added = table_.add(std::move(choice->record));
    if (!added) return refused("the table of runs", added.error());
    held_[*added];
    const auto record = *table_.find(*added);
    note(luban::journal::Kind::Lifecycle, "asked", record, {{"program", record.arguments}, {"in", record.environment.name}});
    held.unlock();
    if (from && record.environment.limits.memory_bytes) {
        if (const auto shared = share_out(*from); !shared) {
            const std::scoped_lock again{lock_};
            finish(record.id, {How::refused, 0, {{"limits.memory", shared.error(), {}}}});
            return refused("limits.memory", shared.error());
        }
    }
    return record;
}

// What a run may use, those it asks for use of it. Under the lock.
Problems Manager::within_its_parents(const Record& parent, Choice& choice) const {
    Problems wrong;
    auto& limits = choice.record.environment.limits;
    if (const auto all = parent.environment.limits.memory_bytes) {
        std::uint64_t given = 0;
        for (const auto& r : table_.all() | std::views::values)
            if (r.active() && r.parent == parent.id) given += r.environment.limits.memory_bytes.value_or(0);
        const auto left = *all - std::min(*all, given);
        const bool said = limits.memory_bytes && choice.from.memory;
        if (!said) limits.memory_bytes = left / 2;
        if (*limits.memory_bytes == 0 || *limits.memory_bytes >= left)
            wrong.push_back({"limits.memory", std::format("is no less than what is left of run {}'s: {} bytes", parent.id, left), "state less, or wait for another of its runs to end"});
    }
    if (const auto all = parent.environment.limits.time) {
        const auto spent = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::milliseconds{parent.started ? now() - parent.started : 0});
        const auto left  = *all - std::min(*all, spent);
        const bool said  = limits.time && choice.from.time;
        if (!said) limits.time = left;
        if (left.count() <= 0 || *limits.time > left)
            wrong.push_back({"limits.time", std::format("is more than what is left of run {}'s: {} s", parent.id, left.count()), {}});
    }
    return wrong;
}

// Holds a run to what its own limit leaves beside those of the runs it asked for.
std::expected<void, std::string> Manager::share_out(RunId id) {
    std::uint64_t own = 0;
    std::optional<subos::Unit> unit;
    {
        const std::scoped_lock held{lock_};
        const auto* r = table_.find(id);
        if (!r || !r->active() || !r->environment.limits.memory_bytes) return {};
        own = *r->environment.limits.memory_bytes;
        for (const auto& other : table_.all() | std::views::values)
            if (other.active() && other.parent == id) own -= std::min(own, other.environment.limits.memory_bytes.value_or(0));
        if (const auto it = held_.find(id); it != held_.end()) unit = it->second.unit;
    }
    // One that uses more than it would be left with is not ended for that.
    if (const auto use = use_of(id); use.is_object() && use.value("memory", std::uint64_t{0}) >= own)
        return std::unexpected(std::format("run {} uses {} bytes now, and would be left with {}", id, use.value("memory", std::uint64_t{0}), own));
    if (unit) {
        if (const auto done = unit->limit_memory(own); !done) return std::unexpected(done.error().what);
        return {};
    }
    const auto said = node_->call(guard_of(id), Json{{"do", "limit"}, {"memory", own}}.dump(), 10s);
    if (!said) return std::unexpected("its guard does not answer");
    if (const auto done = answer_of(*said | std::views::join | std::ranges::to<std::string>()); !done) return std::unexpected(text_of(done.error()));
    return {};
}

Answer Manager::begin(const Json& with, From from) {
    const auto request = read_request(with);
    if (!request) return refused("the question", request.error());
    const auto record = admit(*request, from);
    if (!record) return std::unexpected(record.error());
    open_door(record->id);
    return to_json(*record);
}

// This program again, with other words and the streams of whoever asked.
std::expected<os::process::process, std::string> Manager::own_program(std::vector<std::string> words, const Handles& streams,
                                                                      std::vector<std::pair<std::string, std::optional<std::string>>> variables) const {
    const auto command = command_of(Part::luban, std::move(words));
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.cwd = home_.root;
    how.in = how.out = how.err = os::process::stdio::null;
    std::vector<os::channel::stream> given;
    for (const auto& s : streams) given.push_back(os::channel::stream::view(static_cast<std::uintptr_t>(s.value())));
    const os::channel::stream** const slots[] = {&how.in_stream, &how.out_stream, &how.err_stream};
    for (std::size_t i = 0; i < given.size() && i < std::size(slots); ++i) *slots[i] = &given[i];
    how.own_unit = true;
    how.env = std::move(variables);
    auto started = os::process::process::spawn(how);
    if (!started) return std::unexpected(started.error().message());
    return std::move(*started);
}

// The size of the terminal a run is asked for at, which one of its own begins with.
TerminalSize size_in(const Json& with) {
    TerminalSize out;
    const auto side = [&](const char* name, std::uint16_t& into) {
        const auto of = with.find("terminal");
        if (of == with.end() || !of->is_object()) return;
        if (const auto n = of->value(name, std::int64_t{0}); n > 0 && n < 10'000) into = static_cast<std::uint16_t>(n);
    };
    side("columns", out.columns);
    side("rows", out.rows);
    return out;
}

// A run whose guard is started here: one asked for in another run, or one that goes on by itself, which has a
// terminal where one can be made.
Answer Manager::start(const Json& with, From from, Handles streams) {
    auto run = begin(with, from);
    if (!run) return run;
    const auto id = run->at("run").get<RunId>();
    {
        const std::scoped_lock held{lock_};
        held_[id].variables = with.value("variables", std::vector<std::string>{});
    }
    const std::vector<std::string> guard {"__guard", std::to_string(id)};
    std::expected<os::process::process, std::string> started = std::unexpected(std::string{});
    if (run->value("detached", false)) {
        started = start_on_a_terminal(home_, id, size_in(with), command_of(Part::luban, guard));
        const std::scoped_lock held{lock_};
        held_[id].patience = Clock::now() + kUnspoken;
        if (started) {
            change(id, [](Record& r) { r.terminal = true; });
            // Whoever comes to it later has a terminal of its own kind; one that says nothing of it is one of these.
            auto& v = held_[id].variables;
            if (std::ranges::none_of(v, [](const std::string& one) { return one.starts_with("TERM=") && one != "TERM=dumb" && one != "TERM="; })) {
                std::erase_if(v, [](const std::string& one) { return one.starts_with("TERM="); });
                v.push_back("TERM=xterm-256color");
            }
        } else if (table_.find(id)->tried) {
            // Its guard had begun, and is told of no other.
            return refused("its terminal", started.error());
        } else {
            change(id, [&](Record& r) { r.notes.push_back({"the terminal", std::format("is none: {}; what the run writes is not kept", started.error()), {}}); });
        }
    }
    if (!started) started = own_program(guard, streams);
    if (!started) {
        const std::scoped_lock held{lock_};
        finish(id, {How::refused, 0, {{"its guard", std::format("cannot be started: {}", started.error()), {}}}});
        return refused("its guard", std::format("cannot be started: {}", started.error()));
    }
    // Waited for so that nothing of it is left; what it has to say it says itself.
    std::thread([p = std::move(*started)]() mutable { static_cast<void>(p.wait()); }).detach();
    return run;
}

// A guard says what it holds: once its program has started, and again to each manager that comes after.
Answer Manager::hold(const Json& with, Handles brought) {
    const auto id = meant(with, std::nullopt);
    if (!id) return std::unexpected(id.error());
    std::optional<subos::Unit> unit;
    if (!brought.empty() && brought.front().kind() == kal::kind::job)
        unit = subos::Unit::received(kal_job{static_cast<std::uintptr_t>(brought.front().release())});
    const std::scoped_lock held{lock_};
    const auto* record = table_.find(*id);
    if (!record->active()) return refused(std::format("run {}", *id), "has ended");
    const bool first = record->state == State::preparing;
    change(*id, [&](Record& r) {
        r.happen(Happened::started);
        r.reference = with.value("reference", std::string{});
        r.belonging = with.value("belonging", std::string{});
        r.started   = with.value("started", std::int64_t{0});
        if (with.contains("notes")) r.notes = read_problems(with["notes"]);
        r.elsewhere = with.value("elsewhere", r.elsewhere);
    });
    auto& h   = held_[*id];
    h.guarded = true;
    if (unit) h.unit = std::move(unit);
    if (const auto p = with.find("proxies"); p != with.end())
        h.proxies = {p->value("https", std::string{}), p->value("http", std::string{}), p->value("all", std::string{}), p->value("none", std::string{})};
    if (first) note(luban::journal::Kind::Lifecycle, "started", *table_.find(*id));
    // Held for a moment by a manager that ended before it let go.
    if (table_.find(*id)->still && attending_still_ != *id) {
        change(*id, [](Record& r) { r.still = false; });
        if (table_.find(*id)->state == State::running)
            std::thread([this, id = *id] { static_cast<void>(act(id, "resume")); }).detach();
    }
    return Json{{"state", name_of(table_.find(*id)->state)}};
}

// Its guard has written the end down, and says whether something of it goes on and what its branches hold.
Answer Manager::over(RunId id, const Json& with) {
    {
        const std::scoped_lock held{lock_};
        if (const auto changed = with.value("changed", std::vector<std::uint64_t>{}); !changed.empty())
            change(id, [&](Record& r) {
                for (std::size_t i = 0; i < r.branches.size() && i < changed.size(); ++i) r.branches[i].changed = changed[i];
            });
    }
    settle(id, true);
    // The last program of a unit may take a moment to be gone from it.
    const auto active = [&] {
        const std::scoped_lock held{lock_};
        return table_.find(id)->active();
    };
    const auto told = read_ending(home_, id);
    for (const auto until = Clock::now() + 1s; told && !told->left && active() && Clock::now() < until; settle(id, true)) std::this_thread::sleep_for(5ms);
    bool nothing = false, discarded = false;
    std::string_view state;
    {
        const std::scoped_lock held{lock_};
        const auto& r = *table_.find(id);
        state     = name_of(r.state);
        discarded = r.waits() && r.environment.changes == subos::Changes::discard;
        nothing = r.waits() && (with.value("nothing", false) || (r.ending && r.ending->how == How::refused));
    }
    // Branches nobody changed are of no use to anybody; whoever waits for the run need not wait for that.
    if (nothing) later([this, id] { static_cast<void>(decide(id, {{"outcome", name_of(Outcome::none)}})); });
    else if (discarded) later([this, id] { static_cast<void>(decide(id, {{"outcome", name_of(Outcome::dropped)}})); });
    return Json{{"state", state}};
}

Answer Manager::list(bool all, From from) {
    std::vector<Record> records;
    {
        const std::scoped_lock held{lock_};
        const auto family = from ? table_.family(*from) : std::vector<RunId>{};
        for (const auto& [id, r] : table_.all())
            if ((all || r.active()) && (!from || std::ranges::contains(family, id))) records.push_back(r);
    }
    Json out = Json::array();
    for (const auto& r : records) {
        auto one = to_json(r);
        if (r.active())
            if (auto use = use_of(r.id); !use.is_null()) one["use"] = std::move(use);
        out.push_back(std::move(one));
    }
    return out;
}

Answer Manager::show(RunId id) {
    Json out;
    {
        const std::scoped_lock held{lock_};
        out = to_json(*table_.find(id));
    }
    if (auto use = use_of(id); !use.is_null()) out["use"] = std::move(use);
    return out;
}

// It and every run beneath it: the one that asks for others first, so that none is added behind the hand.
Answer Manager::pause(RunId id, bool pause) {
    std::vector<RunId> family;
    {
        const std::scoped_lock held{lock_};
        const auto state = table_.find(id)->state;
        if (state != (pause ? State::running : State::paused))
            return refused(std::format("run {}", id), std::format("is {}", name_of(state)));
        for (const auto one : table_.family(id))
            if (const auto s = table_.find(one)->state; s == (pause ? State::running : State::paused)) family.push_back(one);
    }
    Problems wrong;
    for (const auto one : family) {
        if (const auto done = act(one, pause ? "pause" : "resume"); !done) {
            wrong.push_back({std::format("run {}", one), done.error(), {}});
            continue;
        }
        const std::scoped_lock held{lock_};
        change(one, [&](Record& r) { r.happen(pause ? Happened::paused : Happened::resumed); });
        note(luban::journal::Kind::Lifecycle, pause ? "paused" : "resumed", *table_.find(one));
    }
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return nothing();
}

Answer Manager::stop(RunId id, std::chrono::milliseconds grace) {
    std::vector<RunId> family;
    std::set<RunId> still, lost;
    {
        const std::scoped_lock held{lock_};
        if (!table_.find(id)->active()) return nothing();
        for (const auto one : table_.family(id)) {
            const auto* r = table_.find(one);
            if (!r->active()) continue;
            if (r->state == State::paused) still.insert(one);
            if (r->state == State::lost) lost.insert(one);
            family.push_back(one);
            change(one, [](Record& r) { r.happen(Happened::stop_asked); });
            note(luban::journal::Kind::Lifecycle, "stopping", *r);
        }
    }
    const auto left = [&] {
        const std::scoped_lock held{lock_};
        std::vector<RunId> out;
        for (const auto one : family)
            if (table_.find(one)->active()) out.push_back(one);
        return out;
    };
    const auto wait_for_the_end = [&](std::chrono::milliseconds up_to) {
        for (const auto until = Clock::now() + up_to; !left().empty() && Clock::now() < until;) std::this_thread::sleep_for(10ms);
    };
    bool asked = false;
    if (grace > 0ms)
        for (const auto one : family) {
            asked = act(one, "ask").has_value() || asked;
            if (still.contains(one)) static_cast<void>(act(one, "resume"));    // it learns of it when it runs
        }
    if (asked) wait_for_the_end(grace);
    Problems wrong;
    for (const auto one : left()) {
        const auto done = act(one, "end");
        if (done) continue;
        // Of one that was lost, whoever says it is to be over at once has looked for its programs.
        if (lost.contains(one) && grace == 0ms) {
            const std::scoped_lock held{lock_};
            finish(one, {How::not_known, 0, {{"its end", "is the word of whoever stopped it: nothing here could tell", {}}}});
        } else if (lost.contains(one)) {
            wrong.push_back({std::format("run {}", one), "is lost: nothing here has a hand on its programs",
                             std::format("look for them by name; once they are gone, luban stop --now {}", one)});
            std::erase(family, one);
            const std::scoped_lock held{lock_};
            change(one, [](Record& r) { r.happen(Happened::not_told); });
        } else {
            wrong.push_back({std::format("run {}", one), done.error(), {}});
        }
    }
    // An end is told by the guard, or found by looking at the unit where there is none.
    for (const auto until = Clock::now() + 5s; !left().empty() && Clock::now() < until;) {
        for (const auto one : left()) {
            bool guarded = false;
            {
                const std::scoped_lock held{lock_};
                if (const auto it = held_.find(one); it != held_.end()) guarded = it->second.guarded;
            }
            if (!guarded) settle(one);
        }
        wait_for_the_end(50ms);
    }
    // One that ended by itself while a hand was laid on it has ended.
    const auto still_there = left();
    std::erase_if(wrong, [&](const auto& p) {
        return std::ranges::any_of(family, [&](RunId one) { return p.where == std::format("run {}", one) && !std::ranges::contains(still_there, one); });
    });
    for (const auto one : still_there)
        if (std::ranges::none_of(wrong, [&](const auto& p) { return p.where == std::format("run {}", one); }))
            wrong.push_back({std::format("run {}", one), "still has a program, or cannot be told to have none", {}});
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return nothing();
}

// ── the files ────────────────────────────────────────────────────────

// One of the programs this one asks: started when nobody answers, and again when one has gone.
Answer Manager::ask_own(const Own& own, std::string_view verb, const Json& with, Handles handles, Handles* brought) {
    const auto name = std::format("{}/{}", own.name, verb), hello = std::format("{}/hello", own.name);
    const auto body = with.dump(-1, ' ', false, Json::error_handler_t::replace);
    for (int attempt = 0;; ++attempt) {
        Handles lent;
        for (const auto& h : handles) lent.push_back(Handle::lent(h.value(), h.kind()));
        auto said = node_->call_with(name, body, std::move(lent), kLong);
        if (said) return joined(*said, brought);
        const auto code = said.error().code;
        if ((code != openbus::ErrorCode::gone && code != openbus::ErrorCode::not_found) || attempt == 3)
            return refused(std::string{own.called}, said.error().message, std::format("see the end of {}", home_.journal().string()));
        if (const auto s = own.start(home_); !s) return refused(std::string{own.called}, std::format("cannot be had: {}", s.error()));
        for (const auto until = Clock::now() + 10s; Clock::now() < until && !node_->call(hello, "{}", 2s);) std::this_thread::sleep_for(5ms);
    }
}

Answer Manager::versions(std::string_view verb, const Json& with, Handles handles, Handles* brought) {
    return ask_own({"versions", "the versions of files", &start_versions}, verb, with, std::move(handles), brought);
}

namespace {

Json places_of(const Record& r) {
    Json out = Json::array();
    for (const auto& b : r.branches) {
        Json one {{"at", b.at}};
        const auto& places = r.environment.places;
        if (const auto it = std::ranges::find(places, b.at, &subos::Place::at); it != places.end())
            one.update({{"hidden", it->hidden}, {"read_only", it->read_only}});
        out.push_back(std::move(one));
    }
    return out;
}

}  // namespace

// The run whose branch of `at` a run works on: its own, or that of the one it shares with.
std::optional<RunId> Manager::owner_of(const Record& record, const std::string& at) const {
    const auto id = record.branches.empty() ? record.shares : std::optional{record.id};
    const std::scoped_lock held{lock_};
    const auto* owner = id ? table_.find(*id) : nullptr;
    if (!owner || owner->outcome != Outcome::undecided || !std::ranges::contains(owner->branches, at, &Branch::at)) return std::nullopt;
    return id;
}

// Holds the programs of a run still while `what` goes on. Whatever comes of it, one that ran runs again; if this
// program ends meanwhile, the next one sees to that.
Answer Manager::still(RunId id, const std::function<Answer()>& what) {
    static std::mutex one_at_a_time;
    const std::scoped_lock one{one_at_a_time};
    bool runs = false;
    {
        const std::scoped_lock held{lock_};
        runs = table_.find(id)->state == State::running;
        if (runs) {
            attending_still_ = id;
            change(id, [](Record& r) { r.still = true; });
        }
    }
    const bool held_still = runs && act(id, "pause").has_value();
    auto said = what();
    bool resume = false;
    if (runs) {
        const std::scoped_lock held{lock_};
        resume = held_still && table_.find(id)->state != State::paused;    // somebody may have paused it for good
        change(id, [](Record& r) { r.still = false; });
        attending_still_ = 0;
    }
    if (resume) static_cast<void>(act(id, "resume"));
    return said;
}

// The directories a run works in that it does not open itself: a branch of each of its project's, made when they are
// asked for first and, asked for in a run that has one itself, of what that holds now; all of the environment it
// shares with another run; and whatever is given to it by a run that has no more itself.
Answer Manager::files(RunId id, Handles& out) {
    Record r;
    std::optional<Record> above, shared;
    {
        const std::scoped_lock held{lock_};
        r = *table_.find(id);
        if (r.parent) if (const auto* p = table_.find(*r.parent)) above = *p;
        if (r.shares) if (const auto* s = table_.find(*r.shares)) shared = *s;
    }
    if (r.shares) {
        const auto whose = std::format("run {}", *r.shares);
        if (!shared || (!shared->branches.empty() && shared->outcome != Outcome::undecided)) return refused(whose, "has no files any more");
        // Its guard has every one of them in its hands; without it, the branches can be opened again.
        if (auto all = in_the_hands_of(shared->id, out)) return all;
        if (shared->branches.empty()) return Json::array();
        return versions("files", {{"run", shared->id}, {"places", places_of(*shared)}}, {}, &out);
    }
    Json told = Json::array();
    if (!r.branches.empty()) {
        Json ask {{"run", id}, {"places", places_of(r)}};
        if (const auto owner = above ? owner_of(*above, r.branches.front().at) : std::nullopt) {
            const auto now = still(*owner, [&] {
                return versions("commit", {{"run", *owner}, {"places", ask["places"]}, {"label", std::format("before run {}", id)}});
            });
            if (!now) return now;
            ask["of"] = *owner;
            for (std::size_t i = 0; i < now->size() && i < ask["places"].size(); ++i) ask["places"][i]["version"] = (*now)[i]["version"];
        }
        auto made = versions("derive", ask, {}, &out);
        if (!made) return made;
        const std::scoped_lock held{lock_};
        change(id, [&](Record& r) {
            for (std::size_t i = 0; i < r.branches.size() && i < made->size(); ++i) r.branches[i].began = (*made)[i].value("began", std::string{});
        });
        told = std::move(*made);
    }
    if (above && above->environment.isolation != subos::Isolation::agreed)
        if (auto wrong = from_what_is_held(*above, r, told, out); !wrong.empty()) return std::unexpected(std::move(wrong));
    return told;
}

// Every directory a run's guard holds, by the names the run knows them by.
Answer Manager::in_the_hands_of(RunId id, Handles& out) {
    auto said = node_->call_with(guard_of(id), Json{{"do", "files"}}.dump(), {}, 10s);
    if (!said) return refused(std::format("run {}", id), "has no guard that answers");
    return joined(*said, &out);
}

// A run that was asked for in one that has only what it was given is given its directories by that one's: each is
// opened beneath a directory its guard holds, by names that are directories themselves, so that no link leads out.
Problems Manager::from_what_is_held(const Record& above, const Record& r, Json& told, Handles& out) {
    Handles held;
    const auto names = in_the_hands_of(above.id, held);
    if (!names) return names.error();
    Problems wrong;
    for (const auto& p : r.environment.places) {
        const auto kind = p.from.starts_with(kHost) ? kHost : kApart;
        const auto path = source(p, kind);
        if (!path) continue;
        bool given = false;
        for (std::size_t i = 0; i < names->size() && i < held.size() && !given; ++i) {
            const auto& places = above.environment.places;
            const auto  q      = std::ranges::find(places, (*names)[i].value("at", std::string{}), &subos::Place::at);
            const auto  whole  = q == places.end() ? std::nullopt : source(*q, kind);
            const auto  rest   = whole ? subos::below(*path, *whole) : std::nullopt;
            if (!rest) continue;
            auto directory = beneath(held[i], rest->empty() ? "." : *rest);
            if (!directory.valid()) continue;
            out.push_back(std::move(directory));
            told.push_back({{"at", p.at}});
            given = true;
        }
        if (!given) wrong.push_back({p.at, std::format("is not beneath a directory run {} has: {}", above.id, *path), {}});
    }
    return wrong;
}

// A run that has branches of its own, and whose changes may still be decided about.
std::expected<Record, Problems> Manager::with_branches(RunId id, bool to_change) const {
    const auto run = std::format("run {}", id);
    const std::scoped_lock held{lock_};
    const auto& r = *table_.find(id);
    if (r.shares) return refused(run, std::format("works on the files of run {}", *r.shares));
    if (r.branches.empty()) return refused(run, "works on the original files: what it changed is changed there");
    if (r.outcome == Outcome::none) return refused(run, "changed nothing");
    if (r.outcome != Outcome::undecided) return refused(run, std::format("had changes, which were {}", name_of(r.outcome)));
    if (r.branches.front().began.empty()) return refused(run, "has no files yet");
    if (to_change) {
        if (r.active()) return refused(run, std::format("is {}", name_of(r.state)), std::format("luban stop {}, or wait for its end", id));
        for (const auto& other : table_.all() | std::views::values)
            if (other.active() && other.shares == id) return refused(run, std::format("has files run {} still works on", other.id), std::format("luban stop {}", other.id));
    }
    return r;
}

// Its directories to look at, as they are or as they were when it began.
Answer Manager::open(RunId id, const Json& with, Handles& out) {
    const auto r = with_branches(id, false);
    if (!r) return std::unexpected(r.error());
    return versions(with.value("began", false) ? "began" : "files", {{"run", id}, {"places", places_of(*r)}}, {}, &out);
}

Answer Manager::about_files(std::string_view verb, RunId id, const Json& with, From from, Handles brought) {
    const auto r = with_branches(id, verb != "changes" && verb != "texts");
    if (!r) return std::unexpected(r.error());
    Json ask {{"run", id}, {"places", places_of(*r)}};
    for (const auto* more : {"paths", "ours", "theirs", "settled", "merged", "fresh"})
        if (const auto it = with.find(more); it != with.end()) ask[more] = *it;
    // They come to whoever asks: a person's directory, or the branch of the run that asks.
    std::optional<RunId> into;
    if (from) {
        Record asks;
        {
            const std::scoped_lock held{lock_};
            asks = *table_.find(*from);
        }
        into = owner_of(asks, r->branches.front().at);
        if (into) ask["of"] = *into;
    }
    const auto done = [&] { return versions(verb, ask, std::move(brought)); };
    return into && verb == "meet" ? still(*into, done) : done();
}

// What becomes of a run's changes is decided once, and its branches are gone then.
Answer Manager::decide(RunId id, const Json& with) {
    const auto word    = with.value("outcome", std::string{});
    const auto outcome = word == name_of(Outcome::taken) ? Outcome::taken : word == name_of(Outcome::dropped) ? Outcome::dropped : Outcome::none;
    const auto r = with_branches(id, true);
    if (!r) return std::unexpected(r.error());
    if (auto gone = versions("drop", {{"run", id}, {"places", places_of(*r)}}); !gone) return gone;
    // What a taking that was ended has left.
    std::error_code ignored;
    std::filesystem::remove_all(home_.taking(id), ignored);
    const std::scoped_lock held{lock_};
    change(id, [&](Record& r) { r.outcome = outcome; });
    note(luban::journal::Kind::Lifecycle, name_of(outcome), *table_.find(id));
    return nothing();
}

// git, where a run's directories are, for one that may not open them itself.
Answer Manager::git(RunId id, const Json& with, Handles streams) {
    std::vector<std::string> words {"__git", std::to_string(id)};
    words.append_range(with.value("words", std::vector<std::string>{}));
    // What the two sides of a fetch speak, which git says by this variable.
    std::vector<std::pair<std::string, std::optional<std::string>>> variables;
    if (const auto protocol = with.value("protocol", std::string{}); !protocol.empty()) variables.emplace_back("GIT_PROTOCOL", protocol);
    auto started = own_program(std::move(words), streams, std::move(variables));
    if (!started) return refused("git", started.error());
    const auto ended = started->wait();
    return Json{{"status", ended ? ended->shell_code() : kFailed}};
}

// A connection to a host for a run whose environment names it, made by the program that has the network.
Answer Manager::connect(RunId id, const Json& with, Handles& out) {
    const auto host = with.value("host", std::string{});
    const auto port = with.value("port", std::uint16_t{0});
    std::string proxy;
    {
        const std::scoped_lock held{lock_};
        const auto& r = *table_.find(id);
        const auto& e = r.environment;
        auto&       h = held_[id];
        const bool may = e.network == subos::Network::all || (e.network == subos::Network::named && named(e.hosts, host));
        if (h.reached.insert(std::format("{}{}", may ? "" : "not ", host)).second)
            note(luban::journal::Kind::Net, may ? "connected" : "not connected", r, {{"host", host}, {"port", port}});
        if (!may) return refused(host, std::format("is not a host run {} may reach", id), std::string{kNotNamed});
        proxy = proxy_for(h.proxies, host, with.value("tunnel", true));
    }
    return ask_own({"network", "the network", &start_network}, "connect", {{"host", host}, {"port", port}, {"proxy", proxy}}, {}, &out);
}

// Why a run may not have what it asks for, by the word of a person; most write none.
std::optional<subos::Problem> Manager::may_not(std::string_view asked, const Json& with, RunId from) const {
    const auto does = std::ranges::find(kDoes, asked, &Does::asked);
    if (does == std::end(kDoes)) return std::nullopt;
    const auto may = read_may(home_);
    if (!may) return may.error().front();
    if (!*may) return std::nullopt;
    const bool takes = asked == "decide" && with.value("outcome", std::string{}) == name_of(Outcome::taken);
    const std::scoped_lock held{lock_};
    const auto& r = *table_.find(from);
    auto no = refusal(**may, takes ? "run.take" : does->verb, does->effect, r.actor, with.value("host", std::string{}));
    if (no) note(luban::journal::Kind::Perm, "refused", r, {{"asked", does->verb}});
    return no;
}

Answer Manager::answer(std::string_view verb, const Json& with, From from, xbus::Call& call, bool& later, Handles& out) {
    if (verb == "hello") return Json{{"protocol", kProtocol}};
    if (verb == "leave") {
        over_ = true;
        return nothing();
    }
    if (from)
        if (const auto no = may_not(verb, with, *from)) return std::unexpected(Problems{*no});
    if (verb == "begin") return begin(with, from);
    if (verb == "start") return start(with, from, call.take_handles());
    if (verb == "connect") return from ? connect(*from, with, out) : refused("the network", "is a person's own to use");
    if (verb == "not-started" && from) {
        const std::scoped_lock held{lock_};
        held_[*from].refused = {{table_.find(*from)->path, with.value("why", std::string{}), {}}};
        return nothing();
    }
    if (verb == "hold") return hold(with, call.take_handles());
    if (verb == "list") return list(with.value("all", false), from);

    const auto id = meant(with, from);
    if (!id) return std::unexpected(id.error());
    if (verb == "take") {
        const std::scoped_lock held{lock_};
        auto out = to_json(*table_.find(*id));
        out["variables"] = std::exchange(held_[*id].variables, {});
        return out;
    }
    if (verb == "try") {
        const std::scoped_lock held{lock_};
        if (table_.find(*id)->state != State::preparing) return refused(std::format("run {}", *id), "was stopped before it started");
        change(*id, [](Record& r) { r.tried = true; });
        return nothing();
    }
    if (verb == "over") return over(*id, with);
    if (verb == "refused") {
        const std::scoped_lock held{lock_};
        return to_json(held_[*id].refused);
    }
    if (verb == "files") return files(*id, out);
    if (verb == "look") {
        Record r;
        {
            const std::scoped_lock held{lock_};
            r = *table_.find(*id);
        }
        return versions("look", {{"run", *id}, {"places", places_of(r)}});
    }
    if (verb == "open") return open(*id, with, out);
    if (verb == "git") return git(*id, with, call.take_handles());
    if (from && *id == *from && std::ranges::contains(kOfWhoeverTakes, verb)) return refused(std::format("run {}", *id), "cannot decide about its own changes: whoever asked for it does");
    if (verb == "changes" || verb == "texts" || verb == "meet" || verb == "merge" || verb == "write") return about_files(verb, *id, with, from, call.take_handles());
    if (verb == "decide") return decide(*id, with);
    if (verb == "show") {
        auto shown = show(*id);
        // Where a run finds its own places, for what it does there itself.
        if (const std::scoped_lock held{lock_}; shown && from) (*shown)["here"] = table_.find(*from)->elsewhere;
        return shown;
    }
    if (verb == "pause") return pause(*id, true);
    if (verb == "resume") return pause(*id, false);
    if (verb == "stop") return stop(*id, std::chrono::milliseconds{with.value("grace", std::int64_t{std::chrono::milliseconds{kGrace}.count()})});
    if (verb == "wait") {
        const std::scoped_lock held{lock_};
        const auto* r = table_.find(*id);
        if (!r->active()) return to_json(*r);
        held_[*id].waiting.push_back(call);
        later = true;
        return nothing();
    }
    return refused("the question", std::format("`{}` is not one of luban's", verb));
}

// Each question on a thread of its own: some wait for programs to end.
void Manager::attend(xbus::Call call, std::string_view verb, From from) {
    ++attending_;
    asked_ = Clock::now().time_since_epoch().count();
    std::thread([this, call = std::move(call), verb = std::string{verb}, from]() mutable {
        bool    later = false;
        Handles out;
        const auto said = answered(call.body(), [&](const Json& with) { return answer(verb, with, from, call, later, out); });
        if (!later) answer_call(call, said, std::move(out));
        asked_ = Clock::now().time_since_epoch().count();
        --attending_;
    }).detach();
}

void Manager::offer(const std::string& prefix, From from) {
    constexpr std::string_view everybody[] = {"hello", "start", "list", "show", "pause", "resume", "stop", "wait",
                                              "changes", "texts", "meet", "merge", "write", "decide", "git", "connect", "not-started"};
    constexpr std::string_view persons[]   = {"leave", "begin", "take", "try", "hold", "over", "refused", "look", "files", "open"};
    const auto add = [&](std::string_view verb) {
        static_cast<void>(node_->offer(prefix + std::string{verb}, {}, [this, verb, from](xbus::Call c) { attend(std::move(c), verb, from); }));
    };
    for (const auto verb : everybody) add(verb);
    if (!from)
        for (const auto verb : persons) add(verb);
}

std::expected<void, std::string> Manager::run() {
    std::error_code ignored;
    std::filesystem::create_directories(home_.manager(), ignored);
    if (const auto heard = router_.listen(); !heard) return std::unexpected(heard.error());
    std::atomic<bool> stop {false};
    std::thread routing {[&] { router_.run(stop); }};
    auto node = xbus::Node::connect({.name = "luban-manager", .router = name_in(home_.manager()), .telemetry = false, .patient = true});
    node_ = std::move(*node);
    std::vector<RunId> active;
    {
        const std::scoped_lock held{lock_};
        for (const auto& [id, record] : table_.all())
            if (record.active()) {
                held_[id].patience = Clock::now() + 2s;
                active.push_back(id);
            }
    }
    for (const auto id : active) open_door(id);
    {
        // Those that ended long ago are not told of any more, unless something of them waits for a decision.
        const std::scoped_lock held{lock_};
        std::vector<RunId> ended;
        for (const auto& [id, record] : table_.all())
            if (!record.active() && !record.waits()) ended.push_back(id);
        for (std::size_t i = 0; i + kEnded < ended.size(); ++i) table_.forget(ended[i]);
    }
    offer("runs/", std::nullopt);
    // For whoever looks for this program: a person, a test.
    static_cast<void>(write_file(home_.manager() / "program", own_number()));
    while (!over_ && !idle()) {
        look();
        std::this_thread::sleep_for(kTick);
    }
    // What was asked is answered before this program goes.
    for (const auto until = Clock::now() + 2s; attending_ > 0 && Clock::now() < until;) std::this_thread::sleep_for(5ms);
    std::this_thread::sleep_for(50ms);
    node_->close();
    stop = true;
    routing.join();
    return {};
}

}  // namespace

std::expected<void, std::string> manage(const Home& home) {
    auto table = Table::open(home);
    const auto ended = table ? std::make_unique<Manager>(home, std::move(*table))->run()
                             : std::expected<void, std::string>{std::unexpected(table.error())};
    // Nobody reads this program's streams. One that found another at the name has nothing to report.
    if (!ended && !xbus::RawConnection::connect(name_in(home.manager())))
        luban::journal::append(home.journal(), {.kind = luban::journal::Kind::Ops, .ts = {},
                                                .fields = {{"what", "the manager did not start"}, {"why", ended.error()}}});
    return ended;
}

}  // namespace luban::run
