// luban.service.runs.manager: the one program that knows every run of a home. It is there while there is something to
// watch. It runs no program itself: each run has a supervisor, which starts
// the program and waits for it, and which goes on when the manager ends. A manager started later reads the table,
// is found by the supervisors again, and is told what happened meanwhile.
//
// It answers at `runs/` for the person, and beneath `run/<n>/outside/` for the programs in each run, which reach
// nothing else by the door their run has. Which run is asking is which name it was asked by; what it asks for is held against its own run and those asked for beneath it.
export module luban.service.runs.manager;

import std;
import luban.home;
import luban.ipc.service;

export namespace luban {

// Until there is nothing to do, or it is over; else why it cannot.
std::expected<void, std::string> manage(const Home& home, Over& over);

}  // namespace luban

module :private;

import luban.service.runs.admission;
import luban.service.runs.carriers;
import luban.service.runs.devices;
import luban.ipc.client;
import luban.service.runs.links;
import luban.service.runs.host;
import luban.service.runs.live_runs;
import luban.service.runs.moving;
import luban.service.runs.rulings;
import luban.environment.choice;
import luban.environment.launch;
import luban.service.runs.system;
import luban.service.runs.systems;
import luban.provision.explained;
import luban.ipc.protocol;
import luban.service.runs.files;
import luban.service.runs.subjects;
import luban.provision.places;
import luban.home.devices;
import luban.provision.proxy;
import luban.run.doing;
import luban.run.record;
import luban.run.reports;
import luban.home.services;
import luban.home.version;
import luban.environment.contents;
import luban.run.table;
import luban.ipc.terminal;
import luban.secrets.unsaid;
import luban.run.usage;
import luban.journal;
import luban.tradeoff;
import luban.subos.core;
import luban.subos.core.path;
import luban.xbus.node;
import openas;
import openbus;
import openkal.types;
import openkal.memory;
import openkal.process;
import mcpplibs.os.env;
import mcpplibs.os.process;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr auto kTick    = 500ms;    // between looks at the runs whose supervisor does not answer
constexpr auto kIdle    = 5s;       // without a run and without a question
constexpr auto kBack    = 5s;       // for a supervisor to meet a bus that is new: it tries at least every two seconds
constexpr auto kGoing   = 8s;       // for the last answers; luban-init waits a little longer
constexpr auto kStarting = 2s;      // a run has a place among those that are started for so long
constexpr auto kGrace   = 5s;       // between asking a run to end and ending it
constexpr std::uint64_t kNumbers = 1000;    // of events, that are written down at once
constexpr std::size_t kEnded = 200;    // runs that have ended and are still told of
constexpr std::size_t kLast  = 4000;    // bytes of what one wrote on a terminal of its own last
constexpr std::size_t kHosts = 1000;    // that one run asked for and are written down; of more it is said that there are


// One beside whoever asks is started as its owner would: with what programs are found in here, and not with what whoever asks says.
std::expected<Request, std::string> asked_for(const Json& with, From from) {
    auto request = read_request(with);
    if (request && from && request->beside) request->finds = finds_in(os::env::variables());
    return request;
}

// By which what a run changed is taken, never one's own: the parts of it one by one, for whoever puts them where it
// belongs with hands of its own, and all of it done here.
constexpr std::string_view kTaking[] = {"meet", "merge", "write", "decide", "bring"};

// What can be said of a taking, as `luban take` names it.
constexpr std::string_view kHow[] = {"files", "ignored", "mine", "theirs", "marks", "undo"};

// The way of a taking where nothing is said of it, and that of one whose parts somebody does by their own hand. Each
// is a place of its own beneath the run, like the ways `kHow` names.
constexpr std::string_view kAsItIs = "plain", kByHand = "by-hand", kInItsOwnWay = "by its own hand";

// Up to which number events were given one by the managers there were.
std::filesystem::path numbers_of_events(const Home& home) { return home.runs() / "events"; }
std::uint64_t         numbered(const Home& home) {
    const auto    text = read_file(numbers_of_events(home)).value_or(std::nullopt).value_or("");
    std::uint64_t n    = 0;
    std::from_chars(text.data(), text.data() + text.size(), n);
    return n;
}

class Manager {
public:
    Manager(Home home, Table table);

    std::expected<void, std::string> run(Over& over);

private:
    void offer(const std::string& prefix, From from);
    // What was offered for a run is withdrawn when that is over: a bus holds so many names of one program.
    void withdraw(From of);
    void attend(xbus::Call call, std::string_view verb, From from);
    Answer answer(std::string_view verb, const Json& with, From from, xbus::Call& call, bool& later, Handles& out);

    std::expected<Admitted, Problems> begin(const Json& with, From from, bool by_luban = false);
    void theirs_to_start(RunId id);
    void runs_now(RunId id);
    void looked_at_for_rules(RunId id, std::string_view what);
    Answer of_rules(std::string_view asked, const Json& with, From from);
    Answer start(const Json& with, From from, Handles streams, bool by_luban = false);
    bool   held_to_nothing(RunId id);    // it finds all that the person does, luban's own files with it
    void        watch_the_room();
    void        look_by_the_rules();
    void        over_is(const Json& question, std::string_view why);
    // Whether somebody may, by the rules and by what was let; a question that waits otherwise.
    // `within`: it is within what is allowed to whoever it is with, which somebody said or which was earned.
    std::expected<void, Problems> judge(std::string_view verb, const std::string& place, bool own, std::string named, Wording what, From from, bool within = false);
    Answer of_the_system(std::string_view asked, const Json& with, From from, xbus::Call& call, bool& later);
    // What another service answers, with who asks.
    Answer explain(const Json& with, From from);
    Answer hand_on(const Ask& ask, Json with, From from, Handles brought, Handles& out);
    void   read_from_outside(RunId id, std::string_view what);
    // What only luban's own services ask, of the system or for somebody who asked them.
    Answer of_services(std::string_view asked, const Json& with, From from);
    Answer answered_by(const Json& with, bool let, From from);
    void   tell_who_waits(std::uint32_t question, const Answer& said);
    Answer choose_tradeoff(const std::string& name, const Json& with, From from);
    Answer stop_all(std::chrono::milliseconds grace, From from);
    Answer together(const Json& with, From from);
    void   happened(Weight weight, std::string_view kind, std::string place, std::string what, std::string problem = {});
    void   told_to_those_who_wait();
    Answer hold(const Json& with, Handles brought);
    Answer over(RunId id, const Json& with);
    // What a supervisor asks for the program it is about to start, and whether it may; `term`: which one of the run's it is.
    Answer take(RunId id, std::uint64_t term);
    Answer try_to(RunId id, std::uint64_t term, std::vector<std::string> desktop);
    Answer carry(std::string_view asked, RunId id, const Json& with, bool beneath);    // `sleep`, `wake`, `renew`
    Answer list(const Json& with, From from);
    std::vector<Json> uses(std::span<const Record> records, bool soon);
    Answer since(const std::string& mark, RunId after, From from);
    Json   told(const std::vector<Event>& events, std::uint64_t before) const;
    void   number_events();
    Json   told_of(const Record& record, bool own) const;
    Answer show(RunId id, bool own, bool doing);
    Earlier earlier(const Record& r, const std::string& problem);
    Computer computer_now() const;
    std::pair<std::vector<Report>, Computer> reports_of(const Record& r) const;
    Answer crashes(From from);
    // Of a run that has ended and had a terminal of its own: what was written on that last.
    std::string wrote_last(RunId id) const;
    bool        may_come_to(const std::string& place, From from);
    Answer pause(RunId id, bool pause);
    Answer stop(RunId id, std::chrono::milliseconds grace);
    // This program again, for whoever asked, with their streams, to its end. `gone`: that nobody is there to have it
    // any more, where it is to end with them: it is asked to, which ends what it started, and is ended if it does not.
    Answer for_whoever_asked(std::vector<std::string> words, const Handles& streams, std::vector<std::pair<std::string, std::optional<std::string>>> variables = {},
                             const std::function<bool()>& gone = {});
    Answer git(RunId id, const Json& with, From from, const xbus::Call& call, Handles streams);
    std::expected<std::uint64_t, Problems> turn_to_look(RunId id, const std::function<bool()>& over);
    void                                   looked(RunId id);
    Answer bring(RunId id, const Json& with, From from, Handles streams);
    Answer connect(RunId id, const Json& with, Handles& out);
    std::expected<Request, Problems> on_the_host(Request request, RunId id);
    Answer host(std::string_view asked, const Json& with, From from, Handles& out);
    std::expected<void, Problems> of_the_host(RunId id, Of_host kind, std::string_view verb_name, const std::string& what, Wording does);

    void later(std::function<void()> what);
    bool open_door(RunId id);
    void close_door(RunId id);
    bool attended(RunId id);
    void open_doors();
    void look();
    void settle(RunId id, std::optional<std::uint64_t> said = {});
    void finish(RunId id, const Ending& ending);
    void becomes(RunId id, Outcome outcome);    // of what it changed, where nobody has to say so
    void look_at_its_changes(RunId id);         // of one that has ended, and on whose branches nobody works any more
    bool idle();

    Board     board_;
    Turns     turns_;    // of whoever asks for a run
    Files     files_;
    Authority authority_;
    Events    events_;
    std::mutex    choosing_;    // of the trade-offs: one at a time writes what is chosen
    Rulings       rulings_;
    Clock::time_point ruled_ {};    // when the computer was looked at for them last
    std::mutex    numbering_;
    std::uint64_t numbers_;     // of events, that are written down as given
    const std::string marked_ { std::format("{:08x}{:08x}-", std::random_device{}(), std::random_device{}()) };    // of this manager
    std::mutex happening_;    // of whoever waits for something
    Desk      desk_;
    struct Waiting {
        xbus::Call    call;
        From          from;
        std::uint64_t since;
    };
    std::vector<Waiting>                              for_events_;
    std::multimap<std::uint32_t, std::shared_ptr<xbus::Call>> for_answers_;    // by the question
    std::map<RunId, std::vector<xbus::Call>>          attended_;    // persons at the terminals of runs
    std::set<RunId>                                   looking_;     // whose files a look is at; under the board's lock
    std::vector<std::string>                          desktop_;     // where the person's desktop was found last; under the board's lock
    bool little_ { false };                                         // that there is little room was said
    std::atomic<int>        met_ { 0 }, opened_ { 0 };    // how often the bus was met, and that all doors were opened for it
    int                     looked_ { 0 };                // and that the runs were looked at on it
    Gate gate_ { std::clamp(std::thread::hardware_concurrency(), 4u, 64u) };    // of those that are started
    Carriers                carriers_;
    Subjects                subjects_;
    On_links                links_;
    Moving                  moving_;
    std::atomic<bool>       unsettled_ { false };    // a run is on its way between nodes, and nobody of this program is at it
    // The names by which something is asked, by whom they are for: a run, or whoever is in none. Each name is an answer of
    // the bus that is waited for, so those of one run keep nobody else waiting.
    struct Names { std::mutex lock; std::vector<std::string> all; };
    std::mutex                              offering_;    // of the table
    std::map<From, std::shared_ptr<Names>>  offered_;
    std::atomic<int>        attending_ { 0 };
    std::atomic<Clock::rep> asked_ { Clock::now().time_since_epoch().count() };
};

Manager::Manager(Home home, Table table)
    : board_(std::move(home), std::move(table)), files_(board_), authority_(board_.home), desk_(board_, authority_, events_), events_(numbered(board_.home)),
      rulings_(board_.home, [this](const std::string& of, std::string what, bool soon) { happened(soon ? Weight::soon : Weight::later, "trade-off", std::format("{}/{}", at::tradeoffs, of), std::move(what)); }), numbers_(events_.last()),
      carriers_(board_, gate_, {.attended = [this](RunId id) { return attended(id); },
                                .open     = [this](RunId id) { open_door(id); },
                                .close    = [this](RunId id) { close_door(id); },
                                .finish   = [this](RunId id, const Ending& ending) { finish(id, ending); },
                                .happened = [this](Weight weight, std::string_view kind, RunId id, std::string what) { happened(weight, kind, std::format("{}/{}", at::runs, id), std::move(what)); },
                                .later    = [this](std::function<void()> what) { later(std::move(what)); }}),
      subjects_(board_.home), links_(board_),
      moving_(board_, authority_, carriers_, files_, {.who      = [this] { return subjects_.answer("node-who", Json::object()); },
                                                       .finish   = [this](RunId id, const Ending& ending) { finish(id, ending); },
                                                       .look     = [this](RunId id) { look_at_its_changes(id); },
                                                       .happened = [this](Weight weight, std::string_view kind, RunId id, std::string what) { happened(weight, kind, std::format("{}/{}", at::runs, id), std::move(what)); },
                                                       .later    = [this](std::function<void()> what) { later(std::move(what)); }}) {
    number_events();
    authority_.at_the_top = [this](RunId id) { return board_.at_the_top(id); };
    authority_.at_work    = [this](RunId top) { return board_.at_work(top); };
    authority_.handed     = [this] {
        const std::scoped_lock held{board_.lock};
        return board_.table.all() | std::views::values | std::views::transform(handed_to) | std::views::join | std::ranges::to<std::vector>();
    };
    authority_.asks = [this](const Question& q) {
        happened(Weight::soon, "question", std::format("{}/{}", at::questions, q.id), std::format("question {} waits, from {}: {}", q.id, openas::short_form(q.who), q.what.text()));
    };
}

