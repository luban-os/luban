// luban.run.terminal: a terminal for a run that goes on by itself. A program of its own makes it (openhal, chapter 10):
// the run's guard is started on it, so the run has one terminal from its start to its end, and a person comes to it
// and leaves it over the bus. What was written last is kept for whoever comes.
export module luban.run.terminal;

import std;
export import luban.run.asking;
export import mcpplibs.os.process;
import mcpplibs.os.terminal;

export namespace luban::run {

// Where the terminal of a run is offered; what is asked of it (its size) goes to `/control` beneath.
std::string terminal_of(RunId run);

struct TerminalSize {
    std::uint16_t columns { 120 }, rows { 40 };
};

// Why no terminal can be made here; empty where one can.
std::string no_terminals();
// Starts `command` on a terminal offered at that name, and returns once it can be come to; else why there is none.
// The program that is returned ends when `command` has, with its status.
std::expected<mcpplibs::os::process::process, std::string>
start_on_a_terminal(const Home& home, RunId run, TerminalSize size, const std::vector<std::string>& command);

// This program's terminal while it is another program's: what is typed goes there as it is, and what that writes is shown
// as it is, on a system that must be asked to obey control sequences as well. It is left as it was.
class Passing {
public:
    static std::expected<Passing, std::string> begin();

private:
    mcpplibs::os::terminal::kept_mode before_;
    mcpplibs::os::terminal::raw_mode  raw_;
};

// What was written on it last, as text and at most so many bytes, from the start of a line. It is there for a moment after
// the run has ended; empty where nothing was written, or nobody offers it.
std::string written_last(xbus::Node& node, RunId run, std::size_t most);
// What a terminal was sent, as lines: without colours and without what a line held before it was written over.
std::string as_text(std::string_view written);

}  // namespace luban::run

module :private;

import mcpplibs.os.env;

namespace luban::run {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

constexpr std::string_view kMaker = "openhal-terminal", kReady = "ready\n";
constexpr auto             kPatience = 15s;    // it waits for a bus itself, and says when there is none

// Beside the loader of this program, as a package of luban has it, or on the path.
std::optional<std::filesystem::path> maker() {
    std::vector<std::filesystem::path> in;
    if (const auto loader = os::env::loader()) in.push_back(loader->parent_path());
    in.append_range(os::env::search_path());
    return os::env::find_executable(kMaker, os::env::join_list(in));
}

}  // namespace

std::string terminal_of(RunId run) { return std::format("device/terminal/{}", run); }

std::string no_terminals() { return maker() ? "" : std::format("{} is not here, which makes terminals", kMaker); }

std::expected<os::process::process, std::string>
start_on_a_terminal(const Home& home, RunId run, TerminalSize size, const std::vector<std::string>& command) {
    const auto program = maker();
    if (!program) return std::unexpected(no_terminals());
    os::process::spawn_options how {.program = *program,
                                    .args    = {"--bus", stream_in(home.bus()).where, "--as", terminal_of(run), "--size",
                                                std::format("{}x{}", size.columns, size.rows), "--"}};
    how.args.append_range(command);
    how.cwd      = home.root;
    how.in       = os::process::stdio::null;
    how.own_unit = true;
    auto started = os::process::process::spawn(how);
    if (!started) return std::unexpected(std::format("{} cannot be started: {}", program->string(), started.error().message()));
    std::string said;
    for (const auto until = std::chrono::steady_clock::now() + kPatience; !said.ends_with(kReady);) {
        const auto piece = started->read_output_for(200ms);
        if (piece && *piece && !(*piece)->empty()) said += **piece;
        else if (!piece || *piece || std::chrono::steady_clock::now() > until) {
            // It has ended, or does not answer: what it says is why.
            started->end_unit();
            const auto why = started->read_error().value_or(std::string{});
            return std::unexpected(why.empty() ? std::format("{} did not start a terminal", kMaker) : why.substr(0, why.find('\n')));
        }
    }
    return std::move(*started);
}

std::expected<Passing, std::string> Passing::begin() {
    Passing out;
    if (auto before = os::terminal::kept_mode::keep()) out.before_ = std::move(*before);
    static_cast<void>(os::terminal::sequences(os::terminal::stream::out));
    auto raw = os::terminal::raw_mode::enter({.keep_interrupt = false, .pass_output = true});
    if (!raw) return std::unexpected(raw.error().message());
    out.raw_ = std::move(*raw);
    return out;
}

std::string written_last(xbus::Node& node, RunId run, std::size_t most) {
    constexpr std::size_t kAll = 1024 * 1024;
    auto stream = node.open(terminal_of(run));
    if (!stream) return {};
    std::string written;
    // What was kept comes at once; a program that still writes is not waited for.
    while (written.size() < kAll) {
        const auto piece = stream->read(written.empty() ? 1000ms : 100ms);
        if (!piece) break;
        written += piece->bytes;
    }
    stream->close();
    auto text = as_text(written);
    if (text.size() <= most) return text;
    auto from = text.size() - most;
    if (const auto line = text.find('\n', from); line != text.npos) from = line + 1;
    while (from < text.size() && (static_cast<unsigned char>(text[from]) & 0xc0) == 0x80) ++from;
    return text.substr(from);
}

std::string as_text(std::string_view written) {
    std::string out;
    std::size_t line = 0;          // where the present one begins
    bool        again = false;     // the cursor is at its beginning
    const auto ends = [&] {
        while (out.size() > line && out.back() == ' ') out.pop_back();
        if (out.size() > line || !(out.empty() || out.ends_with("\n\n"))) out += '\n';    // of empty lines one is enough
        line  = out.size();
        again = false;
    };
    for (std::size_t i = 0; i < written.size(); ++i) {
        const char c = written[i];
        if (c == '\x1b') {
            const char kind = ++i < written.size() ? written[i] : '\0';
            if (kind == '[') {
                while (++i < written.size() && !(written[i] >= '@' && written[i] <= '~')) {}
                // The cursor goes elsewhere: what comes is no part of this line.
                if (i < written.size() && out.size() > line && std::string_view{"ABEFHJdf"}.contains(written[i])) ends();
            } else if (std::string_view{"]PX^_"}.contains(kind)) {
                while (++i < written.size() && written[i] != '\a' && !(written[i] == '\\' && written[i - 1] == '\x1b')) {}
            } else {
                while (i < written.size() && written[i] >= ' ' && written[i] <= '/') ++i;
            }
        } else if (c == '\n') ends();
        else if (c == '\r') again = true;
        else if (c == '\b') {
            while (out.size() > line && (static_cast<unsigned char>(out.back()) & 0xc0) == 0x80) out.pop_back();
            if (out.size() > line) out.pop_back();
        } else if (c == '\t' || static_cast<unsigned char>(c) >= ' ') {
            if (std::exchange(again, false)) out.resize(line);
            if (c != '\x7f') out += c;
        }
    }
    ends();
    while (out.ends_with('\n')) out.pop_back();
    return out;
}

}  // namespace luban::run
