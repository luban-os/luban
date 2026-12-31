// The devices an environment names: a graphics card is given to each program of a run by a provider of its own, which is
// outside of the run. Here the provider is this test program again; what it and a driver say to each other is openhal's.
import std;
import luban.test;
import luban.subos.core;
import mcpplibs.mtest;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import openkal.conn;
import openkal.fs;
import openkal.process;
import openkal.types;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;

std::string heard(kal_conn from) {
    std::string bytes(4096, '\0');
    kal_message in {sizeof(kal_message), bytes.data(), bytes.size(), nullptr, 0};
    return kal_conn_recv(from, &in) == kal_ok ? bytes.substr(0, in.len) : "";
}
void told(kal_conn to, std::string_view what) {
    std::string       bytes{what};
    const kal_message out {sizeof(kal_message), bytes.data(), bytes.size(), nullptr, 0};
    kal_uintptr       sent = 0;
    static_cast<void>(kal_conn_send(to, &out, &sent));
}

// A provider: it notes that it is there in the file `at`, says who it is and whether it is in a run, and answers what it is told.
const child kProvides{"provides", [](Words a) {
    kal_conn user {};
    if (kal_conn_adopt(kal_stdin(), kal::conn::messages_with_handles.bits, &user) != kal_ok) return 9;
    std::ofstream{a.at(0), std::ios::app} << '+';
    told(user, std::format("{} {}", os::env::get("LUBAN_OUTSIDE") ? "in a run" : "outside", std::random_device{}()));
    for (auto said = heard(user); !said.empty(); said = heard(user)) told(user, "carried out: " + said);
    std::ofstream{a.at(0), std::ios::app} << '-';
    return 0;
}};
// A program that draws: it says what its provider said, and what was carried out. With a second word it goes away in the middle.
// A third is the variable by which it finds that.
const child kDraws{"draws", [](Words a) {
    const auto at = os::env::get(a.size() > 2 ? a.at(2) : "OPENHAL_GPU").value_or("");
    if (at.empty()) return std::println("no card"), 1;
    if (!at.starts_with("local:")) return std::println("somebody's own: {}", at), 1;
    const auto path = at.substr(6);
    const auto cut  = path.rfind('/');
    const auto base = kal::fs::locate(path.data(), cut + 1);
    const auto rest = base.rest > cut ? std::string{"."} : path.substr(base.rest, cut - base.rest);    // that directory itself may be what it was given
    kal_dir    in {};
    if (kal_fs_open_dir(base.base, rest.data(), rest.size(), &in) != kal_ok) return std::println("no card"), 1;    // it is led to nobody
    const auto place = kal::conn::at(in, path.data() + cut + 1, path.size() - cut - 1);
    kal_conn   provider {};
    if (kal_conn_open(kal::conn::messages_with_handles.bits, &place, &provider) != kal_ok) return 3;
    std::println("{}", heard(provider));
    std::fflush(nullptr);
    if (a.size() > 1) std::_Exit(0);
    told(provider, a.at(0));
    std::println("{}", heard(provider));
    return 0;
}};

// A person whose graphics cards are given by that provider.
struct Owner : Person {
    fs::path provider = itself / "openhal-gpu", there = itself / "there";

    Owner() {
        if (!starts_scripts()) skip("a script is no program here, and the provider of these cases is one");
        std::string line = "#!/bin/sh\nexec";
        for (const auto& word : child_command("provides", Words{there.string()})) line += std::format(" '{}'", word);
        write(provider, line + "\n");
        static_cast<void>(os::fs::set_executable(provider, true));
        more.emplace_back("OPENHAL_GPU", provider.string());
        defines("draws", "like = \"confined\"\n[has]\ndevices = [\"gpu\"]\n");
    }
    // So many began, and as many ended.
    bool came_and_went(std::ptrdiff_t n) const {
        return eventually([&] { const auto all = read(there); return std::ranges::count(all, '+') == n && std::ranges::count(all, '-') == n; });
    }
    Said runs_(Words options, Words program) const {
        options.insert(options.begin(), "run");
        options.push_back("--");
        options.append_range(program);
        return (*this)(options);
    }
};

}  // namespace