// Of a run, what somebody wrote rules for. One that was over before this was said has ended since.
void Manager::looked_at_for_rules(RunId id, std::string_view what) {
    if (!rulings_.any()) return;
    later([this, id, what] {
        const auto record = [&] {
            const std::scoped_lock held{board_.lock};
            const auto* r = board_.table.find(id);
            return r ? std::optional{*r} : std::nullopt;
        };
        if (const auto r = record(); r && what == kRunStarted) {
            auto facts = facts_of(*r);
            facts.merge(facts_of(computer_now()));
            rulings_.happened({.what = what, .run = id, .facts = std::move(facts), .now = now()});
        }
        if (const auto r = record(); !r || !r->active()) rulings_.happened({.what = kRunEnded, .run = id, .now = now()});
    });
}

// And of this computer, every few seconds.
void Manager::look_by_the_rules() {
    constexpr auto kRuled = 5s;
    if (Clock::now() < ruled_ + kRuled || !rulings_.any()) return;
    ruled_ = Clock::now();
    const auto facts = facts_of(computer_now());
    for (const auto what : {kMemory, kDisk}) rulings_.happened({.what = what, .facts = facts, .now = now()});
}

// Told once, until there is room again.
void Manager::watch_the_room() {
    std::error_code ec;
    const auto      space = std::filesystem::space(board_.home.root, ec);
    if (ec || space.capacity == 0) return;
    const Snapshot is {.room = space.available, .whole = space.capacity};
    if (!little_room(is)) little_ = false;
    else if (!std::exchange(little_, true)) happened(Weight::now, "little room", std::format("{}/versions", at::services), std::format("there is little room left for luban's files, with {}", line_of(is)));
}

// A question nobody has to look at any more, and why: whoever shows it takes it away.
void Manager::over_is(const Json& question, std::string_view why) {
    const auto id = question.value("question", 0u);
    happened(Weight::later, "question over", std::format("{}/{}", at::questions, id), std::format("question {} is over, {}: {}", id, why, question.value("what", std::string{})));
}

// ── the runs ─────────────────────────────────────────────────────────

// Under the lock.
void Manager::finish(RunId id, const Ending& ending) {
    const auto* before = board_.table.find(id);
    if (!before || !before->active()) return;
    if (carriers_.goes_on_without(id, before->ending.value_or(ending))) return;
    if (const auto next = before->next) later([this, id, next] { static_cast<void>(board_.node->call(supervisor_of(id, next), Json{{"do", "end"}}.dump(), 5s)); });
    board_.change(id, [&](Record& r) {
        if (!r.ending) r.ending = ending;
        r.next = 0;
        r.lies_down = false;
        r.happen(Happened::ended);
        r.over = now();
    });
    const auto& r = *board_.table.find(id);
    board_.note(luban::journal::Kind::Lifecycle, "ended", r, {{"how", name_of(r.ending->how)}, {"status", r.ending->status}});
    looked_at_for_rules(id, kRunEnded);
    const auto reports = reports_in(board_.home.reports(id));
    if (!reports.empty()) static_cast<void>(write_passing(board_.home.reported(id), Json{{"reports", to_json(reports)}, {"computer", to_json(computer_now())}}.dump()));
    // What becomes of the branches it worked on is somebody's to say once nobody works on them, but where nothing on
    // them changed or all of it was to be forgotten. Its supervisor looked before it said that it is over: where
    // another run ever worked there, and may have written since, or where no supervisor looked, that is found now.
    // Whoever waits for the run need not wait for it.
    const auto owner = r.shares.value_or(id);
    const auto runs  = board_.table.all() | std::views::values;
    const bool last  = std::ranges::none_of(runs, [&](const Record& o) { return o.active() && o.shares.value_or(o.id) == owner; });
    const bool alone = std::ranges::none_of(runs, [&](const Record& o) { return o.shares == owner; });
    std::string to_decide;
    if (const auto* whose = board_.table.find(owner); whose && whose->undecided()) {
        const auto nothing = alone ? board_.held[id].nothing : std::nullopt;
        const auto already = nothing.value_or(false) ? std::optional{Outcome::none} : whose->decided_already();
        if (!last) board_.change(owner, [](Record& r) { for (auto& b : r.branches) b.changed.reset(); });    // more of it may
        else if (already) becomes(owner, *already);
        else if (!nothing) {
            board_.change(owner, [](Record& r) { r.uncounted = true; });
            later([this, owner] { look_at_its_changes(owner); });
        }
        else to_decide = std::format("; what it changed waits for a decision: luban diff {}", id);
    }
    const bool well = r.ending->how == How::returned && r.ending->status == 0;
    if (!well && !r.stopped) {
        std::string why = !reports.empty() ? line_of(reports.front()) : r.ending->how == How::returned ? std::format("returned {}", r.ending->status) : std::string{name_of(r.ending->how)};
        for (const auto& p : r.ending->why) why += std::format("; {} {}", p.where, p.what);
        if (r.terminal) why += std::format("; what it wrote last: luban show {}", id);
        else if (!reports.empty()) why += std::format(" More: luban show {}", id);
        // Whoever waited for it has its status: it is news where nobody did.
        happened(r.detached ? Weight::soon : Weight::later, "run failed", std::format("{}/{}", at::runs, id), std::format("run {} ({}) failed: {}{}", id, line_of(r), why, to_decide), reports.empty() ? std::string{} : problem_of(reports.front()));
    } else {
        happened(Weight::later, "run ended", std::format("{}/{}", at::runs, id), std::format("run {} ({}) ended{}", id, line_of(r), to_decide));
    }
    later([this, id] {
        close_door(id);    // however far its way came
        std::error_code ignored;
        std::filesystem::remove_all(board_.home.door(id), ignored);
        std::filesystem::remove_all(board_.home.reports(id), ignored);
    });
    // What it had done on the host goes with it.
    for (const auto& other : runs)
        if (other.on_the_host && other.beside == id && other.active()) later([this, of = other.id] { static_cast<void>(stop(of, kGrace)); });
    // Its terminal is there for a moment more.
    if (r.terminal) later([this, id, at = terminal_of(id, r.term)] {
        if (auto text = written_last(*board_.node, at, kLast); !text.empty()) static_cast<void>(write_passing(board_.home.last(id), without_secrets(board_.home, text)));
    });
    // What an environment had of its own goes with the last run in it, and what the run was given of its parent's
    // limit is the parent's again.
    if (last)
        later([this, owner] {
            const auto gone = forget_own(board_.home, owner);
            if (gone) return;
            const std::scoped_lock held{board_.lock};
            if (const auto* there = board_.table.find(owner)) board_.note(luban::journal::Kind::Lifecycle, "not removed", *there, {{"why", gone.error()}});
        });
    if (r.parent && r.environment.limits.memory_bytes) later([this, parent = *r.parent] { static_cast<void>(board_.share_out(parent)); });
    // And the questions nobody waits for any more.
    later([this] {
        for (const auto& one : authority_.gone_with_their_runs()) {
            over_is(one, "as the run that asked has ended");
            tell_who_waits(one.value("question", 0u), one);
        }
    });
    const auto told = body_of(to_json(r));
    if (const auto it = board_.held.find(id); it != board_.held.end()) {
        for (auto* those : {&it->second.starting, &it->second.waiting})
            for (auto& call : *those) {
                call.reply(told);
                call.end();
            }
        board_.held.erase(it);
    }
}

void Manager::becomes(RunId id, Outcome outcome) {
    later([this, id, word = name_of(outcome)] { static_cast<void>(files_.decide(id, {{"outcome", word}})); });
}

// Its branch may be in the hands of a program that is about to be gone, or what keeps the versions be ending: it is asked again
// then. A manager that ends meanwhile leaves it to the next.
void Manager::look_at_its_changes(RunId id) {
    const auto waits = [&] {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        return r && r->uncounted && r->waits();
    };
    auto found = files_.about("changes", id, Json::object(), {}, {});
    for (const auto wait : {100ms, 1000ms, 5000ms}) {
        if (found || !waits()) break;
        std::this_thread::sleep_for(wait);
        found = files_.about("changes", id, Json::object(), {}, {});
    }
    const auto told = found ? summary_of(*found) : Summary{};
    if (found && told.files == 0 && !told.commits && waits()) static_cast<void>(files_.decide(id, {{"outcome", name_of(Outcome::none)}}));
    const std::scoped_lock held{board_.lock};
    const auto* r = board_.table.find(id);
    if (!r || !r->uncounted) return;
    board_.change(id, [&](Record& r) {
        r.uncounted = false;
        if (r.waits() && told.files != 0) r.branches.front().changed = told.files;
    });
    if (!r->waits()) return;
    if (found) happened(Weight::later, "changes wait", std::format("{}/{}", at::runs, id), std::format("what run {} ({}) changed waits for a decision: luban diff {}", id, line_of(*r), id));
    else board_.note(luban::journal::Kind::Ops, "not looked at", *r, {{"why", text_of(found.error())}});    // whoever asks for them is told why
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

void Manager::close_door(RunId id) {
    withdraw(id);
    static_cast<void>(board_.node->call("doors/close", Json{{"run", id}}.dump(), 5s));
}

bool Manager::attended(RunId id) {
    const std::scoped_lock held{happening_};
    const auto it = attended_.find(id);
    return it != attended_.end() && std::ranges::any_of(it->second, [](const xbus::Call& c) { return !c.cancelled(); });
}

// Of every run, for a bus that has none yet: the first this one meets, and each that comes after.
void Manager::open_doors() {
    const int met = met_;
    if (met == opened_) return;
    std::vector<RunId> active;
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& [id, record] : board_.table.all())
            if (record.carried()) active.push_back(id);
    }
    bool all = true;
    for (const auto id : active) all = open_door(id) && all;
    if (all) opened_ = met;
}

// One whose supervisor does not answer, or, being that of the term `said`, says it is over: what is left of it is told by its unit,
// by the unit's reference, and by what its supervisor wrote down. What cannot be told is said to be so.
void Manager::settle(RunId id, std::optional<std::uint64_t> said) {
    std::optional<subos::Unit> unit;
    Record r;
    {
        const std::scoped_lock held{board_.lock};
        const auto* known = board_.table.find(id);
        if (!known || !known->carried() || (said && known->term != *said)) return;
        r = *known;
        const auto it = board_.held.find(id);
        if (it != board_.held.end()) unit = it->second.unit;
        // Another was to come in its place when the manager before this one ended: whether that one is there is found by the look.
        if (said && r.next != 0 && (it == board_.held.end() || !it->second.next)) return;
    }
    enum class Left { none, some, unknown } left = Left::unknown;
    if (unit) left = unit->empty() ? Left::none : Left::some;
    else if (!r.reference.empty()) {
        const auto seen = subos::observe(r.reference);
        left = !seen || *seen == subos::Seen::unknown || *seen == subos::Seen::unobservable ? Left::unknown
               : *seen == subos::Seen::empty                                                ? Left::none
                                                                                            : Left::some;
    } else if (!r.tried) left = Left::none;

    auto ended = read_ending(board_.home, id);
    if (ended && ended->term != r.term) ended.reset();    // it is of another one that carried it, or was about to
    const std::scoped_lock held{board_.lock};
    const auto* known = board_.table.find(id);
    if (!known || !known->carried() || known->term != r.term) return;
    if (const auto it = board_.held.find(id); !said && it != board_.held.end() && it->second.supervised) return;    // it spoke meanwhile
    if (ended && !known->ending) board_.change(id, [&](Record& r) { r.ending = ended->ending; });
    // A supervisor that wrote the end down and left nothing behind has answered for the unit as well.
    if (left == Left::unknown && ended && !ended->left) left = Left::none;
    if (left == Left::none) {
        const Ending none = r.tried || !r.reference.empty()
                                ? Ending{How::not_known, 0, {}}
                                : Ending{How::refused, 0, {{"its supervisor", "ended before it had started anything", {}}}};
        return finish(id, none);
    }
    if (left == Left::some) {
        if (known->state == State::lost) board_.change(id, [](Record& r) { r.happen(Happened::found); });
        return;
    }
    if (known->state != State::lost) {
        board_.change(id, [](Record& r) { r.happen(Happened::not_told); });
        board_.note(luban::journal::Kind::Lifecycle, "lost", *board_.table.find(id));
        happened(Weight::now, "run lost", std::format("{}/{}", at::runs, id), std::format("run {} ({}) is lost: whether a program of it is left cannot be told", id, line_of(*board_.table.find(id))));
    }
}

void Manager::look() {
    const auto loose = [&] {
        const std::scoped_lock held{board_.lock};
        return board_.table.loose();
    }();
    for (const auto& record : loose) static_cast<void>(make_lasting(record));    // one that is gone meanwhile needs it no more
    const auto found = board_.node->resolve("supervisor/**", {}, 2s);
    if (const int met = met_; !found || met != looked_) {
        // A bus that does not answer says nothing of them, and one that took its place is met by each in its own time.
        looked_ = met;
        const std::scoped_lock held{board_.lock};
        for (const auto& [id, record] : board_.table.all()) {
            if (!record.carried()) continue;
            const auto [it, first] = board_.held.try_emplace(id);
            const auto until = Clock::now() + kBack;
            it->second.patience = first ? until : std::max(it->second.patience, until);    // one that has just begun has longer
        }
        if (!found) return;
    }
    std::set<std::string> supervisors;
    for (const auto& g : *found) supervisors.insert(g.path);
    carriers_.look(supervisors);
    std::vector<RunId> unsupervised;
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& [id, record] : board_.table.all()) {
            if (!record.carried()) continue;
            auto& h   = board_.held[id];
            if (h.place && Clock::now() >= h.place_until) h.place.reset();
            if (!h.starting.empty() && record.state != State::preparing && Clock::now() >= h.since + kUnspoken) runs_now(id);    // the luban in front of it does not say it
            h.supervised = supervisors.contains(std::format("{}/{}", board_.node->root(), supervisor_of(id, record.term)));
            if (h.supervised) h.patience = Clock::now() + 2s;    // one that goes is given a moment to come back
            else if (!(h.begun && *h.begun) && Clock::now() >= h.patience) unsupervised.push_back(id);
        }
    }
    for (const auto id : unsupervised) settle(id);
}

