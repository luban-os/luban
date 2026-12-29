// luban.cli.at: `luban at study ps`: a command of luban's at another node of the owner's, as if it was typed there (luban.service.nodes.visits);
// `luban at study:work/app run -- make`: in this directory of it.
// At a terminal the program there has one of its own, and this one shows it; else its streams are this program's.
export module luban.cli.at;

import std;
export import luban.cli.asking;

export namespace luban {

// The status of the command there; one of its own where nothing came of it.
int at(const Typed& t);
// `luban port study:3000`: what is at that port there is at one here, for programs of this computer, until the command ends.
int port(const Typed& t);
// What a command there answers a program (`--json`), within so long.
Answer told_there(Outside& outside, const std::string& node, std::vector<std::string> words, std::chrono::milliseconds most);

}  // namespace luban

module :private;

import luban.ipc.terminal;
import luban.ipc.wire;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;
import mcpplibs.os.net;
import mcpplibs.os.terminal;
import openbus;
import openkal.stream;
import openkal.types;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

constexpr std::string_view kThere = "host/visit/at/";
constexpr std::string_view kTold[] = {"TERM", "COLORTERM", "LANG", "LC_ALL"};
constexpr auto kSoon = 10s;    // for the two buses to have met

std::string there(std::string_view name) { return std::format("{}{}", kThere, name); }
TerminalSize of_this(const auto& size) { return {.columns = static_cast<std::uint16_t>(size.columns), .rows = static_cast<std::uint16_t>(size.rows)}; }

// What is typed goes there, and what is written there is shown, until that terminal ends; and it has the size of this one.
bool at_its_terminal(xbus::Node& node, TerminalSize size) {
    auto met = node.open(there("terminal"), {}, {}, kSoon);
    if (!met) return false;
    const auto terminal = std::make_shared<xbus::Stream>(std::move(*met));
    std::thread([terminal] {    // waited for by nobody: a read of a terminal is not taken back everywhere
        std::array<char, 4096> keys {};
        for (;;) {
            const auto n = kal_stream_read(kal_stdin(), keys.data(), keys.size());
            if (n <= 0 || !terminal->write({keys.data(), static_cast<std::size_t>(n)})) return;
        }
    }).detach();
    for (;;) {
        if (const auto chunk = terminal->read(200ms)) {
            if (!write_all(kal_stdout(), chunk->bytes)) break;
            continue;
        }
        if (terminal->ended()) break;
        if (const auto now = os::terminal::size(); now && (now->columns != size.columns || now->rows != size.rows)) {
            size = of_this(*now);
            static_cast<void>(node.call(there("terminal/control"), Json{{"op", "resize"}, {"cols", size.columns}, {"rows", size.rows}}.dump(), 2s));
        }
    }
    return true;
}

// This side of a visit to a node: the program there is asked for by the bus of the two.
class Visit {
public:
    static std::expected<Visit, Problems> to(Outside& outside, const std::string& name) {
        const auto way = outside.ask("node-reach", {{"node", name}});
        if (!way) return std::unexpected(way.error());
        auto made = xbus::Node::connect({.name = "luban", .router = name_in(way->value("at", std::string{})), .telemetry = false});
        if (!made) return std::unexpected(Problems{{"the way there", made.error(), {}}});
        return Visit{name, std::move(*made)};
    }
    xbus::Node& node() { return *node_; }
    // The two buses meet a moment after the way is there.
    Answer ask(std::string_view what, const Json& body, std::chrono::milliseconds most) {
        for (;; std::this_thread::sleep_for(5ms)) {
            auto said = node_->call_with(there(what), body.dump(-1, ' ', false, Json::error_handler_t::replace), {}, most);
            if (said) return joined(*said, nullptr);
            if (said.error().code != openbus::ErrorCode::not_found || Clock::now() > until_) return refused(std::format("the way to {}", name_), std::format("ended: {}", said.error().message));
        }
    }

private:
    using Clock = std::chrono::steady_clock;
    Visit(std::string name, std::shared_ptr<xbus::Node> node) : name_(std::move(name)), node_(std::move(node)) {}
    std::string                 name_;
    std::shared_ptr<xbus::Node> node_;
    Clock::time_point           until_ { Clock::now() + kSoon };
};

}  // namespace

Answer told_there(Outside& outside, const std::string& node, std::vector<std::string> words, std::chrono::milliseconds most) {
    const auto until = std::chrono::steady_clock::now() + most;
    const auto left  = [&] { return std::max(1ms, std::chrono::duration_cast<std::chrono::milliseconds>(until - std::chrono::steady_clock::now())); };
    words.push_back("--json");
    auto visit = Visit::to(outside, node);
    if (!visit) return std::unexpected(visit.error());
    if (const auto began = visit->ask("start", {{"words", words}}, left()); !began) return began;
    auto        out = visit->node().open(there("stream"), "1");
    std::string text;
    while (out && !out->ended() && left() > 1ms)
        if (const auto chunk = out->read(std::min(left(), 100ms))) text += chunk->bytes;
    while (out)
        if (const auto chunk = out->read(0ms)) text += chunk->bytes;
        else break;
    visit->node().close();
    auto said = Json::parse(text, nullptr, false);
    if (said.is_discarded()) return refused(node, "did not answer in time");
    return said;
}

