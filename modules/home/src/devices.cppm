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
};
// The windows of a run, which a definition says by `windows`: `true`, and `"virtual"`: in memory, for whoever started the run.
inline constexpr std::string_view kWindows = "windows", kVirtualWindows = "windows=virtual";
inline constexpr Device kDevices[] = {
    {"gpu", "OPENHAL_GPU", "openhal-gpu", "", "the graphics cards"},
    {"display", "OPENHAL_DISPLAY", "openhal-display", "hosted,pointers,text", "a screen: a window here, as a desktop within this one has"},
    {"input", "OPENHAL_DISPLAY", "openhal-display", "input,layout", "the keyboard, the pointer and what else is typed and pointed with on that screen"},
    {"gamepad", "OPENHAL_DISPLAY", "openhal-display", "gamepad", "the gamepads"},
    {"audio", "OPENHAL_AUDIO", "openhal-audio", "play", "sound that is played"},
    {"microphone", "OPENHAL_AUDIO", "openhal-audio", "record", "sound that is recorded"},
    {kWindows, "OPENSAL", "osal", "", "windows"},
    {kVirtualWindows, "OPENSAL", "osal", "", "windows nobody sees"},
};
const Device* device(std::string_view name);
// What a person's desktop and sound are found by: of whoever started the run, for luban's services may have been started elsewhere.
inline constexpr std::array<std::string_view, 9> kDesktop {"DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "XDG_RUNTIME_DIR", "XDG_SESSION_TYPE", "XDG_CURRENT_DESKTOP",
                                                          "DBUS_SESSION_BUS_ADDRESS", "PULSE_SERVER", "PULSE_COOKIE"};
// Of what a run has, what one conversation with the provider of `one` gives: its parts, with commas between them; empty: all.
std::string parts_of(const Device& one, std::span<const std::string> has);
// The first device of each provider among those a run has: a program of it connects there for all of that one's.
std::vector<const Device*> by_provider(std::span<const std::string> has);

}  // namespace luban

module :private;

namespace luban {

const Device* device(std::string_view name) {
    const auto it = std::ranges::find(kDevices, name, &Device::name);
    return it == std::end(kDevices) ? nullptr : it;
}

std::string parts_of(const Device& one, std::span<const std::string> has) {
    std::string out;
    for (const auto& d : kDevices)
        if (d.provider == one.provider && !d.parts.empty() && std::ranges::contains(has, d.name)) out += std::format("{}{}", out.empty() ? "" : ",", d.parts);
    return out;
}

std::vector<const Device*> by_provider(std::span<const std::string> has) {
    std::vector<const Device*> out;
    for (const auto& d : kDevices)
        if (std::ranges::contains(has, d.name) && std::ranges::none_of(out, [&](const auto* other) { return other->provider == d.provider; })) out.push_back(&d);
    return out;
}

}  // namespace luban
