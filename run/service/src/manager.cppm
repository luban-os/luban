// luban.run.manager: the one program that knows every run of a home. It is there while there is something to
// watch. It runs no program itself: each run has a guard, which starts
// the program and waits for it, and which goes on when the manager ends. A manager started later reads the table,
// is found by the guards again, and is told what happened meanwhile.
//
// It answers at `runs/` for the person, and beneath `run/<n>/outside/` for the programs in each run, which reach
// nothing else by the door their run has. Which run is asking is which name it was asked by; what it asks for is held against its own run and those asked for beneath it.
export module luban.run.manager;

import std;
import luban.run.home;
import luban.run.serving;

export namespace luban::run {

// Until there is nothing to do, or it is over; else why it cannot.
std::expected<void, std::string> manage(const Home& home, Over& over);

}  // namespace luban::run

module :private;

import luban.run.admission;
import luban.run.asking;
import luban.run.board;
import luban.run.choice;
import luban.run.first;
import luban.run.files;
import luban.run.places;
import luban.run.programs;
import luban.run.proxy;
import luban.run.record;
import luban.run.services;
import luban.run.surroundings;
import luban.run.table;
import luban.run.terminal;
import luban.run.use;
import luban.journal;
import luban.subos.core;
import luban.subos.core.path;
import luban.xbus.node;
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
constexpr auto kIdle    = 5s;       // without a run and without a question
constexpr auto kGoing   = 8s;       // for the last answers; luban-init waits a little longer
constexpr auto kGrace   = 5s;       // between asking a run to end and ending it
constexpr std::size_t kEnded = 200;    // runs that have ended and are still told of

// Of a run beneath, never of one's own.
constexpr std::string_view kOfWhoeverTakes[] = {"meet", "merge", "write", "decide"};

class Manager {
public:
    Manager(Home home, Table table) : board_(std::move(home), std::move(table)), files_(board_) {}

    std::expected<void, std::string> run(Over& over);

private:
    void offer(const std::string& prefix, From from);
    void withdraw();
    void attend(xbus::Call call, std::string_view verb, From from);
    Answer answer(std::string_view verb, const Json& with, From from, xbus::Call& call, bool& later, Handles& out);

    std::expected<Admitted, Problems> begin(const Json& with, From from);
    Answer start(const Json& with, From from, Handles streams);
    Answer hold(const Json& with, Handles brought);
    Answer over(RunId id, const Json& with);
    Answer list(bool all, From from);
    Answer show(RunId id);
    Answer pause(RunId id, bool pause);
    Answer stop(RunId id, std::chrono::milliseconds grace);
    Answer git(RunId id, const Json& with, Handles streams);
    Answer connect(RunId id, const Json& with, Handles& out);

    std::expected<os::process::process, std::string> own_program(std::vector<std::string> words, const Handles& streams,
                                                                 std::vector<std::pair<std::string, std::optional<std::string>>> variables = {}) const;

    void later(std::function<void()> what);
    bool open_door(RunId id);
    void open_doors();
    void look();
    void settle(RunId id, bool by_its_guard = false);
    void finish(RunId id, const Ending& ending);
    bool idle();

    Board board_;
    Files files_;
    std::atomic<int>        met_ { 0 }, opened_ { 0 };    // how often the bus was met, and that all doors were opened for it
    std::mutex               offering_;
    std::vector<std::string> offered_;
    std::atomic<int>        attending_ { 0 };
    std::atomic<Clock::rep> asked_ { Clock::now().time_since_epoch().count() };
};

// ── the runs ─────────────────────────────────────────────────────────

