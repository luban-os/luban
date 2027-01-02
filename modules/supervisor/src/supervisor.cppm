// luban.supervisor: the program that starts a run's program and waits for it. It is in no unit of the run's, so
// that pausing or ending the run leaves it running; and when it ends, the run goes on. What it holds it tells
// the manager, and tells again to each manager that comes after. How the program ended it writes down before it
// tells anybody, so that this is known without a manager.
export module luban.supervisor;

import std;
export import luban.ipc.client;
export import luban.home;
export import luban.run.record;

export namespace luban {

// The manager as a supervisor has it: each that comes after is noticed, and the services are started again where they
// have gone.
class Post {
public:
    static std::expected<Post, Problems> open(const Home& home);
    ~Post();
    Post(Post&&) noexcept;
    Post& operator=(Post&&) noexcept;

    Outside& manager();
    // `again` is called, on a thread of this object's, for each manager that answers after the present one;
    // the one before it is not called any more when this returns.
    void on_another(std::function<void()> again);
    // For as long as that file is there: no manager would know a run whose record is gone, and none is started for it.
    void while_there(std::filesystem::path record);

private:
    struct State;
    explicit Post(std::unique_ptr<State> state);
    std::unique_ptr<State> state_;
};

// Starts the program of `record` and waits for it to end; the status for whoever waits for this program.
// `variables`: all the program has, but for the name of its run's directory, which is added. `voice`: how whoever started it is told
// something; where it does not say so, in a line on standard error.
struct Follows {    // from what was said: a command, and what for
    std::string              why;
    std::vector<std::string> words;
};
struct Voice {
    std::function<void(std::string_view what, const Problems& why)>             why;       // nothing was started
    std::function<void(std::string_view what, const std::vector<Follows>& next)> of_it;    // what became of the run
};
int supervise(const Home& home, Post& post, const Record& record, std::vector<std::string> variables, const Voice& voice = {});

}  // namespace luban

module :private;

import luban.ipc.protocol;
import luban.machine;
import luban.provision.places;
import luban.home.devices;
import luban.home.programs;
import luban.provision.devices;
import luban.provision.proxy;
import luban.run.reports;
import luban.run.table;
import luban.environment.contents;
import luban.environment.launch;
import luban.run.usage;
import luban.provision.variables;
import luban.tradeoff;
import luban.subos.core;
import luban.xbus.handover;
import luban.xbus.node;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;
import mcpplibs.os.fs;
import openkal.types;
import openkal.process;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

constexpr auto kGrace   = 5s;       // from the request to end this program to ending the run
constexpr auto kMoment  = 300ms;    // what a program's own children take to end once it has
constexpr auto kPatient = 10s;      // before whoever waits is told what for
constexpr auto kLooked  = 10min;    // what changed is found out later where that takes longer
constexpr std::uint64_t kMuch = 512u << 20;    // bytes nobody copies unnoticed

}  // namespace

// ── the manager, kept ────────────────────────────────────────────────

struct Post::State {
    Home                    home;
    std::optional<Outside>  manager;
    std::mutex              lock;
    std::condition_variable changed;
    int                     welcomes { 0 }, known { 0 };
    std::function<void()>   again;
    std::filesystem::path   record;
    bool                    telling { false };    // `again` is being called
    bool                    over { false };
    std::thread             keeping;

    void welcomed() {
        const std::scoped_lock held{lock};
        ++welcomes;
        changed.notify_all();
    }
    void keep() {
        bool away = false;
        std::unique_lock held{lock};
        while (!over) {
            changed.wait_for(held, 1s, [&] { return over || (again && welcomes != known); });
            if (over) return;
            if (again && welcomes != known) {
                known   = welcomes;
                telling = true;
                const auto tells = again;
                held.unlock();
                tells();
                held.lock();
                telling = false;
                changed.notify_all();
                continue;
            }
            const auto file = record;
            held.unlock();
            // Gone for two looks in a row: nobody else may be there to start the next one.
            const bool      gone = !manager->node()->connected();
            std::error_code none;
            if (gone && std::exchange(away, true) && (file.empty() || std::filesystem::exists(file, none))) static_cast<void>(start_services(home));
            away = gone;
            held.lock();
        }
    }
};

