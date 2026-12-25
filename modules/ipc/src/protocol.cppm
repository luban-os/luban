// luban.ipc.protocol: what the luban outside an environment and the first program in it (luban-init) say to each other, by
// name. In an environment on this system the first program answers by itself; one in a machine is asked by the supervisor,
// which answers in its place to whoever starts more beside the run's program.
export module luban.ipc.protocol;

import std;
import luban.run.record;

export namespace luban {

// The words luban-init is started with for a run's program: what its programs have through it (`brought_word`), where the
// program is, and its arguments, its own name first.
std::vector<std::string> first_words(const Record& record);
// The word that says it is a machine's first program; what its programs have through it comes after it.
inline constexpr std::string_view kInMachine = "machine";
// `hosts`, reached by its proxy, and the devices of the environment, with commas between them; `none` where there are neither.
inline constexpr std::string_view kHostsWord = "hosts";
// Among them: that it is a system of the person's the program is in, which says who they are there.
inline constexpr std::string_view kSystemWord = "system";
std::string brought_word(const Record& record);
std::vector<std::string> brought_in(std::string_view word);

// The names it answers at, beneath those of its run; the size is of a terminal in a machine.
inline constexpr std::string_view kInsideStart = "inside/start", kInsideWait = "inside/wait", kInsideAsk = "inside/ask-stop",
                                  kInsideResize = "inside/resize";
// A program started beside the first ends with it. One that ends by itself in this time after it is told as it ended,
// any other as one that went with the run; then this long is given for whoever waits to have the answer.
inline constexpr std::chrono::milliseconds kInsideEnds {250}, kInsideTold {500};

// In a machine: what the supervisor asks there, and what it offers.
inline constexpr std::string_view kWithinStart = "within/start", kWithinWait = "within/wait", kWithinStop = "within/stop",
                                  kWithinResize = "within/resize", kWithinEnd = "within/end";
inline constexpr std::string_view kMachineReady = "machine/ready", kMachineStream = "machine/stream", kMachineConnect = "machine/connect";
// The name a machine's Linux has for a path of this system: one that begins with a drive lies beneath `/mnt` there, as
// `C:/work` at `/mnt/c/work`. Every other is the same.
std::string in_a_machine(std::string_view path);
// Where a machine has what its first program is given, one whose root is a system's as well (openkal-linux, src/first.cpp); and
// where the programs inside find their luban.
inline constexpr std::string_view kWithinGiven = "/.first", kGivenInSystem = "/run/.first", kWithinDirectory = "/dev/shm/luban";
inline constexpr std::string_view kWithinTerminal = "openhal-terminal";    // the maker of terminals, among what is given

}  // namespace luban

module :private;

namespace luban {

std::string in_a_machine(std::string_view path) {
    const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    if (path.size() < 2 || path[1] != ':' || !letter(path[0]) || (path.size() > 2 && path[2] != '/')) return std::string{path};
    return std::format("/mnt/{}{}", static_cast<char>(path[0] | 0x20), path.size() == 3 ? std::string_view{} : path.substr(2));
}

std::string brought_word(const Record& r) {
    auto all = r.environment.devices;
    if (by_a_proxy(r.environment)) all.insert(all.begin(), std::string{kHostsWord});
    if (!system_in(r.environment).empty()) all.push_back(std::string{kSystemWord});
    return all.empty() ? "none" : all | std::views::join_with(',') | std::ranges::to<std::string>();
}

std::vector<std::string> brought_in(std::string_view word) {
    return word | std::views::split(',') | std::views::transform([](auto&& one) { return std::ranges::to<std::string>(one); }) | std::ranges::to<std::vector<std::string>>();
}

std::vector<std::string> first_words(const Record& r) {
    auto [path, arguments] = started_through(r.through, r.path, r.arguments);
    std::vector<std::string> words {brought_word(r), std::move(path)};
    words.append_range(std::move(arguments));
    return words;
}

}  // namespace luban