// Under the lock.
void Manager::finish(RunId id, const Ending& ending) {
    const auto* before = board_.table.find(id);
    if (!before || !before->active()) return;
    board_.change(id, [&](Record& r) {
        if (!r.ending) r.ending = ending;
        r.happen(Happened::ended);
        r.over = now();
    });
    const auto& r = *board_.table.find(id);
    board_.note(luban::journal::Kind::Lifecycle, "ended", r, {{"how", name_of(r.ending->how)}, {"status", r.ending->status}});
    later([this, id] {
        static_cast<void>(board_.node->call("doors/close", Json{{"run", id}}.dump(), 5s));
        std::error_code ignored;
        std::filesystem::remove_all(board_.home.door(id), ignored);
    });
    // What an environment had of its own goes with the last run in it, and what the run was given of its parent's
    // limit is the parent's again.
    const auto owner = r.shares.value_or(id);
    if (std::ranges::none_of(board_.table.all() | std::views::values, [&](const Record& o) { return o.active() && o.shares.value_or(o.id) == owner; }))
        later([this, owner] { forget_own(board_.home, owner); });
    if (r.parent && r.environment.limits.memory_bytes) later([this, parent = *r.parent] { static_cast<void>(board_.share_out(parent)); });
    const auto told = body_of(to_json(r));
    if (const auto it = board_.held.find(id); it != board_.held.end()) {
        for (auto& call : it->second.waiting) {
            call.reply(told);
            call.end();
        }
        board_.held.erase(it);
    }
}

void Manager::later(std::function<void()> what) {
    ++attending_;
    std::thread([this, what = std::move(what)] {
        what();
        --attending_;
    }).detach();
}

// The name by which the programs of a run reach luban, and what is answered there.
bool Manager::open_door(RunId id) {
    std::error_code ignored;
    std::filesystem::create_directories(board_.home.door(id), ignored);
    offer(std::format("run/{}/outside/", id), id);
    const auto said = board_.node->call("doors/open", Json{{"run", id}}.dump(), 5s);
    const auto open = said ? answer_of(*said | std::views::join | std::ranges::to<std::string>()) : Answer{refused("the bus", said.error().message)};
    if (!open)
        luban::journal::append(board_.home.journal(), {.kind = luban::journal::Kind::Ops, .ts = {},
                                                 .fields = {{"run", id}, {"what", "no door"}, {"why", text_of(open.error())}}});
    return open.has_value();
}

// Of every run, for a bus that has none yet: the first this one meets, and each that comes after.
void Manager::open_doors() {
    const int met = met_;
    if (met == opened_) return;
    std::vector<RunId> active;
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& [id, record] : board_.table.all())
            if (record.active()) active.push_back(id);
    }
    bool all = true;
    for (const auto id : active) all = open_door(id) && all;
    if (all) opened_ = met;
}

// One whose guard does not answer, or says it is over: what is left of it is told by its unit, by the unit's
// reference, and by what its guard wrote down. What cannot be told is said to be so.
void Manager::settle(RunId id, bool by_its_guard) {
    std::optional<subos::Unit> unit;
    Record r;
    {
        const std::scoped_lock held{board_.lock};
        const auto* known = board_.table.find(id);
        if (!known || !known->active()) return;
        r = *known;
        if (const auto it = board_.held.find(id); it != board_.held.end()) unit = it->second.unit;
    }
    enum class Left { none, some, unknown } left = Left::unknown;
    if (unit) left = unit->empty() ? Left::none : Left::some;
    else if (!r.reference.empty()) {
        const auto seen = subos::observe(r.reference);
        left = !seen || *seen == subos::Seen::unknown || *seen == subos::Seen::unobservable ? Left::unknown
               : *seen == subos::Seen::empty                                                ? Left::none
                                                                                            : Left::some;
    } else if (!r.tried) left = Left::none;

    const auto ended = read_ending(board_.home, id);
    const std::scoped_lock held{board_.lock};
    const auto* known = board_.table.find(id);
    if (!known || !known->active()) return;
    if (const auto it = board_.held.find(id); !by_its_guard && it != board_.held.end() && it->second.guarded) return;    // it spoke meanwhile
    if (ended && !known->ending) board_.change(id, [&](Record& r) { r.ending = ended->ending; });
    // A guard that wrote the end down and left nothing behind has answered for the unit as well.
    if (left == Left::unknown && ended && !ended->left) left = Left::none;
    if (left == Left::none) {
        const Ending none = r.tried || !r.reference.empty()
                                ? Ending{How::not_known, 0, {}}
                                : Ending{How::refused, 0, {{"its guard", "ended before it had started anything", {}}}};
        return finish(id, none);
    }
    if (left == Left::some) {
        if (known->state == State::lost) board_.change(id, [](Record& r) { r.happen(Happened::found); });
        return;
    }
    if (known->state != State::lost) {
        board_.change(id, [](Record& r) { r.happen(Happened::not_told); });
        board_.note(luban::journal::Kind::Lifecycle, "lost", *board_.table.find(id));
    }
}