Post::Post(std::unique_ptr<State> state) : state_(std::move(state)) {}
Post::Post(Post&&) noexcept            = default;
Post& Post::operator=(Post&&) noexcept = default;
Post::~Post() {
    if (!state_) return;
    {
        const std::scoped_lock held{state_->lock};
        state_->over = true;
        state_->changed.notify_all();
    }
    if (state_->keeping.joinable()) state_->keeping.join();
    if (state_->manager) state_->manager->node()->close();    // before what it calls goes
}

std::expected<Post, Problems> Post::open(const Home& home) {
    auto state  = std::make_unique<State>();
    state->home = home;
    auto met    = Outside::manager(home, {.name = "luban-supervisor", .welcomed = [s = state.get()] { s->welcomed(); }});
    if (!met) return std::unexpected(std::move(met.error()));
    state->manager.emplace(std::move(*met));
    state->manager->node()->subscribe(std::string{kAnother}, [s = state.get()](const xbus::Message&) { s->welcomed(); });
    {
        const std::scoped_lock held{state->lock};
        state->known = state->welcomes;
    }
    state->keeping = std::thread([s = state.get()] { s->keep(); });
    return Post{std::move(state)};
}

Outside& Post::manager() { return *state_->manager; }

void Post::on_another(std::function<void()> again) {
    std::unique_lock held{state_->lock};
    state_->again = nullptr;    // however often a manager is met meanwhile, it is called no more
    state_->changed.wait(held, [&] { return !state_->telling; });
    state_->again = std::move(again);
    state_->changed.notify_all();
}

void Post::while_there(std::filesystem::path record) {
    const std::scoped_lock held{state_->lock};
    state_->record = std::move(record);
}

