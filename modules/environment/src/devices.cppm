// luban.environment.devices: the devices a run can have whose environment gives only what it names. Each is given by a
// program that holds the system's driver, one for each program that uses it (openhal, chapters 11 and 12).
export module luban.environment.devices;

import std;
import luban.subos.core;

export namespace luban {

// The program that gives a device, or why none does. `person`: their home directory.
std::expected<std::string, subos::Problem> provider_of(std::string_view device, const std::string& person);

}  // namespace luban

module :private;

import luban.home;
import luban.home.finding;

namespace luban {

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

}  // namespace luban