void Manager::look() {
    std::set<std::string> guards;
    if (const auto found = board_.node->resolve("guard/*", {}, 2s))
        for (const auto& g : *found) guards.insert(g.path);
    std::vector<RunId> unguarded;
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& [id, record] : board_.table.all()) {
            if (!record.active()) continue;
            auto& h   = board_.held[id];
            h.guarded = guards.contains(std::format("{}/{}", board_.node->root(), guard_of(id)));
            if (h.guarded) h.patience = Clock::now() + 2s;    // one that goes is given a moment to come back
            else if (Clock::now() >= h.patience) unguarded.push_back(id);
        }
    }
    for (const auto id : unguarded) settle(id);
}

bool Manager::idle() {
    if (attending_ > 0) return false;
    if (Clock::now().time_since_epoch().count() - asked_ < std::chrono::duration_cast<Clock::duration>(kIdle).count()) return false;
    const std::scoped_lock held{board_.lock};
    return std::ranges::none_of(board_.table.all() | std::views::values,
                                [](const Record& r) { return r.active() && r.state != State::lost; });
}

// ── the questions ────────────────────────────────────────────────────

std::expected<Admitted, Problems> Manager::begin(const Json& with, From from) {
    const auto request = read_request(with);
    if (!request) return refused("the question", request.error());
    auto admitted = run::admitted(board_, *request, from);
    if (!admitted || admitted->again) return admitted;
    const auto& record = admitted->record;
    if (from && record.environment.limits.memory_bytes)
        if (const auto shared = board_.share_out(*from); !shared) {
            const std::scoped_lock held{board_.lock};
            finish(record.id, {How::refused, 0, {{"limits.memory", shared.error(), {}}}});
            return refused("limits.memory", shared.error());
        }
    open_door(record.id);
    return admitted;
}

// This program again, with other words and the streams of whoever asked.
std::expected<os::process::process, std::string> Manager::own_program(std::vector<std::string> words, const Handles& streams,
                                                                      std::vector<std::pair<std::string, std::optional<std::string>>> variables) const {
    const auto command = command_of(Part::luban, std::move(words));
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.cwd = board_.home.root;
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
    const auto begun = begin(with, from);
    if (!begun) return std::unexpected(begun.error());
    if (begun->again) return to_json(begun->record);
    const auto id = begun->record.id;
    {
        const std::scoped_lock held{board_.lock};
        board_.held[id].variables = with.value("variables", std::vector<std::string>{});
    }
    const std::vector<std::string> guard {"__guard", std::to_string(id)};
    std::expected<os::process::process, std::string> started = std::unexpected(std::string{});
    if (begun->record.detached) {
        started = start_on_a_terminal(board_.home, id, size_in(with), command_of(Part::luban, guard));
        const std::scoped_lock held{board_.lock};
        board_.held[id].patience = Clock::now() + kUnspoken;
        if (started) {
            board_.change(id, [](Record& r) { r.terminal = true; });
            // Whoever comes to it later has a terminal of its own kind; one that says nothing of it is one of these.
            auto& v = board_.held[id].variables;
            if (std::ranges::none_of(v, [](const std::string& one) { return one.starts_with("TERM=") && one != "TERM=dumb" && one != "TERM="; })) {
                std::erase_if(v, [](const std::string& one) { return one.starts_with("TERM="); });
                v.push_back("TERM=xterm-256color");
            }
        } else if (board_.table.find(id)->tried) {
            // Its guard had begun, and is told of no other.
            return refused("its terminal", started.error());
        } else {
            board_.change(id, [&](Record& r) { r.notes.push_back({"the terminal", std::format("is none: {}; what the run writes is not kept", started.error()), {}}); });
        }
    }
    if (!started) started = own_program(guard, streams);
    if (!started) {
        const std::scoped_lock held{board_.lock};
        finish(id, {How::refused, 0, {{"its guard", std::format("cannot be started: {}", started.error()), {}}}});
        return refused("its guard", std::format("cannot be started: {}", started.error()));
    }
    // Waited for so that nothing of it is left; what it has to say it says itself.
    std::thread([p = std::move(*started)]() mutable { static_cast<void>(p.wait()); }).detach();
    const std::scoped_lock held{board_.lock};
    return to_json(*board_.table.find(id));
}

