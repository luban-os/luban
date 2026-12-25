// luban.environment.devices: the devices a run can have whose environment gives only what it names. Each is given by a
// program that holds the system's driver, one for each program that uses it (openhal, chapters 11 and 12).
export module luban.environment.devices;

import std;
import luban.subos.core;

export namespace luban {

// The program that gives a device, or why none does. `person`: their home directory.
std::expected<std::string, subos::Problem> provider_of(std::string_view device, const std::string& person);
// Why no device is given to a run of such a kernel here, where none is.
std::optional<subos::Problem> none_for(std::string_view device, subos::Kernel kernel);

}  // namespace luban

module :private;

import luban.home;
import luban.home.finding;
import openkal.exec;

namespace luban {

// A Linux in a machine sees a card's memory where it wants it, by its own pages; a system maps by none smaller than its.
constexpr std::uint64_t kPageOfAMachine = 4096;

std::expected<std::string, subos::Problem> provider_of(std::string_view device, const std::string& person) {
    const auto where = std::format("devices[{}]", device);
    if (device != "gpu") return std::unexpected(subos::Problem{where, "is no device luban gives", "gpu, the graphics cards"});
    // The variable is this program's own, and nothing a run says: what it names is started outside of every environment.
    const Finding find {{}, person};
    auto program = plain(find.set(kCardAt).value_or(std::string{}));
    if (program.empty()) program = find.program("openhal-gpu", {"openhal-gpu", "openhal-gpu.exe"});
    if (there(program)) return program;
    return std::unexpected(subos::Problem{where, "needs a provider of graphics cards, openhal-gpu, which is not here",
                                          std::format("put it on PATH or beside the loader, or name it in {} where luban's services start", kCardAt)});
}

std::optional<subos::Problem> none_for(std::string_view device, subos::Kernel kernel) {
    if (kernel == subos::Kernel::outer || kal_exec_granularity() <= kPageOfAMachine) return std::nullopt;
    return subos::Problem{std::format("devices[{}]", device), "is not given to a Linux of its own on this system, whose pages of memory are larger than that one's",
                          "an environment on this system's kernel"};
}

}  // namespace luban
