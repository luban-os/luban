// luban.cli.at: `luban at study ps`: a command of luban's at another node of the owner's, as if it was typed there (luban.service.nodes.visits).
// At a terminal the program there has one of its own, and this one shows it; else its streams are this program's.
export module luban.cli.at;

import std;
export import luban.cli.asking;

export namespace luban {

// The status of the command there; one of its own where nothing came of it.
int at(const Typed& t);

}  // namespace luban

module :private;

import luban.ipc.terminal;
import luban.ipc.wire;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;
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

}  // namespace

int at(const Typed& t) {
    constexpr std::string_view kNot = "nothing was done there";
    const auto name = t.words.front();
    return asks(t, "node-reach", {{"node", name}}, kNot, [&](Outside&, const Json& way) {
        auto made = xbus::Node::connect({.name = "luban", .router = name_in(way.value("at", std::string{})), .telemetry = false});
        if (!made) return refuse(kNot, {{"the way there", made.error(), {}}}, t.json());
        auto& node = **made;
        Json  with {{"words", std::vector<std::string>(t.words.begin() + 1, t.words.end())}, {"variables", Json::object()}};
        for (const auto one : kTold)
            if (const auto value = os::env::get(one)) with["variables"][std::string{one}] = *value;
        const auto size = os::terminal::interactive(os::terminal::stream::in) && os::terminal::interactive(os::terminal::stream::out) ? os::terminal::size() : std::nullopt;
        if (size) with["terminal"] = {{"columns", size->columns}, {"rows", size->rows}};

        // The two buses meet a moment after the way is there.
        const auto until = std::chrono::steady_clock::now() + kSoon;
        const auto ask   = [&](std::string_view what, const Json& body, std::chrono::milliseconds most) -> Answer {
            for (;; std::this_thread::sleep_for(5ms)) {
                auto said = node.call_with(there(what), body.dump(-1, ' ', false, Json::error_handler_t::replace), {}, most);
                if (said) return joined(*said, nullptr);
                if (said.error().code != openbus::ErrorCode::not_found || std::chrono::steady_clock::now() > until) return refused(std::format("the way to {}", name), std::format("ended: {}", said.error().message));
            }
        };
        std::optional<Passing> passing;
        const auto began = ask("start", with, 30s);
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
        const auto ended = ask("wait", Json::object(), kLong);
        over = true;
        for (auto& one : goes) one.join();
        passing.reset();
        node.close();
        return ended ? ended->value("status", kFailed) : refuse(std::format("how it ended at {} is not known", name), ended.error(), t.json());
    });
}

}  // namespace luban
