// luban.cli.attach: a person at the terminal of a run that goes on by itself. The terminal is one a provider makes
// (openhal, chapter 10): what was written last is shown, then what is written, and what is typed is the program's.
// Leaving ends nothing.
export module luban.cli.attach;

import std;
import luban.ipc.client;
import luban.run.record;

export namespace luban {

// Until the run has ended, and then its status; or until the person leaves, and then 0.
int attach(Outside& manager, RunId run, bool json);

// Where a person's keys ask to leave: the place of Ctrl-\ in them, as a terminal sends it or as it does once a program
// has asked it to tell keys apart; nothing where they do not.
std::optional<std::size_t> leaves(std::string_view keys);

// What a run writes, as a person is shown it: without what would move or size their window (`CSI … t`), which speaks
// of the terminal the run is on. `held` keeps a sequence that is cut at the end until the rest of it has come.
std::string without_window_changes(std::string_view written, std::string& held);

}  // namespace luban

module :private;

import luban.cli.output;
import luban.ipc.terminal;
import luban.xbus.node;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;
import mcpplibs.os.terminal;
import openkal.stream;
import openkal.types;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

void show(std::string_view bytes) {
    while (!bytes.empty()) {
        const auto n = kal_stream_write(kal_stdout(), bytes.data(), bytes.size());
        if (n <= 0) return;
        bytes.remove_prefix(static_cast<std::size_t>(n));
    }
}

// What is typed, read by a thread that is waited for by nobody: a read of a terminal is not taken back.
class Typed {
public:
    // The run's terminal as it is reached now, or none; what was typed meanwhile is typed there first.
    void at(std::shared_ptr<xbus::Stream> terminal) {
        const std::scoped_lock held{lock_};
        to_ = std::move(terminal);
        if (to_ && !waiting_.empty() && to_->write(waiting_)) waiting_.clear();
    }
    void type(std::string_view keys) {
        const std::scoped_lock held{lock_};
        if (keys.empty() || (to_ && to_->write(keys))) return;
        if (waiting_.size() + keys.size() <= kMost) waiting_ += keys;
    }
    std::atomic<bool> left { false };

private:
    static constexpr std::size_t  kMost = 64u << 10;
    std::mutex                    lock_;
    std::shared_ptr<xbus::Stream> to_;
    std::string                   waiting_;
};

void type(std::shared_ptr<Typed> typed) {
    std::array<char, 4096> piece {};
    for (;;) {
        const auto n = kal_stream_read(kal_stdin(), piece.data(), piece.size());
        if (n <= 0) break;
        std::string_view keys {piece.data(), static_cast<std::size_t>(n)};
        const auto leave = leaves(keys);
        typed->type(keys.substr(0, leave.value_or(keys.npos)));
        if (leave) break;
    }
    typed->left = true;
}

// What a program may have asked of a terminal, taken back: its other screen, how it tells keys, the mouse and what is
// pasted, and how it is written on.
constexpr std::string_view kAsItWas =
    "\x1b[<99u\x1b[>4m\x1b[?1l\x1b>\x1b[?9l\x1b[?1000l\x1b[?1002l\x1b[?1003l\x1b[?1004l\x1b[?1005l\x1b[?1006l\x1b[?1015l\x1b[?1016l\x1b[?2004l"
    "\x1b[?2026l\x1b[r\x1b[?6l\x1b[?7h\x1b[4l\x1b[?1049l\x1b[?25h\x1b[0 q\x1b[0m";

}  // namespace

std::optional<std::size_t> leaves(std::string_view keys) {
    // By itself; as `CSI 92 ; <modifiers> u` (Ctrl is 5; with it the locks, and whether it is pressed or held); and as
    // `CSI 27 ; <modifiers> ; 92 ~`.
    for (std::size_t at = 0; at < keys.size(); ++at) {
        if (keys[at] == '\x1c') return at;
        if (!keys.substr(at).starts_with("\x1b[")) continue;
        const auto rest = keys.substr(at + 2);
        const auto end  = rest.find_first_not_of("0123456789;:");
        if (end == rest.npos || end == 0 || (rest[end] != 'u' && rest[end] != '~')) continue;
        std::vector<std::vector<int>> numbers;
        for (const auto field : rest.substr(0, end) | std::views::split(';')) {
            auto& parts = numbers.emplace_back();
            for (const auto part : field | std::views::split(':')) {
                int n = 0;
                const std::string_view text {part};
                std::from_chars(text.data(), text.data() + text.size(), n);
                parts.push_back(n);
            }
            if (parts.empty()) parts.push_back(0);
        }
        const bool other = rest[end] == '~' && numbers.size() == 3 && numbers[0].front() == 27;
        const auto key   = other ? numbers[2].front() : rest[end] == 'u' ? numbers.front().front() : 0;
        const auto with  = numbers.size() > 1 ? numbers[1] : std::vector<int>{1};
        constexpr int kLocks = 64 | 128;
        const bool pressed = with.size() < 2 || with[1] != 3;
        if (key == 92 && pressed && ((with.front() - 1) & ~kLocks) == 4) return at;
    }
    return std::nullopt;
}

