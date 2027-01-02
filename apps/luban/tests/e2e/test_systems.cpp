// Runs in a system of the person's. The one of these cases is made here, as `luban new` lays one out, and its one program is this
// test program; one of `luban new` is worked in by tests/e2e/luban_package_system.sh.
import std;
import luban.test;
import luban.test.terminal;
import luban.subos.core;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {
using Words = std::vector<std::string>;

struct Owner : Person {
    fs::path domain = itself / ".xlings/domains/xlings/private", root = domain / "subos/box/rootfs";

    Owner() : Person(About::finding) {
        if (!can().images) skip("nothing here starts an image as a program");
        const auto tool = domain / "data/xpkgs/xim-x-tool/1/bin/tool";
        write(domain / ".xlings-domain.json", R"({"logical_home": "/xlings"})");
        write(domain / "data/xpkgs/xim-x-docs/1/share/doc/readme", "read this\n");
        fs::create_directories(tool.parent_path());
        fs::copy_file(agent("exit", {}).front(), tool);
        fs::permissions(tool, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add);
        for (const auto* own : {"dev", "home", "proc", "root", "run", "tmp", "usr", "var/tmp", "xlings"}) fs::create_directories(root / own);
        write(root / "etc/os-release", "NAME=box\n");
        write(root / "etc/passwd", "root:x:0:0:root:/root:/usr/bin/tool\n");
        write(root / "etc/group", "root:x:0:\n");
        const auto generation = domain / "subos/box/root.gen/1";
        fs::create_directories(generation / "usr/bin");
        fs::create_directories(generation / "usr/share/doc");
        write(generation / "mounts.tsv", "usr/share/doc\t/xlings/data/xpkgs/xim-x-docs/1/share/doc\n");
        fs::create_symlink("/xlings/data/xpkgs/xim-x-tool/1/bin/tool", generation / "usr/bin/tool");
        fs::create_symlink("root.gen/1", domain / "subos/box/root");
        fs::create_symlink("usr/bin", root / "bin");
        write(domain / "subos/other/rootfs/home/diary", "another's\n");
    }
    // Its program does these steps, asked for as a person does.
    Said there(Words words, Words steps, const fs::path& at = {}) const {
        words.append_range(Words{"--", "tool", "--mtest-child", "does"});
        words.append_range(std::move(steps));
        auto o = how(words);
        o.cwd = at.empty() ? project : at;
        const auto done = os::process::run(o, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        return {done->status.shell_code(), done->out, done->err};
    }
};
}  // namespace

UTest Systems__ARunInOneFindsWhatItsProgramsFind{"Systems.ARunInOneFindsWhatItsProgramsFind", tag{"system"}, clause{"RUN-SYSTEM"}, [] {
    const Owner me;
    const auto  note = (me.itself / "notes/one").string();
    const Words steps {"where", ";", "read", "/etc/os-release", ";", "read", "/usr/share/doc/readme", ";", "read", "file", ";", "read", note, ";", "list", "/xlings/subos", ";",
                       "read", "/xlings/subos/other/rootfs/home/diary", ";", "write", "/etc/kept", "stays\n", ";", "write", "file", "changed\n"};
    const auto said = me.there({"run", "box"}, steps);
    expect(eq(said.status, 0)) << said.err;
    expect(eq(lines(said.out), (Words{luban::plain(me.project.string()), "NAME=box", "read this", "original", "nothing", "box", "nothing"}))) << said.out;
    // What is done there is done: in the system, and in the project.
    expect(eq(read(me.root / "etc/kept"), "stays\n") && eq(read(me.project / "file"), "changed\n"));
    expect(eq(me.of(me.last()).environment.name, "box") && eq(me.of(me.last()).path, "/usr/bin/tool"));
    // What is made from packages is not written there.
    expect(ne(me.there({"run", "--in", "box"}, {"write", "/usr/bin/new", "x", ";", "read", "/usr/bin/new"}).out, "x"));
    expect(!fs::exists(me.domain / "subos/box/root/usr/bin/new"));
    // What luban brings lies in none of the system's directories.
    expect(!fs::exists(me.root / "run/luban") && !fs::exists(me.root / "home" / ".luban"));
}};

UTest Systems__WhoeverIsInOneIsSomebodyThere{"Systems.WhoeverIsInOneIsSomebodyThere", tag{"system"}, clause{"RUN-SYSTEM"}, [] {
    Owner me;
    me.more.emplace_back("USER", "ann");
    me.more.emplace_back("DEPLOY_TOKEN", "a key");
    const Words asks {"variable", "USER", ";", "variable", "HOME", ";", "variable", "LUBAN_KIND", ";", "variable", "DEPLOY_TOKEN", ";", "write", "/home/user/mine", "x"};
    expect(eq(lines(me.there({"run", "box"}, asks).out), (Words{"user", "/home/user", "sandbox", "unset"})));
    expect(me.there({"run", "box"}, {"variable", "PATH"}).out.starts_with("/home/user/.xlings/subos/current/bin:/usr/local/sbin:"));
    const auto users = read(me.root / "etc/passwd");
    expect(users.starts_with("root:x:0:0:") && users.contains("\nuser:x:") && users.ends_with(":/home/user:/usr/bin/tool\n") && !users.contains("ann")) << users;
    expect(fs::exists(me.root / "home/user/mine") && read(me.root / "etc/group").contains("\nuser:x:"));
    // They are the same the next time, whatever they are called outside.
    me.more.emplace_back("USER", "other");
    expect(eq(lines(me.there({"run", "box"}, {"variable", "USER"}).out), Words{"user"}) && eq(read(me.root / "etc/passwd"), users));
}};

UTest Systems__WhereTheSystemHasItsOwnItIsNotTheHosts{"Systems.WhereTheSystemHasItsOwnItIsNotTheHosts", tag{"system"}, clause{"RUN-SYSTEM"}, [] {
    const Owner me;
    // Both have an `/etc`, and it is no project here either.
    const auto said = me.there({"run", "box"}, {"read", "/etc/os-release", ";", "where"}, "/etc");
    expect(eq(said.status, 0) && eq(lines(said.out).at(0), "NAME=box") && lines(said.out).at(1).starts_with("/home/")) << said.out << said.err;
    expect(said.err.contains("is a directory of the system box")) << said.err;
    // Where there is no project one is at home, and nothing is said of it.
    const auto home = me.there({"run", "box"}, {"where"}, "/");
    expect(eq(home.status, 0) && home.out.starts_with("/home/") && home.err.empty()) << home.out << home.err;
}};

UTest Systems__WhatIsForAMomentGoesWithIt{"Systems.WhatIsForAMomentGoesWithIt", tag{"system"}, clause{"RUN-SYSTEM"}, clause{"RUN-DROP"}, [] {
    const Owner me;
    if (!can().apart) {
        // Nothing keeps apart what is written to a system here: that is said, and nothing begins.
        const auto refused = me.there({"run", "box", "--temp"}, {"write", "/etc/kept", "x\n"});
        expect(eq(refused.status, 125) && refused.err.contains("cannot be kept apart here") && !fs::exists(me.root / "etc/kept")) << refused.err;
        return;
    }
    const Words steps {"write", "/etc/os-release", "NAME=other\n", ";", "write", "/opt/new", "x\n", ";", "read", "/etc/os-release", ";", "read", "/opt/new", ";", "write", "file", "changed\n", ";", "read", "file"};
    me.defines("like-it", "[has]\nbase = \"box\"\n");
    for (const auto& how : {Words{"run", "box", "--temp"}, Words{"run", "--in", "like-it"}}) {
        const auto said = me.there(how, steps);
        expect(eq(said.status, 0) && eq(lines(said.out), (Words{"NAME=other", "x", "changed"}))) << said.out << said.err;
        expect(eq(read(me.root / "etc/os-release"), "NAME=box\n") && !fs::exists(me.root / "opt") && eq(read(me.project / "file"), "original\n")) << how.back();
    }
    // On a branch the project waits for a word, as anywhere; for a moment only, nothing does.
    const auto all = me.runs(true);
    expect(eq(std::ranges::count_if(all | std::views::values, &Record::waits), 1));
    const auto taken = me({"take", "--yes", std::to_string(me.last())});
    expect(eq(taken.status, 0) && eq(read(me.project / "file"), "changed\n")) << taken.err;
}};

UTest Systems__WhatRunsThereIsEndedByItsName{"Systems.WhatRunsThereIsEndedByItsName", tag{"system"}, clause{"RUN-SYSTEM"}, [] {
    const Owner me;
    RunId in = 0, beside = 0;
    auto there = me.start({"--in", "box"}, {"tool", "--mtest-child", "does", "await", "never"}, in, me.project);
    auto here  = me.start({}, agent("does", {"await", "never"}), beside, me.project);
    // More is started beside it, by the name it has there.
    const auto joined = me.there({"run", "--in", std::to_string(in)}, {"read", "/etc/os-release"});
    expect(eq(joined.status, 0) && eq(joined.out, "NAME=box\n")) << joined.out << joined.err;
    const auto stopped = me({"stop", "box", "--now"});
    expect(eq(stopped.status, 0) && stopped.out.contains("box")) << stopped.out << stopped.err;
    expect(ended(me, in) && me.of(beside).active());
    expect(ne(me({"stop", "box"}).status, 0));
}};

// Of several that run in it a person sees which these are, and is asked once; of the one that runs there they are not asked.
UTest Systems__APersonSeesWhatEndsWithASystem{"Systems.APersonSeesWhatEndsWithASystem", tag{"system"}, tag{"terminal"}, clause{"RUN-SYSTEM"}, clause{"RUN-STOP"}, [] {
    const Owner me;
    RunId one = 0, two = 0, beside = 0;
    auto first  = me.start({"--in", "box"}, {"tool", "--mtest-child", "does", "await", "never"}, one, me.project);
    auto second = me.start({"--in", "box"}, {"tool", "--mtest-child", "does", "await", "never"}, two, me.project);
    auto here   = me.start({}, agent("does", {"await", "never"}), beside, me.project);
    const auto manager = luban::Outside::manager(me.home).value();
    RunId      last    = 100;
    const auto asked   = [&](std::string_view answer) {
        Screen screen {*manager.node(), me.home, ++last, {100, 30}, child_command("person", Words{me.home.root.string(), me.project.string(), "en", "stop", "box"})};
        expect(fatal(screen.shows("end all of them, with what they started?") && screen.shows("[y/N]"))) << screen.shown();
        for (const auto& [id, listed] : {std::pair{one, true}, {two, true}, {beside, false}})
            expect(eq(screen.shown().contains(std::format("run {}, for ", id)), listed)) << screen.shown();
        screen.types(std::format("{}\r", answer));
        return screen.ends();
    };
    expect(ne(asked("n"), 0) && me.of(one).active() && me.of(two).active());
    expect(eq(asked("y"), 0) && ended(me, one) && ended(me, two) && me.of(beside).active());
}};

UTest Systems__WhatCannotBeMeantIsSaid{"Systems.WhatCannotBeMeantIsSaid", tag{"system"}, clause{"RUN-SYSTEM"}, clause{"RUN-DEFINITION"}, [] {
    const Owner me;
    const auto  why = [&](std::string_view text) {
        me.defines("odd", text);
        const auto said = me.there({"run", "--in", "odd"}, {"where"});
        expect(eq(said.status, 125)) << text << said.out;
        return said.err;
    };
    expect(why("[has]\nbase = \"nobody\"\n").contains("luban new nobody"));
    expect(why("[has]\nbase = \"../box\"\n").contains("is no name"));
    expect(why("like = \"direct\"\n[has]\nbase = \"box\"\n").contains("like = \"confined\""));
    const auto both = why("[has]\nbase = \"box\"\ntools = [\"xim:git\"]\ncopies = [\"~/.npmrc\"]\n");
    expect(both.contains("luban run box -- xlings install") && both.contains("copies")) << both;
    auto o = me.how({"run", "box", "--", "none-such"});
    o.cwd = me.project;
    const auto none = os::process::run(o, os::process::bounds{.hard = 60s}).value();
    expect(eq(none.status.shell_code(), 127) && none.err.contains("none-such is not in the system box")) << none.err;
    // Somebody has settled how it runs, which a run does not hold to yet.
    write(me.domain / "config/subos/box/machine.json", R"({"mode": "machine"})");
    expect(me.there({"run", "--in", "system:box"}, {"where"}).err.contains("mode = machine"));
}};

// What a system is made of is only read there, and is changed by the xlings outside: for that system, and as far as whoever asks may.
UTest Systems__ItsPackagesAreChangedFromInside{"Systems.ItsPackagesAreChangedFromInside", tag{"system"}, clause{"RUN-SYSTEM"}, clause{"RUN-MAY"}, [] {
    const Owner me;
    const auto  xlings = me.itself / ".xlings/bin/xlings";
    write(xlings, "#!/bin/sh\n[ \"$1\" != interface ] || { echo '{\"kind\":\"error\",\"message\":\"unknown capability: domain_prepare\"}'; echo '{\"kind\":\"result\",\"exitCode\":1}'; exit 1; }\necho \"xlings $* for $XLINGS_ACTIVE_SUBOS\"\necho \"$*\" >> \"$XLINGS_HOME/asked\"\nexit 4\n");
    fs::permissions(xlings, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add);
    const auto asked = [&] { return lines(read(me.itself / ".xlings/asked")); };
    const auto said = me.there({"run", "box"}, {"xlings", "install", "-y", "xim:make@4.3"});
    expect(eq(said.status, 0) && eq(lines(said.out), (Words{"xlings install --subos box -y xim:make@4.3 for box", "ended with 4 "}))) << said.out << said.err;
    // What a project there needs is kept with the packages, and is no change of the system.
    const auto kept = me.there({"run", "box"}, {"xlings", "__store-add", "xim:make@4.3"});
    expect(eq(lines(kept.out), (Words{"xlings __store-add xim:make@4.3 for box", "ended with 4 "}))) << kept.out << kept.err;
    // Nothing else is done for whoever asks there: no other system, no other command, no recipe of their own.
    for (const auto& words : {Words{"install", "--subos", "other", "make"}, {"install", "./mine.lua"}, {"install", "mine.lua"}, {"self", "update"}, {"install", "-g", "make"}, {"install"}, {}}) {
        Words steps {"xlings"};
        steps.append_range(words);
        const auto no = me.there({"run", "box"}, steps);
        expect(!no.out.contains("ended with 4") && !no.out.contains(" for box")) << no.out;
    }
    // Nor for a run whose changes go with it: a package would stay.
    if (can().apart) {
        const auto while_it_runs = me.there({"run", "box", "--temp"}, {"xlings", "install", "one"});
        expect(while_it_runs.out.contains("changed for good")) << while_it_runs.out << while_it_runs.err;
    }
    expect(eq(asked().size(), 2uz));
    // An agent asks for the owner's word, for each system once.
    RunId id = 0;
    auto agents = me.start({"--agent", "--in", "box"}, {"tool", "--mtest-child", "does", "xlings", "install", "one", ";", "await", "go", ";", "xlings", "install", "one", ";", "await", "never"}, id, me.project);
    const auto waits = [&] { return me({"may"}).out.contains("xlings install one in the system box"); };
    expect(eventually(waits)) << me({"may"}).out;
    expect(eq(me({"allow", "1"}).status, 0) && eq(asked().size(), 2uz));
    write(me.project / "go", "");
    expect(eventually([&] { return asked().size() == 3; })) << me({"may"}).out;
    // Outside of a system there is nobody to ask.
    expect(ne(me.does({"--in", "confined"}, {"xlings", "install", "one"}).status, 0));
}};

// Who asks at a terminal holds it raw: what is run for them outside has a terminal of its own, where a line is a line.
UTest Systems__AQuestionAboutPackagesIsAnsweredWhereItIsAsked{"Systems.AQuestionAboutPackagesIsAnsweredWhereItIsAsked", tag{"system"}, clause{"RUN-SYSTEM"}, clause{"RUN-TERMINAL"}, [] {
    const Owner me;
    if (const auto none = luban::no_terminals(); !none.empty()) skip(none);
    const auto xlings = me.itself / ".xlings/bin/xlings";
    write(xlings, "#!/bin/sh\n[ \"$1\" != interface ] || { echo '{\"kind\":\"error\",\"message\":\"unknown capability: domain_prepare\"}'; echo '{\"kind\":\"result\",\"exitCode\":1}'; exit 1; }\n[ ! -t 0 ] || [ ! -t 1 ] || echo at a terminal\nprintf 'Proceed? [Y/n] '\nread answer\necho \"answered <$answer>\"\n");
    fs::permissions(xlings, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add);
    luban::Outside manager {(static_cast<void>(me.runs(true)), luban::Outside::manager(me.home).value())};
    const auto asks = me.how({"run", "box", "--", "tool", "--mtest-child", "does", "xlings", "install", "one"});
    Words command {asks.program};
    command.append_range(asks.args);
    Screen screen {*manager.node(), luban::Elsewhere{.bus = luban::stream_in(me.home.bus()).where, .work = me.project, .variables = asks.env}, 101, {90, 20}, command};
    expect(fatal(screen.shows("Proceed? [Y/n]", 60s))) << screen.shown();
    expect(screen.shown().contains("at a terminal")) << screen.shown();
    screen.types("y\r");
    expect(screen.shows("answered <y>")) << screen.shown();
    expect(screen.shows("ended with 0")) << screen.shown();
    expect(eq(screen.ends(), 0)) << screen.shown();
    // What luban itself says there returns as well as feeds a line: that terminal is raw while it is answered.
    const auto refused = me.how({"run", "box", "--", "tool", "--mtest-child", "does", "xlings", "install", "./mine.lua"});
    Words again {refused.program};
    again.append_range(refused.args);
    Screen other {*manager.node(), luban::Elsewhere{.bus = luban::stream_in(me.home.bus()).where, .work = me.project, .variables = refused.env}, 102, {90, 20}, again};
    expect(fatal(other.shows("ended with", 60s))) << other.shown();
    const auto& said = other.all();
    for (std::size_t at = said.find('\n'); at != said.npos; at = said.find('\n', at + 1)) expect(fatal(at > 0 && said[at - 1] == '\r')) << said;
}};

// A run that is asked for in one at work has its directories and not its way to packages: what its programs ask for is asked by it.
UTest Systems__ARunBesideAsksForItsOwnPackages{"Systems.ARunBesideAsksForItsOwnPackages", tag{"system"}, clause{"RUN-MAY"}, clause{"RUN-NEVER-MORE"}, [] {
    const Owner me;
    const auto  xlings = me.itself / ".xlings/bin/xlings";
    write(xlings, "#!/bin/sh\n[ \"$1\" != interface ] || { echo '{\"kind\":\"error\",\"message\":\"unknown capability: domain_prepare\"}'; echo '{\"kind\":\"result\",\"exitCode\":1}'; exit 1; }\necho \"$*\" >> \"$XLINGS_HOME/asked\"\nexit 4\n");
    fs::permissions(xlings, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add);
    const auto asked = [&] { return lines(read(me.itself / ".xlings/asked")); };
    RunId id = 0;
    auto persons = me.start({"--in", "box"}, {"tool", "--mtest-child", "does", "await", "go"}, id, me.project);
    const Words beside {"run", "--in", std::to_string(id)};
    // An agent there waits for the owner's word, as it does anywhere else.
    auto agents = beside;
    agents.push_back("--agent");
    const auto said = me.there(agents, {"xlings", "install", "one"});
    expect((said.out + said.err).contains("waits for the owner's word") && said.out.contains("ended with 75")) << said.out << said.err;
    expect(eq(asked().size(), 0uz));
    // The person's own is done at once.
    const auto own = me.there(beside, {"xlings", "install", "one"});
    expect(own.out.contains("ended with 4") && eq(asked().size(), 1uz)) << own.out << own.err;
    write(me.project / "go", "");
    expect(ended(me, id));
}};

// Whatever it connects to goes through the proxy that is named, also what it asks for; and no other way leads out.
UTest Systems__OneProxyIsTheOnlyWayOut{"Systems.OneProxyIsTheOnlyWayOut", tag{"system"}, clause{"RUN-SYSTEM"}, clause{"RUN-NETWORK"}, [] {
    const Owner me;
    if (!me.held) skip("nothing here gives a program a network of its own, so no host is named");
    if (!can().apart) skip("what is written to a system cannot be kept apart here, and an environment like one keeps nothing");
    Upstream    upstream;
    me.defines("by-one", std::format("[has]\nbase = \"box\"\nproxy = \"{}\"\n", upstream.at()));
    const auto said = me.there({"run", "--in", "by-one"}, {"sends", "one.example", "hello", ";", "sends", "two.example", "there"});
    expect(eq(said.status, 0) && eq(lines(said.out), (Words{"hello", "there"}))) << said.out << said.err;
    expect(eq(upstream.asked(), (Words{"CONNECT one.example:443", "CONNECT two.example:443"})));
    // What it may reach can be named as well.
    me.defines("by-one", std::format("[has]\nbase = \"box\"\nconnect = [\"one.example\"]\nproxy = \"{}\"\n", upstream.at()));
    const auto less = me.there({"run", "--in", "by-one"}, {"sends", "one.example", "again", ";", "sends", "two.example", "never"});
    expect(less.out.starts_with("again\n") && less.out.contains("403") && eq(upstream.asked().size(), 3uz)) << less.out << less.err;
    // One that is asked for within a run that has one proxy has that one and no other.
    me.defines("only", std::format("[has]\nproxy = \"{}\"\n", upstream.at()));
    me.defines("another", "[has]\nproxy = \"http://127.0.0.1:9\"\n");
    me.defines("direct-way", "[has]\nconnect = [\"three.example\"]\n");
    const auto asks = [&](std::string_view in) {
        Words words {"tries", "run", "--in", std::string{in}, "--"};
        words.append_range(agent("does", {"sends", "three.example", "nested"}));
        const auto done = me.does({"--in", "only"}, words);
        return done.out + done.err;
    };
    expect(asks("direct-way").contains("nested") && eq(upstream.asked().size(), 4uz) && eq(upstream.asked().back(), "CONNECT three.example:443"));
    expect(asks("another").contains("is another than that of the environment outside") && eq(upstream.asked().size(), 4uz));
    for (const auto& [text, why] : {std::pair{"ftp://127.0.0.1:1", "names no proxy"}, {"http://", "names no proxy"}, {"http://me:word@127.0.0.1:1", "a password"}}) {
        me.defines("odd", std::format("[has]\nproxy = \"{}\"\n", text));
        expect(me.does({"--in", "odd"}, {"where"}).err.contains(why)) << text;
    }
}};

// Whoever was given the project and no more does not come into a system of the person's by asking for one.
UTest Systems__NobodyComesIntoOneByAsking{"Systems.NobodyComesIntoOneByAsking", tag{"system"}, clause{"RUN-SYSTEM"}, clause{"RUN-NEVER-MORE"}, [] {
    const Owner me;
    if (!me.held) skip("nothing here holds a program to what it is given");
    for (const auto* in : {"box", "system:box"}) {
        const auto said = me.does({"--in", "confined"}, {"tries", "run", "--in", in, "--", "tool", "--mtest-child", "does", "write", "/etc/by-asking", "x"});
        expect(!fs::exists(me.root / "etc/by-asking")) << said.out;
        expect((said.out + said.err).contains("not in the environment outside")) << said.out << said.err;
    }
    me.defines("like-it", "[has]\nbase = \"box\"\n");
    const auto said = me.does({"--in", "confined"}, {"tries", "run", "--in", "like-it", "--", "tool", "--mtest-child", "does", "read", "/etc/os-release"});
    expect(!(said.out + said.err).contains("NAME=box")) << said.out << said.err;
}};

// With a kernel of its own the system is the root of its machine: its programs find the same, as the same user, and what is done there
// is done in the system. What luban and the machine bring lies in none of its directories.
UTest Systems__OneInAMachineIsItsRoot{"Systems.OneInAMachineIsItsRoot", tag{"system"}, tag{"machine"}, clause{"RUN-SYSTEM"}, clause{"RUN-MACHINE"}, [] {
    const Owner me;
    have_machines();
    const auto defined = [](std::string_view changes) { return std::format("[has]\nbase = \"box\"\nkernel = \"linux\"\n[keeps]\nchanges = \"{}\"\n", changes); };
    me.defines("booted", defined("keep"));
    me.defines("a-while", defined("discard"));
    const auto had = [&] { return fs::directory_iterator{me.root} | std::views::transform([](const auto& e) { return e.path().filename().string(); }) | std::ranges::to<std::set>(); };
    const Words steps {"where", ";", "variable", "USER", ";", "variable", "HOME", ";", "read", "/etc/os-release", ";", "read", "/usr/share/doc/readme", ";", "read", "file", ";", "list", "/xlings/subos", ";",
                       "read", (me.itself / "notes/one").string(), ";", "write", "/etc/kept", "stays\n", ";", "write", "/usr/bin/new", "x", ";", "read", "/usr/bin/new", ";", "write", "/tmp/one", "x", ";", "write", "file", "changed\n"};
    const Words found {luban::plain(me.project.string()), "user", "/home/user", "NAME=box", "read this", "original", "box", "nothing"};
    const auto said = me.there({"run", "--in", "booted"}, steps);
    expect(eq(said.status, 0)) << said.err;
    expect(std::ranges::equal(lines(said.out) | std::views::take(found.size()), found) && !said.out.ends_with("x\n")) << said.out << said.err;
    expect(eq(read(me.root / "etc/kept"), "stays\n") && eq(read(me.project / "file"), "changed\n") && !fs::exists(me.domain / "subos/box/root/usr/bin/new"));
    expect(eq(me.of(me.last()).environment.kernel, luban::subos::Kernel::own_linux));
    for (const auto* own : {"run", "tmp"}) expect(fs::is_empty(me.root / own)) << own;
    expect(!had().contains(".first") && !had().contains(".okrun") && !had().contains(".system"));
    // For a while only, nothing of it stays.
    if (can().apart) {
        const auto gone = me.there({"run", "--in", "a-while"}, {"write", "/etc/os-release", "NAME=other\n", ";", "read", "/etc/os-release"});
        expect(eq(gone.status, 0) && eq(gone.out, "NAME=other\n") && eq(read(me.root / "etc/os-release"), "NAME=box\n")) << gone.out << gone.err;
    }
    // Who needs to be root is so there, and here whoever they are: what root writes is the person's.
    me.defines("rooted", std::format("{}[keeps]\nchanges = \"keep\"\n", "[has]\nbase = \"box\"\nkernel = \"linux\"\nuser = \"root\"\n"));
    const auto root = me.there({"run", "--in", "rooted"}, {"variable", "USER", ";", "variable", "HOME", ";", "write", "/etc/by-root", "x\n", ";", "write", "/usr/bin/by-root", "x", ";", "read", "/usr/bin/by-root"});
    expect(std::ranges::equal(lines(root.out) | std::views::take(3), Words{"root", "/root", "nothing"}) && eq(read(me.root / "etc/by-root"), "x\n")) << root.out << root.err;
    fs::remove(me.root / "etc/by-root");    // which only the owner of a directory may
    expect(!fs::exists(me.root / "etc/by-root") && !fs::exists(me.domain / "subos/box/root/usr/bin/by-root"));
    me.defines("rooted-here", "[has]\nbase = \"box\"\nuser = \"root\"\n");
    expect(me.there({"run", "--in", "rooted-here"}, {"where"}).err.contains("kernel = \"linux\""));
    // Its packages are changed from outside of it, and that is said.
    const auto asked = me.there({"run", "--in", "booted"}, {"xlings", "install", "one"});
    expect(asked.out.contains("outside of a machine")) << asked.out << asked.err;
}};

// The time of day is that of whoever is at this computer, where the system says none itself.
UTest Systems__ItsTimeOfDayIsThePersons{"Systems.ItsTimeOfDayIsThePersons", tag{"system"}, clause{"RUN-ZONE"}, [] {
    Owner me;
    me.more.emplace_back("TZ", "EST5EDT,M3.2.0,M11.1.0");
    const Words zone {"variable", "TZ", ";", "variable", "LUBAN_ZONE"};
    const auto  said = me.there({"run", "box"}, zone);
    expect(eq(lines(said.out), (Words{"EST5EDT,M3.2.0,M11.1.0", "unset"}))) << said.out << said.err;
    write(me.root / "etc/localtime", "the zone of the system");
    expect(eq(lines(me.there({"run", "box"}, zone).out), (Words{"unset", "unset"})));
}};

// Whoever is in a system can have its names lead anywhere. Outside of it they lead nowhere: what luban looks up and writes there is the
// system's own.
UTest Systems__WhatWasLeftThereLeadsNowhereOutside{"Systems.WhatWasLeftThereLeadsNowhereOutside", tag{"system"}, clause{"RUN-SYSTEM"}, clause{"RUN-NEVER-MORE"}, [] {
    const Owner me;
    if (!fs::exists("/etc/resolv.conf")) skip("nothing says here who knows the names of hosts");
    const auto outside = me.itself / "outside";
    write(outside / "resolv.conf", "mine\n");
    write(outside / "passwd", "root:x:0:0:root:/root:/usr/bin/read-outside\n");
    write(me.root / "etc/kept", "");
    fs::create_symlink(outside / "resolv.conf", me.root / "etc/resolv.conf");
    expect(eq(me.there({"run", "box"}, {"where"}).status, 0));
    expect(eq(read(outside / "resolv.conf"), "mine\n") && !fs::is_symlink(me.root / "etc/resolv.conf") && eq(read(me.root / "etc/resolv.conf"), read("/etc/resolv.conf")));
    fs::rename(me.root / "etc", me.root / "was");
    fs::create_symlink(outside, me.root / "etc");
    static_cast<void>(me.there({"run", "box"}, {"where"}));
    expect(eq(read(outside / "resolv.conf"), "mine\n") && eq(std::ranges::distance(fs::directory_iterator{outside}), 2));
}};
