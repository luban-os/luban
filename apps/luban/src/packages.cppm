// luban.cli.packages: `luban __packages <system> [--at-a-terminal] <words>`, xlings for a system of the person's: started by the
// manager of runs for a program in that system, with its streams. What is asked is of that system, or of what every system has its
// packages from, or it is not done. Who asks at a terminal holds it raw, so xlings is run on one of its own, joined to it.
export module luban.cli.packages;

import std;

export namespace luban {

int change_packages(std::vector<std::string> words);

// Why these words, `install make`, are not for the system they come from; empty where they are.
std::string not_of_a_system(std::span<const std::string> words);

}  // namespace luban

module :private;

import luban.environment.packages;
import luban.home;
import luban.ipc.client;
import luban.ipc.protocol;
import luban.ipc.terminal;
import luban.run.record;
import luban.systems;
import luban.cli.became;
import luban.cli.systems;
import luban.cli.output;
import mcpplibs.os.interrupt;
import mcpplibs.os.process;
import mcpplibs.os.terminal;

namespace luban {

namespace os = mcpplibs::os;

// Packages are kept for whoever asks for them, a project in the system, and no system is changed.
constexpr std::string_view kKept = "__store-add";

namespace {

// `how` run on a terminal of its own, joined to this program's streams, and what it ended with. Nothing where none can be made.
std::optional<int> on_its_own_terminal(const Home& home, const os::process::spawn_options& how, std::stop_token asked) {
    if (!no_terminals().empty()) return std::nullopt;
    const auto outside = Outside::manager(home);
    if (!outside) return std::nullopt;
    TerminalSize size;
    if (const auto here = os::terminal::size()) size = {static_cast<std::uint16_t>(here->columns), static_cast<std::uint16_t>(here->rows)};
    const auto at = std::format("device/terminal/packages-{:08x}", std::random_device{}());
    std::vector<std::string> command {how.program};
    command.append_range(how.args);
    auto made = start_on_a_terminal(Elsewhere{.bus = stream_in(home.bus()).where, .work = how.cwd, .variables = how.env}, at, size, command);
    if (!made) return std::nullopt;
    const std::stop_callback ends {asked, [&] { made->end_unit(); }};
    if (!join_terminal(*outside->node(), at, size, std::chrono::seconds{10})) return made->end_unit(), std::nullopt;
    const auto ended = made->wait();
    return ended ? ended->shell_code() : kFailed;
}

}  // namespace

std::string not_of_a_system(std::span<const std::string> words) {
    static constexpr std::string_view changes[] = {"install", "remove", "use", kKept};
    // The others name another place than the system, or are about more than it.
    static constexpr std::string_view options[] = {"-y", "--yes", "-u", "--use", "-q", "--quiet", "-v", "--verbose", "--agent", "--no-declare", "--reconfig", "--force", "--all", "--strict", "--dry-run"};
    if (words.empty() || !std::ranges::contains(changes, words.front())) return "installs, removes and chooses packages there, and nothing else";
    // A package is named, as an index of the system's has it. One in a file would be whoever's wrote that, and does its work outside.
    const auto named = [](std::string_view word) {
        return !word.empty() && std::ranges::all_of(word, [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || std::string_view{":@._+-"}.contains(c); })
            && !word.starts_with('.') && !word.ends_with(".lua");
    };
    for (const auto& w : words | std::views::drop(1)) {
        if (w.starts_with('-') && !std::ranges::contains(options, w)) return std::format("is asked for that system alone, and `{}` is not of it", w);
        if (!w.starts_with('-') && !named(w)) return std::format("takes a package by its name, and `{}` is none", w);
    }
    // Without one a project is meant, and nobody says which.
    if (std::ranges::all_of(words | std::views::drop(1), [](const std::string& w) { return w.starts_with('-'); })) return "takes a package by its name, and none is named: a project is not set up in a system yet";
    return {};
}

int change_packages(std::vector<std::string> words) {
    if (words.size() < 2) return 2;
    const auto system = words.front();
    words.erase(words.begin());
    const bool at_a_terminal = words.front() == kAtATerminal;
    if (at_a_terminal) words.erase(words.begin()), lines_return();
    if (const auto why = not_of_a_system(words); !why.empty()) return tell_why("nothing was changed", {{"xlings in a system", why, {}}}), kNo;
    const auto home = Home::of_this_person();
    if (!home) return kFailed;
    const Systems systems {*home};
    const auto    xlings = systems.at_work();
    if (!xlings) return tell_why("nothing was changed", xlings.error()), kNotStarted;
    // `use` has no word for the system, and takes the one it is started in; what is only kept is of none.
    if (words.front() != "use" && words.front() != kKept) words.insert_range(words.begin() + 1, std::vector<std::string>{"--subos", system});
    const auto command = xlings->command(words);
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.env = {{"XLINGS_HOME", xlings->directory()}, {"XLINGS_ACTIVE_SUBOS", system}, {std::string{kOutside}, std::nullopt}};
    how.cwd = xlings->directory();    // no project is meant, and there is none
    how.in = how.out = how.err = os::process::stdio::inherit;
    static_cast<void>(os::interrupt::requested());
    const auto generation = [&] { return systems.standing(system).transform([](const Standing& is) { return is.generation; }).value_or(0); };
    const int  before     = generation();
    std::optional<int> status;
    if (at_a_terminal) status = on_its_own_terminal(*home, how, os::interrupt::token());
    if (!status) {
        auto started = os::process::process::spawn(how);
        if (!started) return tell_why("nothing was changed", {{command.front(), started.error().message(), {}}}), kNotStarted;
        const std::stop_callback ask {os::interrupt::token(), [&] { started->terminate(); }};
        const auto ended = started->wait();
        status = ended ? ended->shell_code() : kFailed;
    }
    // What xlings did there is another generation of it.
    const int now = generation();
    if (now != before) remove_old_generations(*home, system);
    if (now != before) tell(Stream::Err, "{} is on generation {} now. This run goes on with the one it began with: what is new is found in it, and another version of what it had in the next run", system, now);
    return told(*home, {words.front(), system, now == before ? Became::nothing : Became::changed}, *status);
}

}  // namespace luban
