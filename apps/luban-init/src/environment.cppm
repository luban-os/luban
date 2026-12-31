// luban.init.environment: the luban in an environment that gives only what it names, and the first program there. It starts
// the run's program, which has its streams and the terminal, and ends as that ended. For the hosts the environment
// names it listens at the loopback, which there is the environment's own, and has each connection from luban
// outside. More programs are started in the same environment through it, on the same loopback and among the same
// programs. It holds nothing the programs beside it do not: what a run may do is judged outside.
export module luban.init.environment;

import std;

export namespace luban {

// The first word says what the programs have through this one (luban.ipc.protocol), the next where the program is, and the
// rest are its arguments, its own name first.
int inside(std::vector<std::string> words);

}  // namespace luban

module :private;

import luban.home.devices;
import luban.home.finding;
import luban.home.programs;
import luban.ipc.client;
import luban.ipc.protocol;
import luban.provision.devices;
import luban.provision.hosts;
import luban.init.machine;
import luban.init.system;
import luban.xbus.node;
import mcpplibs.os.channel;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;
import mcpplibs.os.ipc;
import mcpplibs.os.process;
import openkal.conn;
import openkal.stream;
import openkal.types;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

// ── the hosts ────────────────────────────────────────────────────────

// The connection luban outside makes, which comes as a handle.
std::expected<Side, std::pair<int, std::string>> asked_outside(Outside& outside, const Wanted_host& wanted) {
    Handles brought;
    const auto said = outside.ask("connect", {{"host", wanted.name}, {"port", wanted.port}, {"tunnel", wanted.tunnel}}, {}, &brought);
    if (!said || brought.empty()) {
        const auto why = said ? std::string{"the connection did not come"} : std::format("{} {}", said.error().front().where, said.error().front().what);
        const bool may_not = !said && said.error().front().help == kNotNamed;
        return std::unexpected(std::pair{may_not ? 403 : 502, why});
    }
    kal_conn link {};
    if (kal_conn_adopt(kal_stream{static_cast<std::uintptr_t>(brought.front().release())}, 0, &link) != kal_ok)
        return std::unexpected(std::pair{502, std::string{"the connection did not come whole"}});
    return side_of(std::make_shared<os::ipc::connection>(os::ipc::connection::adopt(link.h)));
}

// ── the devices ──────────────────────────────────────────────────────

// A program's connection to its provider, which luban outside has it started for.
std::expected<void, std::string> given_outside(Outside& outside, std::string_view device, Handle connection) {
    Handles with;
    with.push_back(std::move(connection));
    const auto said = outside.ask("device", {{"device", device}}, std::move(with));
    return said ? std::expected<void, std::string>{} : std::unexpected(text_of(said.error()));
}

// ── the programs ─────────────────────────────────────────────────────

// Those started here beside the first: how each ended is told to whoever waits, also when they ask later.
class Beside {
public:
    explicit Beside(std::vector<std::string> led) : led_(std::move(led)) {}

    Answer start(const Json& with, Handles streams) {
        os::process::spawn_options how;
        const auto words = with.value("arguments", std::vector<std::string>{});
        how.program = with.value("path", std::string{});
        if (!how.program.string().contains('/'))
            if (const auto path = path_among(led_)) how.program = os::env::find_executable(how.program.string(), std::string_view{led_[*path]}.substr(5)).value_or(how.program);
        if (!words.empty()) how.argv0 = words.front(), how.args = {words.begin() + 1, words.end()};
        how.cwd = with.value("work", std::string{});
        // Where the directory it was asked for in is none of this environment's, it starts where the first program did.
        if (const auto first = std::ranges::find_if(led_, [](const auto& v) { return v.starts_with("PWD="); }); how.cwd.empty() && first != led_.end()) how.cwd = first->substr(4);
        std::vector<os::channel::stream> given;
        for (auto& s : streams) given.push_back(os::channel::stream::adopt(static_cast<std::uintptr_t>(s.release())));
        const os::channel::stream** const slots[] = {&how.in_stream, &how.out_stream, &how.err_stream};
        how.in = how.out = how.err = os::process::stdio::null;
        for (std::size_t i = 0; i < given.size() && i < std::size(slots); ++i) *slots[i] = &given[i];
        how.clear_env = true;
        for (const auto& v : led_)
            if (const auto equals = v.find('='); equals != v.npos) how.env.emplace_back(v.substr(0, equals), v.substr(equals + 1));
        auto started = os::process::process::spawn(how);
        if (!started) return refused(how.program.string(), started.error().message());
        auto one = std::make_shared<One>();
        one->program = std::move(*started);
        const std::scoped_lock held{lock_};
        const auto number = ++last_;
        all_.emplace(number, one);
        std::thread([this, one] {
            const auto ended = one->program.wait();
            const std::scoped_lock held{lock_};
            one->status = ended ? ended->shell_code() : kFailed;
            changed_.notify_all();
        }).detach();
        return Json{{"number", number}};
    }

