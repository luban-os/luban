// Devices of one computer used by runs at another of its owner's: sound, a microphone, a screen and what is typed there. The two computers are
// two homes here; the devices lie in memory, and their provider is this test program again, which the one that lends them starts.
import std;
import luban.test.nodes;
import mcpplibs.mtest;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import openhal.audio.headless;
import openhal.client.displays;
import openhal.client.sound;
import openhal.display.headless;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

namespace a = openhal::audio;
namespace d = openhal::display;
namespace input = openhal::input;

// Sound whose every frame says which it is: a number that goes up by one, and is never silence.
constexpr std::uint32_t kAll = 24000;
std::vector<std::byte> counted(std::uint32_t frames, std::uint32_t from) {
    std::vector<std::byte> out(std::size_t{frames} * 4);
    for (std::uint32_t i = 0; i < frames; ++i) {
        const auto v = static_cast<std::int16_t>((from + i) % 30000 + 1);
        std::memcpy(&out[std::size_t{i} * 4], &v, 2), std::memcpy(&out[std::size_t{i} * 4 + 2], &v, 2);
    }
    return out;
}
// How many frames of it there are in their order, without silence; zero where one is missing in between.
std::size_t whole(std::span<const std::byte> sound) {
    std::size_t  frames = 0;
    std::int16_t last = 0, v = 0;
    for (std::size_t i = 0; i + 4 <= sound.size(); i += 4) {
        std::memcpy(&v, &sound[i], 2);
        if (v == 0) continue;
        if (last != 0 && v != last % 30000 + 1) return 0;
        last = v, ++frames;
    }
    return frames;
}

std::vector<std::string> parts_in(const Words& words) {
    std::vector<std::string> out;
    for (const auto& word : words)
        if (word.starts_with("--parts="))
            for (const auto part : word.substr(8) | std::views::split(',')) out.emplace_back(part.begin(), part.end());
    return out;
}

// The sound of a computer: it writes down that it is there and for what, and at the end what was heard.
const child kHears{"hears", [](Words w) {
    const auto user = openhal::link::End::given();
    if (!user) return 9;
    std::uint32_t said = 0;
    a::Headless   room {{.records_what = [&](std::span<std::byte> into, const a::Format&) {
        const auto frames = static_cast<std::uint32_t>(into.size() / 4);
        std::ranges::copy(counted(frames, said), into.begin());
        said += frames;
    }}};
    std::ofstream{w.at(0), std::ios::app} << std::format("has {}\n", w.size() > 1 ? w[1] : "all");
    a::serve(user, room, parts_in(w));
    std::ofstream{w.at(0), std::ios::app} << std::format("heard {}\n", whole(room.played().first));
    return 0;
}};
// The screen of a computer, and a person at it: they see that a window is red, and type.
const child kSits{"sits", [](Words w) {
    const auto user = openhal::link::End::given();
    if (!user) return 9;
    d::Headless  desk {{.displays = {}, .lends = true, .density = d::kDensity}};
    std::jthread person {[&](std::stop_token over) {
        for (std::string before; !over.stop_requested(); std::this_thread::sleep_for(20ms))
            for (const auto display : desk.displays()) {
                const auto sees = desk.sees(display);
                const auto now  = sees && !sees->pixels.empty() ? std::format("{} {:06x}", desk.title(display), sees->pixels.front() & 0xffffff) : std::string{};
                if (now.empty() || now == before) continue;
                std::ofstream{w.at(0), std::ios::app} << now << '\n';
                before = now;
                if (now.ends_with("ff0000")) desk.looks_at(display), desk.types(display, {{input::ev::key, 30, 1}, {input::ev::key, 30, 0}});
            }
    }};
    d::serve(user, desk, parts_in(w));
    std::ofstream{w.at(0), std::ios::app} << "over\n";
    return 0;
}};

