// luban.service.nodes.visits: one node of an owner used from another: `luban at study ps` here is `luban ps` there, with the terminal it
// is typed at. The way between the two is the letters' (luban.oferry); but who comes by it does what the owner may do, and the program
// that has the way reads what strangers write. So it only passes the bytes on, and the two that are trusted prove their names once
// more inside of it (openferry 5.6), by a statement that is signed for nobody else (luban.service.runs.subjects). What comes then is
// openbus: one program is asked for, its streams are streams of the bus, and all of it ends with the way.
//
// Whoever comes says for whom, and is let in as that (openferry 5.6): the owner does here what is typed here; the admin of the node that
// the owner chose is this system's admin, and another agent a guest. Theirs is a run of this system's as any other (`luban run --visits`),
// so what they may is judged, asked and written down where it always is, and there is no second table of rights.
export module luban.service.nodes.visits;

import std;
import luban.home;
import luban.oferry.stream;
import luban.xbus.node;

export namespace luban {

class Visits {
public:
    // `lets`: the owner's other nodes may do here what the owner may; `own`: the admin of this one alone looks after it. That another
    // may be reached from here is always so.
    Visits(const Home& home, std::shared_ptr<xbus::Node> node, bool lets, bool own);
    ~Visits();
    Visits(const Visits&)            = delete;
    Visits& operator=(const Visits&) = delete;

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};

// Of the program that has the way: it is passed on to the other at this name, until either of the two ends. False: nobody is there.
inline constexpr std::string_view kCame = "came";
bool pass_on(const Home& home, std::string_view name, oferry::Stream& way);

}  // namespace luban

module :private;

import luban.authority.may;
import luban.home.programs;
import luban.ipc.ends;
import luban.ipc.signing;
import luban.ipc.terminal;
import luban.ipc.wire;
import luban.journal;
import luban.environment.devices;
import luban.oferry;
import luban.run.record;
import luban.service.nodes.lending;
import luban.xbus.router;
import mcpplibs.os.env;
import mcpplibs.os.ipc;
import mcpplibs.os.net;
import mcpplibs.os.process;
import mcpplibs.tinyhttps;
import openas;