std::string without_window_changes(std::string_view written, std::string& held) {
    constexpr std::size_t kLongest = 64;    // what is longer is none of these
    std::string out;
    for (const char c : written) {
        if (c == '\x1b') {
            out += std::exchange(held, std::string(1, c));
        } else if (held.empty()) {
            out += c;
        } else if (held.size() < kLongest && (held.size() == 1 ? c == '[' : (c >= '0' && c <= '9') || c == ';')) {
            held += c;
        } else {
            int first = 0;
            if (held.size() > 2) std::from_chars(held.data() + 2, held.data() + held.size(), first);
            // 1 to 10 move, size and stack the window, 24 and more set how many lines it has; the others ask of it or
            // keep its title, and stay.
            if (c != 't' || !((first >= 1 && first <= 10) || first >= 24)) (out += held) += c;
            held.clear();
        }
    }
    return out;
}

int attach(Outside& manager, RunId run, bool json) {
    const auto refuse = [&](const Problems& why) { return luban::refuse("this is not at its terminal", why, json) == kAsked ? kAsked : kFailed; };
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
    // Whoever comes to one that sleeps wakes it.
    if (record->state == State::asleep) {
        if (const auto woken = manager.ask("wake", {{"run", run}, {"variables", os::env::variables()}}); !woken) return refuse(woken.error());
        if (record = known(); !record) return refuse(record.error());
    }
    if (!os::terminal::interactive(os::terminal::stream::in) || !os::terminal::interactive(os::terminal::stream::out))
        return refuse({{"this program", "is not at a terminal itself", {}}});

    auto&      node = *manager.node();
    auto       path = terminal_of(run, record->term);
    auto       size = os::terminal::size();
    const auto resize = [&] {
        if (size) static_cast<void>(node.call(path + "/control", Json{{"op", "resize"}, {"cols", size->columns}, {"rows", size->rows}}.dump(), 2s));
    };
    std::optional<Passing> passing;
    if (auto begun = Passing::begin()) passing.emplace(std::move(*begun));
    else return refuse({{"the terminal", begun.error(), {}}});
    // Said for as long as a person is here: an agent is told of what happens when they have left.
    std::thread([node = manager.node(), what = Json{{"run", run}}.dump()] {
        for (;; std::this_thread::sleep_for(500ms)) static_cast<void>(node->call("runs/attend", what, kLong));
    }).detach();
    const auto asked = os::interrupt::token();
    auto       typed = std::make_shared<Typed>();
    std::thread(type, typed).detach();

    // The way there may be cut while the run goes on: it is taken again, from a cleared screen.
    while (!typed->left && !asked.stop_requested() && record && record->carried()) {
        path = terminal_of(run, record->term);
        resize();
        auto met = node.open(path);
        if (!met) {
            std::this_thread::sleep_for(100ms);
            record = known();
            continue;
        }
        const auto stream = std::make_shared<xbus::Stream>(std::move(*met));
        typed->at(stream);
        show("\x1b[2J\x1b[H");
        // What was written last holds the sizes the run's terminal had. A window that took one would be told to the run
        // as the person's own.
        std::string held;
        while (!typed->left && !asked.stop_requested()) {
            if (const auto chunk = stream->read(200ms)) {
                show(without_window_changes(chunk->bytes, held));
                continue;
            }
            if (stream->ended()) break;
            if (const auto now = os::terminal::size(); now && size && (now->columns != size->columns || now->rows != size->rows)) {
                size = now;
                resize();
            }
        }
        typed->at(nullptr);
        stream->close();
        // The terminal ends a moment before the run is known to have.
        for (int k = 0; k < 50 && !typed->left && (record = known()) && record->carried() && !node.resolve(terminal_of(run, record->term)).transform([](const auto& all) { return !all.empty(); }).value_or(false); ++k)
            std::this_thread::sleep_for(100ms);
    }
    show(kAsItWas);
    show("\r\n");
    passing.reset();
    if (record && !record->active() && record->ending) {
        std::println(std::cerr, "luban: run {} has ended", run);
        return status_of(*record->ending);
    }
    std::println(std::cerr, "luban: run {0} {1}: luban attach {0}", run, record && record->state == State::asleep ? "sleeps" : "goes on");
    return 0;
}

}  // namespace luban