    // Its status, once it has ended; nothing while it has not, after a while, so that whoever waits asks again.
    Answer wait(std::uint64_t number) {
        std::unique_lock held{lock_};
        const auto it = all_.find(number);
        if (it == all_.end()) return refused("the program", "is not one that was started here");
        const auto one = it->second;
        changed_.wait_for(held, 20s, [&] { return one->status || over_; });
        if (one->status) return Json{{"status", *one->status}};
        return over_ ? Json{{"went", true}} : Json::object();
    }
    // It has been told how the program ended, which is all that is kept of it.
    void told(std::uint64_t number) {
        const std::scoped_lock held{lock_};
        const auto it = all_.find(number);
        if (it == all_.end() || !(it->second->status || over_)) return;
        all_.erase(it);
        changed_.notify_all();
    }
    // The first program has ended.
    void finish() {
        std::unique_lock held{lock_};
        changed_.wait_for(held, kInsideEnds, [&] { return std::ranges::all_of(all_ | std::views::values, [](const auto& one) { return one->status.has_value(); }); });
        over_ = true;
        changed_.notify_all();
        changed_.wait_for(held, kInsideTold, [&] { return all_.empty(); });
    }

    Answer ask(std::uint64_t number) {
        const std::scoped_lock held{lock_};
        const auto it = all_.find(number);
        if (it == all_.end()) return refused("the program", "is not one that was started here");
        if (!it->second->status) it->second->program.terminate();
        return Json::object();
    }

private:
    struct One {
        os::process::process program;
        std::optional<int>   status;
    };
    std::vector<std::string>                      led_;    // the variables of all of them
    std::mutex                                    lock_;
    std::condition_variable                       changed_;
    std::map<std::uint64_t, std::shared_ptr<One>> all_;
    std::uint64_t                                 last_ { 0 };
    bool                                          over_ { false };
};

void offer(xbus::Node& node, std::string_view name, std::function<Answer(const Json&, Handles)> answer, std::function<void(const Json&)> then = {}) {
    static_cast<void>(node.offer(std::string{name}, {}, [answer = std::move(answer), then = std::move(then)](xbus::Call call) {
        std::thread([answer, then, call = std::move(call)] {
            auto streams = call.take_handles();
            answer_call(call, answered(call.body(), [&](const Json& with) { return answer(with, std::move(streams)); }));
            if (then) then(read_json(call.body()));
        }).detach();
    }));
}

std::uint64_t number_in(const Json& with) { return with.is_object() ? with.value("number", std::uint64_t{0}) : 0; }

}  // namespace