bool Manager::idle() {
    if (attending_ > 0 || unsettled_) return false;
    if (Clock::now().time_since_epoch().count() - asked_ < std::chrono::duration_cast<Clock::duration>(kIdle).count()) return false;
    const std::scoped_lock held{board_.lock};
    // A run that sleeps needs nobody, but for whoever waits for its end.
    return std::ranges::none_of(board_.table.all() | std::views::values, [&](const Record& r) {
        if (r.state != State::asleep) return r.active() && r.state != State::lost;
        const auto it = board_.held.find(r.id);
        return it != board_.held.end() && std::ranges::any_of(it->second.waiting, [](const xbus::Call& c) { return !c.cancelled(); });
    });
}

// ── the questions ────────────────────────────────────────────────────

// What a run has of the computer outside, and what it asks of it.
Answer Manager::host(std::string_view asked, const Json& with, From from, Handles& out) {
    std::optional<Record> run;
    if (from) {
        const std::scoped_lock held{board_.lock};
        if (const auto* r = board_.table.find(*from)) run = *r;
    }
    const bool held = run && run->environment.finds == subos::Finds::given;
    if (asked == "host") {
        const auto here = format_here();    // `linux-x86_64`
        Json       is {{"system", system_here()}, {"processor", here.substr(here.find('-') + 1)}, {"within", held}};
        if (from) is["run"] = *from;
        if (held) is.update(to_json(run->host)), is["may_run"] = runs_there(run->host);
        return is;
    }
    if (!run) return refused("the host", "is this computer", "luban host is for a run that is held to what it is given");
    if (asked == "host-port") {
        const auto port = with.value("port", 0);
        if (port <= 0 || port > 65535) return refused(std::format("port {}", port), "is none");
        return connect(*from, {{"host", "127.0.0.1"}, {"port", port}, {"ports", true}}, out);
    }
    if (asked == "host-paste") {
        if (auto may = of_the_host(*from, Of_host::clipboard, "host.paste", {}, Wording{}.say("read what is copied on this computer")); !may) return std::unexpected(std::move(may.error()));
        return copied_here().transform([](std::string text) { return Json{{"text", std::move(text)}}; });
    }
    if (asked == "host-copy") {
        const auto text = with.value("text", std::string{});
        if (auto may = of_the_host(*from, Of_host::clipboard, "host.copy", {}, Wording{}.say("replace what is copied on this computer by {} bytes: {}", {std::to_string(text.size()), in_short(text, 200)})); !may) return std::unexpected(std::move(may.error()));
        return copy_here(text).transform([] { return nothing(); });
    }
    const auto what = with.value("what", std::string{});
    if (what.empty()) return refused("the host", "is told nothing to open", "luban host open <link or file>");
    const auto link  = is_a_link(what);
    const auto there = link ? std::optional{what} : outside_of(*run, beneath(plain(what), with.value("work", std::string{"/"})));
    if (!there) return refused(what, std::format("is there for run {} alone", *from), "put it into the project, or into a directory of the host's that it is given");
    const auto opens = link ? openable_link(*there) : openable_file(*there);
    if (!opens) return std::unexpected(opens.error());
    if (auto may = of_the_host(*from, Of_host::open, "host.open", {}, Wording{}.say("open {} on this computer", {*opens})); !may) return std::unexpected(std::move(may.error()));
    return open_here(*opens).transform([&] { return Json{{"opened", *opens}}; });
}

// A command of the host's for a run: its program is the one that is found there, it is where the run is, as the host has that, and it has
// nothing else of what was asked for.
std::expected<Request, Problems> Manager::on_the_host(Request request, RunId id) {
    std::optional<Record> run;
    {
        const std::scoped_lock held{board_.lock};
        if (const auto* r = board_.table.find(id)) run = *r;
    }
    if (!run) return refused(std::format("run {}", id), "is not there");
    if (request.arguments.empty()) return refused("the host", "is told no command", "luban host -- git push");
    const auto& name   = request.arguments.front();
    const bool  by_name = !name.contains('/') && !name.contains('\\');
    const auto  file   = by_name ? os::env::find_executable(name).transform([](const auto& p) { return plain(p.string()); }) : outside_of(*run, beneath(plain(name), request.work));
    if (!file) return refused(name, by_name ? "is not on the path of the host" : std::format("is there for run {} alone", id));
    const auto  work    = outside_of(*run, request.work);
    const auto  command = request.arguments | std::views::join_with(' ') | std::ranges::to<std::string>();
    const auto  where   = work.value_or(board_.home.person_home);
    if (auto may = of_the_host(id, Of_host::run, "host.run", by_name ? name : std::string{}, Wording{}.say("run `{}` on this computer, in {}", {in_short(command, 400), where})); !may) return std::unexpected(std::move(may.error()));
    auto through = through_here(*file, board_.home);
    if (!through) return std::unexpected(through.error());
    Request out {.path = *file, .arguments = request.arguments, .through = std::move(*through), .work = where, .finds = finds_in(os::env::variables()), .person = request.person, .line = {.in = "direct"},
                 .file = {}, .environment = {}, .once = request.once, .definition = {}, .otherwise = {}, .beside = true, .on_the_host = true, .may = {}};
    return out;
}

std::expected<Admitted, Problems> Manager::begin(const Json& with, From from, bool by_luban) {
    auto request = asked_for(with, from);
    if (!request) return refused("the question", request.error());
    if (request->on_the_host) {
        if (!from) return refused("the host", "is where this is asked", "without `luban host --`");
        auto there = on_the_host(std::move(*request), *from);
        if (!there) return std::unexpected(std::move(there.error()));
        *request = std::move(*there);
    }
    const Turns::Turn turn{turns_, request->once};
    auto admitted = luban::admitted(board_, authority_, *request, from, by_luban);
    if (!admitted || admitted->again) return admitted;
    const auto& record = admitted->record;
    {
        auto place = gate_.enter();
        const std::scoped_lock held{board_.lock};
        if (const auto it = board_.held.find(record.id); it != board_.held.end()) it->second.place = std::move(place), it->second.place_until = Clock::now() + kStarting;
    }
    if (from && record.environment.limits.memory_bytes)
        if (const auto shared = board_.share_out(*from); !shared) {
            const std::scoped_lock held{board_.lock};
            finish(record.id, {How::refused, 0, {{"limits.memory", shared.error(), {}}}});
            return refused("limits.memory", shared.error());
        }
    open_door(record.id);
    return admitted;
}

// Under the lock: the run's program has started, which whoever waits for that is told: once its record is on the disk, by which it and what
// it changed are found again.
void Manager::runs_now(RunId id) {
    auto& h = board_.held[id];
    if (!std::exchange(h.running, true)) looked_at_for_rules(id, kRunStarted);
    const auto* r = board_.table.find(id);
    if (r->state == State::preparing) return;    // its supervisor is about to say so as well
    if (h.starting.empty()) return;
    ++attending_;
    std::thread([this, calls = std::exchange(h.starting, {}), is = to_json(*r), record = board_.home.record(id)]() mutable {
        static_cast<void>(make_lasting(record));
        for (auto& call : calls) answer_call(call, is);
        --attending_;
    }).detach();
}

// Whoever asked starts its supervisor.
void Manager::theirs_to_start(RunId id) {
    const std::scoped_lock held{board_.lock};
    if (const auto it = board_.held.find(id); it != board_.held.end()) it->second.not_seen();
}

