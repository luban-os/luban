// luban.cli.native: on macOS and Windows no system is made by this luban yet, and its package brings `luban-native`, which has a Linux
// machine for all of them (native/). What is of systems goes to that as it was typed, with this program's streams and its status.
// Where the package brings none nothing is handed on. This file goes with native/.
export module luban.cli.native;

import std;

export namespace luban {

// Its status, where there is one and `command` is of systems: always, or because the words name one (`names_a_system`).
std::optional<int> handed_on(std::string_view command, bool names_a_system, const std::vector<std::string>& words);

}  // namespace luban

module :private;

import luban.cli.output;
import luban.ipc.protocol;
import luban.home;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;
import mcpplibs.os.process;
import mcpplibs.os.terminal;

namespace luban {

namespace os = mcpplibs::os;

namespace {

constexpr std::array<std::string_view, 12> kOfSystems {"new", "ls", "search", "status", "config", "history", "upgrade", "rollback", "export", "import", "write", "rm"};

// $LUBAN_NATIVE, else beside this image or in the `bin` of the directory it was laid out in. One that is merely on the path is of
// another luban.
std::optional<std::string> native() {
    if (const auto said = os::env::get("LUBAN_NATIVE"); said && !said->empty()) return plain(*said);
    const auto image = os::env::image();
    if (!image) return std::nullopt;
    auto at = plain(image->string());
    for (int up = 0; up < 3 && at.contains('/'); ++up) {
        at.erase(at.rfind('/'));
        for (const auto* name : {"/luban-native", "/bin/luban-native", "/luban-native.exe", "/bin/luban-native.exe"}) {
            std::error_code none;
            if (std::filesystem::is_regular_file(at + name, none)) return at + name;
        }
    }
    return std::nullopt;
}

}  // namespace

std::optional<int> handed_on(std::string_view command, bool names_a_system, const std::vector<std::string>& words) {
    if (!names_a_system && !std::ranges::contains(kOfSystems, command)) return std::nullopt;
    const auto program = native();
    if (!program) return std::nullopt;
    os::process::spawn_options how {.program = *program, .args = words, .argv0 = "luban"};
    how.in = how.out = how.err = os::process::stdio::inherit;
    // The terminal's requests reach both; this program waits for the answer of the other.
    static_cast<void>(os::interrupt::requested());
    auto started = os::process::process::spawn(how);
    if (!started) return say("this command is luban-native's here, which was not started", {{*program, started.error().message(), {}}}), kNotStarted;
    const std::stop_callback ask {os::interrupt::token(), [&] {
        if (!os::terminal::interactive(os::terminal::stream::in)) started->terminate();
    }};
    const auto ended = started->wait();
    return ended ? ended->shell_code() : kFailed;
}

}  // namespace luban
