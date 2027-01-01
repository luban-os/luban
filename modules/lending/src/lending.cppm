// luban.lending: a device of one computer used by a run at another: sound, a microphone, a screen, what is typed and pointed with. Two
// programs stand between the two, and what they say to each other is openhal's over a stream of bytes (openhal.far). The one where the run is
// has the place of the device's provider for one program of it; the one where the device is has the system's own provider. What each of them
// has for a stream, and who may, is for whoever starts them (luban.cli.sharing).
export module luban.lending;

import std;
export import luban.ipc.relay;

export namespace luban {

// The devices' names with commas between them (luban.home.devices), all of one provider, as they pass between the two; nothing where it is no such list.
std::optional<std::vector<std::string>> read_lent(std::string_view text);

// In the place of the provider for the program this one was started for, until that has gone or the way has ended. `node`: what the other
// computer is called, where the program is told why there is no device; `person`: the home directory of this person. `way`: gives the stream;
// else why there is none. The status to end with.
int borrow(const std::vector<std::string>& devices, const std::string& node, const std::string& person, const std::function<std::expected<Side, std::string>()>& way);

// Where the devices are, for whoever has the other end of the stream, until they have gone, a person here has closed the window, or `ends`.
// `here`: what this computer is called there; `title`: of the window that is their screen; `person`: the home directory of this person.
int lend(const std::vector<std::string>& devices, const std::string& here, const std::string& title, const std::string& person, Side way, std::stop_token ends);

}  // namespace luban

module :private;

import luban.environment.devices;
import luban.home.devices;
import luban.subos.core;
import luban.windows;
import openhal.audio.provider;
import openhal.display.provider;
import openhal.far.displays;
import openhal.far.lends;
import openhal.far.sounds;
import openhal.link;

namespace luban {

namespace {

namespace far = openhal::far;
using namespace std::chrono_literals;

constexpr auto kSays = 20s;    // until the device says what it is

std::vector<std::string> split(std::string_view text) {
    return text | std::views::split(',') | std::views::transform([](auto part) { return std::string{part.begin(), part.end()}; })
         | std::views::filter([](const auto& part) { return !part.empty(); }) | std::ranges::to<std::vector>();
}
const Device& first(const std::vector<std::string>& devices) { return *device(devices.front()); }
bool          of_sound(const std::vector<std::string>& devices) { return first(devices).variable == "OPENHAL_AUDIO"; }
// What the devices are by openhal's names. A window here is a screen for whoever borrows it.
std::vector<std::string> parts(const std::vector<std::string>& devices) {
    auto out = split(parts_of(first(devices), devices));
    std::ranges::replace(out, "hosted", "display");
    return out;
}
// Who codes what a screen shows as video, where both computers have one: a film, a game, a page that scrolls. Without it pictures go as they are.
far::Codecs codecs(const std::string& person) {
    return [person]() -> std::expected<openhal::link::Provider, std::string> {
        constexpr std::string_view kCodec = "codec";
        const auto by = providing(kCodec, {}, {}, person);
        if (!by) return std::unexpected(by.error().what);
        return openhal::link::reach(device(kCodec)->variable, device(kCodec)->provider, by->arguments, by->program);
    };
}
// In the place of a provider's first word.
void refuses(openhal::link::End& user, const std::vector<std::string>& devices, std::string why) {
    of_sound(devices) ? openhal::audio::refuse(user, {std::move(why)}) : openhal::display::refuse(user, {std::move(why)});
}

}  // namespace

std::optional<std::vector<std::string>> read_lent(std::string_view text) {
    auto out = split(text);
    if (out.empty()) return std::nullopt;
    for (const auto& name : out)
        if (const auto* one = device(name); !one || one->lends.empty() || name.contains('@') || one->provider != first(out).provider) return std::nullopt;
    return out;
}

int borrow(const std::vector<std::string>& devices, const std::string& node, const std::string& person, const std::function<std::expected<Side, std::string>()>& way) {
    const auto user = openhal::link::End::given();
    if (!user) return 2;
    const auto had = [&](auto there, auto serve) {
        const auto device = way().and_then([&](Side side) { return there(way_over(std::move(side)), kSays); });
        if (!device) return refuses(*user, devices, std::format("{}: {}", node, device.error())), 1;
        serve(user, **device, parts(devices));
        return 0;
    };
    return of_sound(devices) ? had(far::sounds, openhal::audio::serve)
                             : had([&](auto stream, auto most) { return far::displays(std::move(stream), most, codecs(person)); }, openhal::display::serve);
}

int lend(const std::vector<std::string>& devices, const std::string& here, const std::string& title, const std::string& person, Side side, std::stop_token ends) {
    const auto& one = first(devices);
    const auto  way = way_over(std::move(side));
    const auto  by  = providing(one.name, devices, {}, person);
    auto        had = by ? openhal::link::reach(one.variable, one.provider, by->arguments, by->program) : std::unexpected(by.error().what);
    if (!had) {
        // Whoever borrows it is told so by the word that a provider would say.
        auto two = openhal::link::End::pair();
        if (!two) return 1;
        refuses(*two->second, devices, had.error());
        had = openhal::link::Provider{two->first, nullptr};
    }
    const far::Lending how {.at = here, .parts = parts(devices), .window = std::ranges::contains(devices, "display") ? title : std::string{}};
    const auto lent = of_sound(devices) ? far::lend_sound(way, std::move(*had), how) : far::lend_displays(way, std::move(*had), how, codecs(person));
    if (!lent) return 1;
    const std::stop_callback over {ends, [&] { (*lent)->end(); }};
    static_cast<void>((*lent)->run());
    return 0;
}

}  // namespace luban
