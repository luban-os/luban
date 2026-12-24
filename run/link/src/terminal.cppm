// luban.run.terminal: a terminal for a run that goes on by itself. A program of its own makes it (openhal, chapter 10):
// the run's guard is started on it, so the run has one terminal from its start to its end, and a person comes to it
// and leaves it over the bus. What was written last is kept for whoever comes.
export module luban.run.terminal;

import std;
export import luban.run.asking;
export import mcpplibs.os.process;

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

}  // namespace luban::run
