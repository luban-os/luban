// luban.run.first: what the luban outside an environment and the first program in it (luban-init) say to each other, by
// name. In an environment on this system the first program answers by itself; one in a machine is asked by the guard,
// which answers in its place to whoever starts more beside the run's program.
export module luban.run.first;

import std;
import luban.run.record;

export namespace luban::run {

// The words luban-init is started with for a run's program: whether hosts are named, where the program is, and its
// arguments, its own name first.
std::vector<std::string> first_words(const Record& record);
// The word that says it is a machine's first program; whether hosts are named comes after it.
inline constexpr std::string_view kInMachine = "machine";
std::string hosts_word(const Record& record);

// The names it answers at, beneath those of its run; the size is of a terminal in a machine.
inline constexpr std::string_view kInsideStart = "inside/start", kInsideWait = "inside/wait", kInsideAsk = "inside/ask-stop",
                                  kInsideResize = "inside/resize";
// A program started beside the first ends with it. One that ends by itself in this time after it is told as it ended,
// any other as one that went with the run; then this long is given for whoever waits to have the answer.
inline constexpr std::chrono::milliseconds kInsideEnds {250}, kInsideTold {500};

// In a machine: what the guard asks there, and what it offers.
inline constexpr std::string_view kWithinStart = "within/start", kWithinWait = "within/wait", kWithinStop = "within/stop",
                                  kWithinResize = "within/resize", kWithinEnd = "within/end";
inline constexpr std::string_view kMachineReady = "machine/ready", kMachineStream = "machine/stream", kMachineConnect = "machine/connect";
// Where a machine has what its first program is given, and where the programs inside find their luban.
inline constexpr std::string_view kWithinGiven = "/.first", kWithinDirectory = "/dev/shm/luban";
inline constexpr std::string_view kWithinTerminal = "openhal-terminal";    // the maker of terminals, among what is given

}  // namespace luban::run

module :private;

namespace luban::run {

std::string hosts_word(const Record& r) { return r.environment.network == subos::Network::named ? "hosts" : "none"; }

std::vector<std::string> first_words(const Record& r) {
    auto [path, arguments] = started_through(r.through, r.path, r.arguments);
    std::vector<std::string> words {hosts_word(r), std::move(path)};
    words.append_range(std::move(arguments));
    return words;
}

}  // namespace luban::run
