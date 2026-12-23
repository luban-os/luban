// luban.run.inside: the luban in an environment that gives only what it names, and the first program there. It starts
// the run's program, which has its streams and the terminal, and ends as that ended. For the hosts the environment
// names it listens at the loopback, which there is the environment's own, and has each connection from luban
// outside. More programs are started in the same environment through it, on the same loopback and among the same
// programs. It holds nothing the programs beside it do not: what a run may do is judged outside.
export module luban.run.inside;

import std;
import luban.run.record;

export namespace luban::run {

// The first word says whether hosts are named (`hosts` or `none`), the next where the program is, and the rest are its
// arguments, its own name first.
int inside(std::vector<std::string> words);

// What the guard starts for a program that is to run so.
std::vector<std::string> inside_words(const Record& record);

// The names it answers at, beneath those of its run.
inline constexpr std::string_view kInsideStart = "inside/start", kInsideWait = "inside/wait", kInsideAsk = "inside/ask-stop";

}  // namespace luban::run

module :private;

import luban.run.asking;
import luban.run.proxy;
import luban.run.relay;
import luban.xbus.node;
import mcpplibs.os.channel;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;
import mcpplibs.os.ipc;
import mcpplibs.os.net;
import mcpplibs.os.process;
import openkal.conn;
import openkal.stream;
import openkal.types;

namespace luban::run {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;
using Connection = std::shared_ptr<os::ipc::connection>;

// ── the hosts ────────────────────────────────────────────────────────

void serve(Outside& outside, Connection near) {
    std::string head;
    std::size_t end = 0;
    while ((end = head.find("\r\n\r\n")) == head.npos) {
        if (head.size() > kLongestHead) return static_cast<void>(near->write(answer_to(431, "the head of the request is too long")));
        const auto piece = near->read();
        if (!piece || piece->empty()) return;
        head += *piece;
    }
    const auto wanted = read_request_head(std::string_view{head}.substr(0, end + 4));
    if (!wanted) return static_cast<void>(near->write(answer_to(wanted.error(), "this is a proxy, and the request names no host it knows how to reach")));

    Handles brought;
    const auto said = outside.ask("connect", {{"host", wanted->name}, {"port", wanted->port}, {"tunnel", wanted->tunnel}}, {}, &brought);
    if (!said || brought.empty()) {
        const auto why = said ? std::string{"the connection did not come"} : std::format("{} {}", said.error().front().where, said.error().front().what);
        const bool may_not = !said && said.error().front().help == kNotNamed;
        return static_cast<void>(near->write(answer_to(may_not ? 403 : 502, why)));
    }
    kal_conn link {};
    if (kal_conn_adopt(kal_stream{static_cast<std::uintptr_t>(brought.front().release())}, 0, &link) != kal_ok)
        return static_cast<void>(near->write(answer_to(502, "the connection did not come whole")));
    const auto far = std::make_shared<os::ipc::connection>(os::ipc::connection::adopt(link.h));
    if (wanted->tunnel ? !near->write("HTTP/1.1 200 Connection established\r\n\r\n") : !far->write(wanted->first)) return;
    if (const auto more = std::string_view{head}.substr(end + 4); !more.empty() && !far->write(more)) return;
    relay(side_of(near), side_of(far));
}

// The port programs here are led to. What serves it goes with this program.
std::expected<std::uint16_t, std::string> listen(Outside& outside) {
    auto heard = os::net::loopback_listener::listen();
    if (!heard) return std::unexpected(heard.error().message());
    const auto port = heard->port();
    std::thread([&outside, at = std::move(*heard)]() mutable {
        for (;;) {
            auto one = at.accept();
            if (!one) return;
            std::thread([&outside, near = std::make_shared<os::ipc::connection>(std::move(*one))]() mutable { serve(outside, std::move(near)); }).detach();
        }
    }).detach();
    return port;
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
        if (!words.empty()) how.argv0 = words.front(), how.args = {words.begin() + 1, words.end()};
        how.cwd = with.value("work", std::string{});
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
            one->status = ended ? ended->shell_code() : 125;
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
        changed_.wait_for(held, 20s, [&] { return one->status.has_value(); });
        if (!one->status) return Json::object();
        all_.erase(number);
        return Json{{"status", *one->status}};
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
};

void offer(xbus::Node& node, std::string_view name, std::function<Answer(const Json&, Handles)> answer) {
    static_cast<void>(node.offer(std::string{name}, {}, [answer = std::move(answer)](xbus::Call call) {
        std::thread([answer, call = std::move(call)] {
            const auto with = Json::parse(call.body().empty() ? "{}" : call.body(), nullptr, false);
            answer_call(call, with.is_object() ? answer(with, call.take_handles()) : refused("the question", "does not read"));
        }).detach();
    }));
}

}  // namespace

std::vector<std::string> inside_words(const Record& r) {
    std::vector<std::string> words {"__inside", r.environment.network == subos::Network::named ? "hosts" : "none", r.path};
    words.append_range(r.arguments);
    return words;
}

int inside(std::vector<std::string> words) {
    if (words.size() < 2) return 2;
    const bool hosts = words[0] == "hosts";
    // What is asked at the terminal is asked of the program there as well, and is its to hear; what is asked of the
    // run comes by the bus.
    static_cast<void>(os::interrupt::token());

    auto variables = os::env::variables();
    // Kept until this program has gone: what serves the loopback and the bus uses them to the last.
    static std::optional<Outside> outside;
    if (auto met = Outside::of_this_run(); met && *met) outside.emplace(std::move(**met));
    else std::println(std::cerr, "luban: no luban answers outside of this environment: no host is reached, and nothing more can be started in it");
    if (hosts && outside) {
        if (const auto port = listen(*outside)) variables = led_to(std::move(variables), *port);
        else std::println(std::cerr, "luban: nothing can listen here, and no host is reached: {}", port.error());
    }

    os::process::spawn_options how {.program = words[1], .args = {}};
    if (words.size() > 2) how.argv0 = words[2], how.args = {words.begin() + 3, words.end()};
    how.in = how.out = how.err = os::process::stdio::inherit;
    how.clear_env = true;
    for (const auto& v : variables)
        if (const auto equals = v.find('=', 1); equals != v.npos) how.env.emplace_back(v.substr(0, equals), v.substr(equals + 1));
    auto started = os::process::process::spawn(how);
    if (!started) {
        // Said outside, where it is written down; whoever waits is told by the guard.
        if (outside) static_cast<void>(outside->ask("not-started", {{"why", started.error().message()}, {"found", started.error().code != os::errc::not_found}}));
        return started.error().code == os::errc::not_found ? 127 : 126;
    }
    static auto program = std::move(*started);
    if (outside) {
        static Beside beside {std::move(variables)};
        auto& node = *outside->node();
        offer(node, kInsideStart, [](const Json& with, Handles streams) { return beside.start(with, std::move(streams)); });
        offer(node, kInsideWait, [](const Json& with, Handles) { return beside.wait(with.value("number", std::uint64_t{0})); });
        offer(node, kInsideAsk, [](const Json& with, Handles) -> Answer {
            if (with.contains("number")) return beside.ask(with.value("number", std::uint64_t{0}));
            program.terminate();
            return Json::object();
        });
    }
    const auto ended = program.wait();
    std::cout.flush();
    // Nothing that serves is waited for: it goes with this program.
    std::_Exit(ended ? ended->shell_code() : 125);
}

}  // namespace luban::run