namespace {

// A problem that keeps nothing from going on, in a line.
void note(const subos::Problem& p) { std::println(std::cerr, "luban: {} {}{}", p.where, p.what, p.help.empty() ? "" : std::format("; {}", p.help)); }

// Why the system did not start the file, once it has said that it is no program of its own.
subos::Problem what_it_is(const std::string& path, const Home& home) {
    const auto kind = kind_of(path);
    if (!kind) return {path, "is not a program this system starts, and cannot be read", {}};
    const auto& k = *kind;
    switch (k.form) {
        case Form::native:
            return {path, std::format("is {}, which this system does not start", name_of(k)), what_would(k, home)};
        case Form::image:
            return {path, std::format("is {}, and none in it is for this processor", name_of(k)), {}};
        case Form::script:
            return {path, std::format("is {}, which this system does not start", name_of(k)), std::format("luban run {} {}", k.interpreter, path)};
        case Form::text:
            return {path, "is " + name_of(k), std::format("begin it with a line that does, such as #!/bin/sh, or name it: luban run <what reads it> {}", path)};
        case Form::unknown: break;
    }
    return {path, "is " + name_of(k), {}};
}

struct Refusal {
    int      status { kFailed };
    Problems why;
};

using Started = std::expected<subos::Unit, Refusal>;

bool only_named(const Record& r) { return r.environment.finds == subos::Finds::given; }

// The directory of the environment's tools before those the person's programs are looked for in, and after them one
// `luban` is in, where only what is named is there: its programs ask for runs by that name.
std::vector<std::string> with_tools(std::vector<std::string> variables, const std::string& tools, bool only_named) {
    std::vector<std::filesystem::path> all, last;
    if (!tools.empty()) all.emplace_back(tools);
    if (const auto loader = os::env::loader(); only_named && loader && os::env::find_executable("luban", loader->parent_path().string())) last.push_back(loader->parent_path());
    if (all.empty() && last.empty()) return variables;
    const auto path = path_among(variables);
    if (path) all.append_range(os::env::split_list(variables[*path].substr(5)));
    all.append_range(last);
    const auto value = os::env::join_list(all);
    if (path) variables[*path].replace(5, std::string::npos, value);
    else variables.push_back("PATH=" + value);
    return variables;
}

// A run for another kernel has `machine` made for it, whose unit is that of the program that runs it.
Started start(const Home& home, Outside& manager, const Record& record, const Places& places, std::vector<std::string> variables, Problems& notes,
              std::map<std::string, std::string>& elsewhere, std::shared_ptr<Machine>& machine) {
    const auto with_the_cache = [&](std::vector<std::string> told_of) {
        const auto cache = loaders_cache(home.person_home);
        if (const auto at = name_in(record.environment, cache); std::ranges::contains(record.environment.places, at, &subos::Place::at))
            told_of.push_back(std::format("{}={}", kLoadersCache, at));
        return told_of;
    };
    // What was kept back is said.
    const auto tell = [&](std::vector<std::string> all) {
        const auto before = notes.size();
        auto       out    = told(home, record, std::move(all), notes);
        if (notes.size() > before) note(notes.back());
        return out;
    };
    if (record.environment.kernel != subos::Kernel::outer) {
        auto made = Machine::start(home, manager, record, places, with_the_cache(tell(with_tools(std::move(variables), record.tools, only_named(record)))), notes);
        if (!made) return std::unexpected(Refusal{kFailed, std::move(made.error())});
        machine = std::move(*made);
        for (const auto& p : record.environment.places) {
            const auto where = in_a_machine(p.at);
            if (where == p.at || p.from.starts_with("luban:")) continue;
            elsewhere.emplace(p.at, where);
            if (std::ranges::contains(record.branches, p.at, &Branch::at)) std::println(std::cerr, "luban: run {} works on {} at {}: a Linux has no drives", record.id, p.at, where);
        }
        return machine->unit();
    }
    auto opened = open_in(record.environment, places, notes);
    if (!opened) return std::unexpected(Refusal{kFailed, std::move(opened.error())});
    if (opened->running.plan().boundary < record.boundary)
        return std::unexpected(Refusal{kFailed, {{"isolation", "is less here than the run was let to begin with", "ask for the run again"}}});
    for (const auto& at : opened->elsewhere) {
        if (std::ranges::contains(record.branches, at, &Branch::at))
            std::println(std::cerr, "luban: run {} works on {} at {}: this system shows a directory at no other name than its own", record.id, at, places.where(at));
        notes.push_back({at, std::format("is at {} for the run", places.where(at)), {}});
        elsewhere.emplace(at, places.where(at));
    }
    const auto started = started_through(record.through, record.path, record.arguments);
    subos::Program program {.path = started.path, .arguments = started.arguments, .variables = with_tools(std::move(variables), record.tools, only_named(record)), .work = record.work};
    if (only_named(record)) {
        // The luban there is the first program, and starts the run's.
        program.arguments = command_of(Part::init, first_words(record));
        const auto files = files_of(Part::init);
        for (auto& word : program.arguments | std::views::take(command_of(Part::init).size()))
            if (std::ranges::contains(files, word)) word = name_in(record.environment, word);
        program.path      = program.arguments.front();
        program.variables = with_the_cache(tell(std::move(program.variables)));
        if (!opened->running.plan().view)
            program.variables = without_others(as_it_lies(std::move(program.variables), [&](std::string_view at) { return places.where(at); }), record.environment.devices);
    }
    auto unit = opened->running.start(program);
    if (unit) return std::move(*unit);
    const auto& failure = unit.error();
    if (only_named(record) && (failure.cause == subos::Cause::not_found || failure.cause == subos::Cause::not_program))
        return std::unexpected(Refusal{kFailed, {{program.path, "loads luban, and does not start where only what the environment names is there: it needs files beside it",
                                                  "luban as it is released has a loader that is one file"}}});
    switch (failure.cause) {
        case subos::Cause::not_program: return std::unexpected(Refusal{kNotStarted, {what_it_is(started.path, home)}});
        case subos::Cause::not_found: return std::unexpected(Refusal{kNotFound, {{started.path, failure.what, {}}}});
        case subos::Cause::permission: return std::unexpected(Refusal{kNotStarted, {{record.path, failure.what, {}}}});
        default: return std::unexpected(Refusal{kFailed, {{record.path, failure.what, {}}}});
    }
}

// What a run changed is looked at when its program has ended. That takes its time in a large project, and what a program left there
// may hold it up; whoever then asks for the run to end waits for it no longer, and it is found out later, by the manager.
class Look {
public:
    // The answer; nothing where nobody waits for it any more. Asked for on a thread that is left where it is then.
    static std::optional<Answer> at(const std::shared_ptr<Look>& self, const Outside& manager, const Json& which) {
        const auto* interrupted = static_cast<const volatile unsigned*>(kal_process_stop_requested());
        const auto  before      = *interrupted;
        std::thread([self, manager = Outside{manager}, which]() mutable {
            auto said = manager.ask("changes", which, {}, nullptr, kLong);
            const std::scoped_lock held{self->lock_};
            self->said_ = std::move(said);
            self->changed_.notify_all();
        }).detach();
        std::unique_lock held{self->lock_};
        self->begun_ = true;
        const auto from = std::chrono::steady_clock::now();
        const auto took = [&] { return std::chrono::steady_clock::now() - from; };
        for (bool told = false; !self->said_ && !self->enough_ && *interrupted == before && took() < kLooked; self->changed_.wait_for(held, 50ms))
            if (!told && took() > kPatient) {
                told = true;
                std::println(std::cerr, "luban: run {} has ended, and what it changed is looked at still: Ctrl-C does not wait for that", which.at("run").get<RunId>());
            }
        return std::move(self->said_);
    }
    // Said to one that has begun: before that it is the program that is asked to end.
    void enough() {
        const std::scoped_lock held{lock_};
        enough_ = begun_;
        changed_.notify_all();
    }

private:
    std::mutex              lock_;
    std::condition_variable changed_;
    bool                    begun_ { false }, enough_ { false };
    std::optional<Answer>   said_;
};

// What is asked of the run by the bus, from the first moment on: a large project is prepared for a while, and a run nobody
// answers for is taken for lost. That it is to end is noted until it has a program, and it starts none then; what it uses
// nobody can say yet; everything else waits.
class Asked {
public:
    using Serve = std::function<void(xbus::Call)>;