namespace luban {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;
using namespace std::chrono_literals;
using Clock   = std::chrono::steady_clock;
using Process = std::shared_ptr<os::process::process>;

constexpr auto kLooks = 200ms;
constexpr auto kSoon  = 10s;                // for a handshake, and for somebody to come to what was made for them
constexpr auto kEnds  = 3s;                 // between asking a program to end and ending it
constexpr auto kStays = 1s;                 // between looks whether one that is here is the owner's still
constexpr std::size_t kAtOnce = 16;         // visits
constexpr std::string_view kThem[] = {"TERM", "COLORTERM", "LANG", "LC_ALL"};    // of the variables there, those that say what the terminal is

fs::path ways(const Home& home) { return home.node() / "visits"; }
std::string anew() { return std::format("{:08x}{:08x}", std::random_device{}(), std::random_device{}()); }

// Of an answer of the program that reads what strangers write: what is no text is none.
std::string text_of_theirs(const Json& said, const char* name) {
    const auto it = said.is_object() ? said.find(name) : said.end();
    return it != said.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

// A connection of this computer's as a way.
class Local final : public oferry::Stream {
public:
    explicit Local(os::ipc::connection of) : of_(std::move(of)) {}
    std::optional<std::size_t> read(std::span<char> into, std::chrono::milliseconds most) override {
        const auto piece = of_.read_for(most, into.size());
        if (piece && !*piece) return std::nullopt;
        if (!piece) return 0;
        std::ranges::copy(**piece, into.begin());
        return (*piece)->size();
    }
    bool write(std::string_view bytes) override { return of_.write(bytes).has_value(); }
    void end() override { of_.shutdown(); }

private:
    os::ipc::connection of_;
};

xbus::Carrier carrier_of(oferry::Stream& way) {
    return {.read = [&way](std::span<char> into, std::chrono::milliseconds most) -> std::optional<std::size_t> {
                const auto n = way.read(into, most);
                return !n ? std::optional<std::size_t>{0} : *n == 0 ? std::nullopt : n;
            },
            .write = [&way](std::string_view bytes) { return way.write(bytes); },
            .end   = [&way] { way.end(); }};
}

// A bus for one visit, at a name in this home's directory of buses, which goes with it.
struct Bus {
    fs::path          at, stream;    // the second for a program of the system, whose names are to be short: a hundred bytes on macOS
    xbus::Router      router;
    std::atomic<bool> stop { false };
    std::thread       routing;

    // `within`: where whoever is to come to it finds it, else among the buses of this home.
    Bus(const Home& home, std::string_view root, fs::path within = {})
        : at((within.empty() ? home.bus() : std::move(within)) / std::format("visit-{}", anew())), stream(home.bus() / std::format("v-{}", anew().substr(0, 8))),
          router({.root = std::string{root}, .listen = {name_in(at), {"unix", stream.string()}}, .permissions = xbus::Permissions::all(), .log = {}}) {}
    std::expected<void, std::string> begin(std::function<void()> each = [] {}) {
        std::error_code ec;
        fs::create_directories(at, ec);
        if (const auto heard = router.listen(); !heard) return std::unexpected(heard.error());
        routing = std::thread([this, each = std::move(each)] {
            for (; !stop; each()) router.run_once(100);
        });
        return {};
    }
    ~Bus() {
        stop = true;
        if (routing.joinable()) routing.join();
        std::error_code none;
        fs::remove_all(at, none);
        for (const auto* with : {"", ".lock"}) fs::remove(stream.string() + with, none);
    }
};

// The one program of a visit.
class Program {
public:
    // `whom`: who came and from where, `dev:lap`, where that is not the owner; `admin`: in the place of the one here.
    Program(const Home& home, std::string bus, std::string whom, bool admin) : home_(home), bus_(std::move(bus)), whom_(std::move(whom)), admin_(admin) {}
    ~Program() { end(); }

    Answer start(const Json& with) {
        auto words = with.value("words", std::vector<std::string>{});
        if (words.empty()) return refused("a visit", "says nothing that is to be done");
        if (const auto called = with.value("called", std::string{}); !called.empty() && called.size() <= 64) words.insert_range(words.begin(), std::array<std::string, 2>{std::string{kAt}, called});
        // Where it is done: beneath the home of whoever's this is, or where a whole path leads. Whoever else came is where the admin
        // works, or in a directory that goes with them.
        const auto      said = with.value("directory", std::string{});
        std::error_code none;
        auto            work = said.empty() ? home_.person_home : (fs::path{home_.person_home} / said).string();
        if (!whom_.empty()) {
            if (!said.empty()) return refused(std::format("the directory {}", said), "is for the owner to be in");
            const auto place = admin_ ? home_.agents() / kAdmin / "work" : home_.node() / "guests" / anew();
            fs::create_directories(place, none);
            if (!admin_) guests_ = place;
            work = place.string();
            words.insert_range(words.begin(), std::array<std::string, 3>{std::string{kVisit}, admin_ ? "admin" : "guest", whom_});
        }
        if (!fs::is_directory(work, none)) return refused(std::format("the directory {}", said), "is not there");
        std::vector<std::pair<std::string, std::optional<std::string>>> variables {{std::string{kHome}, home_.root.string()}};
        for (const auto& [name, value] : with.value("variables", std::map<std::string, std::string>{}))
            if (std::ranges::contains(kThem, name)) variables.emplace_back(name, value);
        const auto command = command_of(Part::luban, words);
        const auto size    = with.find("terminal");
        const std::scoped_lock held{lock_};
        if (began_) return refused("a visit", "has its program already");
        std::expected<os::process::process, std::string> started = std::unexpected(std::string{});
        const bool terminal = size != with.end() && no_terminals().empty();
        if (terminal) {
            started = start_on_a_terminal({.bus = bus_, .work = work, .variables = variables}, "at/terminal",
                                          {.columns = size->value("columns", std::uint16_t{120}), .rows = size->value("rows", std::uint16_t{40})}, command);
        } else {
            started = spawned(command, work, std::move(variables), os::process::stdio::pipe);
        }
        return begun(std::move(started)).transform([&] { return Json{{"terminal", terminal}}; });
    }

    // Or the one that stands between a device of this computer and whoever came: its streams are what the two say to each other.
    Answer lend(std::vector<std::string> words, const std::vector<std::string>& desktop) {
        std::vector<std::pair<std::string, std::optional<std::string>>> variables {{std::string{kHome}, home_.root.string()}};
        for (const auto& one : desktop)
            if (const auto equals = one.find('='); equals != one.npos) variables.emplace_back(one.substr(0, equals), one.substr(equals + 1));
        words.insert(words.begin(), std::string{kLend});
        const std::scoped_lock held{lock_};
        if (began_) return refused("a visit", "has its program already");
        return begun(spawned(command_of(Part::luban, words), home_.root.string(), std::move(variables), os::process::stdio::null)).transform([] { return Json::object(); });
    }

private:
    using Started = std::expected<os::process::process, std::string>;
    static Started spawned(const std::vector<std::string>& command, const std::string& work, std::vector<std::pair<std::string, std::optional<std::string>>> variables, os::process::stdio err) {
        os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
        how.cwd = work;
        how.in  = os::process::stdio::pipe;
        how.err = err;
        how.env = std::move(variables);
        how.own_unit = true;
        auto made = os::process::process::spawn(how);
        if (!made) return std::unexpected(made.error().message());
        return std::move(*made);
    }
    // What was started is the one of this visit, and how it ends is waited for. Under the lock.
    std::expected<void, Problems> begun(Started started) {
        if (!started) return refused("luban", std::format("cannot be started here: {}", started.error()));
        program_ = std::make_shared<os::process::process>(std::move(*started));
        began_   = true;
        changed_.notify_all();
        std::thread([this, p = program_, me = gone_] {
            const auto ended = p->wait();
            const std::scoped_lock held{me->lock};
            if (me->is) return;
            const std::scoped_lock its{lock_};
            status_ = ended ? ended->shell_code() : 125;
            changed_.notify_all();
        }).detach();
        return {};
    }

public:

    // One of its streams, which is there before it is: 0 is what it reads.
    void stream(xbus::Stream s) {
        const auto  which = s.body();
        const auto  p     = program();
        if (!p) return s.close();
        if (which == "0") {
            for (;;) {
                auto chunk = s.read(kLooks);
                if (!chunk && s.ended() && !(chunk = s.read(0ms))) break;
                if (chunk && !p->write(chunk->bytes)) break;
            }
            p->close_input();
        } else {
            for (;;) {
                const auto piece = which == "1" ? p->read_output_for(kLooks) : p->read_error_for(kLooks);
                if (piece && !*piece) {
                    if (s.ended()) return;
                    continue;
                }
                if (!piece || (*piece)->empty() || !s.write(**piece, 24h)) break;
            }
        }
        s.close();
    }

    Answer wait() {
        std::unique_lock held{lock_};
        changed_.wait(held, [&] { return over_ || status_; });
        if (!status_) return refused("the program", "was ended");
        return Json{{"status", *status_}};
    }
    void ask_to_end() {
        if (const auto p = program()) p->terminate();
    }
    // Nobody is there any more for whom it was started.
    void end() {
        Process p;
        {
            const std::scoped_lock held{lock_};
            over_ = true;
            changed_.notify_all();
            if (!status_) p = program_;
        }
        if (p) {
            p->terminate();
            std::unique_lock held{lock_};
            if (!changed_.wait_for(held, kEnds, [&] { return status_.has_value(); })) p->end_unit(), p->kill();
        }
        std::error_code none;
        if (!guests_.empty()) fs::remove_all(guests_, none);
        const std::scoped_lock held{gone_->lock};
        gone_->is = true;
    }

private:
    struct Gone {
        std::mutex lock;
        bool       is { false };
    };
    Process program() {
        std::unique_lock held{lock_};
        changed_.wait_for(held, kSoon, [&] { return over_ || began_; });
        return program_;
    }

    Home                    home_;
    std::string             bus_, whom_;
    bool                    admin_ { false };
    fs::path                guests_;    // of one who is neither the owner nor the admin, for as long as they are here
    std::mutex              lock_;
    std::condition_variable changed_;
    Process                 program_;
    std::optional<int>      status_;
    bool                    began_ { false }, over_ { false };
    std::shared_ptr<Gone>   gone_ { std::make_shared<Gone>() };
};

}  // namespace

bool pass_on(const Home& home, std::string_view name, oferry::Stream& way) {
    auto there = os::ipc::connection::connect(ways(home), name);
    if (!there) return way.end(), false;
    Local other{std::move(*there)};
    oferry::join(way, other);
    return true;
}

struct Visits::Impl {
    Home                        home;
    std::shared_ptr<xbus::Node> node;
    bool                        lets { false }, own { false };
    std::atomic<bool>           over { false };
    std::atomic<std::size_t>    now_there { 0 }, names { 0 };    // visits; names that are looked up
    mutable Lending             lends;
    std::thread                 listens;

