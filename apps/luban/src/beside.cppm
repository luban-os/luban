// luban.cli.beside: a program beside the one of a run that goes on, on its loopback and among its programs, where the run has a
// luban of its own in its environment: with this program's streams and its terminal, until it has ended.
export module luban.cli.beside;

import std;
import luban.ipc.client;

export namespace luban {

// The status it ends with, or a shell's where it did not start. `with`: its `path` there, its `arguments`, the directory it starts
// in (`work`), and `variables` where the run's own are not meant.
int start_beside(Outside& manager, const Record& record, Json with, bool json);

}  // namespace luban

module :private;

import luban.cli.output;
import luban.ipc.protocol;
import luban.ipc.streams;
import luban.ipc.terminal;
import openbus;
import mcpplibs.os.interrupt;
import mcpplibs.os.terminal;

namespace luban {

namespace os = mcpplibs::os;

int start_beside(Outside& manager, const Record& record, Json with, bool json) {
    const auto at = [&](std::string_view name) { return std::format("run/{}/{}", record.id, name); };
    // A program in a machine has its streams carried to it: at a terminal it is given one of its own there, and what is
    // typed goes to it as it is.
    const bool in_a_machine = record.environment.kernel != subos::Kernel::outer;
    auto size = in_a_machine && os::terminal::interactive(os::terminal::stream::in) && os::terminal::interactive(os::terminal::stream::out)
                    ? os::terminal::size()
                    : std::nullopt;
    std::optional<Passing> passing;
    if (size) {
        with["terminal"] = {{"columns", size->columns}, {"rows", size->rows}};
        if (auto begun = Passing::begin()) passing.emplace(std::move(*begun));
    }
    Lent streams {{.piped = in_a_machine}};
    // The terminal is as it was before anything is said there.
    const auto gives = [&](std::string_view what, const Problems& why, int status) {
        streams.over();
        passing.reset();
        return refuse(what, why, json), status;
    };
    auto&      node = *manager.node();
    const auto what = with.dump(-1, ' ', false, Json::error_handler_t::replace);
    const auto ask_it = [&] { return node.call_with(at(kInsideStart), what, streams.handles(), std::chrono::seconds{30}); };
    auto said = ask_it();
    // The luban there answers a moment after its run has begun.
    for (const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{5}; !said && said.error().code == openbus::ErrorCode::not_found && std::chrono::steady_clock::now() < until; said = ask_it()) {
        const auto now = manager.ask("show", {{"run", record.id}});
        if (!now || now->value("state", std::string{}) == name_of(State::ended)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
    }
    if (!said) return gives("nothing was started", {{std::format("run {}", record.id), "has no luban in its environment that answers", {}}}, kFailed);
    const auto started = joined(*said, nullptr);
    if (!started) return gives("nothing was started", started.error(), kNotStarted);
    const auto which = started->dump();
    std::jthread asking;
    const std::stop_callback ask {os::interrupt::token(), [&] { asking = std::jthread([&] { static_cast<void>(node.call(at(kInsideAsk), which)); }); }};
    std::jthread resizing;
    if (size)
        resizing = std::jthread([&, number = started->value("number", std::uint64_t{0})](std::stop_token over) {
            while (!over.stop_requested()) {
                std::this_thread::sleep_for(std::chrono::milliseconds{100});
                const auto now = os::terminal::size();
                if (!now || (now->columns == size->columns && now->rows == size->rows)) continue;
                size = now;
                static_cast<void>(node.call(at(kInsideResize), Json{{"number", number}, {"columns", now->columns}, {"rows", now->rows}}.dump()));
            }
        });
    const auto went = [&] { return gives("the program was ended", {{std::format("run {}", record.id), "has ended, and what was started beside its program with it", {}}}, kWentWithTheRun); };
    for (;;) {
        auto told = node.call_with(at(kInsideWait), which, {}, std::chrono::seconds{30});
        if (!told) {
            // The run has ended, or whoever carries this between the two has, and comes again.
            const auto now = manager.ask("show", {{"run", record.id}});
            if (!now || now->value("state", std::string{}) == name_of(State::ended)) return went();
            std::this_thread::sleep_for(std::chrono::milliseconds{100});
            continue;
        }
        const auto ended = joined(*told, nullptr);
        if (!ended) return gives("how it ended is not known", ended.error(), kFailed);
        if (ended->contains("status")) return streams.over(), (*ended)["status"].get<int>();
        if (ended->contains("went")) return went();
    }
}

}  // namespace luban