    void take(xbus::Call call) {
        const auto json = read_json(call.body());
        const auto what = json.is_object() ? json.value("do", std::string{}) : std::string{};
        std::unique_lock held{lock_};
        if (serve_) {
            const auto serve = serve_;
            held.unlock();
            return serve(std::move(call));
        }
        const bool end = what == "ask" || what == "end";
        if (!end && what != "use" && !never_) return waiting_.push_back(std::move(call));
        to_end_ = to_end_ || end;
        held.unlock();
        answer_call(call, end ? Answer{nothing()} : Answer{refused("the run", "has not started")});
    }
    bool to_end() const {
        const std::scoped_lock held{lock_};
        return to_end_;
    }
    // It has a program, and `serve` answers for it.
    void started(Serve serve) {
        std::vector<xbus::Call> waited;
        {
            const std::scoped_lock held{lock_};
            serve_ = serve;
            waited = std::exchange(waiting_, {});
        }
        for (auto& call : waited) serve(std::move(call));
    }
    // It will have none.
    void never() {
        std::vector<xbus::Call> waited;
        {
            const std::scoped_lock held{lock_};
            never_ = true;
            waited = std::exchange(waiting_, {});
        }
        for (auto& call : waited) answer_call(call, refused("the run", "has not started"));
    }

private:
    mutable std::mutex      lock_;
    Serve                   serve_;
    std::vector<xbus::Call> waiting_;
    bool                    to_end_ { false }, never_ { false };
};

// Whether a run is over with its program. Once that has ended nobody says any more that it goes on without it.
class Stays {
public:
    bool without() {    // whether that can be said still
        const std::scoped_lock held{lock_};
        without_ = !ended_;
        return without_;
    }
    bool ended() {      // whether it was said before
        const std::scoped_lock held{lock_};
        ended_ = true;
        return without_;
    }

private:
    std::mutex lock_;
    bool       without_ { false }, ended_ { false };
};

Ending ending_of(const subos::Exit& exit) {
    using How_ = subos::Exit::How;
    const auto how = exit.how == How_::returned ? How::returned : exit.how == How_::memory ? How::memory : exit.how == How_::time ? How::time : How::terminated;
    return {how, exit.status, {}};
}

}  // namespace