// A guard says what it holds: once its program has started, and again to each manager that comes after.
Answer Manager::hold(const Json& with, Handles brought) {
    const auto id = meant(board_, with, std::nullopt);
    if (!id) return std::unexpected(id.error());
    std::optional<subos::Unit> unit;
    if (!brought.empty() && brought.front().kind() == kal::kind::job)
        unit = subos::Unit::received(kal_job{static_cast<std::uintptr_t>(brought.front().release())});
    const std::scoped_lock held{board_.lock};
    const auto* record = board_.table.find(*id);
    if (!record->active()) return refused(std::format("run {}", *id), "has ended");
    const bool first = record->state == State::preparing;
    board_.change(*id, [&](Record& r) {
        r.happen(Happened::started);
        r.reference = with.value("reference", std::string{});
        r.belonging = with.value("belonging", std::string{});
        r.started   = with.value("started", std::int64_t{0});
        if (with.contains("notes")) r.notes = read_problems(with["notes"]);
        r.elsewhere = with.value("elsewhere", r.elsewhere);
    });
    auto& h   = board_.held[*id];
    h.guarded = true;
    h.variables.clear();
    if (unit) h.unit = std::move(unit);
    if (const auto p = with.find("proxies"); p != with.end())
        h.proxies = {p->value("https", std::string{}), p->value("http", std::string{}), p->value("all", std::string{}), p->value("none", std::string{})};
    if (first) board_.note(luban::journal::Kind::Lifecycle, "started", *board_.table.find(*id));
    // Held for a moment by a manager that ended before it let go.
    if (board_.table.find(*id)->still && !files_.holds_still(*id)) {
        board_.change(*id, [](Record& r) { r.still = false; });
        if (board_.table.find(*id)->state == State::running)
            std::thread([this, id = *id] { static_cast<void>(board_.act(id, "resume")); }).detach();
    }
    return Json{{"state", name_of(board_.table.find(*id)->state)}};
}

// Its guard has written the end down, and says whether something of it goes on and what its branches hold.
Answer Manager::over(RunId id, const Json& with) {
    {
        const std::scoped_lock held{board_.lock};
        if (const auto changed = with.value("changed", std::vector<std::uint64_t>{}); !changed.empty())
            board_.change(id, [&](Record& r) {
                for (std::size_t i = 0; i < r.branches.size() && i < changed.size(); ++i) r.branches[i].changed = changed[i];
            });
    }
    settle(id, true);
    // The last program of a unit may take a moment to be gone from it.
    const auto active = [&] {
        const std::scoped_lock held{board_.lock};
        return board_.table.find(id)->active();
    };
    const auto told = read_ending(board_.home, id);
    for (const auto until = Clock::now() + 1s; told && !told->left && active() && Clock::now() < until; settle(id, true)) std::this_thread::sleep_for(5ms);
    bool nothing = false, discarded = false;
    std::string_view state;
    {
        const std::scoped_lock held{board_.lock};
        const auto& r = *board_.table.find(id);
        state     = name_of(r.state);
        discarded = r.waits() && r.environment.changes == subos::Changes::discard;
        nothing = r.waits() && (with.value("nothing", false) || (r.ending && r.ending->how == How::refused));
    }
    // Branches nobody changed are of no use to anybody; whoever waits for the run need not wait for that.
    if (nothing) later([this, id] { static_cast<void>(files_.decide(id, {{"outcome", name_of(Outcome::none)}})); });
    else if (discarded) later([this, id] { static_cast<void>(files_.decide(id, {{"outcome", name_of(Outcome::dropped)}})); });
    return Json{{"state", state}};
}