UTest Devices__EachProgramOfARunHasItsOwnProviderOfTheCard{"Devices.EachProgramOfARunHasItsOwnProviderOfTheCard", tag{"confined"}, clause{"RUN-DEVICES"}, [] {
    const Owner me;
    const auto  one = me.runs_({"--in", "draws"}, agent("draws", {"a triangle"})), other = me.runs_({"--in", "draws"}, agent("draws", {"another"}));
    const auto  a = lines(one.out), b = lines(other.out);
    expect(fatal(eq(one.status, 0) && eq(other.status, 0) && a.size() == 2 && b.size() == 2)) << one.out << one.err << other.out << other.err;
    expect(a[0].starts_with("outside ") && b[0].starts_with("outside ") && a[0] != b[0]) << a[0] << b[0];
    expect(eq(a[1], std::string{"carried out: a triangle"}) && eq(b[1], std::string{"carried out: another"}));
    // Each ends with the program it was started for, also with one that goes without a word.
    expect(me.came_and_went(2)) << read(me.there);
    expect(eq(me.runs_({"--in", "draws"}, agent("draws", {"", "goes"})).status, 0));
    expect(me.came_and_went(3)) << read(me.there);
    // What a run has is told before and after.
    const auto told = me({"run", "--in", "draws", "--explain", "--", "true"});
    expect(told.out.contains("devices") && told.out.contains("gpu")) << told.out << told.err;
}};

UTest Devices__WhatIsNotNamedIsNotGiven{"Devices.WhatIsNotNamedIsNotGiven", tag{"confined"}, clause{"RUN-DEVICES"}, [] {
    const Owner me;
    // Neither the person's own variable, nor by asking for it.
    expect(eq(lines(me.runs_({"--in", "confined"}, agent("draws", {"x"})).out), Words{"no card"}));
    const auto asked = me.runs_({"--in", "confined"}, agent("raw", {"device", R"({"device":"gpu"})"}));
    expect(ne(asked.status, 0) && asked.out.contains("is not a device run")) << asked.out << asked.err;
    // Nor by a run beneath, whose environment says so.
    const auto file = (me.project / "wide.toml").string();
    write(file, "like = \"confined\"\n[has]\ndevices = [\"gpu\"]\n");
    Words beneath {"luban", "run", "--in", file, "--"};
    beneath.append_range(agent("draws", {"x"}));
    const auto refused = me.does({"--in", "confined"}, beneath);
    expect(ne(refused.status, 0) && refused.err.contains("device gpu is not in the environment outside")) << refused.out << refused.err;
    expect(!fs::exists(me.there));
    // Beneath one that has it, it is there.
    const auto passed = me.does({"--in", "draws"}, beneath);
    expect(passed.out.contains("carried out: x")) << passed.out << passed.err;
}};

UTest Devices__WhatNobodyGivesIsSaidBeforeAnythingStarts{"Devices.WhatNobodyGivesIsSaidBeforeAnythingStarts", tag{"confined"}, clause{"RUN-DEVICES"}, [] {
    Owner me;
    me.defines("hears", "like = \"confined\"\n[has]\ndevices = [\"camera\"]\n");
    const auto unknown = me.runs_({"--in", "hears"}, agent("exit", {"0"}));
    expect(ne(unknown.status, 0) && unknown.err.contains("devices[camera]") && unknown.err.contains("is no device luban gives")) << unknown.err;
    // The provider has been taken away: this is looked at for each run, and for one with a Linux of its own as well.
    fs::remove(me.provider);
    me.defines("far", "like = \"confined\"\n[has]\ndevices = [\"gpu\"]\nkernel = \"linux\"\n");
    for (const std::string in : {"draws", "far"}) {
        const auto none = me.runs_({"--in", in}, agent("exit", {"0"}));
        const bool never = in == "far" && none.err.contains("whose pages of memory are larger");
        expect(ne(none.status, 0) && none.err.contains("devices[gpu]") && (never || none.err.contains("openhal-gpu"))) << none.err;
    }
}};

// Several devices of one provider are parts of what one connection gives, and what is not named is not among them.
UTest Devices__OneProviderGivesThePartsThatAreNamed{"Devices.OneProviderGivesThePartsThatAreNamed", tag{"confined"}, clause{"RUN-DEVICES"}, [] {
    Owner me;
    const auto told = me.itself / "told";
    write(me.itself / "sounds", std::format("#!/bin/sh\necho \"$@\" >> {}\n", told.string()));
    static_cast<void>(os::fs::set_executable(me.itself / "sounds", true));
    me.more.emplace_back("OPENHAL_AUDIO", (me.itself / "sounds").string());
    me.defines("plays", "like = \"confined\"\n[has]\ndevices = [\"audio\"]\n");
    me.defines("talks", "like = \"confined\"\n[has]\ndevices = [\"audio\", \"microphone\"]\n");
    for (const std::string in : {"plays", "talks"}) static_cast<void>(me.runs_({"--in", in}, agent("draws", {"x", "goes", "OPENHAL_AUDIO"})));
    expect(eventually([&] { return lines(read(told)).size() == 2; }) && eq(lines(read(told)), (Words{"--parts=play", "--parts=play,record"}))) << read(told);
}};