int supervise(const Home& home, Post& post, const Record& record, std::vector<std::string> variables, const Voice& voice) {
    const auto not_begun = [&](std::string_view what, const Problems& why) { voice.why ? voice.why(what, why) : say(std::string{what}, why); };
    const auto of_it     = [&](std::string_view what, const std::vector<Follows>& next) {
        if (voice.of_it) return voice.of_it(what, next);
        std::println(std::cerr, "luban: {}: {}", what,
                     next | std::views::transform([](const Follows& f) { return f.words | std::views::join_with(' ') | std::ranges::to<std::string>(); }) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
    };
    const auto number = std::to_string(record.id);
    auto& manager = post.manager();
    post.while_there(home.record(record.id));
    const Json which {{"run", record.id}, {"term", record.term}};
    // What it is told last, whatever became of it: written down first.
    Json found = which;
    const auto over = [&](const Ended& ended) {
        if (const auto written = write_ending(home, record.id, ended); !written)
            say(std::format("how run {} ended could not be written down", record.id), {{"", written.error(), {}}});
        static_cast<void>(manager.ask("over", found));
        return status_of(ended.ending);
    };

    // Taken over before anything starts, so that a request that comes now is not missed.
    const auto asked = os::interrupt::token();
    const auto by_the_bus = std::make_shared<Asked>();
    static_cast<void>(manager.node()->offer(supervisor_of(record.id, record.term), {}, [by_the_bus](xbus::Call call) { by_the_bus->take(std::move(call)); }));
    const auto refuse = [&](int status, const Problems& why) {
        not_begun("nothing was started", why);
        by_the_bus->never();
        return over({{How::refused, status, why}, now(), false, record.term});
    };
    // Where the desktop is that its devices are of, which a machine has before its program starts. What a run says of it is no person's word.
    std::vector<std::string> desktop;
    if (!record.environment.devices.empty() && !record.parent && !record.beside)
        std::ranges::copy_if(variables, std::back_inserter(desktop), [](const std::string& v) { return std::ranges::contains(kDesktop, v.substr(0, v.find('=', 1))); });
    if (const auto may = manager.ask("try", Json{{"run", record.id}, {"term", record.term}, {"desktop", desktop}}); !may) return refuse(kFailed, may.error());
    std::erase_if(variables, [](const std::string& v) { return std::ranges::contains(std::initializer_list<std::string_view>{kOutside, xbus::kHandoverVariable, kKeepsReports}, std::string_view{v}.substr(0, v.find('='))); });
    const auto proxies = record.proxy.empty() ? proxies_of(variables) : Proxies{record.proxy, record.proxy, record.proxy, {}};
    const auto door = door_of(record.environment);
    const auto at_the_door = door.empty() ? plain(home.door(record.id).string()) : door;
    variables.push_back(std::format("{}={}", kOutside, door.empty() ? home.door(record.id).string() : door));
    // Where a program of it that does not return leaves word of how it ended: a run that is held to what it is given has a place for that.
    std::error_code without;
    std::filesystem::create_directories(home.reports(record.id), without);
    if (const auto place = door.empty() ? plain(home.reports(record.id).string()) : reports_of(record.environment); !place.empty() && !without)
        variables.push_back(std::format("{}={}", kKeepsReports, place));
    // What the one before it left for it (openbus 13.3).
    if (!record.saved.empty()) variables.push_back(std::format("{}={}/{}", xbus::kHandoverVariable, at_the_door, record.saved));
    // What the system prefers; whoever starts it has the last word.
    if (std::ranges::none_of(variables, [](const std::string& v) { return v.starts_with(kResources) && v.size() > kResources.size() && v[kResources.size()] == '='; }))
        if (const auto may_spend = Chosen{home}.resources(); !may_spend.empty()) variables.push_back(std::format("{}={}", kResources, may_spend));
    // Said before it is waited for: a directory nothing is known of yet is copied as a whole, once.
    if (!record.branches.empty())
        if (const auto much = manager.ask("look", which, {}, nullptr, kLong); much)
            for (const auto& one : *much)
                if (!one.value("known", true) && one.value("bytes", std::uint64_t{0}) > kMuch)
                    std::println(std::cerr, "luban: {} is recorded for the first time: {} files, {:.1f} GB", one.value("at", std::string{}),
                                 one.value("files", std::uint64_t{0}), static_cast<double>(one.value("bytes", std::uint64_t{0})) / 1e9);
    // Such a variable leads git past the branch, to the repository it names.
    if (!record.branches.empty())
        for (const std::string_view name : {"GIT_DIR", "GIT_WORK_TREE", "GIT_COMMON_DIR", "GIT_INDEX_FILE", "GIT_OBJECT_DIRECTORY"})
            if (std::ranges::any_of(variables, [&](const std::string& v) { return v.size() > name.size() + 1 && v.starts_with(name) && v[name.size()] == '='; }))
                return refuse(kFailed, {{std::string{name}, "is set, and leads git to that place from any directory: the branch would not keep it apart", std::format("unset {}", name)}});
    // What was settled otherwise than whoever asked may expect.
    std::ranges::for_each(record.notes, note);
    // Windows are given to whatever a run is held to; the luban in one that has only what is named gives them itself.
    for (const auto* one : only_named(record) ? std::vector<const Device*>{} : by_provider(record.environment.devices)) {
        if (!one->name.starts_with(kWindows)) continue;
        const auto at = hear_device(one->name, [node = manager.node(), id = record.id, name = one->name](Handle connection) -> std::expected<void, std::string> {
            Handles with;
            with.push_back(std::move(connection));
            auto       said   = node->call_with("runs/device", Json{{"run", id}, {"device", name}}.dump(), std::move(with), 30s);
            const auto answer = said ? joined(*said, nullptr) : Answer{refused("the manager", said.error().message)};
            return answer ? std::expected<void, std::string>{} : std::unexpected(text_of(answer.error()));
        }, plain(home.run(record.id).string()));
        if (!at) return refuse(kFailed, {{"windows", at.error(), {}}});
        variables.push_back(std::format("{}={}", one->variable, *at));
    }
    const auto places = places_of(home, manager, record);
    if (asked.stop_requested() || by_the_bus->to_end()) return refuse(kFailed, {{std::format("run {}", record.id), "was asked to end before it had started", {}}});
    if (!places) return refuse(kFailed, places.error());
    // Which files are not there as they are elsewhere: the first of them, where there are many.
    constexpr std::size_t kSaid = 8;
    std::ranges::for_each(places->notes | std::views::take(kSaid), note);
    if (const auto all = places->notes.size(); all > kSaid) note({std::format("{} more", all - kSaid), std::format("are listed by luban show {}", record.id), {}});
    Problems notes = record.notes;
    std::map<std::string, std::string> elsewhere;
    std::shared_ptr<Machine> machine;
    auto as_held = record;
    only_what_is_held(as_held.environment, *places);
    auto unit = start(home, manager, as_held, *places, std::move(variables), notes, elsewhere, machine);
    if (!unit) return refuse(unit.error().status, unit.error().why);
    std::ranges::copy(places->notes, std::back_inserter(notes));

    const bool given = subos::abilities().transfers && unit->belonging() != subos::Belonging::grouped;
    const Json holds = [&] {
        Json out = which;
        out["started"]   = now();
        out["running"]   = !machine && !only_named(record);    // else its first program is luban's, and the run's is said to have started later
        out["belonging"] = unit->belonging() == subos::Belonging::held ? "held" : given ? "kept" : "grouped";
        out["notes"]     = to_json(notes);
        out["elsewhere"] = elsewhere;
        if (asks_for_hosts(record.environment))
            out["proxies"] = {{"https", proxies.https}, {"http", proxies.http}, {"all", proxies.all}, {"none", proxies.none}};
        if (!desktop.empty()) out["desktop"] = desktop;
        if (const auto reference = unit->reference()) out["reference"] = *reference;
        return out;
    }();
    const auto hold = [&] {
        Handles hand;
        if (given) hand.push_back(Handle::lent(static_cast<std::intptr_t>(unit->job().h), kal::kind::job));
        const auto told = manager.ask("hold", holds, std::move(hand));
        // Asked to end before it had started: it does now. And so does one in whose place another carries the run.
        const auto state = told ? told->value("state", std::string{}) : std::string{};
        if (state == name_of(State::stopping) || state == kAnothers) static_cast<void>(unit->stop());
    };
    // The first program where only what is named is given is luban's own: it is asked by the bus, and passes on
    // what it is asked for to the run's.
    auto ask_to_end = [unit = *unit, machine, node = manager.node(),
                       inside = only_named(record) && !machine ? std::format("run/{}/{}", record.id, kInsideAsk) : std::string{}]() mutable
        -> std::expected<void, subos::Failure> {
        if (machine && machine->ask_stop()) return {};
        if (!inside.empty())
            if (const auto said = node->call(inside, "{}", 2s); said) return {};
        return unit.ask_stop();
    };
    const auto look  = std::make_shared<Look>();
    const auto stays = std::make_shared<Stays>();
    by_the_bus->started([unit = *unit, &places, ask_to_end, machine, look, stays](xbus::Call call) mutable {
        const auto json = read_json(call.body());
        const auto what = json.is_object() ? json.value("do", std::string{}) : std::string{};
        if (what == "ask" || what == "end") look->enough();
        // Its program is asked to end, or ended, and the run goes on without it. One that has ended by itself did not leave.
        if ((what == "leave" || what == "go") && !stays->without()) return answer_call(call, refused("the run", "is ending by itself"));
        if (what == "ask" || what == "leave") {
            // On a thread of its own: it asks by the node this is called on.
            std::thread([call, ask_to_end]() mutable {
                const auto done = ask_to_end();
                answer_call(call, done ? Answer{nothing()} : Answer{refused("the run", done.error().what)});
            }).detach();
            return;
        }
        std::expected<void, subos::Failure> done;
        Handles out;
        Answer said = Json::object();
        // A machine is held still by stopping its processors, and its program's unit with it where one can be.
        if (machine && what == "limit") said = refused("the run", "is in a machine, whose memory is set when it starts");
        else if (machine && (what == "pause" || what == "resume")) {
            if (what == "resume") static_cast<void>(unit.resume());
            if (const auto held = what == "pause" ? machine->pause() : machine->resume(); !held) said = refused("the machine", held.error());
            if (what == "pause") static_cast<void>(unit.pause());
        }
        else if (what == "limit") done = unit.limit_memory(json.value("memory", std::uint64_t{0}));
        else if (what == "pause") done = unit.pause();
        else if (what == "resume") done = unit.resume();
        else if (what == "end" || what == "go") done = unit.stop();
        else if (what == "use") said = use_json(unit);
        else if (what == "files") said = places->given_away(out);
        else said = refused("the supervisor", std::format("does not know `{}`", what));
        if (!done) said = refused("the run", done.error().what);
        answer_call(call, said, std::move(out));
    });
    if (by_the_bus->to_end()) static_cast<void>(unit->stop());    // said while it was started
    hold();
    post.on_another(hold);
    if (machine) machine->run([&manager, which] { static_cast<void>(manager.ask("started", which)); });

    // A request to end this program is one to end the run: asked, and ended when it takes too long.
    std::mutex              lock;
    std::condition_variable changed;
    bool                    ended = false;
    std::thread             ending;
    const auto exit = [&] {
        const std::stop_callback ask {asked, [&] {
            ending = std::thread([&, ask_to_end]() mutable {
                static_cast<void>(ask_to_end());
                std::unique_lock held{lock};
                if (!changed.wait_for(held, record.disk ? kOntoADisk : kGrace, [&] { return ended; })) static_cast<void>(unit->stop());
            });
        }};
        return unit->wait();
    }();
    {
        const std::scoped_lock held{lock};
        ended = true;
        changed.notify_all();
    }
    if (ending.joinable()) ending.join();

    // The run goes on without this program: what its program left of itself does not, and what became of the run is nobody's
    // to find yet.
    if (stays->ended()) {
        static_cast<void>(unit->stop());
        post.on_another({});
        static_cast<void>(manager.ask("left", which));
        manager.node()->withdraw(supervisor_of(record.id, record.term));
        return 0;
    }

    // What it started and left goes on where the manager has it in its hand, and ends where nobody would. What is
    // about to end by itself was not left.
    // Nothing of a machine is left when it has ended.
    // And nothing of one that is given only what it names: its programs are there for as long as the first is, which a kernel sees to by
    // itself where that is the first of a name space of its own, and this program where it is not.
    const bool with_the_first = !machine && only_named(record);
    if (with_the_first) static_cast<void>(unit->stop());
    const bool told_of = !machine && !with_the_first && kal::process::has(kal::process::job_members);
    for (const auto until = std::chrono::steady_clock::now() + kMoment; told_of && !unit->empty() && std::chrono::steady_clock::now() < until;) std::this_thread::sleep_for(2ms);
    bool left = told_of && !unit->empty();
    if (left && !given) {
        std::string names;
        if (const auto members = unit->members())
            for (const auto& m : members->programs) names += std::format("{}{}", names.empty() ? "" : ", ", m.name.value_or(std::to_string(m.id)));
        std::println(std::cerr, "luban: what run {} left running was ended, for nothing here can keep it: {}", record.id, names);
        static_cast<void>(unit->stop());
        left = false;
    }
    if (left) of_it(std::format("run {} goes on with what it started", record.id), {{"what that is", {"luban", "show", number}}, {"end it", {"luban", "stop", number}}});
    else if (!record.branches.empty()) {
        const auto changes = Look::at(look, manager, which);
        if (!changes) std::println(std::cerr, "luban: what run {0} changed was not waited for: luban diff {0}; where that does not answer either, luban services restart versions", record.id);
        else if (!*changes) say(std::format("what run {} changed is not known", record.id), changes->error());
        else {
            const auto told = summary_of(**changes);
            if (told.files != 0 || !told.commits) found["changed"] = std::vector{told.files};
            found["nothing"] = told.files == 0 && !told.commits;
            if ((told.files != 0 || told.commits) && record.environment.changes == subos::Changes::discard)
                std::println(std::cerr, "luban: run {} changed {} on its branch, which is gone with it", record.id, told.text);
            else if (told.files != 0 || told.commits)
                of_it(std::format("run {} changed {} on its branch", record.id, told.text), {{"see what it changed", {"luban", "diff", number}}, {"take that into the project", {"luban", "take", number}}});
            else if (!told.kept.empty())
                std::println(std::cerr, "luban: run {} changed {}, and nothing else: that is a person's, is never taken, and is here as it was", record.id,
                             told.kept | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
        }
    }
    post.on_another({});
    auto end = machine ? machine->ending(exit) : exit ? ending_of(*exit) : Ending{How::not_known, 0, {{"the program", exit.error().what, {}}}};
    if (machine && end.how == How::refused) not_begun("the program was not started", end.why);
    else if (machine && end.how == How::not_known) say("how the program ended is not known", end.why);
    // One the luban in the environment could not start was not started.
    if (!machine && only_named(record) && end.how == How::returned && (end.status == kNotStarted || end.status == kNotFound))
        if (const auto why = manager.ask("refused", which); why && !why->empty()) {
            end = {How::refused, end.status, end.status == kNotFound ? read_problems(*why) : Problems{what_it_is(started_through(record.through, record.path, record.arguments).path, home)}};
            not_begun("the program was not started", end.why);
        }
    const int status = over({end, now(), left, record.term});
    manager.node()->withdraw(supervisor_of(record.id, record.term));
    return status;
}

}  // namespace luban
