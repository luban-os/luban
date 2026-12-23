// luban.run.guard: the program that starts a run's program and waits for it. It is in no unit of the run's, so
// that pausing or ending the run leaves it running; and when it ends, the run goes on. What it holds it tells
// the manager, and tells again to each manager that comes after. How the program ended it writes down before it
// tells anybody, so that this is known without a manager.
export module luban.run.guard;

import std;
export import luban.run.asking;
export import luban.run.home;
export import luban.run.record;

export namespace luban::run {

// The manager as a guard has it: one that goes is noticed, and started again.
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

private:
    struct State;
    explicit Post(std::unique_ptr<State> state);
    std::unique_ptr<State> state_;
};

// The statuses of a `luban` that started nothing, as other programs that start one use them.
inline constexpr int kFailed = 125, kNotStarted = 126, kNotFound = 127;
// What a shell would say of a program that ended so.
int status_of(const Ending& ending);

// Starts the program of `record` and waits for it to end; the status for whoever waits for this program.
// `variables`: all the program has, but for the name of its run's directory, which is added.
int guard(const Home& home, Post& post, const Record& record, std::vector<std::string> variables);

// Problems on the error stream, for a person.
void say(std::string_view what, const Problems& problems);

}  // namespace luban::run

module :private;

import luban.run.kind;
import luban.run.table;
import luban.run.use;
import luban.subos.core;
import luban.xbus.node;
import mcpplibs.os.interrupt;
import mcpplibs.os.fs;
import openkal.types;
import openkal.process;

namespace luban::run {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

constexpr auto kGrace = 5s;    // from the request to end this program to ending the run

}  // namespace

// ── the manager, kept ────────────────────────────────────────────────

struct Post::State {
    Home                    home;
    std::optional<Outside>  manager;
    std::mutex              lock;
    std::condition_variable changed;
    int                     welcomes { 0 }, known { 0 };
    std::function<void()>   again;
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
                held.unlock();
                again();
                held.lock();
                telling = false;
                changed.notify_all();
                continue;
            }
            held.unlock();
            // Gone for two looks in a row: nobody else may be there to start the next one.
            const bool gone = !manager->node()->connected();
            if (gone && std::exchange(away, true)) static_cast<void>(start_manager(home));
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
    auto met    = Outside::manager(home, {.name = "luban-guard", .welcomed = [s = state.get()] { s->welcomed(); }});
    if (!met) return std::unexpected(std::move(met.error()));
    state->manager.emplace(std::move(*met));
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
    state_->changed.wait(held, [&] { return !state_->telling; });
    state_->again = std::move(again);
    state_->changed.notify_all();
}

// ── a person's words ─────────────────────────────────────────────────

void say(std::string_view what, const Problems& problems) {
    std::println(std::cerr, "luban: {}", what);
    for (const auto& p : problems) {
        std::println(std::cerr, "  {} {}", p.where, p.what);
        if (!p.help.empty()) std::println(std::cerr, "    {}", p.help);
    }
}

int status_of(const Ending& ending) {
    switch (ending.how) {
        case How::returned: return ending.status;
        case How::refused: return ending.status ? ending.status : kFailed;
        case How::terminated:
        case How::memory:
        case How::time: return 128 + (ending.status > 0 && ending.status < 128 ? ending.status : 9);
        case How::not_known: break;
    }
    return kFailed;
}

namespace {

// Why the system did not start the file, once it has said that it is no program of its own.
subos::Problem what_it_is(const std::string& path) {
    const auto head = os::fs::read(path, 4096);
    if (!head) return {path, "is not a program this system starts, and cannot be read", {}};
    const auto k = recognize(std::as_bytes(std::span{*head}));
    switch (k.form) {
        case Form::native:
            return {path, std::format("is {}, which this system does not start", name_of(k)),
                    std::format("it runs in a machine that has {}", k.system)};
        case Form::image:
            return {path, std::format("is {}, and none in it is for this processor", name_of(k)), {}};
        case Form::script:
            return {path, std::format("is {}, which this system does not start", name_of(k)), std::format("luban run {} {}", k.interpreter, path)};
        case Form::unknown: break;
    }
    return {path, "is " + name_of(k), {}};
}

struct Refusal {
    int      status { kFailed };
    Problems why;
};

using Started = std::expected<subos::Unit, Refusal>;

Started start(const Record& record, std::vector<std::string> variables, Problems& notes) {
    auto plan = subos::plan(record.environment, subos::abilities());
    if (!plan) return std::unexpected(Refusal{kFailed, std::move(plan.error())});
    notes = plan->notes;
    auto running = subos::Running::open(std::move(*plan), {});
    if (!running) return std::unexpected(Refusal{kFailed, std::move(running.error())});
    auto unit = running->start({.path = record.path, .arguments = record.arguments, .variables = std::move(variables), .work = record.work});
    if (unit) return std::move(*unit);
    const auto& failure = unit.error();
    switch (failure.cause) {
        case subos::Cause::not_program: return std::unexpected(Refusal{kNotStarted, {what_it_is(record.path)}});
        case subos::Cause::not_found: return std::unexpected(Refusal{kNotFound, {{record.path, failure.what, {}}}});
        case subos::Cause::permission: return std::unexpected(Refusal{kNotStarted, {{record.path, failure.what, {}}}});
        default: return std::unexpected(Refusal{kFailed, {{record.path, failure.what, {}}}});
    }
}

Ending ending_of(const subos::Exit& exit) {
    using How_ = subos::Exit::How;
    const auto how = exit.how == How_::returned ? How::returned : exit.how == How_::memory ? How::memory : exit.how == How_::time ? How::time : How::terminated;
    return {how, exit.status, {}};
}

}  // namespace

