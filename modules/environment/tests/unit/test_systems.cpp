// A system as it lies on the disk, and what the names in it lead to: by its links, which name what only its programs find.
import std;
import luban.home;
import luban.environment.systems;
import luban.subos.core.path;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
namespace fs = std::filesystem;

namespace {
void write(const fs::path& file, std::string_view text = "") {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}

// One as `luban new` makes it, in the home of its domain.
struct Made {
    std::string xlings = plain(fs::canonical(temp_dir()).string()), home = xlings + "/domains/xlings/private", box = home + "/subos/box";
    std::error_code links;

    void link(const std::string& to, const fs::path& at) {
        fs::create_directories(at.parent_path());
        std::error_code ec;
        fs::create_symlink(to, at, ec);
        if (ec) links = ec;
    }
    Made() {
        write(home + "/.xlings-domain.json", R"({"logical_home": "/xlings"})");
        write(home + "/data/xpkgs/xim-x-shell/1/bin/sh", "a shell");
        write(home + "/data/xpkgs/xim-x-docs/1/share/doc/readme", "read this");
        for (const auto* own : {"etc", "home", "root", "run", "tmp", "usr", "xlings"}) fs::create_directories(fs::path{box} / "rootfs" / own);
        write(box + "/rootfs/etc/passwd", "root:x:0:0:root:/root:/usr/bin/sh\nme:x:1000:1000::/home/me:/usr/bin/gone\n");
        link("usr/bin", box + "/rootfs/bin");
        fs::create_directories(box + "/root.gen/2/usr/share/doc");
        write(box + "/root.gen/2/mounts.tsv", "usr/share/doc\t/xlings/data/xpkgs/xim-x-docs/1/share/doc\n../../etc\t/etc\n");
        link("/xlings/data/xpkgs/xim-x-shell/1/bin/sh", box + "/root.gen/2/usr/bin/sh");
        link("sh", box + "/root.gen/2/usr/bin/ash");
        link("/usr/bin/round", box + "/root.gen/2/usr/bin/about");
        link("about", box + "/root.gen/2/usr/bin/round");
        link("root.gen/2", box + "/root");
        fs::create_directories(home + "/subos/other/rootfs");
    }
    System system() const {
        auto s = System::named(xlings, "box");
        expect(fatal(s.has_value())) << (s ? "" : s.error().what);
        return std::move(*s);
    }
};
}  // namespace

UTest Systems__ANameLeadsWhereItsProgramsFollowIt{"Systems.ANameLeadsWhereItsProgramsFollowIt", tag{"run"}, clause{"RUN-SYSTEM"}, [] {
    const Made made;
    if (made.links) skip("no link can be made here");
    const auto s = made.system();
    const auto shell = std::optional{made.home + "/data/xpkgs/xim-x-shell/1/bin/sh"};
    for (const auto* name : {"/usr/bin/sh", "/bin/sh", "/usr/bin/ash", "/bin/../bin/./ash", "/xlings/data/xpkgs/xim-x-shell/1/bin/sh"}) expect(s.leads_to(name) == shell) << name;
    expect(s.leads_to("/usr/share/doc/readme") == std::optional{made.home + "/data/xpkgs/xim-x-docs/1/share/doc/readme"});
    expect(s.leads_to("/etc/passwd") == std::optional{made.box + "/rootfs/etc/passwd"} && s.leads_to("/../etc") == std::optional{made.box + "/rootfs/etc"});
    for (const auto* nowhere : {"/usr/bin/about", "/usr/bin/none", "etc/passwd", "/home/me", ""}) expect(!s.leads_to(nowhere).has_value()) << nowhere;
    expect(s.program("sh") == std::optional<std::string>{"/usr/bin/sh"} && s.program("/bin/ash") == std::optional<std::string>{"/bin/ash"});
    for (const auto* none : {"none", "about", "/etc", "bin/sh", ""}) expect(!s.program(none).has_value()) << none;
    expect(eq(s.title(), ""));
    write(made.box + "/rootfs/etc/os-release", "NAME=Box\nPRETTY_NAME=\"Box 1.2\"\n");
    expect(eq(s.title(), "Box 1.2"));
    // Who is in it is root where nothing else is said, and one whose shell has gone has that every system has.
    expect(eq(s.shell(), "/usr/bin/sh"));
    write(made.box + "/rootfs/etc/luban/login", "me\n");
    expect(eq(s.shell(), "/bin/sh"));
}};

UTest Systems__ItsPlacesAreItsOwnAndNoOthers{"Systems.ItsPlacesAreItsOwnAndNoOthers", tag{"run"}, clause{"RUN-SYSTEM"}, [] {
    const Made made;
    if (made.links) skip("no link can be made here");
    const auto s = made.system();
    std::map<std::string, std::string> from;
    for (const auto& p : s.places()) {
        expect(!from.contains(p.at)) << p.at;
        from[p.at] = p.from;
        expect(eq(p.write, p.at == "/")) << p.at;
    }
    expect(eq(from["/"], "system:box") && eq(from["/usr"], "system:box/usr") && eq(from["/usr/share/doc"], "system:box/usr/share/doc") && eq(from["/xlings"], "system:box/xlings"));
    expect(eq(from["/xlings/subos"], "empty:/xlings/subos") && eq(from["/xlings/subos/box"], "system:box/xlings/subos/box") && !from.contains("/etc"));
    expect(eq(s.here("/usr/share/doc"), made.home + "/data/xpkgs/xim-x-docs/1/share/doc") && eq(s.here("/usr"), made.box + "/root.gen/2/usr") && eq(s.here("/"), made.box + "/rootfs"));
    // A directory of the host's is given where the system has none, or one that was made for such a directory.
    expect(s.has_room_at("/home/me/project") && s.has_room_at("/home"));
    fs::create_directories(made.box + "/rootfs/work/deep");
    expect(s.has_room_at("/work"));
    write(made.box + "/rootfs/work/deep/mine");
    expect(!s.has_room_at("/work") && s.has_room_at("/work/other"));
    for (const auto* its : {"/", "/etc", "/usr", "/usr/local/x", "/xlings/x"}) expect(!s.has_room_at(its)) << its;
}};