Answer Manager::list(bool all, From from) {
    std::vector<Record> records;
    {
        const std::scoped_lock held{board_.lock};
        const auto family = from ? board_.table.family(*from) : std::vector<RunId>{};
        for (const auto& [id, r] : board_.table.all())
            if ((all || r.active()) && (!from || std::ranges::contains(family, id))) records.push_back(r);
    }
    Json out = Json::array();
    for (const auto& r : records) {
        auto one = to_json(r);
        if (r.active())
            if (auto use = board_.use_of(r.id); !use.is_null()) one["use"] = std::move(use);
        out.push_back(std::move(one));
    }
    return out;
}

Answer Manager::show(RunId id) {
    Json out;
    {
        const std::scoped_lock held{board_.lock};
        out = to_json(*board_.table.find(id));
    }
    if (auto use = board_.use_of(id); !use.is_null()) out["use"] = std::move(use);
    return out;
}

// It and every run beneath it: the one that asks for others first, so that none is added behind the hand.
Answer Manager::pause(RunId id, bool pause) {
    std::vector<RunId> family;
    {
        const std::scoped_lock held{board_.lock};
        const auto state = board_.table.find(id)->state;
        if (state != (pause ? State::running : State::paused))
            return refused(std::format("run {}", id), std::format("is {}", name_of(state)));
        for (const auto one : board_.table.family(id))
            if (const auto s = board_.table.find(one)->state; s == (pause ? State::running : State::paused)) family.push_back(one);
    }
    Problems wrong;
    for (const auto one : family) {
        if (const auto done = board_.act(one, pause ? "pause" : "resume"); !done) {
            wrong.push_back({std::format("run {}", one), done.error(), {}});
            continue;
        }
        const std::scoped_lock held{board_.lock};
        board_.change(one, [&](Record& r) { r.happen(pause ? Happened::paused : Happened::resumed); });
        board_.note(luban::journal::Kind::Lifecycle, pause ? "paused" : "resumed", *board_.table.find(one));
    }
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return nothing();
}

