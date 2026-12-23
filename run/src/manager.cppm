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
import luban.run.record;
import luban.run.table;
import luban.run.use;
import luban.journal;
import luban.subos.core;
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

Answer nothing() { return Json::object(); }

class Manager {
public:
    Manager(Home home, Table table)
        : home_(std::move(home)), table_(std::move(table)),
          router_({.root = xbus::host_root(), .listen = {name_in(home_.manager())}, .log = {},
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
        std::vector<xbus::Call>    waiting;      // whoever wants to be told of its end
    };
    using From = std::optional<RunId>;    // the run that asks; nothing: the person

    void offer(const std::string& prefix, From from);
    void attend(xbus::Call call, std::string_view verb, From from);
    Answer answer(std::string_view verb, const Json& with, From from, xbus::Call& call, bool& later);

    Answer begin(const Json& with, From from);
    Answer start(const Json& with, From from, Handles streams);
    Answer hold(const Json& with, Handles brought);
    Answer list(bool all, From from);
    Answer show(RunId id);
    Answer pause(RunId id, bool pause);
    Answer stop(RunId id, std::chrono::milliseconds grace);

    std::expected<Record, Problems> admit(const Request& request, From from);
    std::expected<RunId, Problems>  meant(const Json& with, From from) const;
    std::expected<void, std::string> act(RunId id, std::string_view what);
    Json use_of(RunId id);

    void open_door(RunId id);
    void look();
    void settle(RunId id);
    void change(RunId id, const std::function<void(Record&)>& what);
    void finish(RunId id, const Ending& ending);
    void note(luban::journal::Kind kind, std::string_view what, const Record& record, Json more = Json::object());
    bool idle();

    Home         home_;
    mutable std::mutex lock_;    // of the table and what is held; not held while a run is acted on
    Table        table_;
    std::map<RunId, Held> held_;
    xbus::Router router_;
    std::shared_ptr<xbus::Node> node_;
    std::atomic<bool> over_ { false };
    std::atomic<int>  attending_ { 0 };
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

void Manager::note(luban::journal::Kind kind, std::string_view what, const Record& r, Json more) {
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
    const auto told = body_of(to_json(r));
    if (const auto it = held_.find(id); it != held_.end()) {
        for (auto& call : it->second.waiting) {
            call.reply(told);
            call.end();
        }
        held_.erase(it);
    }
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

// One whose guard does not answer: what is left of it is told by its unit, by the unit's reference, and by what
// its guard wrote down. What cannot be told is said to be so.
void Manager::settle(RunId id) {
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
    if (const auto it = held_.find(id); it != held_.end() && it->second.guarded) return;    // it spoke meanwhile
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
    const std::scoped_lock held{lock_};
    const Record* parent = from ? table_.find(*from) : nullptr;
    if (from && (!parent || parent->state == State::stopping || !parent->active()))
        return refused(std::format("run {}", *from), "is ending, and starts nothing new");
    auto choice = choose(home_, request, parent);
    if (!choice) return std::unexpected(std::move(choice.error()));
    if (choice->agent) {
        // One that has a name does one thing at a time.
        for (const auto& r : table_.all() | std::views::values) {
            const auto who = openas::parse(r.actor);
            if (r.active() && who && who->kind == openas::Kind::agent && who->name == *choice->agent)
                return refused(std::format("agent {}", *choice->agent), std::format("is at work already, in run {}", r.id));
        }
    }
    const auto id = table_.next();
    choice->record.actor = actor_of(*choice, id, request, parent);
    choice->record.asked = now();
    const auto added = table_.add(std::move(choice->record));
    if (!added) return refused("the table of runs", added.error());
    held_[id];
    const auto record = *table_.find(id);
    note(luban::journal::Kind::Lifecycle, "asked", record, {{"program", record.arguments}, {"in", record.environment.name}});
    return record;
}

Answer Manager::begin(const Json& with, From from) {
    const auto request = read_request(with);
    if (!request) return refused("the question", request.error());
    const auto record = admit(*request, from);
    if (!record) return std::unexpected(record.error());
    open_door(record->id);
    return to_json(*record);
}

// A run whose guard is started here: one asked for in another run, or one that goes on without a terminal.
Answer Manager::start(const Json& with, From from, Handles streams) {
    auto run = begin(with, from);
    if (!run) return run;
    const auto id = run->at("run").get<RunId>();
    {
        const std::scoped_lock held{lock_};
        held_[id].variables = with.value("variables", std::vector<std::string>{});
    }
    const auto command = this_program({"__guard", std::to_string(id)});
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.cwd     = home_.root;
    how.in = how.out = how.err = os::process::stdio::null;
    std::vector<os::channel::stream> given;
    for (const auto& s : streams) given.push_back(os::channel::stream::view(static_cast<std::uintptr_t>(s.value())));
    const os::channel::stream** const slots[] = {&how.in_stream, &how.out_stream, &how.err_stream};
    for (std::size_t i = 0; i < given.size() && i < std::size(slots); ++i) *slots[i] = &given[i];
    how.own_unit = true;
    auto started = os::process::process::spawn(how);
    if (!started) {
        const std::scoped_lock held{lock_};
        finish(id, {How::refused, 0, {{"its guard", std::format("cannot be started: {}", started.error().message()), {}}}});
        return refused("its guard", std::format("cannot be started: {}", started.error().message()));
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
    });
    auto& h   = held_[*id];
    h.guarded = true;
    if (unit) h.unit = std::move(unit);
    if (first) note(luban::journal::Kind::Lifecycle, "started", *table_.find(*id));
    return Json{{"state", name_of(table_.find(*id)->state)}};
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
    std::set<RunId> still;
    {
        const std::scoped_lock held{lock_};
        if (!table_.find(id)->active()) return nothing();
        for (const auto one : table_.family(id)) {
            const auto* r = table_.find(one);
            if (!r->active()) continue;
            if (r->state == State::paused) still.insert(one);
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
    for (const auto one : left())
        if (const auto done = act(one, "end"); !done) wrong.push_back({std::format("run {}", one), done.error(), {}});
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
    for (const auto one : left())
        if (std::ranges::none_of(wrong, [&](const auto& p) { return p.where == std::format("run {}", one); }))
            wrong.push_back({std::format("run {}", one), "still has a program, or cannot be told to have none", {}});
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return nothing();
}

Answer Manager::answer(std::string_view verb, const Json& with, From from, xbus::Call& call, bool& later) {
    if (verb == "hello") return Json{{"protocol", kProtocol}};
    if (verb == "leave") {
        over_ = true;
        return nothing();
    }
    if (verb == "begin") return begin(with, from);
    if (verb == "start") return start(with, from, call.take_handles());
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
    if (verb == "over") {
        // Its guard has written the end down, and says whether something of it goes on.
        {
            const std::scoped_lock held{lock_};
            if (const auto it = held_.find(*id); it != held_.end()) it->second.guarded = false;
        }
        settle(*id);
        const std::scoped_lock held{lock_};
        return Json{{"state", name_of(table_.find(*id)->state)}};
    }
    if (verb == "show") return show(*id);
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
        const auto with = Json::parse(call.body().empty() ? "{}" : call.body(), nullptr, false);
        bool later = false;
        const Answer said = with.is_object() ? answer(verb, with, from, call, later) : refused("the question", "does not read");
        if (!later) {
            call.reply(body_of(said));
            call.end();
        }
        asked_ = Clock::now().time_since_epoch().count();
        --attending_;
    }).detach();
}

void Manager::offer(const std::string& prefix, From from) {
    constexpr std::string_view everybody[] = {"hello", "start", "list", "show", "pause", "resume", "stop", "wait"};
    constexpr std::string_view persons[]   = {"leave", "begin", "take", "try", "hold", "over"};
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
    offer("runs/", std::nullopt);
    // For whoever looks for this program: a person, a test.
    kal_program_info self {};
    self.self_size = sizeof self;
    if (kal_process me {}; kal_process_self(&me) == kal_ok && kal_process_info(me, kal::process::info::id, &self) == kal_ok)
        static_cast<void>(write_file(home_.manager() / "program", std::to_string(self.id)));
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