// Programs of a run. One plays so much, or until the sound is closed; it says why where it has none.
const child kPlays{"plays", [](Words w) {
    auto sound = openhal::client::Sound::open();
    if (!sound) return std::println("none: {}", sound.error()), 3;
    auto stream = (*sound)->stream({.format = {.rate = 48000, .channels = 2}, .frames = 4096});
    if (!stream) return std::println("no stream: {}", stream.error()), 4;
    const bool on = !w.empty() && w[0] == "on";
    auto       put = (*stream)->put(counted(4096, 0));
    (*stream)->start();
    std::println("plays");
    std::fflush(nullptr);
    for (const auto until = std::chrono::steady_clock::now() + 60s; (on || put < kAll) && std::chrono::steady_clock::now() < until;) {
        if (!(*stream)->wait(256, 2s)) break;
        put += (*stream)->put(counted(on ? 1024u : std::min(1024u, kAll - put), put));
    }
    if (on) return std::println("closed: {}", (*stream)->closed().value_or("it is not")), 0;
    static_cast<void>((*stream)->drained(5s));
    std::this_thread::sleep_for(300ms);
    for (const auto& end : (*sound)->endpoints()) std::println("at {}", end.device.traits.contains("at") ? end.device.traits.at("at") : "this one");
    return std::println("played {}", put), 0;
}};
const child kRecords{"records", [](Words) {
    auto sound = openhal::client::Sound::open();
    if (!sound) return std::println("none: {}", sound.error()), 3;
    auto stream = (*sound)->stream({.direction = a::Direction::input, .format = {.rate = 48000, .channels = 2}, .frames = 8192});
    if (!stream) return std::println("no stream: {}", stream.error()), 4;
    (*stream)->start();
    std::vector<std::byte> all, piece(4 * 1024);
    while (all.size() < std::size_t{kAll} * 4 && (*stream)->wait(1024, 5s)) all.append_range(std::span(piece).first((*stream)->take(piece) * std::size_t{4}));
    return std::println("recorded {}", whole(all) * 4 == all.size() ? "whole" : "with gaps"), 0;
}};
// One draws in blue and then in red, and says which key was typed.
const child kDraws{"paints", [](Words) {
    auto had = openhal::client::Displays::open();
    if (!had) return std::println("none: {}", had.error()), 3;
    auto user = *had;
    std::optional<openhal::client::Pictures> pictures;
    d::Mode mode;
    std::uint32_t display = 0;
    const auto draws = [&](std::uint32_t colour) {
        const auto canvas = pictures->next(mode.width, mode.height);
        if (!canvas) return;
        for (std::uint32_t y = 0; y < mode.height; ++y) std::ranges::fill(std::span(canvas->row(y), mode.width), colour);
        pictures->show({});
    };
    int shown = 0;
    while (const auto m = user->wait(20s)) {
        if (const auto* there = std::get_if<openhal::provider::There>(&*m); there && there->device.kind == openhal::Kind::Display) std::println("a display at {}", there->device.traits.contains("at") ? there->device.traits.at("at") : "this one");
        if (const auto* is = std::get_if<d::Display>(&*m); is && !pictures) {
            display = is->display, mode = d::Mode::of(is->mode);
            user->say(d::Take{display, 0});
            pictures.emplace(user, display);
            draws(0xff0000ff);
        }
        if (const auto* s = std::get_if<d::Shown>(&*m); s && pictures && pictures->shown(*s) && ++shown == 1) draws(0xffff0000);
        if (const auto* r = std::get_if<input::Report>(&*m); r && std::ranges::contains(r->events, input::Event{input::ev::key, 30, 1}.packed())) return std::println("typed"), 0;
    }
    return std::println("nobody typed"), 5;
}};

// Two computers of one owner, who is at the second. The first has those devices, and may let the other have all.
struct Two {
    Luban       study;
    AtATerminal lap;
    fs::path    heard = study.here / "heard", seen = study.here / "seen";