Answer Manager::stop(RunId id, std::chrono::milliseconds grace) {
    std::vector<RunId> family;
    std::set<RunId> still, lost;
    {
        const std::scoped_lock held{board_.lock};
        if (!board_.table.find(id)->active()) return nothing();
        for (const auto one : board_.table.family(id)) {
            const auto* r = board_.table.find(one);
            if (!r->active()) continue;
            if (r->state == State::paused) still.insert(one);
            if (r->state == State::lost) lost.insert(one);
            family.push_back(one);
            board_.change(one, [](Record& r) { r.happen(Happened::stop_asked); });
            board_.note(luban::journal::Kind::Lifecycle, "stopping", *r);
        }
    }
    const auto left = [&] {
        const std::scoped_lock held{board_.lock};
        std::vector<RunId> out;
        for (const auto one : family)
            if (board_.table.find(one)->active()) out.push_back(one);
        return out;
    };
    const auto wait_for_the_end = [&](std::chrono::milliseconds up_to) {
        for (const auto until = Clock::now() + up_to; !left().empty() && Clock::now() < until;) std::this_thread::sleep_for(10ms);
    };
    bool asked = false;
    if (grace > 0ms)
        for (const auto one : family) {
            asked = board_.act(one, "ask").has_value() || asked;
            if (still.contains(one)) static_cast<void>(board_.act(one, "resume"));    // it learns of it when it runs
        }
    if (asked) wait_for_the_end(grace);
    Problems wrong;
    for (const auto one : left()) {
        const auto done = board_.act(one, "end");
        if (done) continue;
        // Of one that was lost, whoever says it is to be over at once has looked for its programs.
        if (lost.contains(one) && grace == 0ms) {
            const std::scoped_lock held{board_.lock};
            finish(one, {How::not_known, 0, {{"its end", "is the word of whoever stopped it: nothing here could tell", {}}}});
        } else if (lost.contains(one)) {
            wrong.push_back({std::format("run {}", one), "is lost: nothing here has a hand on its programs",
                             std::format("look for them by name; once they are gone, luban stop --now {}", one)});
            std::erase(family, one);
            const std::scoped_lock held{board_.lock};
            board_.change(one, [](Record& r) { r.happen(Happened::not_told); });
        } else {
            wrong.push_back({std::format("run {}", one), done.error(), {}});
        }
    }
    // An end is told by the guard, or found by looking at the unit where there is none.
    for (const auto until = Clock::now() + 5s; !left().empty() && Clock::now() < until;) {
        for (const auto one : left()) {
            bool guarded = false;
            {
                const std::scoped_lock held{board_.lock};
                if (const auto it = board_.held.find(one); it != board_.held.end()) guarded = it->second.guarded;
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
        const std::scoped_lock held{board_.lock};
        const auto& r = *board_.table.find(id);
        const auto& e = r.environment;
        auto&       h = board_.held[id];
        const bool may = e.network == subos::Network::all || (e.network == subos::Network::named && named(e.hosts, host));
        if (h.reached.insert(std::format("{}{}", may ? "" : "not ", host)).second)
            board_.note(luban::journal::Kind::Net, may ? "connected" : "not connected", r, {{"host", host}, {"port", port}});
        if (!may) return refused(host, std::format("is not a host run {} may reach", id), std::string{kNotNamed});
        proxy = proxy_for(h.proxies, host, with.value("tunnel", true));
    }
    return board_.ask_service("network", "connect", {{"host", host}, {"port", port}, {"proxy", proxy}}, {}, &out);
}

Answer Manager::answer(std::string_view verb, const Json& with, From from, xbus::Call& call, bool& later, Handles& out) {
    if (verb == "hello") return Json{{"protocol", kProtocol}};
    if (from)
        if (const auto no = may_not(board_, verb, with, *from)) return std::unexpected(Problems{*no});
    if (verb == "begin") return begin(with, from).transform([](const Admitted& a) { return to_json(a.record); });
    if (verb == "start") return start(with, from, call.take_handles());
    if (verb == "connect") return from ? connect(*from, with, out) : refused("the network", "is a person's own to use");
    if (verb == "not-started" && from) {
        const std::scoped_lock held{board_.lock};
        board_.held[*from].refused = {{board_.table.find(*from)->path, with.value("why", std::string{}), {}}};
        return nothing();
    }
    if (verb == "hold") return hold(with, call.take_handles());
    if (verb == "list") return list(with.value("all", false), from);

    const auto id = meant(board_, with, from);
    if (!id) return std::unexpected(id.error());
    if (verb == "take") {
        const std::scoped_lock held{board_.lock};
        auto out = to_json(*board_.table.find(*id));
        out["variables"] = board_.held[*id].variables;
        return out;
    }
    if (verb == "try") {
        const std::scoped_lock held{board_.lock};
        if (board_.table.find(*id)->state != State::preparing) return refused(std::format("run {}", *id), "was stopped before it started");
        board_.change(*id, [](Record& r) { r.tried = true; });
        return nothing();
    }
    if (verb == "over") return over(*id, with);
    if (verb == "refused") {
        const std::scoped_lock held{board_.lock};
        return to_json(board_.held[*id].refused);
    }
    if (verb == "files") return files_.given(*id, out);
    if (verb == "look") return files_.look(*id);
    if (verb == "open") return files_.open(*id, with, out);
    if (verb == "git") return git(*id, with, call.take_handles());
    if (from && *id == *from && std::ranges::contains(kOfWhoeverTakes, verb)) return refused(std::format("run {}", *id), "cannot decide about its own changes: whoever asked for it does");
    if (verb == "changes" || verb == "texts" || verb == "meet" || verb == "merge" || verb == "write") return files_.about(verb, *id, with, from, call.take_handles());
    if (verb == "decide") return files_.decide(*id, with);
    if (verb == "show") {
        auto shown = show(*id);
        // Where a run finds its own places, for what it does there itself.
        if (const std::scoped_lock held{board_.lock}; shown && from) (*shown)["here"] = board_.table.find(*from)->elsewhere;
        return shown;
    }
    if (verb == "pause") return pause(*id, true);
    if (verb == "resume") return pause(*id, false);
    if (verb == "stop") return stop(*id, std::chrono::milliseconds{with.value("grace", std::int64_t{std::chrono::milliseconds{kGrace}.count()})});
    if (verb == "wait") {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(*id);
        if (!r->active()) return to_json(*r);
        board_.held[*id].waiting.push_back(call);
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
    constexpr std::string_view everybody[] = {"start", "list", "show", "pause", "resume", "stop", "wait",
                                              "changes", "texts", "meet", "merge", "write", "decide", "git", "connect", "not-started"};
    constexpr std::string_view persons[]   = {"begin", "take", "try", "hold", "over", "refused", "look", "files", "open"};
    const auto add = [&](std::string_view verb) {
        const auto name = prefix + std::string{verb};
        static_cast<void>(board_.node->offer(name, {}, [this, verb, from](xbus::Call c) { attend(std::move(c), verb, from); }));
        const std::scoped_lock held{offering_};
        offered_.push_back(name);
    };
    for (const auto verb : everybody) add(verb);
    if (!from)
        for (const auto verb : persons) add(verb);
    add("hello");    // last: who hears this may ask for the rest
}

// What is asked from now on is asked of the next one.
void Manager::withdraw() {
    const std::scoped_lock held{offering_};
    for (const auto& name : offered_ | std::views::reverse) board_.node->withdraw(name);
    offered_.clear();
}

std::expected<void, std::string> Manager::run(Over& over) {
    auto node = xbus::Node::connect({.name = "luban-runs", .router = name_in(board_.home.bus()), .patient = true, .welcomed = [this] { ++met_; }});
    if (!node) return std::unexpected(node.error());
    board_.node = std::move(*node);
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& [id, record] : board_.table.all())
            if (record.active()) board_.held[id].patience = Clock::now() + 2s;
    }
    if (have_service(*board_.node, "bus", 10s)) open_doors();
    {
        // Those that ended long ago are not told of any more, unless something of them waits for a decision.
        const std::scoped_lock held{board_.lock};
        std::vector<RunId> ended;
        for (const auto& [id, record] : board_.table.all())
            if (!record.active() && !record.waits()) ended.push_back(id);
        for (std::size_t i = 0; i + kEnded < ended.size(); ++i) board_.table.forget(ended[i]);
    }
    offer("runs/", std::nullopt);
    // The guards of what runs tell each manager what they hold.
    board_.node->publish(std::string{kAnother}, "{}");
    do {
        open_doors();
        look();
    } while (!over.within(kTick) && !idle());
    // What was asked before the names went is answered, but for what takes longer than whoever ends this one waits.
    withdraw();
    std::this_thread::sleep_for(50ms);
    for (const auto until = Clock::now() + kGoing; attending_ > 0 && Clock::now() < until;) std::this_thread::sleep_for(5ms);
    board_.node->close();
    return {};
}

}  // namespace

std::expected<void, std::string> manage(const Home& home, Over& over) {
    auto table = Table::open(home);
    if (!table) return std::unexpected(table.error());
    auto& manager = *new Manager(home, std::move(*table));    // of threads that go with the program
    return manager.run(over);
}

}  // namespace luban::run