int port(const Typed& t) {
    constexpr std::string_view kNot = "no port is here for it";
    const auto& where = t.words.front();
    const auto  colon = where.rfind(':');
    const auto  is    = colon == where.npos ? std::nullopt : number<std::uint16_t>(where.substr(colon + 1));
    const auto  here  = t.words.size() > 1 ? number<std::uint16_t>(t.words[1]) : is;
    if (!is || !here) return misunderstood("a port of a node, and one here where it is to be another: `luban port study:3000 8080`", t.command);
    const auto name = where.substr(0, colon);
    auto outside = Outside::here();
    if (!outside) return refuse(kNot, outside.error(), t.json());
    auto visit = Visit::to(*outside, name);
    if (!visit) return refuse(kNot, visit.error(), t.json());
    // Whether something is there is known before anybody comes.
    if (const auto there_is = visit->ask("listens", {{"port", *is}}, 10s); !there_is) return refuse(kNot, there_is.error(), t.json());
    const auto listens  = [](std::uint16_t at) { return os::net::listen({os::net::address::loopback_v4(), at}); };
    auto       listener = listens(*here);
    if (!listener && t.words.size() < 2) listener = listens(0);    // it is taken here, and nobody said that it is to be this one
    if (!listener) return refuse(kNot, {{std::format("port {}", *here), "is taken here", std::format("luban port {} <another>", where)}}, t.json());
    const auto at = os::net::local(*listener).transform([](const os::net::endpoint& is) { return is.to_string(); }).value_or("");
    if (t.json()) static_cast<void>(give({{"at", at}, {"node", name}, {"port", *is}}));
    else std::println("{} is {} of {}, until this ends (Ctrl-C)", at, *is, name);
    std::cout.flush();

    while (!os::interrupt::token().stop_requested()) {
        if (!visit->node().connected()) return refuse(std::format("{} is reached no more", name), {{"the way there", "ended", {}}}, t.json());
        auto came = listener->accept_for(200ms);
        if (!came) return refuse(kNot, {{at, came.error().message(), {}}}, t.json());
        if (!*came) continue;
        auto stream = visit->node().open(there("port"), std::to_string(*is));
        if (!stream) continue;
        std::thread([one = std::make_shared<os::ipc::connection>(std::move(**came)), s = std::move(*stream)] { relay(side_of(one), side_of(s)); }).detach();
    }
    return 0;
}

int at(const Typed& t) {
    constexpr std::string_view kNot = "nothing was done there";
    const auto& where = t.words.front();
    const auto  colon = where.find(':');
    const auto  name  = where.substr(0, colon);
    auto outside = Outside::here();
    if (!outside) return refuse(kNot, outside.error(), t.json());
    auto visit = Visit::to(*outside, name);
    if (!visit) return refuse(kNot, visit.error(), t.json());
    auto& node = visit->node();
    Json with {{"words", std::vector<std::string>(t.words.begin() + 1, t.words.end())}, {"variables", Json::object()}};
    for (const auto one : kTold)
        if (const auto value = os::env::get(one)) with["variables"][std::string{one}] = *value;
    if (colon != where.npos) with["directory"] = where.substr(colon + 1);
    const auto size = os::terminal::interactive(os::terminal::stream::in) && os::terminal::interactive(os::terminal::stream::out) ? os::terminal::size() : std::nullopt;
    if (size) with["terminal"] = {{"columns", size->columns}, {"rows", size->rows}};

    std::optional<Passing> passing;
    const auto began = visit->ask("start", with, 30s);
    if (!began) return refuse(kNot, began.error(), t.json());
    std::vector<std::thread> goes;
    std::atomic<bool>        over { false };
    if (began->value("terminal", false)) {
        if (auto begun = Passing::begin()) passing.emplace(std::move(*begun));
        static_cast<void>(at_its_terminal(node, of_this(*size)));
    } else {
        for (const auto& [which, own] : {std::pair{"0", kal_stdin()}, {"1", kal_stdout()}, {"2", kal_stderr()}}) {
            auto stream = node.open(there("stream"), which);
            if (!stream) continue;
            if (std::string_view{which} == "0") goes.emplace_back([&over, own, s = std::move(*stream)] { type(own, s, over, true); });
            else goes.emplace_back([own, s = std::move(*stream)] { drain(s, own); });
        }
    }
    std::jthread asking;
    const std::stop_callback ends {os::interrupt::token(), [&] { asking = std::jthread([&] { static_cast<void>(node.call(there("stop"), "{}", 5s)); }); }};
    const auto ended = visit->ask("wait", Json::object(), kLong);
    over = true;
    for (auto& one : goes) one.join();
    passing.reset();
    node.close();
    return ended ? ended->value("status", kFailed) : refuse(std::format("how it ended at {} is not known", name), ended.error(), t.json());
}

}  // namespace luban