    Two() {
        if (!starts_scripts()) skip("a script is no program here, and the provider of these cases is one");
        if (!can().held) skip("nothing here holds a program to what it is given");
        study.more.emplace_back("OPENHAL_AUDIO", provider("sound", "hears", heard));
        study.more.emplace_back("OPENHAL_DISPLAY", provider("screen", "sits", seen));
        become_of_one_owner(study, lap);
        in("plays", R"(["audio@study"])"), in("records", R"(["microphone@study"])"), in("shows", R"(["display@study", "input@study"])");
    }
    void lets() const { expect(fatal(eq(study({"node", "set", "--lets", "domain"}).status, 0))); }
    void in(std::string_view name, std::string_view devices) const { write(lap.home.environments() / std::format("{}.toml", name), std::format("like = \"confined\"\n[has]\ndevices = {}\n", devices)); }
    Said has(std::string in, Words program) const {
        Words words {"run", "--in", std::move(in), "--"};
        words.append_range(program);
        return lap(words);
    }
    Json lent() const { return told(study, {"node"}).value("lent", Json::array()); }

private:
    std::string provider(std::string_view name, std::string_view is, const fs::path& tells) const {
        const auto  file = study.here / name;
        std::string line = "#!/bin/sh\nexec";
        for (const auto& word : child_command(std::string{is}, Words{tells.string()})) line += std::format(" '{}'", word);
        write(file, line + " \"$@\"\n");
        static_cast<void>(os::fs::set_executable(file, true));
        return file.string();
    }
};

}  // namespace

UTest Sharing__SoundOfARunIsHeardAtAnotherNode{"Sharing.SoundOfARunIsHeardAtAnotherNode", tag{"confined"}, clause{"NET-LENT"}, [] {
    const Two two;
    two.lets();
    const auto played = two.has("plays", agent("plays", {}));
    expect(eq(played.status, 0) && played.out.contains("at study") && played.out.contains(std::format("played {}", kAll))) << played.out << played.err << two.study.how_it_stands();
    // Every frame, in its order; and of the device that alone which was named.
    expect(eventually([&] { return lines(read(two.heard)).size() == 2; }) && eq(lines(read(two.heard)), (Words{"has --parts=play", std::format("heard {}", kAll)}))) << read(two.heard);
    expect(eventually([&] { return two.lent().empty(); })) << two.lent().dump();
    const auto recorded = two.has("records", agent("records", {}));
    expect(recorded.out.contains("recorded whole")) << recorded.out << recorded.err;
    expect(eventually([&] { return read(two.heard).contains("has --parts=record"); })) << read(two.heard);
}};

// Whoever is at the computer whose device it is sees who uses it and for what, and takes it back: it is unplugged for the run, which is told why.
UTest Sharing__WhatIsLentIsSeenAndTakenBackWhereItIs{"Sharing.WhatIsLentIsSeenAndTakenBackWhereItIs", tag{"confined"}, clause{"NET-LENT"}, [] {
    const Two two;
    two.lets();
    Words words {"run", "--in", "plays", "--"};
    words.append_range(agent("plays", {"on"}));
    auto runs = os::process::process::spawn([&] { auto o = two.lap.how(words); o.out = os::process::stdio::pipe; return o; }());
    expect(fatal(runs.has_value()));
    expect(fatal(eventually([&] { return two.lent().size() == 1; }, 20s))) << two.study.how_it_stands();
    const auto one = two.lent()[0];
    expect(eq(one["devices"], Json::array({"audio"})) && eq(one["node"], Json("lap")) && one["for"].get<std::string>().starts_with("run ")) << one.dump();
    const auto shown = two.study({"node"});
    expect(shown.out.contains("lent now") && shown.out.contains("lap: audio")) << shown.out;
    expect(ne(two.study({"node", "end", "77"}).status, 0));
    expect(eq(two.study({"node", "end", std::to_string(one["number"].get<int>())}).status, 0));
    std::string said;
    while (const auto piece = runs->read_output_for(30s)) {
        if (!*piece || (*piece)->empty()) break;
        said += **piece;
    }
    static_cast<void>(runs->wait());
    expect(said.contains("closed: it was taken back")) << said;
    expect(eventually([&] { return two.lent().empty() && read(two.heard).contains("heard "); })) << read(two.heard);
}};