Answer Manager::explain(const Json& with, From from) {
    const auto request = asked_for(with, from);
    if (!request) return refused("the question", request.error());
    RunId number = 0;
    {
        const std::scoped_lock held{board_.lock};
        number = board_.table.next();
    }
    return chosen(board_, *request, from, number).transform([&](Choice choice) { return explained(*request, choice, board_.home); });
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

bool Manager::held_to_nothing(RunId id) {
    const std::scoped_lock held{board_.lock};
    const auto* r = board_.table.find(id);
    return r && r->environment.finds == subos::Finds::all;
}

// A run whose supervisor is started here: one asked for in another run, or one that goes on by itself, which has a
// terminal where one can be made.
Answer Manager::start(const Json& with, From from, Handles streams, bool by_luban) {
    // One that luban starts is spoken to at its terminal: without one it would find its input at an end, and go.
    if (by_luban)
        if (auto none = no_terminals(); !none.empty()) return refused("its terminal", std::format("is none: {}", none));
    // Whoever asks may start the supervisor where they are, at a terminal that is for the programs there alone: a
    // program that can, and whose run this one is part of.
    const bool theirs = with.value("own_supervisor", false);
    if (theirs && !(from && !with.value("beside", false) && held_to_nothing(*from))) return refused("its supervisor", "is luban's to start");
    const auto begun = begin(with, from, by_luban);
    if (!begun) return std::unexpected(begun.error());
    if (theirs) {
        theirs_to_start(begun->record.id);
        // With where this luban is at home: by the variables of whoever asks it could be elsewhere.
        auto given = to_json(begun->record);
        given["home"] = {{"root", board_.home.root.string()}, {"person", board_.home.person_home}};
        return given;
    }
    if (begun->again) return to_json(begun->record);
    const auto id = begun->record.id;
    {
        // One beside whoever asks is not theirs to give variables to: one of them can be a program.
        const bool beside = from && !begun->record.parent;
        const std::scoped_lock held{board_.lock};
        auto variables = beside ? os::env::variables() : with.value("variables", std::vector<std::string>{});
        // Hosts are reached for it as for the one it is asked for in: a proxy is an address, which that one may not name.
        if (begun->record.parent && asks_for_hosts(board_.table.find(*begun->record.parent)->environment))
            variables = with_proxies(std::move(variables), board_.held[*begun->record.parent].proxies);
        board_.held[id].variables = std::move(variables);
    }
    auto started = carriers_.start(id, begun->record.term, size_in(with), streams);
    const std::scoped_lock held{board_.lock};
    if (started) return to_json(*board_.table.find(id));
    if (!board_.table.find(id)->tried) finish(id, {How::refused, 0, started.error()});
    return std::unexpected(std::move(started.error()));
}

// A supervisor says what it holds: once its program has started, and again to each manager that comes after.
Answer Manager::hold(const Json& with, Handles brought) {
    const auto one = meant(board_, with, std::nullopt);
    if (!one) return std::unexpected(one.error());
    const auto id = one->id;
    std::optional<subos::Unit> unit;
    if (!brought.empty() && brought.front().kind() == kal::kind::job)
        unit = subos::Unit::received(kal_job{static_cast<std::uintptr_t>(brought.front().release())});
    const std::scoped_lock held{board_.lock};
    const auto* record = board_.table.find(id);
    if (!record->active()) return refused(std::format("run {}", id), "has ended");
    const auto term = with.value("term", std::uint64_t{1});
    // One of an earlier term, or one that was called off: it is not the run any more.
    if (!record->carried() || !Carriers::is_of(*record, term)) return Json{{"state", kAnothers}};
    if (term != record->term) {
        // One that a manager before this one began waits on, until the look has found which of the two goes on.
        auto& waits = board_.held[id].next;
        if (!waits) waits = std::make_shared<Held>();
        auto& next = *waits;
        next.reference  = with.value("reference", std::string{});
        next.belonging  = with.value("belonging", std::string{});
        next.started    = with.value("started", now());
        next.supervised = true;
        next.variables.clear();
        if (unit) next.unit = std::move(unit);
        return Json{{"state", name_of(State::running)}};
    }
    const bool first = record->state == State::preparing;
    board_.change(id, [&](Record& r) {
        r.happen(Happened::started);
        r.wakes     = 0;
        r.reference = with.value("reference", std::string{});
        r.belonging = with.value("belonging", std::string{});
        r.since     = with.value("started", std::int64_t{0});
        if (r.started == 0) r.started = r.since;
        for (auto& note : read_problems(with.value("notes", Json::array())))    // whatever carries it says them again
            if (std::ranges::none_of(r.notes, [&](const auto& n) { return n.where == note.where && n.what == note.what; })) r.notes.push_back(std::move(note));
        r.elsewhere = with.value("elsewhere", r.elsewhere);
    });
    auto& h   = board_.held[id];
    h.supervised = true;
    h.place.reset();
    h.variables.clear();
    if (unit) h.unit = std::move(unit);
    if (const auto p = with.find("proxies"); p != with.end())
        h.proxies = {p->value("https", std::string{}), p->value("http", std::string{}), p->value("all", std::string{}), p->value("none", std::string{})};
    if (with.contains("desktop")) desktop_ = h.desktop = with.value("desktop", std::vector<std::string>{});
    if (first) board_.note(luban::journal::Kind::Lifecycle, term > 1 ? "woken" : "started", *board_.table.find(id));
    if (first) h.since = Clock::now();
    if (h.running || with.value("running", true)) runs_now(id);
    // Held for a moment by a manager that ended before it let go.
    if (board_.table.find(id)->still && !files_.holds_still(id)) {
        board_.change(id, [](Record& r) { r.still = false; });
        if (board_.table.find(id)->state == State::running)
            std::thread([this, id] { static_cast<void>(board_.act(id, "resume")); }).detach();
    }
    return Json{{"state", name_of(board_.table.find(id)->state)}};
}

std::string Manager::wrote_last(RunId id) const {
    std::int64_t over = 0;
    {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (r && r->terminal && !r->active()) over = r->over;
    }
    // One that has just ended is still being read.
    for (; over != 0; std::this_thread::sleep_for(20ms)) {
        if (const auto text = read_file(board_.home.last(id)); text && *text) return **text;
        if (now() - over > 3000) break;
    }
    return {};
}

// What was written to a terminal is for whoever may come to it: a person, and whoever may `attach` there, as the run
// itself and those above it may, which the caller has seen. Nobody is asked for it.
bool Manager::may_come_to(const std::string& place, From from) {
    return !from || authority_.let_now({.verb = verb("run.attach"), .place = place, .own = false}, whoever(board_, from));
}

// Its supervisor has written the end down, and says whether something of it goes on and what its branches hold.
Answer Manager::over(RunId id, const Json& with) {
    {
        const std::scoped_lock held{board_.lock};
        const auto* r    = board_.table.find(id);
        const auto  term = with.value("term", std::uint64_t{1});
        if (!r->carried() || term != r->term) {
            // One that was to take the place of the one there is, and did not come to that.
            if (auto& h = board_.held[id]; r->carried() && term == r->next && h.next) {
                const auto ended = read_ending(board_.home, id);
                h.next->refused  = ended && ended->term == term && !ended->ending.why.empty() ? ended->ending.why : Problems{{"the next one", "ended before it had read what was saved", {}}};
            }
            return Json{{"state", kAnothers}};
        }
        if (const auto nothing = with.find("nothing"); nothing != with.end() && board_.table.find(id)->active()) board_.held[id].nothing = nothing->get<bool>();
        // Of one that is over already more is known than its supervisor saw.
        if (const auto changed = with.value("changed", std::vector<std::uint64_t>{}); !changed.empty() && board_.table.find(id)->active())
            board_.change(id, [&](Record& r) {
                for (std::size_t i = 0; i < r.branches.size() && i < changed.size(); ++i) r.branches[i].changed = changed[i];
            });
    }
    const auto term = with.value("term", std::uint64_t{1});
    settle(id, term);
    // The last program of a unit may take a moment to be gone from it.
    const auto its = [&] {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        return r->active() && r->term == term;
    };
    const auto told = read_ending(board_.home, id);
    for (const auto until = Clock::now() + 1s; told && !told->left && its() && Clock::now() < until; settle(id, term)) std::this_thread::sleep_for(5ms);
    const std::scoped_lock held{board_.lock};
    return Json{{"state", name_of(board_.table.find(id)->state)}};
}

Answer Manager::take(RunId id, std::uint64_t term) {
    const std::scoped_lock held{board_.lock};
    const auto* r = board_.table.find(id);
    auto&       h = board_.held[id];
    if (!r->carried() || !Carriers::is_of(*r, term) || (term != r->term && !h.next)) return refused(std::format("run {}", id), "is carried by another one");
    auto as = *r;
    as.term = term;
    // What it was carried for before counts.
    if (auto& time = as.environment.limits.time) *time = std::max(std::chrono::seconds{1}, *time - std::chrono::duration_cast<std::chrono::seconds>(std::chrono::milliseconds{r->carried(now())}));
    auto out = to_json(as);
    out["variables"] = h.of(term, *r).variables;
    return out;
}

Answer Manager::try_to(RunId id, std::uint64_t term, std::vector<std::string> desktop) {
    const std::scoped_lock held{board_.lock};
    const auto* r = board_.table.find(id);
    if (r->next == term && r->carried() && board_.held[id].next) return nothing();
    if (r->state != State::preparing || r->term != term) return refused(std::format("run {}", id), "was stopped before it started");
    board_.change(id, [](Record& r) { r.tried = true; });
    if (!desktop.empty()) desktop_ = board_.held[id].desktop = std::move(desktop);
    return nothing();
}

Answer Manager::carry(std::string_view asked, RunId id, const Json& with, bool beneath) {
    // One that is not beneath whoever asks goes on with what its owner would give it: a variable can be a program, and the words of one are
    // its own.
    const auto variables = beneath ? with.value("variables", std::vector<std::string>{}) : os::env::variables();
    const auto arguments = beneath ? with.value("arguments", std::vector<std::string>{}) : std::vector<std::string>{};
    const auto done = asked == "sleep" ? carriers_.sleep(id) : asked == "wake" ? carriers_.wake(id, arguments, variables, size_in(with)) : carriers_.renew(id, variables, size_in(with));
    if (!done) return std::unexpected(done.error());
    const std::scoped_lock held{board_.lock};
    return to_json(*board_.table.find(id));
}

// Its words may hold a key, which whoever reads them has no need of; what else is written of it is its own to know.
Json Manager::told_of(const Record& r, bool own) const {
    auto out = to_json(r);
    if (!own) return all_without_secrets(board_.home, std::move(out));
    for (const auto* words : {"arguments", "own_words", "again"})
        if (const auto it = out.find(words); it != out.end()) *it = all_without_secrets(board_.home, std::move(*it));
    return out;
}

// Every run, for whoever asks again and again: what is another since the mark they were given last, and all where that is another
// manager's. So many at a time; of the rest, those after the run `more` names, is asked with the same mark. The mark of the first
// answer is the next one: what changes meanwhile is told again.
Answer Manager::since(const std::string& mark, RunId after, From from) {
    constexpr std::size_t kAtOnce = 500;
    if (from) return refused("what changed of the runs", "is for whoever sees all of them");
    std::uint64_t       seen  = 0;
    const bool          known = mark.starts_with(marked_) && std::from_chars(mark.data() + marked_.size(), mark.data() + mark.size(), seen).ec == std::errc{};
    std::vector<Record> records;
    Json                out {{"whole", !known}, {"runs", Json::array()}, {"gone", Json::array()}};
    {
        const std::scoped_lock held{board_.lock};
        const auto& table = board_.table;
        for (const auto& [id, r] : std::ranges::subrange(table.all().upper_bound(after), table.all().end())) {
            if (known && !table.changed_since(id, seen)) continue;
            if (records.size() == kAtOnce) {
                out["more"] = records.back().id;
                break;
            }
            records.push_back(r);
        }
        if (known) out["gone"] = table.forgotten_since(seen);
        out["mark"] = std::format("{}{}", marked_, table.changes());
    }
    for (const auto& r : records) out["runs"].push_back(told_of(r, is_own(board_, r.id, from)));
    return out;
}

// `lines`: of each what a person reads in one, and also of those that ended and wait for a word.
Answer Manager::list(const Json& with, From from) {
    const bool all = with.value("all", false), use = with.value("use", true), lines = with.value("lines", false), undecided = with.value("undecided", false);
    std::vector<Record> records;
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& r : board_.table.all() | std::views::values)
            if (undecided ? r.waits() : all || r.active() || (lines && r.waits())) records.push_back(r);
    }
    if (!authority_.sees(at::runs, whoever(board_, from))) std::erase_if(records, [&](const Record& r) { return !is_own(board_, r.id, from); });
    const auto used = use ? uses(records, lines) : std::vector<Json>(records.size());
    Json out = Json::array();
    for (const auto& [r, its] : std::views::zip(records, used)) {
        auto one = lines ? in_a_line(r, without_secrets(board_.home, command_line(r))) : told_of(r, is_own(board_, r.id, from));
        if (!its.is_null()) one["use"] = its;
        out.push_back(std::move(one));
    }
    return out;
}

// What each of them uses now. A system that keeps no account for a unit looks through all of its programs for each: where that
// takes longer than somebody who wants to see a list waits (`soon`), nothing is said of any.
std::vector<Json> Manager::uses(std::span<const Record> records, bool soon) {
    constexpr std::size_t kLooking = 8;
    constexpr auto        kSoon    = 150ms;
    const auto               until = Clock::now() + kSoon;
    std::vector<Json>        out(records.size());
    std::atomic<std::size_t> next {0};
    std::atomic<bool>        late {false};
    const auto look = [&] {
        for (std::size_t i; (i = next++) < records.size() && !late;) {
            if (!records[i].carried()) continue;
            if (soon && Clock::now() > until) late = true;
            else out[i] = board_.use_of(records[i].id);
        }
    };
    {
        std::vector<std::jthread> others;
        for (std::size_t i = 1; i < std::min(records.size(), kLooking); ++i) others.emplace_back(look);
        look();
    }
    if (late) std::ranges::fill(out, Json{});
    return out;
}

// `doing`: with what it does now, which takes a moment to see.
Computer Manager::computer_now() const {
    Computer            out;
    kal_memory_status memory {};
    memory.self_size = sizeof memory;
    constexpr auto both = kal::mstatus::total | kal::mstatus::available;
    if (kal_memory_info(&memory) == kal_ok && (memory.present & both) == both) out.memory = memory.available_bytes, out.of_memory = memory.total_bytes;
    std::error_code none;
    if (const auto space = std::filesystem::space(board_.home.root, none); !none) out.room = space.available, out.of_room = space.capacity;
    return out;
}

// How programs of it ended that did not return: of one that goes on, those there are by now. And how the computer was then.
std::pair<std::vector<Report>, Computer> Manager::reports_of(const Record& r) const {
    if (r.active()) return {reports_in(board_.home.reports(r.id)), computer_now()};
    const auto kept = read_file(board_.home.reported(r.id)).value_or(std::nullopt);
    const auto json = kept ? read_json(*kept) : Json{};
    if (!json.is_object()) return {};
    return {read_reports(json.value("reports", Json{})), read_computer(json.value("computer", Json{}))};
}

// Of all the runs that whoever asks sees.
Answer Manager::crashes(From from) {
    std::vector<Record> those;
    {
        const std::scoped_lock held{board_.lock};
        those = board_.table.all() | std::views::values | std::views::reverse | std::ranges::to<std::vector>();
    }
    if (!authority_.sees(at::runs, whoever(board_, from))) std::erase_if(those, [&](const Record& r) { return !is_own(board_, r.id, from); });
    std::vector<Crashed> all;
    for (const auto& r : those)
        if (auto reports = reports_of(r).first; !reports.empty()) all.push_back({r.id, r.over ? r.over : now(), std::move(reports)});
    auto out = crashes_of(all);
    for (auto& c : out) {
        const auto& latest = *std::ranges::find(those, c.runs.front(), &Record::id);
        const auto  well   = std::ranges::find_if(those, [&](const Record& r) {
            return r.id > latest.id && r.path == latest.path && r.arguments == latest.arguments && r.ending && r.ending->how == How::returned && r.ending->status == 0;
        });
        if (well != those.end()) c.well = well->id;
    }
    return to_json(out);
}

// What the runs of the same program say about how one ended: in which it was the same, and when it last went well.
Earlier Manager::earlier(const Record& r, const std::string& problem) {
    constexpr std::size_t kLooked = 50;
    std::vector<Record> those;
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& [id, one] : board_.table.all() | std::views::reverse)
            if (id < r.id && !one.active() && one.ending && one.path == r.path && those.size() < kLooked) those.push_back(one);
    }
    Earlier out;
    for (const auto& one : those) {
        if (one.ending->how == How::returned && one.ending->status == 0) {
            if (!out.well && one.arguments == r.arguments) out.well = one.id;
            continue;
        }
        if (std::ranges::contains(reports_of(one).first, problem, problem_of)) out.same.push_back(one.id);
    }
    if (!out.well) return out;
    const auto& well = *std::ranges::find(those, *out.well, &Record::id);
    if (well.generation != r.generation) out.from = well.generation, out.to = r.generation;
    // The file is the host's own where the run is in no system.
    std::error_code none;
    if (const auto written = std::filesystem::last_write_time(r.path, none); !none && system_in(r.environment).empty())
        out.written = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::file_clock::to_sys(written).time_since_epoch()).count() > well.started;
    return out;
}

