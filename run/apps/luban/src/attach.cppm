// luban.run.attach: a person at the terminal of a run that goes on by itself. The terminal is one a provider makes
// (openhal, chapter 10): what was written last is shown, then what is written, and what is typed is the program's.
// Leaving ends nothing.
export module luban.run.attach;

import std;
import luban.run.asking;
import luban.run.record;

export namespace luban::run {

// Until the run has ended, and then its status; or until the person leaves, and then 0.
int attach(Outside& manager, RunId run, bool json);

// Where the terminal of a run is offered.
std::string terminal_of(RunId run);

}  // namespace luban::run

module :private;

import luban.run.guard;
import luban.xbus.node;
import mcpplibs.os.interrupt;
import mcpplibs.os.terminal;
import openkal.stream;
import openkal.types;

namespace luban::run {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

constexpr char kLeave = '\x1c';    // Ctrl-\, which a terminal otherwise ends a program with

void show(std::string_view bytes) {
    while (!bytes.empty()) {
        const auto n = kal_stream_write(kal_stdout(), bytes.data(), bytes.size());
        if (n <= 0) return;
        bytes.remove_prefix(static_cast<std::size_t>(n));
    }
}

// What is typed, read by a thread that is waited for by nobody: a read of a terminal is not taken back.
struct Typed {
    std::mutex                    lock;
    std::shared_ptr<xbus::Stream> to;    // the terminal there is now
    std::atomic<bool>             left { false };
};

void type(std::shared_ptr<Typed> typed) {
    std::array<char, 4096> piece {};
    for (;;) {
        const auto n = kal_stream_read(kal_stdin(), piece.data(), piece.size());
        if (n <= 0) break;
        std::string_view keys {piece.data(), static_cast<std::size_t>(n)};
        const auto leave = keys.find(kLeave);
        keys = keys.substr(0, leave);
        std::shared_ptr<xbus::Stream> to;
        {
            const std::scoped_lock held{typed->lock};
            to = typed->to;
        }
        if (to && !keys.empty()) static_cast<void>(to->write(keys));
        if (leave != keys.npos) break;
    }
    typed->left = true;
}

}  // namespace

std::string terminal_of(RunId run) { return std::format("device/terminal/{}", run); }

int attach(Outside& manager, RunId run, bool json) {
    const auto refuse = [&](const Problems& why) {
        if (json) std::println("{}", body_of(std::unexpected(why)));
        else say("this is not at its terminal", why);
        return kFailed;
    };
    const auto of = std::format("run {}", run);
    const auto known = [&] { return manager.ask("show", {{"run", run}}).and_then([&](const Json& j) -> std::expected<Record, Problems> {
        auto r = read_record(j);
        if (r) return std::move(*r);
        return refused(of, r.error());
    }); };
    auto record = known();
    if (!record) return refuse(record.error());
    if (record->active() && !record->terminal)
        return refuse({{of, "has no terminal to join: it was started at one, or nothing here makes them", "start it with luban run --detach"}});
    if (!record->active()) return refuse({{of, "has ended", std::format("luban show {}", run)}});
    if (!os::terminal::interactive(os::terminal::stream::in) || !os::terminal::interactive(os::terminal::stream::out))
        return refuse({{"this program", "is not at a terminal itself", {}}});

    auto&      node = *manager.node();
    const auto path = terminal_of(run), control = path + "/control";
    auto       size = os::terminal::size();
    const auto resize = [&] {
        if (size) static_cast<void>(node.call(control, Json{{"op", "resize"}, {"cols", size->columns}, {"rows", size->rows}}.dump(), 2s));
    };
    auto raw = os::terminal::raw_mode::enter({.keep_interrupt = false, .pass_output = true});
    if (!raw) return refuse({{"the terminal", raw.error().message(), {}}});
    const auto asked = os::interrupt::token();
    auto       typed = std::make_shared<Typed>();
    std::thread(type, typed).detach();
    show(std::format("\x1b[2J\x1b[H\x1b]0;run {}\x07", run));

    // The way there may be cut while the run goes on: it is taken again, from a cleared screen.
    while (!typed->left && !asked.stop_requested() && record && record->active()) {
        resize();
        auto met = node.open(path);
        if (!met) {
            std::this_thread::sleep_for(100ms);
            record = known();
            continue;
        }
        const auto stream = std::make_shared<xbus::Stream>(std::move(*met));
        {
            const std::scoped_lock held{typed->lock};
            typed->to = stream;
        }
        show("\x1b[2J\x1b[H");
        while (!typed->left && !asked.stop_requested()) {
            if (const auto chunk = stream->read(200ms)) {
                show(chunk->bytes);
                continue;
            }
            if (stream->ended()) break;
            if (const auto now = os::terminal::size(); now && size && (now->columns != size->columns || now->rows != size->rows)) {
                size = now;
                resize();
            }
        }
        {
            const std::scoped_lock held{typed->lock};
            typed->to = nullptr;
        }
        stream->close();
        // The terminal ends a moment before the run is known to have.
        for (int k = 0; k < 50 && !typed->left && (record = known()) && record->active() && !node.resolve(path).transform([](const auto& all) { return !all.empty(); }).value_or(false); ++k)
            std::this_thread::sleep_for(100ms);
    }
    // What the program had asked of the terminal is taken back: its other screen, its keys, the cursor.
    show("\x1b[?1049l\x1b[?2004l\x1b[?1000l\x1b[?1002l\x1b[?1003l\x1b[?1006l\x1b[?25h\x1b[0m\r\n");
    raw = {};
    if (record && !record->active() && record->ending) {
        std::println(std::cerr, "luban: run {} has ended", run);
        return status_of(*record->ending);
    }
    std::println(std::cerr, "luban: run {0} goes on: luban attach {0}", run);
    return 0;
}

}  // namespace luban::run