UTest Sharing__AWindowThereIsTheScreenOfARunHere{"Sharing.AWindowThereIsTheScreenOfARunHere", tag{"confined"}, clause{"NET-LENT"}, [] {
    const Two two;
    two.lets();
    const auto drew = two.has("shows", agent("paints", {}));
    expect(eq(drew.status, 0) && drew.out.contains("a display at study") && drew.out.contains("typed")) << drew.out << drew.err << read(two.seen) << two.study.how_it_stands();
    // The window says whose it is.
    expect(eventually([&] { return read(two.seen).ends_with("over\n"); })) << read(two.seen);
    const auto all = lines(read(two.seen));
    expect(all.size() >= 2 && std::ranges::all_of(all | std::views::take(all.size() - 1), [](const auto& l) { return l.starts_with("lap: run "); }) && all[all.size() - 2].ends_with("ff0000")) << read(two.seen);
}};

// Where the owner's other nodes may not do what the owner may, the owner is asked where the device is, once of each kind.
UTest Sharing__AnotherNodeAsksForEachKindOnce{"Sharing.AnotherNodeAsksForEachKindOnce", tag{"confined"}, clause{"NET-LENT"}, [] {
    const Two two;
    const auto asked = two.has("plays", agent("plays", {}));
    expect(ne(asked.status, 0) && asked.out.contains("none: study: ") && asked.out.contains("question 1")) << asked.out << asked.err << two.study.how_it_stands();
    expect(!fs::exists(two.heard));
    auto waits = told(two.study, {"may"});
    const auto first = waits.dump();
    expect(fatal(first.contains("sound.lend") && first.contains("nodes/lap"))) << first;
    expect(eq(two.study({"allow", "1", "--always"}).status, 0)) << first;
    expect(two.has("plays", agent("plays", {})).out.contains(std::format("played {}", kAll)));
    expect(two.has("plays", agent("plays", {})).out.contains(std::format("played {}", kAll)));
    // Another kind is another question.
    const auto another = two.has("records", agent("records", {}));
    expect(another.out.contains("none: study: ") && another.out.contains("question 2")) << another.out;
    expect(told(two.study, {"may"}).dump().contains("microphone.lend"));
}};

UTest Sharing__WhatCannotBeIsSaidBeforeAnythingStarts{"Sharing.WhatCannotBeIsSaidBeforeAnythingStarts", tag{"confined"}, clause{"NET-LENT"}, [] {
    const Two two;
    two.in("nobody", R"(["audio@nowhere"])"), two.in("both", R"(["display@study", "input"])"), two.in("card", R"(["gpu@study"])");
    for (const auto& [in, says] : {std::pair{"nobody", "devices[audio@nowhere]"}, {"both", "are to be of several computers"}, {"card", "is no device luban gives"}}) {
        const auto none = two.has(in, agent("exit", {"0"}));
        expect(ne(none.status, 0) && none.err.contains(says)) << none.out << none.err;
    }
    // A run without the device has it from no other computer, and neither does one beneath a run that has none.
    write(two.lap.where / "more.toml", "like = \"confined\"\n[has]\ndevices = [\"audio@study\"]\n");
    const auto beneath = two.has("confined", {"luban", "run", "--in", (two.lap.where / "more.toml").string(), "--", "true"});
    expect(ne(beneath.status, 0)) << beneath.out << beneath.err;
}};

// For a Linux of a run's own the window there is a monitor, and it is there from the first: who the desktop is of is known before the machine is.
UTest Sharing__ALinuxOfARunsOwnHasItsMonitorThere{"Sharing.ALinuxOfARunsOwnHasItsMonitorThere", tag{"machine"}, clause{"NET-LENT"}, clause{"RUN-MACHINE"}, [] {
    have_machines();
    const Two two;
    two.lets();
    write(two.lap.home.environments() / "linux.toml", "like = \"confined\"\n[has]\nkernel = \"linux\"\ndevices = [\"display@study\", \"input@study\"]\n");
    const auto said = two.has("linux", {"sh", "-c", "cat /sys/class/drm/card0-Virtual-1/status /proc/uptime; ls /dev/input"});
    expect(said.out.starts_with("connected\n") && said.out.contains("event0")) << said.out << said.err;
    expect(eventually([&] { return read(two.seen).ends_with("over\n"); })) << read(two.seen);
    // Its supervisor asked for it while the run was prepared, and nobody was waited for that could not come.
    const auto run = two.lap.runs(true).rbegin()->second;
    expect(run.started != 0 && run.started - run.asked < 8'000) << run.started - run.asked;
}};