    Answer ask(std::string_view service, std::string_view what, const Json& with = Json::object()) const { return ask_service(*node, home, service, what, with); }
    void   note(std::string_view what, std::string_view peer, std::string_view more = {}) const {
        luban::journal::append(home.journal(), {.kind = luban::journal::Kind::Perm, .ts = {}, .fields = {{"what", what}, {"node", peer}, {"asks", more}}});
    }

    struct Who {
        std::string              node, admin;
        std::vector<std::string> nodes;    // of the owner, without this one
    };
    Who who() const {
        const auto said = ask("runs", "node-who");
        Who        out {.node = said ? said->value("node", std::string{}) : std::string{}, .admin = {}, .nodes = {}};
        if (said && said->contains("domain")) out.nodes = (*said)["domain"].value("nodes", std::vector<std::string>{}), out.admin = (*said)["domain"].value("admin", std::string{});
        std::erase(out.nodes, out.node);
        return out;
    }
    openferry::Seat seat(const Who& is, std::string_view peer, std::string_view as) const {
        return openferry::seat({.self = is.node, .nodes = is.nodes, .admin = is.admin, .lets = lets, .keeps = own}, peer, as);
    }
    std::unique_ptr<oferry::Proof> proof(const std::string& name, std::string as = {}) const {
        return std::make_unique<oferry::Proof>(
            name,
            [this] {
                // Its own card alone, without those of its inboxes.
                const auto said = ask("nodes", "card");
                const auto all  = said ? oself::read_all(text_of_theirs(*said, "cards")) : oself::Result<std::vector<oself::Statement>>{};
                return all && !all->empty() ? all->front().text() : std::string{};
            },
            [this, name](oself::Statement s) { return oself::signed_by(std::move(s), signer_of(*node, home, name)); }, std::string{openferry::name_of(openferry::For::bus)}, std::move(as));
    }