int inside(std::vector<std::string> words) {
    // A machine's first program is one of another kind.
    if (!words.empty() && words.front() == kInMachine) return within({words.begin() + 1, words.end()});
    if (words.size() < 2) return 2;
    const auto brought = brought_in(words[0]);
    // What is asked at the terminal is asked of the program there as well, and is its to hear; what is asked of the
    // run comes by the bus.
    static_cast<void>(os::interrupt::token());

    auto variables = os::env::variables();
    // Kept until this program has gone: what serves the loopback and the bus uses them to the last.
    static std::optional<Outside> outside;
    if (auto met = Outside::of_this_run(); met && *met) outside.emplace(std::move(**met));
    else std::println(std::cerr, "luban: no luban answers outside of this environment{}: no host is reached, and nothing more can be started in it", met ? std::format(" ({})", text_of(met->error())) : std::string{});
    if (outside && std::ranges::contains(brought, kHostsWord)) {
        if (const auto port = hear_hosts([](const Wanted_host& wanted) { return asked_outside(*outside, wanted); })) variables = led_to(std::move(variables), *port);
        else std::println(std::cerr, "luban: nothing can listen here, and no host is reached: {}", port.error());
    }
    for (const auto* one : outside ? by_provider(brought) : std::vector<const Device*>{}) {
        if (const auto at = hear_device(one->name, [one](Handle connection) { return given_outside(*outside, one->name, std::move(connection)); })) variables.push_back(std::format("{}={}", one->variable, *at));
        else std::println(std::cerr, "luban: {} are not given: {}", one->name, at.error());
    }

    os::process::spawn_options how {.program = words[1], .args = {}};
    if (std::ranges::contains(brought, kSystemWord)) {
        if (outside) {
            const auto heard = hear_changes([](std::vector<std::string> asked, Handles streams, bool at_a_terminal) -> Changed {
                const auto done = outside->ask("packages", {{"words", std::move(asked)}, {"tty", at_a_terminal}}, std::move(streams), nullptr, kLong);
                // Its words for a question that waits for somebody, and for what is not to be.
                constexpr int kWaits = 75, kMayNot = 13;
                if (!done) return {question_in(done.error()) ? kWaits : kMayNot, std::format("{} {}", done.error().front().where, done.error().front().what), done.error().front().help};
                return {done->value("status", kFailed), {}, {}};
            });
            if (!heard) std::println(std::cerr, "luban: packages cannot be changed from here: {}", heard.error());
        }
        // Of the directory it starts in this program is told by the variable; at the root nothing is meant, and it is at home there.
        const auto user = user_here();
        const auto told = os::env::get("PWD").value_or("/");
        how.cwd   = told == "/" ? user.home : told;
        variables = as_user(user, how.cwd.string(), std::move(variables));
    }
    if (words.size() > 2) how.argv0 = words[2], how.args = {words.begin() + 3, words.end()};
    how.in = how.out = how.err = os::process::stdio::inherit;
    how.clear_env = true;
    for (const auto& v : variables)
        if (const auto equals = v.find('=', 1); equals != v.npos) how.env.emplace_back(v.substr(0, equals), v.substr(equals + 1));
    auto started = os::process::process::spawn(how);
    if (!started) {
        // Said outside, where it is written down; whoever waits is told by the supervisor.
        if (outside) static_cast<void>(outside->ask("not-started", {{"why", started.error().message()}, {"found", started.error().code != os::errc::not_found}}));
        return started.error().code == os::errc::not_found ? kNotFound : kNotStarted;
    }
    if (outside) static_cast<void>(outside->ask("started"));    // whoever asked for a run that goes on by itself waits for that
    static auto program = std::move(*started);
    static std::optional<Beside> beside;
    if (outside) {
        beside.emplace(std::move(variables));
        auto& node = *outside->node();
        offer(node, kInsideStart, [](const Json& with, Handles streams) { return beside->start(with, std::move(streams)); });
        offer(node, kInsideWait, [](const Json& with, Handles) { return beside->wait(number_in(with)); }, [](const Json& with) { beside->told(number_in(with)); });
        offer(node, kInsideAsk, [](const Json& with, Handles) -> Answer {
            if (with.contains("number")) return beside->ask(number_in(with));
            program.terminate();
            return Json::object();
        });
    }
    const auto ended = program.wait();
    std::cout.flush();
    if (beside) {
        beside->finish();
        outside->node()->close();    // what was answered is on its way
    }
    // Nothing that serves is waited for: it goes with this program.
    std::_Exit(ended ? ended->shell_code() : kFailed);
}

}  // namespace luban