Answer Manager::show(RunId id, bool own, bool doing) {
    constexpr auto kMoment = 200ms;
    Record             r;
    std::vector<RunId> family;
    {
        const std::scoped_lock held{board_.lock};
        r = *board_.table.find(id);
        if (doing) family = board_.table.family(id);
    }
    auto       out   = told_of(r, own);
    const auto began = Clock::now();
    auto       use   = board_.use_of(id);
    if (doing) {
        Seen seen {.questions = authority_.waiting_in(family)};
        // Who carries its connections to hosts is asked where it is there, and is not started for this.
        const auto waits = [&] {
            const auto said = board_.node->call("network/waits", Json{{"run", id}}.dump(), 1s);
            return said ? read_json(*said | std::views::join | std::ranges::to<std::string>()) : Json{};
        };
        for (const auto& one : r.carried() ? waits() : Json{})
            seen.hosts.push_back({own ? one.value("host", std::string{}) : std::string{}, one.value("connecting", false), std::chrono::milliseconds{one.value("silent", std::int64_t{0})}});
        if (use.contains("memory")) seen.memory = use["memory"].get<std::uint64_t>();
        if (use.contains("processor") && seen.questions.empty()) {
            std::this_thread::sleep_until(began + kMoment);
            if (auto later = board_.use_of(id); later.contains("processor")) {
                seen.used = Used{std::chrono::milliseconds{later["processor"].get<std::int64_t>() - use["processor"].get<std::int64_t>()}, std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - began)};
                use = std::move(later);
            }
        }
        if (const auto is = doing_of(r, seen, now())) out["doing"] = to_json(*is);
    }
    if (!use.is_null()) out["use"] = own ? std::move(use) : all_without_secrets(board_.home, std::move(use));
    if (doing) {
        const auto [reports, computer] = reports_of(r);
        if (!reports.empty()) out["reports"] = to_json(reports), out["computer"] = to_json(computer), out["earlier"] = to_json(earlier(r, problem_of(reports.front())));
    }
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
    // And the looks at their files.
    for (const auto one : family) {
        const bool looked_at = [&] {
            const std::scoped_lock held{board_.lock};
            return looking_.contains(one);
        }();
        if (looked_at) static_cast<void>(board_.node->call(std::format("look/{}", one), Json{{"do", pause ? "pause" : "resume"}}.dump(), 5s));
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
            // Of one that sleeps nothing is left to end.
            if (r->state == State::asleep) {
                board_.change(one, [](Record& r) {
                    r.stopped = true;
                    if (r.is_away()) r.away.reset();    // what it had changed when it left waits for a word here
                });
                finish(one, {How::terminated, 0, {}});
                continue;
            }
            if (r->state == State::paused) still.insert(one);
            if (r->state == State::lost) lost.insert(one);
            family.push_back(one);
            if (r->disk && grace > 0ms) grace = std::max(grace, kOntoADisk);
            board_.change(one, [](Record& r) { r.happen(Happened::stop_asked); r.stopped = true; });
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
    const auto prepared = [&](RunId one) {
        const std::scoped_lock held{board_.lock};
        return board_.table.find(one)->started == 0 && board_.held[one].supervised;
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
    // An end is told by the supervisor, or found by looking at the unit where there is none.
    for (const auto until = Clock::now() + 5s; !left().empty() && Clock::now() < until;) {
        for (const auto one : left()) {
            bool supervised = false;
            {
                const std::scoped_lock held{board_.lock};
                if (const auto it = board_.held.find(one); it != board_.held.end()) supervised = it->second.supervised;
            }
            if (!supervised) settle(one);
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
            wrong.push_back({std::format("run {}", one), prepared(one) ? "is prepared still: it ends as soon as that is done, and starts nothing"
                                                                       : "still has a program, or cannot be told to have none", {}});
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return nothing();
}

Answer Manager::for_whoever_asked(std::vector<std::string> words, const Handles& streams, std::vector<std::pair<std::string, std::optional<std::string>>> variables,
                                  const std::function<bool()>& gone) {
    const auto what    = words.front();
    auto       started = luban_again(board_.home, std::move(words), streams, std::move(variables));
    if (!started) return refused(what, std::format("cannot be started: {}", started.error()));
    std::optional<Clock::time_point> asked;
    while (gone) {
        const auto ended = started->wait_for(50ms);
        if (!ended) return Json{{"status", kFailed}};
        if (*ended) return Json{{"status", (*ended)->shell_code()}};
        if (!asked && gone()) started->terminate(), asked = Clock::now();
        else if (asked && Clock::now() - *asked > kGrace) started->kill();
    }
    const auto ended = started->wait();
    return Json{{"status", ended ? ended->shell_code() : kFailed}};
}

// What another run changed comes into the person's directory by luban's own hand, as if they had taken it: whoever asks
// says which run, and nothing of what is written.
Answer Manager::bring(RunId id, const Json& with, From from, Handles streams) {
    if (!from) return Json{{"yourself", true}};
    std::vector<std::string> words {"take", "--yes"};
    for (const auto word : kHow)
        if (with.value(word, false)) words.push_back(std::format("--{}", word));
    if (with.value("json", false)) words.push_back(with.value("steps", false) ? "--steps" : "--json");
    words.push_back(std::to_string(id));
    return for_whoever_asked(std::move(words), streams);
}

// git where a run's directories are, for a person and for one that may not open them itself. Which words of git's these
// are is seen to where it is started (luban.changes.take).
//
// What luban starts to look at a run's files is that run's: it has the run's limits together with it and not beside them,
// stands still while the run is paused, and ends when the run or whoever asked ends. So of one run one look is at work at
// a time, with a share of what is left of its memory limit; a run that is over has no programs, and a look at it has the
// run's limits alone.
Answer Manager::git(RunId id, const Json& with, From from, const xbus::Call& call, Handles streams) {
    std::vector<std::string> words {"__git", std::to_string(id)};
    words.append_range(with.value("words", std::vector<std::string>{}));
    std::vector<std::pair<std::string, std::optional<std::string>>> variables;
    // A person's git is started with their variables, and none of git's that only this program has. One in a run has none
    // to give: one of them can be a program.
    if (!from) {
        for (const auto& v : os::env::variables())
            if (v.starts_with("GIT_")) variables.emplace_back(v.substr(0, v.find('=')), std::nullopt);
        for (const auto& v : with.value("variables", std::vector<std::string>{}))
            if (const auto is = v.find('=', 1); is != v.npos) variables.emplace_back(v.substr(0, is), v.substr(is + 1));
    }
    // What the two sides of a fetch speak, which git says by this variable.
    if (const auto protocol = with.value("protocol", std::string{}); !protocol.empty()) variables.emplace_back("GIT_PROTOCOL", protocol);
    const auto active = [this](RunId one) {
        const auto* r = board_.table.find(one);
        return r && r->active();
    };
    const bool was_at_work = [&] {
        const std::scoped_lock held{board_.lock};
        return active(id);
    }();
    const auto over = [&] {
        if (call.cancelled()) return true;
        const std::scoped_lock held{board_.lock};
        return (from && !active(*from)) || (was_at_work && !active(id));
    };
    const auto share = turn_to_look(id, over);
    if (!share) return std::unexpected(share.error());
    variables.emplace_back(std::string{kLook}, std::to_string(*share));
    auto said = for_whoever_asked(std::move(words), streams, std::move(variables), over);
    looked(id);
    return said;
}

// Waited for as long as the look itself may take; a paused run has none begin.
std::expected<std::uint64_t, Problems> Manager::turn_to_look(RunId id, const std::function<bool()>& over) {
    const auto refuse = [id](std::string why) { return refused(std::format("a look at run {}", id), std::move(why)); };
    std::chrono::seconds most {};
    {
        const std::scoped_lock held{board_.lock};
        most = *to_read(*board_.table.find(id)).limits.time;
    }
    for (const auto until = Clock::now() + most; !over(); std::this_thread::sleep_for(20ms)) {
        std::uint64_t share = 0;
        {
            const std::scoped_lock held{board_.lock};
            const auto& r = *board_.table.find(id);
            if (looking_.contains(id) || r.state == State::paused) {
                if (Clock::now() < until) continue;
                return refuse(r.state == State::paused ? "the run is paused, and its looks with it" : "another look at it is at work still");
            }
            if (const auto all = r.environment.limits.memory_bytes; all && r.active()) {
                if (r.environment.kernel != subos::Kernel::outer) return refuse("is in a machine, which has all its memory while it runs: look once it has ended");
                share = (*all - std::min(*all, board_.given(id))) / 2;
                if (share == 0) return refuse("nothing is left of the run's memory limit");
                board_.held[id].looks = share;
            }
            looking_.insert(id);
        }
        if (share > 0)
            if (const auto shared = board_.share_out(id); !shared) {
                looked(id);
                return refuse(shared.error());
            }
        return share;
    }
    return refuse("whoever asked for it, or the run, has ended");
}

void Manager::looked(RunId id) {
    bool had = false;
    {
        const std::scoped_lock held{board_.lock};
        looking_.erase(id);
        if (const auto it = board_.held.find(id); it != board_.held.end()) had = std::exchange(it->second.looks, 0) > 0;
    }
    if (had) static_cast<void>(board_.share_out(id));
}

// A connection to a host for a run whose environment names it, made by the program that has the network.
// Whether a run may have that of the computer outside: by the word it was started with; else by the owner's, who is asked once of each
// kind, and whose yes holds until the run at its top is over.
std::expected<void, Problems> Manager::of_the_host(RunId id, Of_host kind, std::string_view verb_name, const std::string& what, Wording does) {
    Host_may may;
    RunId    top = id;
    {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (!r || r->environment.finds == subos::Finds::all) return {};    // it is on the host
        may = r->host;
    }
    top = board_.at_the_top(id);
    const std::string name {verb_name};
    const auto said = lets(may, kind, what);
    if (said == Lets::no) {
        const auto& only = may[kind].only;
        return refused(name, only.empty() ? std::format("is not let here: `{}`, said by {}", may.level, may.by.empty() ? kDefault : std::string_view{may.by}) : std::format("is let for {} alone, by {}", in_words(may[kind]), may.by),
                       "luban host   what is let, and by which file; it is changed outside, and for the next run");
    }
    if (said == Lets::yes) {
        const std::scoped_lock held{board_.lock};
        if (const auto* r = board_.table.find(id)) board_.note(luban::journal::Kind::Perm, "had something of the host", *r, {{"kind", name_of(kind)}, {"what", does.text()}});
        return {};
    }
    auto yes = authority_.judge({.verb = verb(name), .place = std::format("{}/{}/{}", at::host, name.substr(name.find('.') + 1), top), .own = false, .known = true}, whoever(board_, id),
                                does.say("; and from then on whatever run {} asks for of this kind", {std::to_string(top)}), id);
    return yes;
}

Answer Manager::connect(RunId id, const Json& with, Handles& out) {
    const auto host = with.value("host", std::string{});
    const auto port = with.value("port", std::uint16_t{0});
    std::string proxy;
    bool        elsewhere = false;    // every host but this computer, which is reached where it is named
    // A port of this computer that is asked for as such is one more thing of the host's, whatever hosts are named.
    if (with.value("ports", false) && is_this_computer(host))
        if (auto may = of_the_host(id, Of_host::ports, "host.ports", std::to_string(port), Wording{}.say("reach port {} of this computer", {std::to_string(port)})); !may) return std::unexpected(std::move(may.error()));
    {
        const std::scoped_lock held{board_.lock};
        const auto& r = *board_.table.find(id);
        const auto& e = r.environment;
        auto&       h = board_.held[id];
        const bool here = is_this_computer(host), port_is_let = here && (with.value("ports", false) || lets(r.host, Of_host::ports, std::to_string(port)) == Lets::yes);
        const bool may  = port_is_let || e.network == subos::Network::all || (e.network == subos::Network::named && named(e.hosts, host) && !(here && e.hosts == std::vector<std::string>{"*"}));
        elsewhere = !port_is_let && (e.network == subos::Network::all || e.hosts == std::vector<std::string>{"*"});
        if (h.reached.size() <= kHosts && h.reached.insert(std::format("{}{}", may ? "" : "not ", host)).second) {
            if (h.reached.size() <= kHosts) board_.note(luban::journal::Kind::Net, may ? "connected" : "not connected", r, {{"host", host}, {"port", port}});
            else board_.note(luban::journal::Kind::Net, "more hosts than are written down", r);
        }
        if (!may) return refused(host, std::format("is not a host run {} may reach", id), std::string{kNotNamed});
        proxy = proxy_for(h.proxies, host, with.value("tunnel", true));
    }
    auto asked = links_.on_its_way_out(id);
    asked.update({{"run", id}, {"host", host}, {"port", port}, {"proxy", proxy}, {"elsewhere", elsewhere}});
    return board_.ask_service("network", "connect", asked, {}, &out);
}

std::expected<void, Problems> Manager::judge(std::string_view name, const std::string& place, bool own, std::string named, Wording what, From from, bool within) {
    const auto by  = whoever(board_, from);
    auto       may = authority_.judge({.verb = verb(name), .place = place, .own = own, .within = within}, by, std::move(what), from);
    if (!may) {
        if (may.error().front().what == kNotThere) may.error().front().where = std::move(named);
        return may;
    }
    // A host or a device its environment names is part of that: to reach it is no act of its own.
    if (const auto agent = name_of_agent(by.who); !agent.empty() && verb(name).effect != openas::Effect::read && name != "connect" && name != "device.use")
        board_.node->publish(std::string{kActs}, Json{{"agent", agent}, {"verb", name}, {"place", place}, {"own", own}}.dump(-1, ' ', false, Json::error_handler_t::replace));
    return may;
}

void Manager::happened(Weight weight, std::string_view kind, std::string place, std::string what, std::string problem) {
    events_.add({.when = now(), .weight = weight, .kind = std::string{kind}, .place = std::move(place), .what = without_secrets(board_.home, what), .problem = std::move(problem)});
    number_events();
    // Told by a thread of its own: this may be said where something is held.
    later([this] { told_to_those_who_wait(); });
}

// The numbers are written down before they are given, many at once: the next manager begins after them, and whoever was told up to
// one, as an agent that sleeps, is told of what came after.
void Manager::number_events() {
    const std::scoped_lock held{numbering_};
    if (events_.last() + kNumbers / 2 < numbers_) return;
    numbers_ += kNumbers;
    static_cast<void>(write_file(numbers_of_events(board_.home), std::to_string(numbers_)));
}

// `before`: the last there was before these were looked for. One that came meanwhile is told the next time.
Json Manager::told(const std::vector<Event>& events, std::uint64_t before) const {
    Json out {{"last", before}, {"events", Json::array()}};
    for (const auto& e : events) {
        if (e.id > out["last"].get<std::uint64_t>()) out["last"] = e.id;
        out["events"].push_back(luban::to_json(e));
    }
    return out;
}

void Manager::told_to_those_who_wait() {
    std::vector<Waiting> all;
    {
        const std::scoped_lock held{happening_};
        all = std::exchange(for_events_, {});
    }
    for (auto& w : all) {
        if (w.call.cancelled()) continue;
        const auto last = events_.last();
        const auto seen = desk_.events(w.from, w.since);
        if (seen.empty()) {
            const std::scoped_lock held{happening_};
            for_events_.push_back(std::move(w));
            continue;
        }
        answer_call(w.call, told(seen, last));
    }
}

// Whoever may answers a question, and those who wait for it are told.
Answer Manager::answered_by(const Json& with, bool let, From from) {
    const auto id  = with.value("question", 0u);
    const auto by  = whoever(board_, from);
    if (!let && with.contains("grant")) {
        auto said = authority_.take_back(with["grant"].get<std::string>(), by);
        if (said) luban::journal::append(board_.home.journal(), {.kind = luban::journal::Kind::Perm, .ts = {}, .fields = {{"what", "taken back"}, {"grant", (*said)["grant"]}, {"actor", openas::format(by.who)}, {"for", (*said)["who"]}}});
        return said;
    }
    Let how {.lasts = with.contains("lasts") ? std::optional{std::chrono::seconds{with["lasts"].get<std::int64_t>()}} : std::nullopt, .always = with.value("always", false), .and_the_like = with.value("admin", false)};
    auto said = let ? authority_.let(id, how, by) : authority_.deny(id, by);
    if (!said) return said;
    if (how.and_the_like) luban::journal::append(board_.home.journal(), {.kind = luban::journal::Kind::Perm, .ts = {}, .fields = {{"what", "the admin may let the like"}, {"question", id}, {"actor", openas::format(by.who)}}});
    luban::journal::append(board_.home.journal(), {.kind = luban::journal::Kind::Perm, .ts = {},
                                                    .fields = {{"what", let ? "let" : "denied"}, {"question", id}, {"actor", openas::format(by.who)}, {"for", (*said)["who"]}, {"asked", (*said)["what"]}}});
    happened(Weight::soon, "answer", std::format("{}/{}", at::questions, id), std::format("question {} was {}: {}", id, let ? "let" : "denied", (*said)["what"].get<std::string>()));
    tell_who_waits(id, said);
    return said;
}

void Manager::tell_who_waits(std::uint32_t id, const Answer& said) {
    std::vector<std::shared_ptr<xbus::Call>> waiting;
    {
        const std::scoped_lock held{happening_};
        const auto [first, last] = for_answers_.equal_range(id);
        waiting.append_range(std::ranges::subrange(first, last) | std::views::values);
        for_answers_.erase(first, last);
    }
    for (const auto& call : waiting) answer_call(*call, said);
}

// What anybody may do at any time, whatever the rules say: an end to everything.
// What one of these asks of a run, as it is judged: which verb it is, where, and in which way, for whoever answers. What a grant covers is its
// place and all beneath, so the ways of taking stand beside each other: a yes for one is none for another. By the parts whoever asks
// chooses the way themselves.
struct Deed {
    const Verb* does;
    std::string place, way;
};
Deed deed_of(std::string_view asked, RunId id, const Json& with, const Verb* does, bool part) {
    const auto how  = asked == "bring" ? kHow | std::views::filter([&](std::string_view word) { return with.value(word, false); }) | std::views::join_with('+') | std::ranges::to<std::string>() : std::string{};
    const auto node = asked == "move" ? with.value("node", std::string{}) : std::string{};
    const auto way  = part ? std::string{kByHand} : asked == "move" ? node : asked == "bring" ? (how.empty() ? std::string{kAsItIs} : how) : std::string{};
    return {does, std::format("{}/{}{}{}", at::runs, id, way.empty() ? "" : "/", way), part ? std::string{kInItsOwnWay} : asked == "move" ? node : how};
}
// A verb as it is said of something: `stop`.
std::string_view said_as(const Verb& verb) { return verb.name.substr(verb.name.find('.') + 1); }
// And how: the node it goes to, or the words of `luban take`.
Wording in_which_way(std::string_view asked, const std::string& way) {
    if (way.empty()) return {};
    return way == kInItsOwnWay ? Wording{}.say(", by its own hand, in whatever way it chooses") : asked == "move" ? Wording{}.say(", to {}", {way}) : Wording{}.say(", {}", {way});
}

// One thing is asked of several runs: whoever answers for the owner is asked once, with all of them. Nothing is done here: each is asked
// for by itself afterwards, and has its part of the answer then. What cannot be done is told there as well, of each by itself.
Answer Manager::together(const Json& with, From from) {
    constexpr std::string_view those[] = {"stop", "pause", "resume", "sleep", "wake", "renew", "bring", "decide"};
    constexpr std::size_t      kMost   = 100;
    const auto asked = with.value("asked", std::string{});
    auto       runs  = with.value("runs", std::vector<RunId>{});
    std::ranges::sort(runs);
    runs.erase(std::ranges::unique(runs).begin(), runs.end());    // one that is named twice is let once
    const auto* does = asked == "decide" ? &verb("run.drop") : verb_of(asked);
    if (!does || !std::ranges::contains(those, asked)) return refused("the question", std::format("`{}` is not asked of several runs", asked));
    if (runs.size() > kMost) return refused("the question", std::format("names {} runs: {} at most are asked about together", runs.size(), kMost));
    if (!from) return nothing();
    const auto of = with.value("with", Json::object());
    std::vector<Act>         acts;
    std::vector<std::string> called;
    std::string              way;
    for (const auto id : runs) {
        const auto one = meant(board_, {{"run", id}}, from);
        if (!one) continue;
        // Of what a run changed: not its own, not what it takes part by part itself, and not what is decided.
        if ((asked == "bring" || asked == "decide")
            && (id == *from || (asked == "bring" && one->own && files_.in_its_hands(*from, id)) || !(of.value("undo", false) ? files_.can_be_undone(id) : files_.can_be_decided(id)))) continue;
        auto deed = deed_of(asked, id, of, does, false);
        acts.push_back({.verb = *does, .place = std::move(deed.place), .own = one->own});
        way = std::move(deed.way);
        const std::scoped_lock held{board_.lock};
        called.push_back(std::format("{} ({})", id, line_of(*board_.table.find(id))));
    }
    const auto what = [&](std::span<const std::size_t> which) {
        return Wording{}.say(std::format("{} {{}} runs: {{}}", said_as(*does)), {std::to_string(which.size()), which | std::views::transform([&](std::size_t i) { return called[i]; }) | std::views::join_with(std::string_view{"; "}) | std::ranges::to<std::string>()}).say(in_which_way(asked, way));
    };
    // One alone is asked about as ever, when it is done.
    if (acts.size() < 2) return nothing();
    if (const auto yes = authority_.asks_for(std::move(acts), whoever(board_, from), what, from); !yes) return std::unexpected(yes.error());
    return nothing();
}

Answer Manager::stop_all(std::chrono::milliseconds grace, From from) {
    luban::journal::append(board_.home.journal(), {.kind = luban::journal::Kind::Perm, .ts = {}, .fields = {{"what", "everything is stopped"}, {"actor", openas::format(asker(board_, from))}}});
    std::vector<RunId> tops;
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& r : board_.table.all() | std::views::values)
            if (r.active() && !(r.parent && board_.table.find(*r.parent) && board_.table.find(*r.parent)->active())) tops.push_back(r.id);
    }
    Problems wrong;
    std::mutex of_wrong;
    {
        std::vector<std::jthread> each;
        for (const auto id : tops)
            each.emplace_back([&, id] {
                if (const auto done = stop(id, grace); !done) {
                    const std::scoped_lock held{of_wrong};
                    wrong.append_range(done.error());
                }
            });
    }
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return Json{{"stopped", tops}};
}

// Whether an answer has what came from outside of this system: it says so, or one of what it lists does.
bool is_from_outside(const Json& said) {
    const auto is = [](const Json& one) {
        const auto it = one.is_object() ? one.find("outside") : one.end();
        return it != one.end() && it->is_boolean() && it->get<bool>();
    };
    return is(said) || (said.is_structured() && std::ranges::any_of(said, is));
}

Answer Manager::hand_on(const Ask& ask, Json with, From from, Handles brought, Handles& out) {
    const auto who   = asker(board_, from);
    const auto may   = read_may(board_.home);
    if (!may) return std::unexpected(may.error());    // whose system this is, is not known: that is said, and not that nothing is there
    // Which others the owner has is for whoever sees them.
    if (from && ask.asked == "node" && !desk_.sees(from, at::nodes)) return refused("the owner's nodes", std::string{kNotThere});
    // A person is told something by a run where that is let.
    if (from && ask.asked == "notify")
        if (auto told = of_the_host(*from, Of_host::notify, "notify", {}, Wording{}.say("tell its person something")); !told) return std::unexpected(std::move(told.error()));
    with["asks"] = {{"who", openas::format(who)}, {"owner", openas::format(may->owner)}, {"owns", is_owner(*may, who)}};
    if (from) with["asks"]["run"] = *from;
    auto said = board_.ask_service(ask.service, ask.asked, with, std::move(brought), &out);
    if (from && said && is_from_outside(*said)) read_from_outside(*from, ask.asked);
    return said;
}

// A run has what others wrote, and with it all that come of it: it may have been written to lead them.
void Manager::read_from_outside(RunId id, std::string_view what) {
    const std::scoped_lock held{board_.lock};
    for (const auto one : board_.table.family(id)) {
        const auto* r = board_.table.find(one);
        if (!r->active() || r->outside) continue;
        board_.change(one, [](Record& record) { record.outside = true; });
        board_.note(luban::journal::Kind::Perm, "has read what came from outside", *board_.table.find(one), {{"by", what}, {"in", id}});
    }
}

Answer Manager::of_services(std::string_view asked, const Json& with, From from) {
    if (asked == "sees") {
        const auto place = with.at("place").get<std::string>();
        // One that is not there now is asked about by who they are.
        if (const auto who = !from && with.contains("who") ? openas::parse(with["who"].get<std::string>()) : std::nullopt) return Json{{"sees", authority_.sees(place, {.who = *who})}};
        return Json{{"sees", desk_.sees(from, place)}};
    }
    if (asked == "comes") return Json{{"comes", may_come_to(std::string{at::runs}, from)}};    // to the terminals of runs
    if (asked == "judge") {
        const auto name = with.at("verb").get<std::string>();
        if (!is_verb(name)) return refused("the question", std::format("`{}` is no verb of luban's", name));
        const auto of  = with.contains("of") ? std::optional{with["of"].get<RunId>()} : std::nullopt;
        const bool own = with.value("own", false) || (of && is_own(board_, *of, from));
        return judge(name, with.value("place", std::string{}), own, with.value("named", std::string{}), with.value("what", std::string{}), from, with.value("within", false)).transform([&] {
            // Whoever is told something by one that read what came from outside has it from there.
            if (of && name == "agent.tell" && whoever(board_, from).outside) read_from_outside(*of, name);
            return nothing();
        });
    }
    if (asked == "system") return luban::to_json(desk_.snapshot());
    if (asked == "attended") return Json{{"attended", attended(with.at("run").get<RunId>())}};
    if (asked == "told") return events_.told_up_to(with.at("up_to").get<std::uint64_t>()), nothing();
    const auto event = read_event(with);
    if (!event) return refused("the question", "names no event");
    return happened(event->weight, event->kind, event->place, event->what, event->problem), nothing();
}

Answer Manager::of_the_system(std::string_view asked, const Json& with, From from, xbus::Call& call, bool& later) {
    const auto name  = with.value("name", std::string{});
    const auto place = [&](std::string_view of) { return name.empty() ? std::string{of} : std::format("{}/{}", of, name); };
    const auto may   = [&](std::string_view verb_name, std::string_view of, std::string_view called, Wording what, bool own = false) {
        return judge(verb_name, place(of), own, std::format("{} {}", called, name), std::move(what), from);
    };
    if (asked == "me") {
        auto out = desk_.me(from);
        if (out) {
            Json seen = Json::array();
            for (const auto& e : desk_.events(from, 0) | std::views::take(10)) seen.push_back(luban::to_json(e));
            (*out)["events"] = std::move(seen);
        }
        return out;
    }
    if (asked == "may") {
        const auto by = whoever(board_, from);
        if (!with.contains("question")) return authority_.list(by);
        const auto id  = with["question"].get<std::uint32_t>();
        auto       one = authority_.one(id, by);
        if (!one) return refused(std::format("{}{}", kQuestion, id), std::string{kNotThere}, "luban may");
        if (!with.value("wait", false) || (*one)["state"] != "waits") return std::move(*one);
        const auto waits = std::make_shared<xbus::Call>(call);
        {
            const std::scoped_lock held{happening_};
            std::erase_if(for_answers_, [](const auto& w) { return w.second->cancelled(); });
            for_answers_.emplace(id, waits);
        }
        later = true;
        // It may have been answered or be gone meanwhile. Who has taken this one from those that wait answers it, once.
        if (one = authority_.one(id, by); !one || (*one)["state"] != "waits") {
            const std::scoped_lock held{happening_};
            if (std::erase_if(for_answers_, [&](const auto& w) { return w.second == waits; }) != 0) later = false;
        }
        if (later) return nothing();
        return one ? Answer{std::move(*one)} : Answer{refused(std::format("{}{}", kQuestion, id), std::string{kNotThere}, "luban may")};
    }
    if (asked == "allow" || asked == "deny") return answered_by(with, asked == "allow", from);
    if (asked == "events") {
        const bool wait  = with.value("wait", false);
        // A number that was not reached yet is one of a manager that is no more: all since then is new.
        auto since = with.value("since", wait ? events_.last() : 0);
        if (since > events_.last()) since = 0;
        const auto last  = events_.last();
        const auto seen  = desk_.events(from, since);
        if (seen.empty() && wait) {
            {
                const std::scoped_lock held{happening_};
                for_events_.push_back({call, from, since});
            }
            later = true;
            this->later([this] { told_to_those_who_wait(); });    // of what happened meanwhile
            return nothing();
        }
        return told(seen, last);
    }
    if (asked == "services") {
        if (!desk_.sees(from, at::services)) return refused("luban's services", std::string{kNotThere});
        return desk_.services();
    }
    if (asked == "service-restart") {
        if (const auto yes = may("service.restart", at::services, "service", Wording{}.say("start {} again", {name})); !yes) return std::unexpected(yes.error());
        return desk_.service_again(name);
    }
    if (asked == "tradeoffs") {
        if (!desk_.sees(from, at::tradeoffs)) return refused("the trade-offs", std::string{kNotThere});
        const Chosen now {board_.home};
        return tradeoffs() | std::views::transform([&](const Tradeoff& one) { return now.told(one); }) | std::ranges::to<Json::array_t>();
    }
    if (asked == "tradeoff-set") return choose_tradeoff(name, with, from);
    if (asked.starts_with("rule")) return of_rules(asked, with, from);
    return refused("the question", std::format("`{}` is not one of luban's", asked));
}

// The rules a person wrote, or had written: to see them is to see the trade-offs, and to write one is asked about as a choice is.
Answer Manager::of_rules(std::string_view asked, const Json& with, From from) {
    constexpr std::size_t kLooked = 200;
    if (asked == "rules") {
        if (!desk_.sees(from, at::tradeoffs)) return refused("the trade-offs", std::string{kNotThere});
        const auto recent = [&] {
            const std::scoped_lock held{board_.lock};
            return board_.table.all() | std::views::values | std::views::reverse | std::views::take(kLooked) | std::ranges::to<std::vector>();
        }();
        return rulings_.list(recent);
    }
    const auto name = with.value("name", std::string{});
    const bool adds = asked == "rule-add";
    auto       rule = adds ? read_rule(with) : std::expected<Rule, Problems>{Rule{}};
    if (!rule) return std::unexpected(std::move(rule.error()));
    const auto sets = rule->sets | std::views::transform([](const auto& s) { return std::format("{}={}", s.first, s.second); }) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>();
    auto       what = adds ? Wording{}.say("write the rule `{}`, by which luban chooses {} by itself", {name, sets}) : Wording{}.say("take out the rule `{}`", {name});
    if (const auto yes = judge("tradeoff.rule", std::format("{}/rules", at::tradeoffs), false, "the rules for trade-offs", std::move(what), from); !yes) return std::unexpected(yes.error());
    if (auto done = adds ? rulings_.add(*rule) : rulings_.remove(name); !done) return std::unexpected(std::move(done.error()));
    return nothing();
}

// Nothing of it changes but by a word of somebody: the owner's, or that of an agent, which is asked about like all it does.
Answer Manager::choose_tradeoff(const std::string& name, const Json& with, From from) {
    const auto* one = tradeoff(name);
    if (!one) return refused(std::format("the trade-off {}", legible(name)), std::string{kNotThere}, "luban tradeoff");
    const auto value = with.contains("value") ? std::optional{with["value"].get<std::string>()} : std::nullopt;    // without one, as nobody chose it
    if (value)
        if (auto may = takes(*one, *value); !may) return std::unexpected(std::move(may.error()));
    const auto is = value.value_or(one->normally);
    auto       was = Chosen{board_.home}.word(name);
    if (const auto yes = judge("tradeoff.set", std::format("{}/{}", at::tradeoffs, name), false, std::format("the trade-off {}", name), Wording{}.say("have the trade-off {} be {}, which is {}", {name, is, was}), from); !yes)
        return std::unexpected(yes.error());
    const auto             by = whoever(board_, from).who;
    const std::scoped_lock held {choosing_};
    was = Chosen{board_.home}.word(name);    // it may have been asked about for long
    if (auto done = choose(board_.home, *one, value, openas::format(by)); !done) return std::unexpected(std::move(done.error()));
    if (is != was) happened(Weight::later, "trade-off", std::format("{}/{}", at::tradeoffs, name), std::format("the trade-off {} is {}, by {}; it was {}", name, is, openas::short_form(by), was));
    const Chosen chosen {board_.home};
    auto         told = chosen.told(*one);
    if (name == kPrefers)
        for (const auto& other : tradeoffs())
            if (!other.under.empty() && !chosen.by_somebody(other.name)) told["with_it"].push_back({{"name", other.name}, {"is", chosen.word(other.name)}});
    return told;
}

Answer Manager::answer(std::string_view asked, const Json& with, From from, xbus::Call& call, bool& later, Handles& out) {
    constexpr std::string_view of_all[] = {"me", "may", "allow", "deny", "events", "services", "service-restart", "tradeoffs", "tradeoff-set", "rules", "rule-add", "rule-rm"};
    constexpr std::string_view of_services_[] = {"sees", "comes", "judge", "system", "attended", "told", "happened"};
    // Whoever is outside of every run may ask in the place of one, which may do less.
    if (!from && with.contains("for")) {
        from = with["for"].get<RunId>();
        const std::scoped_lock held{board_.lock};
        if (!board_.table.find(*from)) return refused(std::format("run {}", *from), "is not there");
    }
    if (asked == "hello") return Json{{"protocol", kProtocol}, {"version", kVersion}};
    if (const auto* ask = ask_of(asked); ask && ask->service != "runs") return hand_on(*ask, with, from, call.take_handles(), out);
    if (std::ranges::contains(of_all, asked)) return of_the_system(asked, with, from, call, later);
    if (std::ranges::contains(of_services_, asked)) return of_services(asked, with, from);
    if (Subjects::answers(asked)) {
        if (from) return refused("a key", "is a system's to use");
        auto said = subjects_.answer(asked, with);
        // Whose node this is, and which others there are, the service of the nodes is to know at once, where it is there; and by the
        // cards that were given where they are.
        if (said && (asked == "node-add" || asked == "node-rm" || asked == "node-join" || asked == "node-set"))
            this->later([this, cards = with.value("cards", std::string{})] {
                if (!cards.empty()) static_cast<void>(board_.ask_service("nodes", "node-meet", Json{{"cards", cards}}));
                if (is_there(*board_.node, "nodes")) static_cast<void>(board_.ask_service("nodes", "changed", Json::object()));
            });
        return said;
    }
    if (asked == "begin")
        return begin(with, from).transform([this](const Admitted& a) {
            if (!a.again) theirs_to_start(a.record.id);
            auto out = to_json(a.record);
            if (a.held_unasked) out["held_unasked"] = true;
            return out;
        });
    if (asked == "explain") return explain(with, from);
    if (asked == "start") return start(with, from, call.take_handles(), !from && with.value("by_itself", false));
    if (asked == "connect") {
        if (!from) return refused("the network", "is a person's own to use");
        const auto host = with.value("host", std::string{});
        if (!names_a_host(host)) return refused("what was asked for", "is no name of a host");
        // Whoever is on a link with others was put there with them: nobody is asked for one of those.
        if (auto there = links_.connect(*from, host, with.value("port", std::uint16_t{0}), out)) return std::move(*there);
        if (const auto yes = judge("connect", host, true, host, Wording{}.say("connect to {}", {host}), from); !yes) return std::unexpected(yes.error());
        return connect(*from, with, out);
    }
    if (asked.starts_with("host")) return host(asked, with, from, out);
    if (asked == "datagram") return from ? links_.datagram(*from, with) : refused("a datagram", "is a machine's to send");
    if (asked == "links") return from ? refused("the links", "are a person's to ask for, outside of every run") : links_.list();
    if (asked == "link-move") return from ? refused("the links", "are a person's to change, outside of every run") : links_.move(with.value("run", RunId{0}), with.value("link", std::string{}));
    // Asked by the service of the nodes, for one of the owner's others (luban.service.nodes.lending).
    if (asked == "lend") {
        if (from) return refused("a device of this computer", "is lent to another by luban itself");
        if (auto may = may_lend(board_, authority_, with); !may) return std::unexpected(std::move(may.error()));
        const auto node = with.value("node", std::string{}), what = with.value("devices", std::vector<std::string>{}) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>();
        happened(what.contains("microphone") ? Weight::soon : Weight::later, "device lent", std::format("{}/{}", at::nodes, node), std::format("{} uses a device of this computer, {}, for {}: luban node", node, what, with.value("by", std::string{})));
        const std::scoped_lock held{board_.lock};
        return Json{{"desktop", desktop_}};
    }
    if (asked == "device") {
        // Of a run that is held to nothing its supervisor asks: it has no luban of its own in it.
        const auto id = from ? *from : with.value("run", RunId{0});
        if (const std::scoped_lock held{board_.lock}; !board_.table.find(id)) return refused("a device", "is a person's own to use");
        const auto device = with.value("device", std::string{});
        if (const auto yes = judge("device.use", std::format("device/{}", device), true, device, Wording{}.say("use the device {}", {std::string{device}}), from); !yes) return std::unexpected(yes.error());
        return give_device(board_, id, device, call.take_handles());
    }
    if (asked == "pick") {
        if (!from) return refused("a file", "is chosen by a person's own programs themselves");
        const auto environment = [&] {
            const std::scoped_lock held{board_.lock};
            return board_.table.find(*from)->environment;
        }();
        const bool in_memory = std::ranges::contains(environment.devices, kVirtualWindows);
        const auto device = in_memory ? kVirtualWindows : kWindows;
        if (!std::ranges::contains(environment.devices, device))
            return refused("a file", std::format("is chosen in windows, which run {} has none of", *from), "windows = true, or \"virtual\", in the environment");
        if (const auto yes = judge("device.use", std::format("device/{}", device), true, std::string{device}, Wording{}.say("have a person choose a file for it"), from); !yes) return std::unexpected(yes.error());
        if (with.value("what", std::string{}) == "directory" && environment.isolation == subos::Isolation::kernel && subos::holds_by_place())
            return refused("a directory", "that is chosen later cannot be used by a program that is held here, where the system looks at the place of each file",
                           "let files be chosen, or name the directory in the environment");
        auto question = with;
        question["run"] = *from, question["environment"] = environment.name, question["virtual"] = in_memory;
        return board_.ask_service("windows", "pick", question, {}, &out);
    }
    // Systems, and what they are made of, are changed outside of every run.
    if (asked == "packages" || asked.starts_with("system-")) {
        auto program = system_asked(board_, authority_, asked, with, from);
        if (!program) return std::unexpected(program.error());
        return for_whoever_asked(std::move(*program), call.take_handles(), {}, [&] { return call.cancelled(); });
    }
    if (asked == "started") {
        const auto id = from.value_or(with.value("run", RunId{0}));
        const std::scoped_lock held{board_.lock};
        if (const auto* r = board_.table.find(id); r && r->active()) runs_now(id);
        return nothing();
    }
    if (asked == "not-started" && from) {
        const std::scoped_lock held{board_.lock};
        board_.held[*from].refused = {{board_.table.find(*from)->path, with.value("why", std::string{}), {}}};
        return nothing();
    }
    if (asked == "move-in") return moving_.comes(with);
    if (asked == "move-was") return moving_.moved(with);
    if (asked == "hold") return hold(with, call.take_handles());
    if (asked == "crashes") return crashes(from);
    if (asked == "list") return with.contains("since") ? since(with["since"].get<std::string>(), with.value("after", RunId{0}), from) : list(with, from);
    const std::chrono::milliseconds grace {with.value("grace", std::int64_t{std::chrono::milliseconds{kGrace}.count()})};
    if (asked == "stop" && with.value("all", false)) return stop_all(grace, from);
    if (asked == "together") return together(with, from);

    const auto of = meant(board_, with, from);
    if (!of) return std::unexpected(of.error());
    const auto id = of->id;
    // Between luban's own programs, which hold the run.
    if (asked == "take") return take(id, with.value("term", std::uint64_t{1}));
    if (asked == "try") return try_to(id, with.value("term", std::uint64_t{1}), with.value("desktop", std::vector<std::string>{}));
    if (asked == "over") return over(id, with);
    if (asked == "left") return carriers_.left(id, with.value("term", std::uint64_t{1})), nothing();
    if (asked == "refused") {
        const std::scoped_lock held{board_.lock};
        return to_json(board_.held[id].refused);
    }
    if (asked == "files") return files_.given(id, out);
    if (asked == "look") return files_.look(id);
    if (asked == "open") return files_.open(id, with, out);
    if (asked == "attend") {
        const std::scoped_lock held{happening_};
        std::erase_if(attended_[id], [](const xbus::Call& c) { return c.cancelled(); });
        attended_[id].push_back(call);
        later = true;
        return nothing();
    }
    // What is somebody's to ask is judged.
    const auto called = std::format("run {}", id);
    const auto word   = with.value("outcome", std::string{});
    // What was taken goes back by the same parts, the last of which says that it waits for a word again.
    const bool back   = asked == "decide" ? word == name_of(Outcome::undecided) : with.value(asked == "bring" ? "undo" : "back", false);
    const bool taken  = asked == "decide" && (back || word == name_of(Outcome::taken));
    // That there was nothing is found, and nobody's to say.
    if (asked == "decide" && !taken && word != name_of(Outcome::dropped))
        return refused(called, std::format("is decided as `taken`, `dropped` or, taken back, `undecided`, and `{}` is none of them", word));
    const auto* does  = asked == "git" ? &verb("run.diff") : verb_of(asked == "decide" ? (taken ? "merge" : "drop") : asked);
    if (!does) return refused("the question", std::format("`{}` is not one of luban's", asked));
    if (from && id == *from && std::ranges::contains(kTaking, asked)) return refused(called, "cannot decide about its own changes: whoever asked for it does");
    // The parts of a taking put what they are given where it is said: that is for whoever has both in their hands. And all
    // that a run changed is decided about once it changes no more, so that what is let is what was read.
    const bool part = asked == "meet" || asked == "merge" || asked == "write" || taken;
    const bool is_so = asked == "decide" && files_.is_decided(id, word);
    if (from && (part || asked == "bring" || asked == "decide")) {
        if (!of->own && !desk_.sees(from, std::format("{}/{}", at::runs, id))) return refused(called, std::string{kNotThere});
        if (part && !(of->own && files_.in_its_hands(*from, id)))
            return refused(called, "is taken by luban, for whoever has not both sides in their own hands", std::format("luban take {}", id));
        if (const auto over = back ? files_.can_be_undone(id) : files_.can_be_decided(id); !over && !is_so) return std::unexpected(over.error());
    }
    if (is_so) return nothing();
    std::string line;
    {
        const std::scoped_lock held{board_.lock};
        line = line_of(*board_.table.find(id));
    }
    const auto deed = deed_of(asked, id, with, does, part);
    // What comes into what is in one's own hands is taken there, part by part, and the parts are what is judged.
    if (from && asked == "bring" && of->own && files_.in_its_hands(*from, id)) return Json{{"yourself", true}};
    if (asked == "move")
        if (const auto can = moving_.can_go(id); !can) return std::unexpected(can.error());
    bool goes_on = false;
    if (from && part) {
        const std::scoped_lock held{board_.lock};
        goes_on = board_.held[*from].taking.goes_on(asked, id);
    }
    if (!goes_on) {
        if (const auto yes = judge(does->name, deed.place, of->own, called, Wording{}.say(std::format("{} run {{}} ({{}})", said_as(*does)), {std::to_string(id), line}).say(in_which_way(asked, deed.way)), from); !yes)
            return std::unexpected(yes.error());
        if (from && part) {
            const std::scoped_lock held{board_.lock};
            board_.held[*from].taking.let(asked, id);
        }
    }
    if (asked == "bring") return bring(id, with, from, call.take_handles());
    if (asked == "git") return git(id, with, from, call, call.take_handles());
    if (asked == "changes" || asked == "texts" || asked == "meet" || asked == "merge" || asked == "write") return files_.about(asked, id, with, from, call.take_handles());
    if (asked == "decide") return files_.decide(id, with);
    if (asked == "show") {
        auto shown = show(id, of->own, with.value("doing", false));
        if (shown && with.value("last", false)) {
            if (of->own || may_come_to(std::format("{}/{}", at::runs, id), from)) {
                if (auto text = wrote_last(id); !text.empty()) (*shown)["wrote_last"] = std::move(text);
            } else if (shown->value("terminal", false)) {
                for (auto& note : to_json(Problems{{"what it wrote last", "is left out: it is for whoever may come to its terminal", std::format("luban attach {}", id)}}))
                    (*shown)["notes"].push_back(std::move(note));
            }
        }
        // Where a run finds its own places, for what it does there itself.
        if (const std::scoped_lock held{board_.lock}; shown && from) (*shown)["here"] = board_.table.find(*from)->elsewhere;
        return shown;
    }
    if (asked == "windows") {
        if (const std::scoped_lock held{board_.lock}; !std::ranges::contains(board_.table.find(id)->environment.devices, kVirtualWindows))
            return refused(called, "has no windows in memory", "windows = \"virtual\" in its environment");
        auto said = board_.ask_service("windows", "use", with, call.take_handles());
        if (said && with.value("do", std::string{}) == "programs") {
            const std::scoped_lock held{board_.lock};
            (*said)["active"] = board_.table.find(id)->active();
        }
        return said;
    }
    if (asked == "sleep" || asked == "wake" || asked == "renew") return carry(asked, id, with, is_beneath(board_, id, from));
    if (asked == "move") return moving_.go(id, with.value("node", std::string{}), call.take_handles());
    if (asked == "pause") return pause(id, true);
    if (asked == "resume") return pause(id, false);
    if (asked == "stop") return stop(id, grace);
    if (asked == "wait") {
        std::unique_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        const bool started = with.value("until", std::string{}) == "started";
        if (!r->active()) return to_json(*r);
        auto& whose = board_.held[id];
        // Of one that another manager saw begin nothing more is said.
        if (started && r->state != State::preparing && (whose.running || !whose.begun)) {
            const auto is = to_json(*r);
            held.unlock();
            static_cast<void>(make_lasting(board_.home.record(id)));
            return is;
        }
        (started ? whose.starting : whose.waiting).push_back(call);
        later = true;
        return nothing();
    }
    return refused("the question", std::format("`{}` is not one of luban's", asked));
}

// Each question on a thread of its own: some wait for programs to end.
void Manager::attend(xbus::Call call, std::string_view verb, From from) {
    // Each question is a thread of this program's until it is answered, and one to a person may wait for long.
    constexpr std::size_t kOfARun = 256;
    std::shared_ptr<std::atomic<std::size_t>> questions;
    if (from) {
        const std::scoped_lock held{board_.lock};
        if (const auto it = board_.held.find(*from); it != board_.held.end()) questions = it->second.questions;
    }
    if (questions && *questions >= kOfARun) return answer_call(call, refused(std::format("run {}", *from), std::format("waits for {} answers, which is the most", kOfARun)));
    if (questions) ++*questions;
    ++attending_;
    asked_ = Clock::now().time_since_epoch().count();
    std::thread([this, questions, call = std::move(call), verb = std::string{verb}, from]() mutable {
        bool    later = false;
        Handles out;
        const auto said = answered(call.body(), [&](const Json& with) { return answer(verb, with, from, call, later, out); });
        if (!later) answer_call(call, said, std::move(out));
        asked_ = Clock::now().time_since_epoch().count();
        if (questions) --*questions;
        --attending_;
    }).detach();
}

void Manager::offer(const std::string& prefix, From from) {
    // Beside what has a verb: what luban's own programs ask of the run they are in, and those outside of all of them.
    static constexpr std::string_view everybody[] = {"decide", "together", "git", "started", "not-started", "hello", "datagram"};
    constexpr std::string_view persons[]   = {"move-in", "move-was", "begin", "take", "try", "hold", "over", "left", "refused", "look", "files", "open", "attend",
                                              "sees", "comes", "judge", "system", "attended", "told", "happened", "lend"};
    const auto of = [&] {
        const std::scoped_lock held{offering_};
        auto& there = offered_[from];
        if (!there) there = std::make_shared<Names>();
        return there;
    }();
    const std::scoped_lock held{of->lock};
    // One that is over has no way any more: its names are withdrawn, or are about to be.
    if (from) {
        const std::scoped_lock table{board_.lock};
        const auto* record = board_.table.find(*from);
        if (!record || !record->active()) {
            const std::scoped_lock table_of_names{offering_};
            if (const auto it = offered_.find(from); it != offered_.end() && it->second == of) offered_.erase(it);
            return;
        }
    }
    auto& names = of->all;
    names.clear();
    // What asks by a name that is not there finds no luban, and cannot say so to anybody.
    const auto said_not = [&](const std::string& name, const auto& offered) {
        if (!offered) luban::journal::append(board_.home.journal(), {.kind = luban::journal::Kind::Ops, .ts = {}, .fields = {{"what", "a name is not offered"}, {"name", name}, {"why", offered.error().message}}});
    };
    const auto put = [&](std::string name, xbus::CallHandler answers) {
        said_not(name, board_.node->offer(name, {}, std::move(answers)));
        names.push_back(std::move(name));
    };
    // Of a run it is all at once: many runs with a name for each question of each would be tens of thousands on the bus.
    if (from) {
        // By the name a program knows that knows nothing of luban (docs/93-desktop-pick.md).
        put(std::format("run/{}/desktop/pick", *from), [this, from](xbus::Call c) { attend(std::move(c), "pick", from); });
        put(prefix + "**", [this, from](xbus::Call c) {
            const auto asked = c.path().substr(c.path().rfind('/') + 1);
            if (const auto* one = ask_of(asked); one && !one->persons) return attend(std::move(c), one->asked, from);
            for (const auto one : everybody)
                if (one == asked) return attend(std::move(c), one, from);
            c.fail(openbus::ErrorCode::not_found, std::format("luban answers no `{}` here", asked));
        });
        return;
    }
    const auto add = [&](std::string_view asked) {
        const auto name = prefix + std::string{asked};
        // What it is and does is told on the bus with it.
        xbus::OfferOptions options;
        if (const auto* does = verb_of(asked)) options.verb = does->name, options.effect = openas::name(does->effect);
        said_not(name, board_.node->offer(name, std::move(options), [this, asked, from](xbus::Call c) { attend(std::move(c), asked, from); }));
        names.push_back(name);
    };
    for (const auto& ask : asks()) add(ask.asked);
    for (const auto asked : everybody)
        if (asked != "hello") add(asked);
    for (const auto asked : persons) add(asked);
    for (const auto asked : Subjects::asked())
        if (!ask_of(asked)) add(asked);
    add("hello");    // last: who hears this may ask for the rest
}

void Manager::withdraw(From of) {
    std::shared_ptr<Names> gone;
    {
        const std::scoped_lock held{offering_};
        if (const auto it = offered_.find(of); it != offered_.end()) gone = std::move(it->second), offered_.erase(it);
    }
    if (!gone) return;
    const std::scoped_lock held{gone->lock};    // while they are offered they are not withdrawn: whoever offers them sees that it is over, or this comes after
    for (const auto& name : gone->all | std::views::reverse) board_.node->withdraw(name);
}

std::expected<void, std::string> Manager::run(Over& over) {
    auto node = xbus::Node::connect({.name = "luban-runs", .router = name_in(board_.home.bus()), .patient = true, .welcomed = [this] { ++met_; }});
    if (!node) return std::unexpected(node.error());
    board_.node = std::move(*node);
    if (have_service(*board_.node, "bus", 10s)) open_doors();
    {
        // Those that ended long ago are not told of any more, unless something of them waits for a decision, or another node for a word.
        const std::scoped_lock held{board_.lock};
        for (const auto& [id, record] : board_.table.all())
            // Another manager did not come to it.
            if (const auto already = record.decided_already()) becomes(id, *already);
            else if (record.uncounted && record.waits()) later([this, id] { look_at_its_changes(id); });
        std::vector<RunId> ended;
        for (const auto& [id, record] : board_.table.all())
            if (!record.active() && !record.undecided() && !record.undo && !record.going && record.owed.empty()) ended.push_back(id);
        for (std::size_t i = 0; i + kEnded < ended.size(); ++i) board_.table.forget(ended[i]);
    }
    offer("runs/", std::nullopt);
    // The supervisors of what runs tell each manager what they hold.
    board_.node->publish(std::string{kAnother}, "{}");
    rulings_.begins([this](RunId id) {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        return r && r->active();
    });
    Clock::time_point swept {}, settled {};
    do {
        open_doors();
        look();
        watch_the_room();
        look_by_the_rules();
        for (const auto& one : authority_.lapsed()) over_is(one, "as the time it was let for has passed");
        if (const auto now = Clock::now(); now >= swept) {
            swept = now + 1min;
            later([this] { files_.tidy(); authority_.settle(); });
        }
        if (const auto now = Clock::now(); now >= settled) settled = now + 20s, later([this] { unsettled_ = moving_.look(); });
    } while (!over.within(kTick) && !idle());
    // What is asked from now on is asked of the next one. What was asked before the names went is answered, but for what
    // takes longer than whoever ends this one waits.
    std::vector<From> all;
    {
        const std::scoped_lock held{offering_};
        all.append_range(offered_ | std::views::keys);
    }
    for (const auto of : all) withdraw(of);
    std::this_thread::sleep_for(50ms);
    for (const auto until = Clock::now() + kGoing; attending_ > 0 && Clock::now() < until;) std::this_thread::sleep_for(5ms);
    board_.node->close();
    authority_.settle();
    return {};
}

}  // namespace

std::expected<void, std::string> manage(const Home& home, Over& over) {
    auto table = Table::open(home);
    if (!table) return std::unexpected(table.error());
    auto& manager = *new Manager(home, std::move(*table));    // of threads that go with the program
    return manager.run(over);
}

}  // namespace luban