    // ── somebody comes ──
    void comes(os::ipc::connection by) const {
        const auto is   = who();
        const auto self = proof(is.node);
        auto       path = oferry::answer_path(std::make_unique<Local>(std::move(by)), *self, luban::now(), kSoon);
        if (!path) return note("a node that came did not prove its name", {}, path.error().why);
        const auto peer = (*path)->name(), as = (*path)->as();
        const auto let  = seat(is, peer, as);
        const bool out  = let == openferry::Seat::none;
        if (out) note(std::ranges::contains(is.nodes, peer) ? "another node of the owner's came and is not let in" : "a node that is not the owner's came", peer, as);
        if (out && !std::ranges::contains(is.nodes, peer)) return;    // one of the owner's is told
        const bool owner = let == openferry::Seat::owner;
        // A guest is called by its name and its node's, as is whoever it asks something of; an agent there has not named itself so.
        const auto from = called(peer).value_or(peer.substr(0, 12));
        const auto whom = owner ? std::string{} : std::format("{}:{}", as.starts_with(openferry::as_agent) ? as.substr(openferry::as_agent.size()) : as, from);
        Bus bus {home, "host/visit"};
        // One that is taken out of the owner's while it is here goes: what it began and the ports it has end with the way.
        const auto begun = bus.begin([this, peer, as, let, way = path->get(), next = Clock::now() + kStays]() mutable {
            if (Clock::now() < next) return;
            next = Clock::now() + kStays;
            if (const auto now = who(); !now.node.empty() && seat(now, peer, as) != let) way->end();
        });
        if (!begun) return note("a visit had no bus", peer, begun.error());
        auto here = xbus::Node::connect({.name = "luban-visit", .router = name_in(bus.at), .telemetry = false});
        if (!here) return note("a visit had no bus", peer, here.error());
        const auto one   = std::make_shared<Program>(home, bus.stream.string(), whom, let == openferry::Seat::admin);
        const auto offer = [&](std::string name, std::function<Answer(const Json&)> answer) {
            static_cast<void>((*here)->offer("at/" + name, {}, [answer = std::move(answer)](xbus::Call call) {
                std::thread([call = std::move(call), answer] { answer_call(call, answered(call.body(), answer)); }).detach();
            }));
        };
        static_cast<void>((*here)->offer_stream("at/stream", {}, [one](xbus::Stream s) { std::thread([one, s = std::move(s)]() mutable { one->stream(std::move(s)); }).detach(); }));
        // What follows until `wait` is the owner's alone: whoever else came asks luban, which knows who they are.
        // A port of this computer, as programs here reach it.
        const auto reached = [](std::uint16_t port) { return os::net::connect({os::net::address::loopback_v4(), port}); };
        const auto offer_the_owner = [&](std::string name, std::function<Answer(const Json&)> answer) {
            offer(std::move(name), owner ? std::move(answer) : [this, out, as](const Json&) -> Answer {
                if (out && as.empty()) return refused(std::format("node {}", who().node.substr(0, 12)), "lets nobody do anything there from another node", "there: luban node set --lets domain");
                return refused("this", "is for the owner to have from another node");
            });
        };
        offer_the_owner("listens", [reached, this, peer](const Json& with) -> Answer {
            const auto port = with.value("port", 0);
            note("another node of the owner's asks for a port", peer, std::to_string(port));
            if (port <= 0 || port > 65535 || !reached(static_cast<std::uint16_t>(port))) return refused(std::format("port {}", port), "nobody listens there");
            return nothing();
        });
        if (owner) static_cast<void>((*here)->offer_stream("at/port", {}, [reached](xbus::Stream s) {
            std::thread([reached, s = std::move(s)]() mutable {
                std::uint16_t port = 0;
                std::from_chars(s.body().data(), s.body().data() + s.body().size(), port);
                auto to = reached(port);
                if (!to) return s.close();
                relay(side_of(std::make_shared<os::ipc::connection>(std::move(*to))), side_of(s));
            }).detach();
        }));
        // The windows of a run here, for a person who is there: which programs have some, and those of one over a stream.
        offer_the_owner("windows", [this](const Json& with) { return ask("runs", "windows", {{"run", with.value("run", RunId{0})}, {"do", "programs"}}); });
        if (owner) static_cast<void>((*here)->offer_stream("at/window", {}, [this, peer](xbus::Stream s) {
            std::thread([this, peer, s = std::move(s)]() mutable {
                auto with = read_json(s.body());
                auto two  = ends();
                if (!with.is_object() || !two) return s.close();
                note("another node of the owner's has the windows of a run", peer, std::to_string(with.value("run", RunId{0})));
                with["do"] = "attach", with["where"] = called(peer).value_or(peer.substr(0, 12));
                // They are shown once whoever is there has said what they can show, which passes here.
                std::jthread asks {[&, theirs = std::move(two->theirs)]() mutable {
                    Handles beside;
                    beside.push_back(std::move(theirs));
                    if (!ask_service(*node, home, "runs", "windows", with, std::move(beside))) two->mine->shutdown();
                }};
                relay(side_of(two->mine), side_of(s));
            }).detach();
        }));
        // A device here for what runs there. Where the owner's other nodes do what the owner may, it is theirs as the rest is; where they
        // do not, the owner is asked, once of each kind.
        const auto lent = std::make_shared<std::shared_ptr<void>>();
        offer("lend", [this, one, peer, from, owner, lent, whose = as.empty()](const Json& with) -> Answer {
            if (!whose) return refused("a device", "is for the owner to have from another node");
            auto devices = lent_together(with);
            if (!devices) return std::unexpected(std::move(devices.error()));
            const auto by = in_short(legible(with.value("by", std::string{})), 120);
            const auto may = ask("runs", "lend", {{"node", from}, {"devices", *devices}, {"by", by}, {"let", owner}});
            if (!may) return may;
            const auto here = called(who().node).value_or(who().node.substr(0, 12));
            const auto title = by.empty() ? from : std::format("{}: {}", from, by);
            auto       begun = one->lend({*devices | std::views::join_with(',') | std::ranges::to<std::string>(), here, title}, may->value("desktop", std::vector<std::string>{}));
            if (begun) *lent = lends.add({.node = from, .devices = std::move(*devices), .by = by, .since = luban::now(), .ends = [one] { one->ask_to_end(); }});
            return begun;
        });
        offer("wait", [one](const Json&) { return one->wait(); });
        offer("stop", [one](const Json&) { return one->ask_to_end(), nothing(); });
        offer("start", [one, this, peer, whom, out](const Json& with) -> Answer {
            if (out) return refused(std::format("node {}", who().node.substr(0, 12)), "lets nobody do anything there from another node", "there: luban node set --lets domain");
            const auto words = with.value("words", std::vector<std::string>{});
            note(whom.empty() ? "another node of the owner's asks" : std::format("{} of another node of the owner's asks", whom.substr(0, whom.find(':'))), peer, words.empty() ? std::string{} : words.front());
            return one->start(with);
        });
        xbus::carry(bus.router, carrier_of(**path), {.offer = {}, .call = {"at/**"}, .open = {"at/**"}, .subscribe = {}, .publish = {}});
        lent->reset();
        one->end();
        (*here)->close();
    }