int guard(const Home& home, Post& post, const Record& record, std::vector<std::string> variables) {
    auto& manager = post.manager();
    const Json which {{"run", record.id}};
    // What it is told last, whatever became of it: written down first.
    const auto over = [&](const Ended& ended) {
        if (const auto written = write_ending(home, record.id, ended); !written)
            say(std::format("how run {} ended could not be written down", record.id), {{"", written.error(), {}}});
        static_cast<void>(manager.ask("over", which));
        return status_of(ended.ending);
    };

    // Taken over before anything starts, so that a request that comes now is not missed.
    const auto asked = os::interrupt::token();
    if (const auto may = manager.ask("try", which); !may) {
        say("nothing was started", may.error());
        return over({{How::refused, kFailed, may.error()}, now(), false});
    }
    std::erase_if(variables, [](const std::string& v) { return v.starts_with(std::string{kOutside} + "="); });
    variables.push_back(std::format("{}={}", kOutside, home.door(record.id).string()));
    Problems notes;
    auto unit = start(record, std::move(variables), notes);
    if (!unit) {
        say("nothing was started", unit.error().why);
        return over({{How::refused, unit.error().status, unit.error().why}, now(), false});
    }

    const bool given = subos::abilities().transfers && unit->belonging() != subos::Belonging::grouped;
    const Json holds = [&] {
        Json out = which;
        out["started"]   = now();
        out["belonging"] = unit->belonging() == subos::Belonging::held ? "held" : given ? "kept" : "grouped";
        out["notes"]     = to_json(notes);
        if (const auto reference = unit->reference()) out["reference"] = *reference;
        return out;
    }();
    const auto hold = [&] {
        Handles hand;
        if (given) hand.push_back(Handle::lent(static_cast<std::intptr_t>(unit->job().h), kal::kind::job));
        const auto told = manager.ask("hold", holds, std::move(hand));
        // Asked to end before it had started: it does now.
        if (told && told->value("state", std::string{}) == name_of(State::stopping)) static_cast<void>(unit->stop());
    };
    static_cast<void>(manager.node()->offer(std::format("guard/{}", record.id), {}, [unit = *unit](xbus::Call call) mutable {
        const auto json = Json::parse(call.body(), nullptr, false);
        const auto what = json.is_object() ? json.value("do", std::string{}) : std::string{};
        std::expected<void, subos::Failure> done;
        Answer said = Json::object();
        if (what == "ask") done = unit.ask_stop();
        else if (what == "pause") done = unit.pause();
        else if (what == "resume") done = unit.resume();
        else if (what == "end") done = unit.stop();
        else if (what == "use") said = use_json(unit);
        else said = refused("the guard", std::format("does not know `{}`", what));
        if (!done) said = refused("the run", done.error().what);
        call.reply(body_of(said));
        call.end();
    }));
    hold();
    post.on_another(hold);

    // A request to end this program is one to end the run: asked, and ended when it takes too long.
    std::mutex              lock;
    std::condition_variable changed;
    bool                    ended = false;
    std::thread             ending;
    const auto exit = [&] {
        const std::stop_callback ask {asked, [&] {
            ending = std::thread([&] {
                static_cast<void>(unit->ask_stop());
                std::unique_lock held{lock};
                if (!changed.wait_for(held, kGrace, [&] { return ended; })) static_cast<void>(unit->stop());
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

    // What it started and left goes on where the manager has it in its hand, and ends where nobody would.
    bool left = !unit->empty() && kal::process::has(kal::process::job_members);
    if (left && !given) {
        std::println(std::cerr, "luban: what run {} left running was ended: nothing here can keep it", record.id);
        static_cast<void>(unit->stop());
        left = false;
    }
    if (left) std::println(std::cerr, "luban: run {} goes on with what it started: luban ps, luban stop {}", record.id, record.id);
    post.on_another({});
    const int status = over({exit ? ending_of(*exit) : Ending{How::not_known, 0, {{"the program", exit.error().what, {}}}}, now(), left});
    manager.node()->withdraw(std::format("guard/{}", record.id));
    return status;
}

}  // namespace luban::run
