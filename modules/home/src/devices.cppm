// luban.home.devices: what of this computer a run can be given to use, as data: a card, a screen, sound, windows. Each is given by a
// program of its own, a provider, which is started for one program of the run and has the system's driver (openhal, §3.5; opensal,
// §2.1). A program finds it by a variable. Several of one provider are parts of one conversation.
export module luban.home.devices;

import std;

export namespace luban {

struct Device {
    std::string_view name;        // as an environment has it
    std::string_view variable;    // where a program finds its provider, and where luban's services do: a file there, or a name to connect to
    std::string_view provider;    // the program
    std::string_view parts;       // of what that gives; empty: all of it
    std::string_view is;          // for a person
    std::string_view lends {};    // what it is to lend it to another computer (luban.authority.verbs); empty: it is not lent
};
// The windows of a run, which a definition says by `windows`: `true`, and `"virtual"`: in memory, for whoever started the run.
inline constexpr std::string_view kWindows = "windows", kVirtualWindows = "windows=virtual";
inline constexpr Device kDevices[] = {
    {"gpu", "OPENHAL_GPU", "openhal-gpu", "", "the graphics cards"},
    {"display", "OPENHAL_DISPLAY", "openhal-display", "hosted,pointers,text", "a screen: a window here, as a desktop within this one has", "screen.lend"},
    {"input", "OPENHAL_DISPLAY", "openhal-display", "input,layout", "the keyboard, the pointer and what else is typed and pointed with on that screen", "input.lend"},
    {"gamepad", "OPENHAL_DISPLAY", "openhal-display", "gamepad", "the gamepads", "input.lend"},
    {"audio", "OPENHAL_AUDIO", "openhal-audio", "play", "sound that is played", "sound.lend"},
    {"microphone", "OPENHAL_AUDIO", "openhal-audio", "record", "sound that is recorded", "microphone.lend"},
    {"codec", "OPENHAL_CODEC", "openhal-codec", "", "video that is encoded and decoded, by the system's hardware where there is some"},
    {kWindows, "OPENSAL", "osal", "", "windows"},
    {kVirtualWindows, "OPENSAL", "osal", "", "windows nobody sees"},
};
const Device* device(std::string_view name);
// A device may be another computer's of the owner's, `audio@study`: what is heard and recorded, and a screen with what is typed and pointed
// with there. Everything one provider gives is of one computer. The node, or nothing of one of this computer.
std::string_view node_of(std::string_view name);
// As a run has the device of this name: itself, or that of another computer; nothing where it has none.
std::optional<std::string> given_as(std::span<const std::string> has, std::string_view name);
// The provider several of these are to be of, where they are of more than one computer.
std::optional<std::string_view> of_several(std::span<const std::string> has);
// What a person's desktop and sound are found by: of whoever started the run, for luban's services may have been started elsewhere.
inline constexpr std::array<std::string_view, 9> kDesktop {"DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "XDG_RUNTIME_DIR", "XDG_SESSION_TYPE", "XDG_CURRENT_DESKTOP",
                                                          "DBUS_SESSION_BUS_ADDRESS", "PULSE_SERVER", "PULSE_COOKIE"};
// Of what a run has, what one conversation with the provider of `one` gives: the devices, and their parts with commas between them, of which
// none are all.
std::vector<std::string> with_it(const Device& one, std::span<const std::string> has);
std::string parts_of(const Device& one, std::span<const std::string> has);
// The first device of each provider among those a run has: a program of it connects there for all of that one's.
std::vector<const Device*> by_provider(std::span<const std::string> has);

}  // namespace luban

module :private;

namespace luban {

namespace {
std::string_view kind_of(std::string_view name) { return name.substr(0, name.find('@')); }
}  // namespace

const Device* device(std::string_view name) {
    const auto it = std::ranges::find(kDevices, kind_of(name), &Device::name);
    return it == std::end(kDevices) || (name.contains('@') && (it->lends.empty() || node_of(name).empty())) ? nullptr : it;
}

std::string_view node_of(std::string_view name) {
    const auto at = name.find('@');
    return at == name.npos ? std::string_view{} : name.substr(at + 1);
}

std::optional<std::string> given_as(std::span<const std::string> has, std::string_view name) {
    const auto it = std::ranges::find(has, kind_of(name), [](const std::string& one) { return kind_of(one); });
    return it == has.end() ? std::nullopt : std::optional{*it};
}

std::optional<std::string_view> of_several(std::span<const std::string> has) {
    std::map<std::string_view, std::string_view> where;
    for (const auto& one : has)
        if (const auto* d = device(one); d && where.try_emplace(d->provider, node_of(one)).first->second != node_of(one)) return d->provider;
    return std::nullopt;
}

std::vector<std::string> with_it(const Device& one, std::span<const std::string> has) {
    return kDevices | std::views::filter([&](const Device& d) { return d.provider == one.provider && given_as(has, d.name); })
         | std::views::transform([](const Device& d) { return std::string{d.name}; }) | std::ranges::to<std::vector>();
}

std::string parts_of(const Device& one, std::span<const std::string> has) {
    return with_it(one, has) | std::views::transform([](const std::string& name) { return device(name)->parts; }) | std::views::filter([](auto parts) { return !parts.empty(); })
         | std::views::join_with(',') | std::ranges::to<std::string>();
}

std::vector<const Device*> by_provider(std::span<const std::string> has) {
    std::vector<const Device*> out;
    for (const auto& d : kDevices)
        if (given_as(has, d.name) && std::ranges::none_of(out, [&](const auto* other) { return other->provider == d.provider; })) out.push_back(&d);
    return out;
}

}  // namespace luban