    // What a node calls itself is in its card: whoever keeps the card cannot give one node the word of another. Nothing: it is not known.
    std::optional<std::string> called(const std::string& one) const {
        const auto known = ask("nodes", "known", {{"subject", one}});
        const auto text  = known ? text_of_theirs(*known, "card") : std::string{};
        const auto until = oself::read(text).transform([](const oself::Statement& s) { return s.until.value_or(0); }).value_or(0);
        const auto card  = oself::read_card(text, std::min(luban::now(), until));
        return card && card->name() == one && !card->called.empty() ? std::optional{card->called} : std::nullopt;
    }

    // ── one goes ──
    std::expected<std::string, Problems> meant(const std::string& word) const {
        const auto is = who();
        std::vector<std::string> found;
        for (const auto& one : is.nodes) {
            if (one == word) return one;
            if (one.starts_with(word) || called(one) == word) found.push_back(one);
        }
        if (word.empty() || found.empty()) return refused(std::format("`{}`", word), "is none of the owner's other nodes", "luban node");
        if (found.size() > 1) return refused(std::format("`{}`", word), "may be more than one of the owner's nodes", "say more of its name");
        return found.front();
    }
    // To an agent that may not: one of the owner's and one that is none are answered alike, with what lets it either way.
    static std::unexpected<Problems> not_there(const std::string& word) {
        return refused(std::format("node {}", word), std::string{kNotThere}, std::format("whoever starts it lets it by `luban run --may \"external@node.use#{}/{}\"`", at::nodes, word));
    }
    // As whom the other is asked: the owner says nothing of it, and who else may is judged here first.
    std::expected<std::string, Problems> as_whom(const Json& asks, const std::string& peer) const {
        if (asks.value("owns", false)) return std::string{};
        const auto who  = openas::parse(asks.value("who", std::string{}));
        const auto name = who && who->kind == openas::Kind::agent ? who->name : std::string{};
        if (name.empty()) return refused("another node", "is for the owner, or for an agent itself: a program it started asks nothing there");
        const auto to = called(peer).value_or(peer.substr(0, 12));
        Json with {{"verb", "node.use"}, {"place", std::format("{}/{}", at::nodes, to)}, {"own", false}, {"named", std::format("node {}", to)}, {"what", std::format("do something at {}, another node of its owner", to)}};
        if (asks.contains("run")) with["for"] = asks["run"];
        if (const auto may = ask("runs", "judge", with); !may) return may.error().front().what == kNotThere ? not_there(to) : std::unexpected(may.error());
        return name == kAdmin ? std::string{openferry::as_admin} : std::format("{}{}", openferry::as_agent, name);
    }
    Answer reach(const Json& with) const {
        const auto word = with.value("node", std::string{});
        const auto peer = meant(word);
        const auto asks = with.value("asks", Json::object());
        if (!peer) return asks.value("owns", false) ? std::unexpected(peer.error()) : not_there(word);
        const auto as   = as_whom(asks, *peer);
        if (!as) return std::unexpected(as.error());
        const auto name  = anew();
        auto       heard = os::ipc::listener::listen(ways(home), name);
        if (!heard) return refused("this node", std::format("has no name for the way there: {}", heard.error().message()));
        if (const auto open = ask("nodes", "path", {{"node", *peer}, {"at", name}}); !open) return open;
        auto by = heard->accept_for(kSoon);
        if (!by || !*by) return refused(peer->substr(0, 12), "was reached, and the way there did not come");
        const auto self = proof(who().node, *as);
        auto path = oferry::open_path(std::make_unique<Local>(std::move(**by)), *self, [&](const oself::Card& one) { return one.name() == *peer; }, luban::now(), kSoon);
        if (!path) return refused(peer->substr(0, 12), std::format("does not answer as that node: {}", path.error().why));
        // The bus of whoever asked, joined to the one over there: it goes with them.
        const auto way = std::shared_ptr<oferry::Path>(std::move(*path));
        // A run finds what is in the directory of its door, and nothing else of luban's.
        const auto bus = std::make_shared<Bus>(home, "host/here", asks.contains("run") ? home.door(asks["run"].get<RunId>()) : fs::path{});
        const auto until = Clock::now() + kSoon;
        const auto begun = bus->begin([way, router = &bus->router, until, came = false]() mutable {
            came = came || router->nodes() != 0;
            if (came ? router->nodes() == 0 : Clock::now() > until) way->end();
        });
        if (!begun) return refused("this node", std::format("has no bus for the way there: {}", begun.error()));
        std::thread([bus, way] { xbus::carry(bus->router, carrier_of(*way), {.offer = {"host/visit/at/**"}, .call = {}, .open = {}, .subscribe = {}, .publish = {}}, xbus::Side::opened); }).detach();
        return Json{{"at", bus->at.string()}, {"name", bus->at.filename().string()}};
    }
};

Visits::Visits(const Home& home, std::shared_ptr<xbus::Node> node, bool lets, bool own) : impl_(std::make_shared<Impl>()) {
    impl_->home = home, impl_->node = std::move(node), impl_->lets = lets, impl_->own = own;
    std::error_code none;
    for (const auto& left : fs::directory_iterator{home.bus(), none})    // of a program that ended without a word
        if (const auto name = left.path().filename().string(); name.starts_with("visit-") || name.starts_with("v-")) fs::remove_all(left.path(), none);
    fs::remove_all(ways(home), none);
    fs::create_directories(ways(home), none);
    static_cast<void>(impl_->node->offer("nodes/node-reach", {}, [is = impl_](xbus::Call call) {
        std::thread([is, call = std::move(call)] { answer_call(call, answered(call.body(), [&](const Json& with) { return is->reach(with); })); }).detach();
    }));
    const auto answers = [&](std::string name, std::function<Answer(const Json&)> answer) {
        static_cast<void>(impl_->node->offer("nodes/" + name, {}, [is = impl_, answer = std::move(answer)](xbus::Call call) {
            std::thread([is, call = std::move(call), answer] { answer_call(call, answered(call.body(), answer)); }).detach();
        }));
    };
    answers("node-meant", [is = impl_.get()](const Json& with) -> Answer { return is->meant(with.value("node", std::string{})).transform([](const std::string& name) { return Json{{"node", name}}; }); });
    answers("lent", [is = impl_.get()](const Json&) -> Answer { return Json{{"lent", is->lends.told()}}; });
    answers("lent-end", [is = impl_.get()](const Json& with) { return is->lends.end(with.value("number", 0u)); });
    // What a name of the DNS is an address of: the system's own word for that is in files that the one that asks does not find.
    static_cast<void>(impl_->node->offer("nodes/node-address", {}, [is = impl_](xbus::Call call) {
        if (is->names >= kAtOnce) return answer_call(call, refused("a name", "is looked for later: there are many"));
        ++is->names;
        std::thread([is, call = std::move(call)] {
            answer_call(call, answered(call.body(), [](const Json& with) -> Answer {
                const auto host = with.value("host", std::string{});
                const auto is   = host.empty() || host.size() > 253 ? std::vector<unsigned char>{} : mcpplibs::tinyhttps::Socket::resolve_address(host.c_str());
                if (is.size() == 4) return Json{{"address", std::format("{}.{}.{}.{}", is[0], is[1], is[2], is[3])}};
                if (is.size() != 16) return refused("a name", "has no address here");
                std::string out;
                for (std::size_t i = 0; i < is.size(); i += 2) out += std::format("{}{:x}", i ? ":" : "", is[i] << 8 | is[i + 1]);
                return Json{{"address", std::move(out)}};
            }));
            --is->names;
        }).detach();
    }));
    if (own && !lets) return;    // nobody is ever let in
    impl_->listens = std::thread([is = impl_] {
        auto heard = os::ipc::listener::listen(ways(is->home), kCame);
        if (!heard) return is->note("nobody can come from another node", {}, heard.error().message());
        while (!is->over) {
            auto one = heard->accept_for(kLooks);
            if (!one) std::this_thread::sleep_for(kLooks);
            if (!one || !*one) continue;
            if (is->now_there >= kAtOnce) continue;    // it is over at once
            ++is->now_there;
            std::thread([is, by = std::move(**one)]() mutable {
                try { is->comes(std::move(by)); } catch (const std::exception& e) { is->note("a node that came said what does not read", {}, e.what()); }
                --is->now_there;
            }).detach();
        }
    });
}

Visits::~Visits() {
    impl_->over = true;
    if (impl_->listens.joinable()) impl_->listens.join();
    for (const auto* name : {"node-reach", "node-address", "node-meant", "lent", "lent-end"}) impl_->node->withdraw(std::format("nodes/{}", name));
    for (const auto until = Clock::now() + kEnds; impl_->now_there != 0 && Clock::now() < until;) std::this_thread::sleep_for(5ms);
}

}  // namespace luban
