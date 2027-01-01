// luban.environment.devices: the devices a run can have whose environment gives only what it names. Each is given by a
// program that holds the system's driver, one for each program that uses it (openhal, chapters 11 and 12).
export module luban.environment.devices;

import std;
import luban.subos.core;

export namespace luban {

// The first word of luban where it stands between a run and a device of another computer (luban.cli.sharing): before the node, the devices
// and for whom; and, where the device is, before the devices, what that computer is called and a title for a window.
inline constexpr std::string_view kBorrow = "__borrow", kLend = "__lend";
// The program that gives a device, or why none does. `person`: their home directory.
std::expected<std::string, subos::Problem> provider_of(std::string_view device, const std::string& person);
// How that program is started for one that uses the device, whose connection to it is its input.
struct Providing {
    std::string              program, named;    // `named`: as what, where one file is several programs
    std::vector<std::string> arguments;
    std::vector<std::pair<std::string, std::optional<std::string>>> variables;
};
// `has`: every device of the run; `whose`: the environment that holds the program, which a window's title says, or empty; `by`: for whom it
// is, which is told where the device is another computer's.
std::expected<Providing, subos::Problem> providing(std::string_view device, std::span<const std::string> has, const std::string& whose, const std::string& person, const std::string& by = {});
// Why no device is given to a run of such a kernel here, where none is.
std::optional<subos::Problem> none_for(std::string_view device, subos::Kernel kernel);

}  // namespace luban

module :private;

import luban.home.programs;
import luban.home;
import luban.home.devices;
import luban.home.finding;
import openkal.exec;

namespace luban {

// A Linux in a machine sees a card's memory where it wants it, by its own pages; a system maps by none smaller than its.
constexpr std::uint64_t kPageOfAMachine = 4096;

std::expected<std::string, subos::Problem> provider_of(std::string_view name, const std::string& person) {
    const auto where = std::format("devices[{}]", name);
    const auto* const one = device(name);
    if (!one) {
        const auto all = kDevices | std::views::filter([](const Device& d) { return !d.name.starts_with(kWindows); })
                       | std::views::transform([](const Device& d) { return std::format("{}, {}", d.name, d.is); }) | std::views::join_with(std::string_view{"; "}) | std::ranges::to<std::string>();
        return std::unexpected(subos::Problem{where, "is no device luban gives", all});
    }
    if (one->name == kVirtualWindows) return std::string{};    // a service of luban's has them
    if (!node_of(name).empty()) return command_of(Part::luban).front();    // which has it lent (luban.cli.sharing)
    // The variable is this program's own, and nothing a run says: what it names is started outside of every environment.
    const Finding find {{}, person};
    const auto    name_of = [&](std::string_view ending) { return std::format("{}{}", one->provider, ending); };
    const auto    image = name_of(".oke"), program = name_of(".exe");
    auto at = plain(find.set(one->variable).value_or(std::string{}));
    if (at.empty() && one->name == kWindows) at = in_one_file();
    if (at.empty()) at = find.program(one->provider, {one->provider, program, image});
    if (there(at)) return at;
    return std::unexpected(subos::Problem{where, std::format("needs a provider of it, {}, which is not here", one->provider),
                                          std::format("put it on PATH or beside the loader, or name it in {} where luban's services start", one->variable)});
}

std::expected<Providing, subos::Problem> providing(std::string_view name, std::span<const std::string> has, const std::string& whose, const std::string& person, const std::string& by) {
    const auto as      = given_as(has, name).value_or(std::string{name});
    const auto program = provider_of(as, person);
    if (!program) return std::unexpected(program.error());
    const auto& one = *device(name);
    if (const auto node = node_of(as); !node.empty()) {
        const auto command = command_of(Part::luban, {std::string{kBorrow}, std::string{node}, with_it(one, has) | std::views::join_with(',') | std::ranges::to<std::string>(), by});
        return Providing{.program = command.front(), .named = {}, .arguments = {command.begin() + 1, command.end()}, .variables = {}};
    }
    Providing   out {.program = *program, .named = {}, .arguments = {}, .variables = {}};
    if (out.program == in_one_file()) out.named = one.provider;
    if (const auto parts = parts_of(one, has); !parts.empty()) out.arguments.push_back("--parts=" + parts);
    if (name != kWindows) return out;
    // Windows are told whose they are, and have their screen from its provider.
    if (!whose.empty()) out.arguments.push_back("--confined=" + whose);
    const auto screen = provider_of("display", person);
    if (!screen) return std::unexpected(screen.error());
    out.variables.emplace_back("OPENHAL_DISPLAY", *screen);
    return out;
}

std::optional<subos::Problem> none_for(std::string_view name, subos::Kernel kernel) {
    if (kernel == subos::Kernel::outer) return std::nullopt;
    const auto where = std::format("devices[{}]", name);
    if (name.starts_with(kWindows)) return subos::Problem{where, "are not given to a Linux of its own yet", "devices = [\"display\", \"input\"]: a screen, which its own desktop has windows on"};
    if (name == "gamepad" || name == "codec") return subos::Problem{where, "is not given to a Linux of its own yet", "an environment on this system's kernel"};
    if (name != "gpu" || kal_exec_granularity() <= kPageOfAMachine) return std::nullopt;
    return subos::Problem{where, "is not given to a Linux of its own on this system, whose pages of memory are larger than that one's",
                          "an environment on this system's kernel"};
}

}  // namespace luban