UTest Systems__WhatARunCoversOrHasOfItsOwnLeadsNowhere{"Systems.WhatARunCoversOrHasOfItsOwnLeadsNowhere", tag{"run"}, clause{"RUN-SYSTEM"}, [] {
    Made made;
    for (const auto* at : {"/subos/other/rootfs/home/diary", "/config/subos/box/secret", "/logs/a", "/domains/a", "/subos/box/rootfs/tmp/left", "/subos/box/rootfs/run/left", "/subos/box/rootfs/var/tmp/left", "/subos/box/rootfs/dev/left"}) write(made.home + at);
    made.link("/xlings/subos/other/rootfs", made.box + "/rootfs/etc/peek");
    if (made.links) skip("no link can be made here");
    const auto s = made.system();
    for (const auto* nowhere : {"/xlings/subos", "/xlings/subos/other", "/xlings/subos/other/rootfs/home/diary", "/etc/peek/home/diary", "/xlings/config", "/xlings/config/subos/box/secret", "/xlings/logs/a", "/xlings/domains/a",
                                "/xlings/data/../subos/other/rootfs", "/tmp", "/tmp/left", "/run/left", "/var/tmp/left", "/dev/left"})
        expect(!s.leads_to(nowhere).has_value()) << nowhere;
    // Its own beside the others and its packages are there, and a name that only passes by is followed.
    const auto passwd = std::optional{made.box + "/rootfs/etc/passwd"};
    expect(s.leads_to("/xlings/subos/box/rootfs/etc/passwd") == passwd && s.leads_to("/tmp/../etc/passwd") == passwd && s.leads_to("/xlings/subos/other/../box/rootfs/etc/passwd") == std::nullopt);
    expect(s.resolved("/bin/ash") == std::optional<std::string>{"/xlings/data/xpkgs/xim-x-shell/1/bin/sh"} && eq(s.store(), "/xlings/data/xpkgs"));
}};

UTest Systems__WhatCannotBeWorkedInIsSaid{"Systems.WhatCannotBeWorkedInIsSaid", tag{"run"}, clause{"RUN-SYSTEM"}, [] {
    const Made made;
    if (made.links) skip("no link can be made here");
    expect(System::there(made.xlings, "box") && System::there(made.xlings, "other"));
    for (const auto* name : {"none", "", "..", "../private/subos/box", ".box", "box/rootfs"}) expect(!System::there(made.xlings, name) && System::named(made.xlings, name).error().what.contains("none of yours")) << name;
    expect(eq(System::named(made.xlings, "other").error().what, "has no generation in effect"));
    // By the number of a generation, one that waits to be in effect among them.
    fs::create_directories(made.box + "/root.gen/.3-prepared/usr/bin");
    write(made.box + "/root.gen/.3-prepared/usr/bin/new", "a program");
    const auto waits = System::named(made.xlings, "box@3");
    expect(fatal(waits.has_value()));
    expect(eq(waits->name(), "box") && eq(waits->generation(), 3) && waits->program("new").has_value() && !waits->program("sh") && eq(waits->places().front().from, "system:box"));
    expect(eq(made.system().generation(), 2) && eq(System::named(made.xlings, "box@2")->generation(), 2) && eq(System::named(made.xlings, "box@4").error().what, "has no generation 4"));
    for (const auto* name : {"box@", "box@0", "box@x", "@2", "box@2@"}) expect(!System::there(made.xlings, name)) << name;
    // One of before domains lies among the person's own environments.
    fs::create_directories(made.xlings + "/subos/old/rootfs");
    expect(System::named(made.xlings, "old").error().help.contains("luban new old-2"));
    // What a run does not hold to yet: what a person has said goes before what the edition does.
    expect(eq(made.system().settled(), "") && !made.system().has_a_desktop());
    write(made.box + "/root.gen/2/usr/share/luban/settings.json", R"({"mode": "machine"})");
    expect(eq(made.system().settled(), "mode = machine"));
    write(made.home + "/config/subos/box/machine.json", R"({"mode": "sandbox", "persist": "home"})");
    expect(eq(made.system().settled(), "persist = home"));
    write(made.home + "/config/subos/box/policy.json", "{}");
    expect(eq(made.system().settled(), "a policy"));
    write(made.box + "/root.gen/2/usr/share/wayland-sessions/x.desktop");
    expect(made.system().has_a_desktop());
    write(made.home + "/config/subos/box/machine.json", R"({"enter": "console"})");
    expect(!made.system().has_a_desktop());
    fs::remove_all(made.home + "/data/xpkgs/xim-x-docs");
    expect(System::named(made.xlings, "box").error().what.contains("/usr/share/doc"));
}};
