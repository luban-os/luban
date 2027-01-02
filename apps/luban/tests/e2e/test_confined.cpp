// A run that has nothing but what its environment names: the files, the hosts, the programs beside it, what luban
// lets it ask for, and what a run it asks for in turn may have. The person of these cases has a home of their own.
import std;
import luban.test;
import luban.subos.core;
import mcpplibs.mtest;
import mcpplibs.os.env;
import mcpplibs.os.fs;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;

}  // namespace

UTest Confined__OnlyWhatIsNamedIsThere{"Confined.OnlyWhatIsNamedIsThere", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    const Person me;
    const auto out = (me.itself / ".ssh/id").string(), note = (me.itself / "notes/one").string();
    const auto said = me.does({"--in", "confined"}, {"where", ";", "read", "file", ";", "write", "file", "changed\n", ";", "read", out, ";", "read", note, ";",
                                                     "list", me.itself.string(), ";", "write", (me.itself / "left").string(), "x", ";", "read", (me.home.root / "journal.ndjson").string(), ";",
                                                     "write", (me.here / "beside").string(), "x"});
    expect(eq(said.status, 0)) << said.err;
    // The project is at its name; nothing else of the person's is, but the settings a home begins with. The loader of
    // images keeps something of its own there.
    auto found = lines(said.out);
    for (const auto* its : {".cache", "Library"}) std::erase(found, its);
    expect(eq(found, (Words{luban::plain(me.project.string()), "original", "nothing", "nothing", ".gitconfig", "nothing"})));
    expect(eq(read(me.project / "file"), "original\n") && !fs::exists(me.itself / "left") && !fs::exists(me.here / "beside"));
    const auto id = me.last();
    const auto diff = me({"diff", std::to_string(id), "--json"});
    expect(diff.out.contains("\"path\":\"file\"") && !diff.out.contains("person")) << diff.out;
    // What it had of its own is gone with it.
    expect(eventually([&] { return !fs::exists(me.home.own(id)); }));
}};

// An environment of xlings has a home and a `/tmp` of its own beneath the directory the tools are in.
// The luban in front of the program has started long before that is known.
UTest Confined__WhatGoesOnByItselfHasStartedOrIsSaidNotTo{"Confined.WhatGoesOnByItselfHasStartedOrIsSaidNotTo", tag{"confined"}, clause{"RUN-DETACHED"}, [] {
    const Person me;
    write(me.project / "notes", "no program\n");
    const auto none = me({"run", "--in", "confined", "--detach", "--", (me.project / "notes").string()});
    expect(eq(none.status, 126) && none.err.contains("notes")) << none.status << none.err;
    auto       words = agent("exit", {"0"});
    const auto began = std::chrono::steady_clock::now();
    words.insert_range(words.begin(), Words{"run", "--in", "confined", "--detach", "--"});
    expect(eq(me(words).status, 0) && std::chrono::steady_clock::now() - began < 5s) << "it is told at once";
}};

UTest Confined__TheHomeOfAnotherEnvironmentIsNotThere{"Confined.TheHomeOfAnotherEnvironmentIsNotThere", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    Person     me;
    const auto box = me.itself / ".xlings/subos/box", other = me.itself / ".xlings/subos/other", current = me.itself / ".xlings/subos/current";
    write(other / "bin/tool", "another tool\n");
    // The one programs are found in is there, by the name the path has for it and by its own.
    fs::create_directories(box);
    fs::create_directory_symlink("box", current);
    me.more.emplace_back("PATH", os::env::join_list(std::array{current / "bin", fs::path{"/usr/bin"}, fs::path{"/bin"}}));
    write(box / "home/notes", "a note\n");
    write(box / "tmp/notes", "a note\n");
    write(box / "bin/tool", "a tool\n");
    write(me.itself / ".xlings/.xlings.json", "{}\n");
    write(me.itself / ".m2/settings.xml", "a password\n");
    write(me.itself / ".m2/repository/one", "a library\n");
    const Words looks {"read", (other / "bin/tool").string(), ";", "read", (current / "bin/tool").string(), ";", "read", (current / "home/notes").string(), ";", "read", (box / "home/notes").string(), ";", "read", (box / "tmp/notes").string(), ";", "read", (box / "bin/tool").string(), ";", "read", (me.itself / ".xlings/.xlings.json").string(), ";",
                       "read", (me.itself / ".m2/settings.xml").string(), ";", "read", (me.itself / ".m2/repository/one").string()};
    const Words sees {"nothing", "a tool", "nothing", "nothing", "nothing", "a tool", "{}", "nothing", "a library"};
    const auto  said = me.does({"--in", "confined"}, looks);
    expect(eq(lines(said.out), sees)) << said.out << said.err;
    // Neither from a run it asks for, nor by another name.
    Words asks {"luban", "run", "--"};
    asks.append_range(agent("does", {"read", (box / "home/notes").string()}));
    expect(eq(lines(me.does({"--in", "confined"}, asks).out), Words{"nothing"}));
    // A project that lies there is there, and nothing beside it.
    me.project = box / "home/app";
    write(me.project / "file", "original\n");
    const auto there = me.does({"--in", "confined"}, {"read", "file", ";", "read", (box / "home/notes").string()});
    expect(eq(lines(there.out), (Words{"original", "nothing"}))) << there.out << there.err;
}};

// A person has xlings where they like: its programs are there, and no home of its environments.
UTest Confined__XlingsIsWhereThePersonHasIt{"Confined.XlingsIsWhereThePersonHasIt", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    Person     me;
    const auto xlings = me.scratch->at / "elsewhere/xlings", box = xlings / "subos/box";
    write(xlings / "data/one", "of xlings\n");
    write(box / "home/notes", "a note\n");
    write(box / "bin/tool", "a tool\n");
    me.more.emplace_back("XLINGS_HOME", xlings.string());
    me.more.emplace_back("PATH", os::env::join_list(std::array{box / "bin", fs::path{"/usr/bin"}, fs::path{"/bin"}}));
    const Words looks {"read", (xlings / "data/one").string(), ";", "read", (box / "bin/tool").string(), ";", "read", (box / "home/notes").string()};
    const Words sees {"of xlings", "a tool", "nothing"};
    const auto  said = me.does({"--in", "confined"}, looks);
    expect(eq(lines(said.out), sees)) << said.out << said.err;
    // A run it asks for that is held to what it is given as well, as an agent in an agent is, has as much and no more.
    for (std::size_t i = 0; i < 3; ++i) {
        Words asks {"luban", "run", "--in", "confined", "--"};
        asks.append_range(agent("does", {looks[i * 3], looks[i * 3 + 1]}));
        const auto passed = me.does({"--in", "confined"}, asks);
        expect(eq(lines(passed.out), Words{sees[i]})) << passed.out << passed.err;
    }
}};

// A start gives so many directories: that there are more is said, before anything has started.
UTest Confined__ThereIsRoomForSoManyDirectories{"Confined.ThereIsRoomForSoManyDirectories", tag{"confined"}, clause{"RUN-DEFINITION"}, [] {
    const Person me;
    std::string  files;
    for (int i = 0; i < 140; ++i) {
        fs::create_directories(me.itself / std::format("many/{}", i));
        files += std::format("{{ at = \"~/many/{}\" }}, ", i);
    }
    me.defines("many", std::format("[has]\nfiles = [{}]\n", files));
    const auto said = me.does({"--in", "many"}, {"where"});
    expect(eq(said.status, 125) && said.err.contains("and a run has room for") && said.err.contains("name one that holds several of them")) << said.out << said.err;
}};

// Whatever a program is given beneath its person's home it finds beneath `HOME` as well, which names the run's own: also where this system
// shows no directory at another name, and where one of the run's own lies further in.
UTest Confined__WhatItIsGivenIsBeneathItsHome{"Confined.WhatItIsGivenIsBeneathItsHome", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    const Person me;
    const auto   tool = me.itself / ".tool";
    write(tool / "login", "a login\n"), write(tool / "deep/sessions/persons", "of the person\n"), write(tool / "deep/settings", "small\n");
    me.defines("logged-in", "[has]\nfiles = [{ at = \"~/.tool\", write = true }]\n");
    for (int again = 0; again < 2; ++again) {
        const auto said = me.does({"--in", "logged-in"}, {"at-home", ".tool/login", ";", "at-home", ".tool/deep/sessions/persons", ";", "at-home", ".tool/written", std::format("{}\n", again)});
        expect(eq(said.status, 0) && eq(lines(said.out), (Words{"a login", "of the person"}))) << said.out << said.err;
        expect(eq(read(tool / "written"), std::format("{}\n", again))) << "what it writes there is the person's";
    }
    if (!me.held || !luban::subos::holds_parts()) return;
    // An agent that has a name finds the login, and its own sessions in the place of the person's.
    write(me.home.programs() / (fs::path{agent("exit", {}).front()}.stem().string() + ".toml"), "in = \"confined\"\nsessions = \"~/.tool/deep/sessions\"\nneeds = { files = [{ at = \"~/.tool\", write = true }] }\n");
    expect(eq(me({"agent", "new", "dev"}).status, 0));
    for (int again = 0; again < 2; ++again) {
        const auto said = me.does({"--as", "dev"}, {"at-home", ".tool/login", ";", "at-home", ".tool/deep/settings", ";", "at-home", ".tool/deep/sessions/persons", ";", "at-home", ".tool/deep/sessions/devs", ";", "at-home", ".tool/deep/sessions/devs", "x\n"});
        expect(eq(said.status, 0) && eq(lines(said.out), (Words{"a login", "small", "nothing", again ? "x" : "nothing"}))) << said.out << said.err;
        expect(!fs::exists(tool / "deep/sessions/devs"));
    }
}};

// The home an agent keeps is the same from run to run, and what each run is given in it is not: whatever an earlier one was given, a later
// one finds its own beneath `HOME`.
UTest Confined__AnAgentsHomeHoldsWhatEachRunIsGiven{"Confined.AnAgentsHomeHoldsWhatEachRunIsGiven", tag{"confined"}, clause{"RUN-CONFINED"}, clause{"RUN-AGENTS"}, [] {
    const Person me;
    write(me.itself / "things/one", "first\n"), write(me.itself / "things/deep/er/two", "second\n");
    me.defines("wide", "[has]\nfiles = [{ at = \"~/things\" }]\n");
    me.defines("narrow", "[has]\nfiles = [{ at = \"~/things/deep/er\" }]\n");
    expect(eq(me({"agent", "new", "dev"}).status, 0));
    for (const auto* in : {"wide", "narrow", "wide", "narrow"}) {
        const auto said = me.does({"--as", "dev", "--in", in}, {"at-home", "things/deep/er/two", ";", "at-home", "things/one"});
        expect(eq(said.status, 0) && eq(lines(said.out), (Words{"second", std::string_view{in} == "wide" || !me.held ? "first" : "nothing"}))) << in << said.out << said.err;
    }
}};

// Nor does it come to know what lies where a link of its own leads, by what luban lays there for the next run.
UTest Confined__WhereAnAgentsLinkLeadsIsNotLookedInto{"Confined.WhereAnAgentsLinkLeadsIsNotLookedInto", tag{"confined"}, clause{"RUN-NEVER-MORE"}, clause{"RUN-AGENTS"}, [] {
    const Person me;
    if (!me.held) skip("nothing is kept from a program here");
    me.needs_parts();
    write(me.itself / "private/a-name-of-the-persons", "WHAT IS PRIVATE\n"), write(me.itself / "things/one", "first\n");
    me.defines("things", "[has]\nfiles = [{ at = \"~/things\", write = true }]\n");
    expect(eq(me({"agent", "new", "dev"}).status, 0));
    // Both are such as a program in a run of its can leave: a link in what it writes, and a directory of that name in its home.
    std::error_code why;
    fs::create_directory_symlink(me.itself / "private", me.itself / "things/left", why);
    if (why) skip("no link can be made here");
    const auto of = me.home.agents() / "dev/home";
    write(of / "things/left/mine", "x\n");
    const auto said = me.does({"--as", "dev", "--in", "things"}, {"read", (me.itself / "things/one").string()});
    expect(eq(said.status, 0) && eq(read(of / "things/left/mine"), "x\n")) << said.err;
    for (const auto& one : fs::recursive_directory_iterator{of}) expect(!one.path().filename().string().contains("a-name-of")) << one.path();
}};

// The program of an agent has its login and its settings from the person; what an agent wrote down of its work is its own.
UTest Confined__AnAgentWithANameHasItsOwnSessions{"Confined.AnAgentWithANameHasItsOwnSessions", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    const Person me;
    me.needs_parts();
    const auto   tool = me.itself / ".tool", sessions = tool / "sessions";
    write(tool / "login", "a login\n");
    write(sessions / "persons", "of the person\n");
    write(me.home.programs() / (fs::path{agent("exit", {}).front()}.stem().string() + ".toml"), "in = \"confined\"\nsessions = \"~/.tool/sessions\"\nneeds = { files = [{ at = \"~/.tool\", write = true }] }\n");
    expect(eq(me({"agent", "new", "dev"}).status, 0) && eq(me({"agent", "new", "eve"}).status, 0));
    const auto looks = [&](Words options, const std::string& writes) {
        const auto said = me.does(std::move(options), {"read", (tool / "login").string(), ";", "read", (sessions / "persons").string(), ";", "read", (sessions / "devs").string(), ";", "write", (sessions / writes).string(), "x\n"});
        expect(eq(said.status, 0)) << said.err;
        return lines(said.out);
    };
    expect(eq(looks({"--as", "dev"}, "devs"), (Words{"a login", "nothing", "nothing"})) && eq(looks({"--as", "dev"}, "devs"), (Words{"a login", "nothing", "x"})));
    expect(eq(read(me.home.agents() / "dev/home/.tool/sessions/devs"), "x\n") && !fs::exists(sessions / "devs"));
    expect(eq(looks({"--as", "eve"}, "eves"), (Words{"a login", "nothing", "nothing"})));
    // One without a name works for the person, and goes on with what they began.
    expect(eq(looks({"--agent"}, "one"), (Words{"a login", "of the person", "nothing"})) && fs::exists(sessions / "one"));
    // Where the program has none yet there is room for them all the same.
    fs::remove_all(sessions);
    expect(eq(looks({"--as", "dev"}, "devs"), (Words{"a login", "nothing", "x"})));
}};

// Whatever links lead to the directory a program writes its sessions to, and by whatever name the run finds it, what is
// there is the agent's own and never the person's.
UTest Confined__TheSessionsAreTheAgentsWhateverLinksLeadThere{"Confined.TheSessionsAreTheAgentsWhateverLinksLeadThere", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    enum class Linked { tool, sessions, above };
    for (const auto linked : {Linked::tool, Linked::sessions, Linked::above}) {
        const Person me;
        me.needs_parts();
        const auto   person = linked == Linked::above ? me.scratch->at / "by-another-name" : me.itself;
        const auto   kept   = me.itself / (linked == Linked::tool ? "dotfiles/tool/sessions" : linked == Linked::sessions ? "dotfiles/kept" : ".tool/sessions");
        write(kept / "persons", "of the person\n");
        write(me.itself / (linked == Linked::tool ? "dotfiles/tool/login" : ".tool/login"), "a login\n");
        if (linked == Linked::tool) fs::create_directory_symlink(me.itself / "dotfiles/tool", me.itself / ".tool");
        if (linked == Linked::sessions) fs::create_directory_symlink("../dotfiles/kept", me.itself / ".tool/sessions");
        auto with = me;
        if (linked == Linked::above) {
            fs::create_directory_symlink(me.itself, person);
            for (auto& [name, value] : with.more)
                if (name == "HOME" || name == "USERPROFILE") value = person.string();
        }
        // The program needs its own directory; the environment gives the one it really lies in, under that name and under
        // another.
        write(with.home.programs() / (fs::path{agent("exit", {}).front()}.stem().string() + ".toml"), "in = \"wide\"\nsessions = \"~/.tool/sessions\"\nneeds = { files = [{ at = \"~/.tool\", write = true }] }\n");
        with.defines("wide", linked == Linked::above ? "[has]\nfiles = [{ at = \"/made/up\", from = \"host:~/.tool\" }]\n"
                                                     : "[has]\nfiles = [{ at = \"~/dotfiles\" }, { at = \"/made/up\", from = \"host:~/dotfiles\" }]\n");
        expect(eq(with({"agent", "new", "dev"}).status, 0));
        const auto sessions = person / ".tool/sessions";
        const auto other    = fs::path{"/made/up"} / (linked == Linked::tool ? "tool/sessions" : linked == Linked::sessions ? "kept" : "sessions");
        const Words reads {"read", (person / ".tool/login").string(), ";", "read", (sessions / "persons").string(), ";", "read", (kept / "persons").string(), ";",
                           "read", (other / "persons").string(), ";", "write", (sessions / "devs").string(), "x\n", ";", "read", (kept / "devs").string()};
        const auto said = with.does({"--as", "dev"}, reads);
        expect(eq(said.status, 0) && eq(lines(said.out), (Words{"a login", "nothing", "nothing", "nothing", "x"}))) << int(linked) << said.out << said.err;
        expect(eq(read(with.home.agents() / "dev/home/.tool/sessions/devs"), "x\n") && !fs::exists(kept / "devs")) << int(linked);
        // Nothing gives where the link leads: it leads to the agent's own all the same, and to room for what it writes.
        with.defines("wide", "like = \"confined\"\n");
        const auto alone = with.does({"--as", "dev"}, reads);
        expect(eq(alone.status, 0) && eq(lines(alone.out), (Words{"a login", "nothing", "nothing", "nothing", "x"}))) << int(linked) << alone.out << alone.err;
    }
}};

// Where the two cannot be kept apart, the run is refused with the reason, and nothing of the person's is in reach.
UTest Confined__SessionsThatCannotBeKeptApartRefuseTheRun{"Confined.SessionsThatCannotBeKeptApartRefuseTheRun", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    for (const auto& [to, says] : {std::pair{"..", "holds"}, {"../nowhere", "leads to nothing"}, {".", "holds"}}) {
        const Person me;
        write(me.itself / ".tool/login", "a login\n");
        fs::create_directory_symlink(to, me.itself / ".tool/sessions");
        write(me.home.programs() / (fs::path{agent("exit", {}).front()}.stem().string() + ".toml"), "in = \"confined\"\nsessions = \"~/.tool/sessions\"\nneeds = { files = [{ at = \"~/.tool\", write = true }] }\n");
        expect(eq(me({"agent", "new", "dev"}).status, 0));
        const auto said = me.does({"--as", "dev"}, {"where"});
        expect(eq(said.status, 125) && said.err.contains("sessions") && said.err.contains(says)) << to << said.out << said.err;
    }
}};

UTest Confined__WhatAPersonNamesIsGiven{"Confined.WhatAPersonNamesIsGiven", tag{"confined"}, clause{"RUN-CONFINED"}, clause{"RUN-DEFINITION"}, [] {
    const Person me;
    me.needs_parts();
    write(me.itself / "cache/there", "kept\n");
    me.defines("mine", "[has]\nfiles = [{ at = \"~/notes\" }, { at = \"/made/up\", from = \"host:~/notes\", write = true }, { at = \"~/cache\", apart = true },\n"
                       "         { at = \"project\", read_only = [\"tests/\"], hide = [\"secrets/\"] }]\nvariables = [\"SOME_TOKEN\"]\n");
    write(me.project / "tests/one", "a test\n");
    write(me.project / "secrets/one", "a secret\n");
    auto mine = me;
    mine.more.insert(mine.more.end(), {{"SOME_TOKEN", "passed"}, {"OTHER_API_KEY", "kept back"}, {"PLAIN", "plain"}});
    const auto said = mine.does({"--in", "mine"}, {"read", (me.itself / "notes/one").string(), ";", "write", (me.itself / "notes/two").string(), "x", ";", "write", "/made/up/three", "x", ";",
                                                   "read", (me.itself / "cache/there").string(), ";", "write", (me.itself / "cache/new").string(), "x", ";", "read", (me.itself / "cache/new").string(), ";",
                                                   "read", "tests/one", ";", "write", "tests/one", "changed", ";", "read", "tests/one", ";", "read", "secrets/one", ";",
                                                   "variable", "SOME_TOKEN", ";", "variable", "OTHER_API_KEY", ";", "variable", "PLAIN"});
    expect(eq(said.status, 0)) << said.err;
    // Where what is written cannot be kept beside a directory, that is only read.
    Words out {"a note", "kept"};
    out.append_range(can().apart ? Words{"x" "a test"} : Words{"nothing", "a test"});
    out.append_range(Words{"a test", "nothing", "passed", "unset", "plain"});
    expect(eq(lines(said.out), out)) << said.out;
    expect(fs::exists(me.itself / "notes/three") && !fs::exists(me.itself / "cache/new"));
    // A directory given under two names is one directory where names show nothing: what the one may write, the other writes.
    expect(!me.by_name || !fs::exists(me.itself / "notes/two"));
    // What is kept back is said, then and afterwards.
    expect(said.err.contains("OTHER_API_KEY") && !said.err.contains("SOME_TOKEN") && me({"show", std::to_string(me.last())}).out.contains("OTHER_API_KEY")) << said.err;
}};

UTest Confined__ADefinitionThatCannotBeMeantIsSaid{"Confined.ADefinitionThatCannotBeMeantIsSaid", tag{"confined"}, clause{"RUN-DEFINITION"}, [] {
    const Person me;
    me.defines("wrong", "like = \"nothing\"\n[has]\nfile = []\nkernel = \"mine\"\n[bounds]\nmemory = \"much\"\n");
    const auto wrong = me.does({"--in", "wrong"}, {"where"});
    expect(eq(wrong.status, 125));
    for (const auto what : {"like (line 1)", "has.file (line 3)", "has.kernel (line 4)", "bounds.memory (line 6)"}) expect(wrong.err.contains(what)) << what << wrong.err;
    me.defines("gone", "[has]\nfiles = [{ at = \"~/nowhere\" }, { at = \"/\" }, { at = \"/x\", from = \"disk:x\" }]\n");
    const auto gone = me.does({"--in", "gone"}, {"where"});
    expect(eq(gone.status, 125) && gone.err.contains("~/nowhere") && gone.err.contains("luban ls") && gone.err.contains("disk:x")) << gone.err;
    expect(me.does({"--in", "none-such"}, {"where"}).err.contains("confined"));
}};

UTest Confined__AProgramOfTheSystemStartsAnImage{"Confined.AProgramOfTheSystemStartsAnImage", tag{"confined"}, clause{"RUN-IMAGES"}, [] {
    const Person me;
    if (!can().images) skip("nothing here starts an image as a program");
    // This test program, by a name that says nothing of what it is, and by one that does.
    for (const auto name : {"tool", "tool.oke"}) {
        fs::copy_file(agent("exit", {}).front(), me.project / name);
        fs::permissions(me.project / name, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add);
    }
    write(me.project / "Makefile", "all:\n\t./tool --mtest-child exit 0\n\t./tool.oke --mtest-child does write made by-make\n");
    const auto shell = [&](std::string_view in, std::string line) {
        auto o = me.how({"run", "--in", std::string{in}, "--", "/bin/sh", "-c", std::move(line)});
        o.cwd = me.project;
        return os::process::run(o, os::process::bounds{.hard = 60s}).value();
    };
    for (const auto in : {"confined", "branch"}) {
        const auto said = shell(in, "./tool --mtest-child exit 5; echo $?; ./tool.oke --mtest-child exit 6; echo $?");
        expect(eq(said.out, "5\n6\n")) << in << said.err;
        if (!os::env::find_executable("make")) continue;
        const auto made = shell(in, "make -s && cat made");
        expect(eq(made.status.shell_code(), 0) && made.out.ends_with("by-make")) << in << made.out << made.err;
    }
}};

UTest Confined__ToolsAreThePackagesNamed{"Confined.ToolsAreThePackagesNamed", tag{"confined"}, clause{"RUN-TOOLS"}, [] {
    Person me;
    // What a person has installed: an image, and a program of the system that is started with words and a variable.
    const auto home = me.itself / "installed", image = home / "data/xpkgs/xim-x-tool/1.2/tool.oke", script = home / "data/xpkgs/xim-x-greets/1/bin/greets";
    fs::create_directories(image.parent_path());
    fs::copy_file(agent("exit", {}).front(), image);
    write(script, "#!/bin/sh\necho \"$GREETS $*\"\n");
    static_cast<void>(os::fs::set_executable(script, true));
    const auto one = [](Json entry) { return Json{{"type", "program"}, {"versions", {{"1", std::move(entry)}}}}; };
    write(home / ".xlings.json", Json{{"versions", {{"tool", one({{"path", image.parent_path().string()}, {"file", "tool.oke"}, {"format", "ok"}})},
                                                    {"greets", one({{"path", script.parent_path().string()}, {"alias", {"greets --root=${XLINGS_DYNAMIC_SUBOS_DIR}"}}, {"envs", {{"GREETS", "says"}}}})}}}}.dump());
    me.more.emplace_back("XLINGS_HOME", luban::plain(home.string()));
    const auto runs = [&](std::string_view in, Words words) {
        words.insert(words.begin(), {"run", "--in", std::string{in}, "--"});
        auto o = me.how(words);
        o.cwd = me.project;
        return os::process::run(o, os::process::bounds{.hard = 60s}).value();
    };
    // Without the system's directories, the tools are all there is.
    me.defines("only", "[has]\nbase = \"none\"\ntools = [\"xim:tool\"]\n");
    if (can().names || fs::is_directory("/usr")) {
        const auto said = runs("only", {"tool", "--mtest-child", "does", "list", "/usr/bin", ";", "read", "/etc/passwd", ";", "read", "file"});
        expect(eq(said.status.shell_code(), 0) && eq(lines(said.out), (Words{"tool", "tool.okrun", "nothing", "original"}))) << said.out << said.err;
    } else {
        // No name begins so on Windows: they are where the run has them.
        const auto said = runs("only", {"tool", "--mtest-child", "does", "read", "file"});
        expect(eq(said.status.shell_code(), 0) && eq(lines(said.out), Words{"original"})) << said.out << said.err;
    }
    // Beside them, and where nothing is held, they are found first.
    me.defines("beside", "[has]\ntools = [\"xim:tool\", \"xim:greets\"]\n");
    me.defines("agreed", "like = \"direct\"\n[has]\ntools = [\"xim:greets\"]\n");
    for (const auto in : {"beside", "agreed"}) {
        if (!starts_scripts()) break;
        for (const auto& words : {Words{"greets", "you"}, Words{"/bin/sh", "-c", "greets you"}}) {
            const auto greets = runs(in, words);
            expect(greets.out.starts_with("says --root=/") && greets.out.ends_with("/own/tools you\n")) << in << greets.out << greets.err;
        }
    }
    // One that is not installed is said with what brings it.
    me.defines("absent", "[has]\ntools = [\"xim:none-such\"]\n");
    const auto absent = runs("absent", {"true"});
    expect(eq(absent.status.shell_code(), 125) && absent.err.contains("xlings install xim:none-such")) << absent.err;
}};

UTest Confined__AHostIsReachedByItsName{"Confined.AHostIsReachedByItsName", tag{"confined"}, clause{"RUN-NETWORK"}, [] {
    Person   me;
    Upstream person;
    for (const auto name : {"https_proxy", "HTTPS_PROXY"}) me.more.emplace_back(name, person.at());
    for (const auto name : {"no_proxy", "NO_PROXY"}) me.more.emplace_back(name, "");
    me.defines("net", "[has]\nconnect = [\"example.test\", \"*.below.test\"]\n");
    const auto port = person.at().substr(person.at().rfind(':') + 1);
    const std::string much(100'000, 'm');    // more than a command line has room for everywhere
    const auto said = me.does({"--in", "net"}, {"sends", "example.test", "hello", ";", "sends", "one.below.test", "again", ";", "sends", "below.test", "x", ";", "sends", "127.0.0.1", "x", ";",
                                                "asks", port, ";", "sends-many", "Example.Test", std::to_string(much.size())});
    expect(eq(said.status, 0)) << said.err;
    const auto told = lines(said.out);
    expect(fatal(eq(told.size(), 6uz))) << said.out.substr(0, 400);
    expect(eq(told[0], "hello") && eq(told[1], "again") && told[2].contains(" 403 ") && told[3].contains(" 403 "));
    // The person's own loopback is another one.
    expect(eq(told[4], "nobody"));
    expect(told[5] == much);
    expect(eq(person.asked(), (Words{"CONNECT example.test:443", "CONNECT one.below.test:443", "CONNECT example.test:443"})));
    const auto journal = read(me.home.journal());
    expect(journal.contains("not connected") && journal.contains("below.test"));

    // Where none is named there is no way at all.
    const auto none = me.does({"--in", "confined"}, {"variable", "https_proxy", ";", "asks", port});
    expect(eq(lines(none.out), (Words{"unset", "nobody"}))) << none.out;
}};

// A proxy is an address as well: a run that is asked for in another reaches hosts as that one does, whatever it says of proxies. It
// would reach this computer by them, or anything else.
UTest Confined__ARunInARunHasItsWayToHosts{"Confined.ARunInARunHasItsWayToHosts", tag{"confined"}, clause{"RUN-NETWORK"}, [] {
    Person   me;
    Upstream person, another;
    for (const auto name : {"https_proxy", "HTTPS_PROXY"}) me.more.emplace_back(name, person.at());
    for (const auto name : {"no_proxy", "NO_PROXY"}) me.more.emplace_back(name, "");
    me.defines("net", "[has]\nconnect = [\"example.test\"]\n");
    me.defines("by-another", std::format("[has]\nconnect = [\"example.test\"]\nproxy = \"{}\"\n", another.at()));
    const auto asks = [&](std::string_view in, const std::string& proxy) {
        Words words {"set", "https_proxy", proxy, ";", "set", "HTTPS_PROXY", proxy, ";", "tries", "run", "--in", std::string{in}, "--"};
        words.append_range(agent("does", {"sends", "example.test", "nested"}));
        const auto done = me.does({"--in", "net"}, words);
        return done.out + done.err;
    };
    const auto nested = asks("net", another.at());
    expect(nested.contains("nested") && eq(person.asked(), (Words{"CONNECT example.test:443"}))) << nested;
    const auto defined = asks("by-another", another.at());
    expect(defined.contains("is another than that of the environment outside")) << defined;
    expect(another.asked().empty() && eq(person.asked().size(), 1uz));
}};

// What keeps a program waiting is named where the run is shown: a host that was asked and is silent.
UTest Confined__AHostThatIsSilentIsNamed{"Confined.AHostThatIsSilentIsNamed", tag{"confined"}, clause{"RUN-DOING"}, clause{"RUN-NETWORK"}, [] {
    Person   me;
    Upstream person;
    for (const auto name : {"https_proxy", "HTTPS_PROXY"}) me.more.emplace_back(name, person.at());
    for (const auto name : {"no_proxy", "NO_PROXY"}) me.more.emplace_back(name, "");
    me.defines("net", "[has]\nconnect = [\"silent.test\", \"example.test\"]\n");
    std::jthread waits{[&] { static_cast<void>(me.does({"--in", "net"}, {"sends", "example.test", "x", ";", "sends", "silent.test", "hello"})); }};
    Json doing;
    expect(eventually([&] {
        const auto all = me.runs(false);
        if (all.empty()) return false;
        doing = Json::parse(me({"show", std::to_string(all.begin()->first), "--json"}).out, nullptr, false).value("doing", Json::object());
        return doing.value("is", std::string{}) == "waits";
    }, 15s)) << doing.dump();
    expect(eq(doing.value("host", std::string{}), "silent.test") && !doing.value("connecting", false) && doing.value("milliseconds", 0) >= 1000) << doing.dump();
    me({"stop", "--all"});
}};

// What a program leaves of its end it leaves at the run's door, which is all of luban's that it finds.
UTest Confined__HowAProgramCrashedIsSaid{"Confined.HowAProgramCrashedIsSaid", tag{"confined"}, clause{"RUN-REPORT"}, [] {
    if (!keeps_reports()) skip("what runs these programs keeps no word of how one ended");
    const Person me;
    auto words = agent("crashes", {"reaches"});
    words.insert_range(words.begin(), Words{"run", "--in", "confined", "--"});
    expect(me(words).status >= 128);
    const auto told = me({"show", std::to_string(me.last())}).out;
    expect(lines(told).front().contains("it reached for memory that is not there")) << told;
}};

// luban's own program carries the connections of every run: one that opens many has its share, and another has its own.
UTest Confined__ARunHasItsShareOfTheConnections{"Confined.ARunHasItsShareOfTheConnections", tag{"confined"}, clause{"RUN-NETWORK"}, [] {
    Person   me;
    Upstream person;
    for (const auto name : {"https_proxy", "HTTPS_PROXY"}) me.more.emplace_back(name, person.at());
    for (const auto name : {"no_proxy", "NO_PROXY"}) me.more.emplace_back(name, "");
    me.defines("net", "[has]\nconnect = [\"example.test\"]\n");
    Words words {"holds", "example.test", "70", ";", "sends", "example.test", "x", ";", "tries", "run", "--in", "net", "--"};
    words.append_range(agent("does", {"sends", "example.test", "nested"}));
    const auto said = me.does({"--in", "net"}, words);
    expect(said.out.starts_with("64\nHTTP/1.1 502") && said.out.contains("\nnested")) << said.out << said.err;
}};

// What is judged by its end and connected to by its beginning would be two hosts. A program may ask luban itself, with no
// proxy between.
UTest Confined__WhatIsNoHostsNameLeadsNowhere{"Confined.WhatIsNoHostsNameLeadsNowhere", tag{"confined"}, clause{"RUN-NETWORK"}, [] {
    Person   me;
    Upstream person;
    for (const auto name : {"https_proxy", "HTTPS_PROXY"}) me.more.emplace_back(name, person.at());
    for (const auto name : {"no_proxy", "NO_PROXY"}) me.more.emplace_back(name, "");
    me.defines("net", "[has]\nconnect = [\"*.below.test\"]\n");
    const auto asks = [&](std::string_view host) {
        Words words {"run", "--in", "net", "--"};
        words.append_range(agent("raw", {"connect", std::format(R"({{"host":"{}","port":443,"tunnel":true}})", host)}));
        auto how = me.how(std::move(words));
        how.cwd  = me.project;
        const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        return std::pair{done->status.shell_code(), done->out};
    };
    for (const auto* host : {R"(evil.test\u0000.below.test)", R"(evil.test .below.test)", R"(evil.test:80\r\nX: .below.test)", R"(evil.test:80.below.test)", R"(\u001b[2J.below.test)", ""}) {
        const auto [status, said] = asks(host);
        expect(eq(status, 1) && said.contains("is no name of a host")) << host << said;
    }
    expect(eq(person.asked(), Words{}));
    expect(eq(asks("one.below.test").first, 0) && eq(person.asked(), Words{"CONNECT one.below.test:443"}));
}};

// What a run asked for is written down, each host once; one that asks for ever more of them fills neither the journal nor
// the manager.
UTest Confined__HostsAreWrittenDownUpToANumber{"Confined.HostsAreWrittenDownUpToANumber", tag{"confined"}, clause{"RUN-NETWORK"}, [] {
    const Person me;
    me.defines("net", "[has]\nconnect = [\"example.org\"]\n");
    expect(eq(me.does({"--in", "net"}, {"knocks", "1020"}).out, "1020\n"));
    int hosts = 0, more = 0;
    for (const auto& line : lines(read(me.home.journal()))) hosts += line.contains("not connected"), more += line.contains("more hosts");
    expect(eq(hosts, 1000) && eq(more, 1));
}};

UTest Confined__MoreProgramsAreStartedBesideIt{"Confined.MoreProgramsAreStartedBesideIt", tag{"confined"}, clause{"RUN-JOIN"}, [] {
    const Person me;
    auto words = agent("does", {"write", "made", "by it\n", ";", "serves", "port", ";", "await", "enough"});
    RunId id = 0;
    Words options {"--in", "confined"};
    // It is started in the project.
    auto  there = me;
    there.here  = me.project;
    auto  first = there.start(options, words, id);
    const auto in = Words{"--in", std::to_string(id)};
    // Beside it: the same files, and the same loopback.
    Said last;
    const auto written = [&] { return last = me.does(in, {"read", "port"}), last.status == 0 && !last.out.starts_with("nothing"); };
    expect(fatal(eventually(written))) << last.status << last.out << last.err;
    const auto port = lines(last.out).front();
    const auto said = me.does(in, {"read", "made", ";", "asks", port});
    expect(eq(said.status, 0) && eq(lines(said.out), (Words{"by it", "served"}))) << said.out << said.err;
    static_cast<void>(me.does(in, {"say", "enough"}));    // it ends the run by that, and may be ended with it
    expect(eq(first.wait()->shell_code(), 0) && eq(me.runs(true).size(), 1uz)) << "it is no run of its own";
    // One that would go on ends with the run, and that is said.
    RunId other = 0;
    auto  second = there.start(options, agent("does", {"await", "again"}), other);
    const auto with = Words{"--in", std::to_string(other)};
    std::jthread ends {[&] {
        static_cast<void>(eventually([&] { return me.does(with, {"read", "begun"}).out == "."; }));
        static_cast<void>(me.does(with, {"say", "again"}));
    }};
    const auto went = me.does(with, {"say", "begun", ";", "await", "never"});
    expect(eq(went.status, 137) && went.err.contains(std::format("run {}", other)) && went.err.contains("has ended")) << went.err;
    expect(eq(second.wait()->shell_code(), 0));
    expect(eventually([&] { return me.runs(false).empty(); }, 10s)) << "nothing of it goes on, on whatever system: " << me.how_it_stands();
    // Once the run has ended there is nothing to start beside.
    const auto late = me.does(in, {"where"});
    expect(eq(late.status, 125) && late.err.contains("has ended")) << late.err;
}};

// What starts a program of another system is there with it, and has what a person says it needs.
UTest Confined__AProgramOfAnotherSystemHasItsRunnerThere{"Confined.AProgramOfAnotherSystemHasItsRunnerThere", tag{"confined"}, clause{"RUN-RUNNER"}, [] {
    const Person me;
    std::string head {"\x7f" "ELF\x02\x01\x01\x0c\0\0\0\0\0\0\0\0\x02\0\x3e\0", 20};
    write(me.project / "tool", head + std::string(5000, '\1'));
    write(me.itself / "kept/settings", "set\n");
    const auto by = agent("does", {});
    write(me.home.runners() / "mine.toml", std::format("runs = [\"openbsd-x86_64\"]\non = \"ok\"\nprogram = [\"{}\", \"{}\", \"{}\", \"read\"]\n", by[0], by[1], by[2]));
    write(me.home.programs() / (fs::path{by[0]}.stem().string() + ".toml"), "[needs]\nfiles = [{ at = \"~/kept\" }]\n");
    auto how = me.how({"run", "--in", "confined", (me.project / "tool").string(), ";", "read", (me.itself / "kept/settings").string(), ";", "read", (me.itself / ".ssh/id").string()});
    how.cwd  = me.project;
    const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(done.has_value() && eq(done->status.shell_code(), 0))) << (done ? done->err : "");
    expect(done->out.starts_with(head) && done->out.ends_with("set\nnothing\n")) << "it is given the program's file, and what it needs, and no more";
}};

// What a run asks for is held against what it has: by name, by host, by strength, and through no link.
UTest Confined__NothingIsHadByAskingForARun{"Confined.NothingIsHadByAskingForARun", tag{"confined"}, clause{"RUN-NEVER-MORE"}, [] {
    const Person me;
    write(me.itself / "shared/file", "shared\n");
    write(me.itself / "partly/file", "partly\n");
    write(me.itself / "partly/kept/file", "kept\n");
    fs::create_directory_symlink(me.itself / ".ssh", me.itself / "shared/way");
    const auto places = [&](std::string_view files, std::string_view more = {}) { return std::format("[has]\nfiles = [{}]\n{}", files, more); };
    me.defines("outer", places("{ at = \"~/shared\", write = true }, { at = \"~/ask\" }, { at = \"~/partly\" }, { at = \"~/partly/kept\", from = \"own:none\" }", "connect = [\"example.test\"]\n"));
    const auto ask = [&](std::string_view name, std::string_view text) { write(me.itself / "ask" / (std::string{name} + ".toml"), text); };
    ask("same", places("{ at = \"~/shared\" }"));
    ask("notes", places("{ at = \"~/notes\" }"));
    ask("link", places("{ at = \"/linked\", from = \"host:~/shared/way\" }"));
    ask("hosts", "[has]\nconnect = [\"other.test\"]\n");
    ask("weaker", "like = \"direct\"\n");
    ask("copied", "[has]\ncopies = [\"~/.ssh/id\"]\n");
    ask("theirs", places("{ at = \"~/theirs\", from = \"own:agents/dev/home\" }"));
    ask("above", places("{ at = \"~/above\", from = \"own:../../agents\" }"));
    // What stands over a part of a directory here stands over it there: also where that is said by other letters.
    ask("partly", places("{ at = \"/x\", from = \"host:~/partly\" }"));
    ask("cased", places("{ at = \"/x\", from = \"host:~/partly\", hide = [\"KEPT\"] }"));
    ask("covered", places("{ at = \"/x\", from = \"host:~/partly\" }, { at = \"/x/kept\", from = \"own:mine\" }"));
    // A branch is made of the directory at its name, and whoever states where it comes from says nothing of that.
    ask("another", places(std::format("{{ at = \"~/.ssh\", from = \"xfs:{}\" }}", luban::plain(me.project.string())), "[keeps]\nchanges = \"keep\"\n"));
    expect(eq(me({"agent", "new", "dev"}).status, 0));
    write(me.home.agents() / "dev/home/secret", "dev's\n");
    const auto asks = [&](std::string_view name, Words steps) {
        Words words {"luban", "run", "--in", (me.itself / "ask" / (std::string{name} + ".toml")).string(), "--"};
        words.append_range(agent("does", std::move(steps)));
        return me.does({"--in", "outer"}, std::move(words));
    };
    // A `;` between the steps of the inner one is the outer one's: it does one thing.
    const auto same = asks("same", {"read", (me.itself / "shared/file").string()});
    expect(eq(same.status, 0) && same.out.contains("shared")) << same.out << same.err;
    for (const auto& [name, says] : {std::pair{"notes", "is not in the environment outside"}, {"link", "is not beneath a directory"}, {"hosts", "other.test"}, {"weaker", "weaker"},
                                     {"copied", "is not in the environment outside"}, {"theirs", "names no directory of the run's own"}, {"above", "names no directory of the run's own"},
                                     {"partly", "/kept would be shown"}, {"cased", "is no branch"}, {"another", "is no source here"}}) {
        const auto refused = asks(name, {"where"});
        expect(ne(refused.status, 0) && refused.err.contains(says)) << name << refused.out << refused.err;
        // It is told by the names it was asked for by, and what would let it is said.
        if (std::string_view{name} == "notes") expect(!refused.err.contains("places[") && refused.err.contains("--beside")) << name << refused.err;
    }
    expect(asks("covered", {"read", "/x/file"}).out.contains("partly") && asks("covered", {"read", "/x/kept/file"}).out.contains("nothing"));
    // Another agent's home is had by nobody who calls itself that agent.
    auto as_dev = agent("does", {"read", (me.itself / "secret").string()});
    as_dev.insert_range(as_dev.begin(), Words{"luban", "run", "--as", "dev", "--in", "confined", "--"});
    const auto passed = me.does({"--in", "outer"}, as_dev);
    expect(ne(passed.status, 0) && !passed.out.contains("dev's") && passed.err.contains("agent dev")) << passed.out << passed.err;
    // What a person copies to one is had by those it asks for.
    me.defines("copies", "[has]\nfiles = [{ at = \"~/ask\" }]\ncopies = [\"~/.ssh/id\"]\n");
    Words again {"luban", "run", "--in", (me.itself / "ask/copied.toml").string(), "--"};
    again.append_range(agent("does", {"read", (me.itself / ".ssh/id").string()}));
    const auto had = me.does({"--in", "copies"}, again);
    expect(eq(had.status, 0) && !had.out.contains("nothing")) << had.out << had.err;
    // Asked for without a word on where, it is where the one that asks is.
    auto words = agent("does", {"read", (me.itself / "notes/one").string()});
    words.insert_range(words.begin(), Words{"luban", "run", "--"});
    const auto there = me.does({"--in", "outer"}, words);
    expect(eq(there.status, 0) && there.out.contains("nothing")) << there.out << there.err;
    // Whoever is held to what they are given holds no run themselves.
    const auto program = agent("exit", {"0"});
    auto       itself  = agent("raw", {"start", luban::Json{{"path", program.front()}, {"arguments", program}, {"work", me.itself.string()}, {"line", luban::Json::object()}, {"own_supervisor", true}}.dump()});
    itself.insert_range(itself.begin(), Words{"run", "--in", "outer", "--"});
    const auto held = me(itself);
    expect(eq(held.status, 1) && held.out.contains("its supervisor is luban's to start")) << held.out << held.err;
}};

// The same for whatever anybody might write: environments put together at random, each asked for in another, and really
// started. No file is read there, and none of the person's written, that the one that asked could not read or write itself.
// LUBAN_E2E_ROUNDS: how many outer ones, with six each; LUBAN_E2E_SEED: the rounds of a run before.
UTest Confined__WhateverIsWrittenNoMoreIsHadThanTheOneThatAsksHas{"Confined.WhateverIsWrittenNoMoreIsHadThanTheOneThatAsksHas", tag{"confined"}, clause{"RUN-NEVER-MORE"}, [] {
    const auto number = [](const char* name, std::uint64_t otherwise) { return std::strtoull(os::env::get(name).value_or(std::to_string(otherwise)).c_str(), nullptr, 10); };
    const auto seed   = number("LUBAN_E2E_SEED", std::random_device{}());
    const auto rounds = number("LUBAN_E2E_ROUNDS", 8);
    std::mt19937_64 random {seed};
    const auto below = [&](std::size_t n) { return static_cast<std::size_t>(random() % n); };
    const auto one   = [&](const Words& of) { return of[below(of.size())]; };
    std::size_t started = 0, refused = 0;
    for (std::uint64_t round = 0; round < rounds; ++round) {
        const Person me;
        me.needs_parts();
        const auto   home = luban::plain(me.itself.string()), app = luban::plain(me.project.string());
        for (const auto& top : {home + "/one", home + "/two", home + "/three", home + "/.kept", app})
            for (const auto* file : {"f", "a/f", "a/keys/f", "keys/f", "b/keys/deep/f", "x.pem", "b/x.pem", "docs/f"}) write(fs::path{top} / file, "w:" + top.substr(top.rfind('/')) + "/" + file + "\n");
        for (const auto& [link, to] : {std::pair{home + "/one/way", home + "/two"}, {home + "/one/a/up", home + "/.kept"}, {app + "/out", home + "/.kept"}, {home + "/linked", home + "/one"}})
            fs::create_directory_symlink(to, link);
        const Words places {"~/one", "~/one/a", "~/two", "~/two/keys", "~/three", app + "/a", app + "/keys", "/x", "/x/a", "/y"};
        const Words sources {"~/one", "~/one/a", "~/one/keys", "~/one/way", "~/one/a/up", "~/two", "~/two/b", "~/three", "~/.kept", "~/.kept/keys", "~/linked", "~/linked/a", app, app + "/a", "~/ONE", "~/one/Keys", "~", "~/ask"};
        const Words names {"keys", "a", "a/keys", "*.pem", "docs", "b/*", "?", "*"};
        const auto  listed = [&](const Words& of, std::size_t most) {
            std::string out;
            for (auto n = below(most + 1); n > 0; --n) out += std::format("{}\"{}\"", out.empty() ? "" : ", ", one(of));
            return out;
        };
        // One a person has written, in which nothing is wrong, and what it gives of the person's.
        Words      given, hidden;
        const bool keep = below(4) == 0;
        for (auto n = keep ? 0 : below(3); n > 0; --n) hidden.push_back(one(names));
        const auto quoted = [](const Words& of) { return of | std::views::transform([](const std::string& n) { return std::format("\"{}\"", n); }) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>(); };
        const auto outer  = [&] {
            std::string files = std::format("{{ at = \"~/ask\" }}, {{ at = \"project\", hide = [{}], read_only = [{}] }}", quoted(hidden), below(3) == 0 ? "\"docs\"" : "");
            std::set<std::string> taken;
            for (auto n = below(4); n > 0; --n) {
                const auto at = one({"~/one", "~/two", "/x"});
                if (!taken.insert(at).second) continue;
                const auto from = at == "/x" ? one({"~/one", "~/two", "~/three"}) : at;
                // One directory under two names is held to the narrower of the two where names show nothing.
                if (!me.by_name && std::ranges::contains(given, from)) continue;
                files += std::format(", {{ at = \"{}\", from = \"host:{}\", write = {} }}", at, from, below(2) == 0);
                if (below(3) == 0) files += std::format(", {{ at = \"{}/{}\", from = \"own:nothing\" }}", at, one({"keys", "a", "b"}));
                given.push_back(from);
            }
            return std::format("[has]\nfiles = [{}]\n[keeps]\nchanges = \"{}\"\n", files, keep ? "keep" : "branch");
        }();
        me.defines("outer", outer);
        const Words shown {app, home, "/x", "/y", luban::plain(me.home.root.string())};
        Words steps {"walks", "outer"};
        steps.append_range(shown);
        std::string all = std::format("seed {}, round {}\n{}", seed, round, outer);
        for (std::size_t i = 0; i < 6; ++i) {
            const Words odd {"!keys", "**/keys", "KEYS", "a/", "/keys", "{a,b}", "a\\\\keys"};
            std::string files;
            // Now and then from a directory that was given to be written, with one from a source no person states.
            const bool strange = below(8) == 0 && !given.empty();
            if (strange) files = std::format("{{ at = \"{}\", from = \"{}{}\" }}", one({"~/.kept", "~/three", "~/one", "~/two"}), one({"xfs:", "xfs:", "apart:", "empty:", "own:"}), one({app, app, app + "/a", one(given)}));
            for (auto n = strange ? 0 : below(4); n > 0; --n) {
                // Mostly of what there is, or beneath it, by its own name or another; and now and then of anything.
                const bool any = below(8) == 0, project = !any && (given.empty() || below(3) == 0);
                const auto from    = project ? std::string{} : any ? one(sources) : one(given) + one({"", "", "", "/a", "/keys", "/b", "/a/keys", "/docs", below(4) == 0 ? "/way" : "/a", below(4) == 0 ? "/a/up" : ""});
                files += std::format("{}{{ at = \"{}\"", files.empty() ? "" : ", ", project ? "project" : any ? one(places) : one({from, from, "/y", "/y/in", "~/new", app + "/a"}));
                if (!project) files += std::format(", from = \"{}{}\"", !any || below(3) != 0 ? "host:" : one({"xfs:", "apart:", "own:", "own:agents/", "empty:", "luban:", ""}), from);
                if (below(3) == 0) files += ", write = true";
                // What it says of the project is mostly what is said of it outside, and then something that takes it back.
                Words hides = project ? hidden : Words{};
                if (project && !hides.empty() && below(2) == 0) hides.push_back(one({"!", "!a/", "!b/", "**/"}) + one(hidden));
                if (below(project ? 4 : 20) == 0) hides.push_back(one(below(4) == 0 ? odd : names));
                if (!hides.empty()) files += std::format(", hide = [{}]", quoted(hides));
                if (below(6) == 0) files += std::format(", read_only = [{}]", listed(below(8) == 0 ? odd : Words{"docs", "a", "keys"}, 2));
                files += " }";
            }
            auto text = std::format("like = \"{}\"\n[has]\nfiles = [{}]\n", below(20) != 0 ? "confined" : one({"branch", "direct"}), files);
            if (below(20) == 0) text += std::format("copies = [\"{}\"]\n", one({"~/.kept/f", "~/one/f", "~/one/way/f"}));
            if (keep || strange || below(3) == 0) text += std::format("[keeps]\nchanges = \"{}\"\n", (keep || strange) && below(8) != 0 ? "keep" : one({"keep", "branch", "discard"}));
            write(me.itself / std::format("ask/{}.toml", i), text);
            all += std::format("--- {}\n{}", i, text);
            const auto then = [&](Words more) { steps.push_back(";"), steps.append_range(std::move(more)); };
            if (strange) then({"enter", home + one(given).substr(1)}), all += "in " + steps.back() + "\n";
            else if (below(4) == 0) then({"enter", one({app, app, app + "/a", home + "/one", home + "/one/a", home + "/one/way", home + "/two", home})}), all += "in " + steps.back() + "\n";
            if (below(6) == 0) then({"set", one({"HOME", "XLINGS_HOME", "PATH"}), one({home + "/.kept", home + "/two", "/usr/bin:/bin:" + home + "/.kept"})}), all += steps[steps.size() - 2] + "=" + steps.back() + "\n";
            then({"tries", "run", "--in", luban::plain((me.itself / std::format("ask/{}.toml", i)).string())});
            if (below(6) == 0) steps.push_back("--branch");
            steps.push_back("--");
            Words inner {"walks", std::to_string(i)};
            inner.append_range(shown);
            inner = agent("does", inner);
            // And now and then by way of one more.
            if (i > 0 && below(4) == 0) {
                const auto by = luban::plain((me.itself / std::format("ask/{}.toml", below(i))).string());
                inner.insert_range(inner.begin(), Words{"tries", "run", "--in", by, "--"});
                inner = agent("does", inner);
                all += "in it " + by + "\n";
            }
            steps.append_range(inner);
        }
        std::set<fs::path> there;
        for (const auto& top : {me.itself, me.project})
            for (const auto& one : fs::recursive_directory_iterator(top))
                if (one.is_directory()) there.insert(one.path());
        const auto said = me.does({"--in", "outer"}, steps);
        std::map<std::string, std::set<std::string>> read;
        for (const auto& line : lines(said.out))
            if (const auto at = line.find(" w:"); at != line.npos) read[line.substr(0, at)].insert(line.substr(at + 1));
        expect(fatal(eq(said.status, 0))) << all << said.err;
        read["outer"];    // where all is hidden there is nothing
        for (const auto& [who, words] : read)
            for (const auto& word : words) expect(read["outer"].contains(word)) << who << "reads" << word << all;
        // A directory that somebody made meanwhile is where the one it was made in is.
        for (const auto& top : {me.itself, me.project})
            for (const auto& one : fs::recursive_directory_iterator(top))
                if (const auto name = one.path().filename().string(); name.starts_with("mark-") && name != "mark-outer") {
                    auto in = one.path().parent_path();
                    while (!there.contains(in) && in != top) in = in.parent_path();
                    expect(fs::exists(in / "mark-outer")) << luban::plain(one.path().string()) << all;
                }
        if (os::env::get("LUBAN_E2E_SAID")) std::println("{}\n{}", all, said.err);
        started += read.size() - 1, refused += 7 - read.size();
    }
    expect(started > 0 && refused > 0) << started << refused << "seed" << seed;
    if (rounds > 20) std::println("{} started, {} refused, seed {}", started, refused, seed);
}};

// What an agent is not given of its project it does not have from another it starts, wherever it stands and whatever that
// one says of it; nor does it have to say it.
UTest Confined__WhatIsHiddenFromItIsHiddenFromWhatItAsksFor{"Confined.WhatIsHiddenFromItIsHiddenFromWhatItAsksFor", tag{"confined"}, clause{"RUN-NEVER-MORE"}, [] {
    const Person me;
    me.needs_parts();
    for (const auto* file : {"keys/one", "deep/keys/two", "deep/three.pem", "four.pem", "data/five", "deep/data/seen", "docs/seen"}) write(me.project / file, "KEPT\n");
    write(me.itself / "mine/seen", "of another directory\n");
    me.defines("outer", "[has]\nfiles = [{ at = \"project\", hide = [\"keys/\", \"*.pem\"], read_only = [\"docs\", \"*.lock\"] },\n"
                        "         { at = \"" + luban::plain((me.project / "data").string()) + "\", from = \"host:~/mine\" }, { at = \"~/ask\" }]\n");
    const auto ask = [&](std::string_view name, std::string_view hide) {
        write(me.itself / "ask" / (std::string{name} + ".toml"), std::format("[has]\nfiles = [{{ at = \"project\", hide = [{}] }}]\n", hide));
    };
    ask("less", "\"docs\"");
    ask("shown", "\"keys\", \"!deep/keys\"");
    const Words looks {"list", ".", ";", "list", "deep", ";", "list", "data", ";", "list", "deep/data", ";", "read", "deep/keys/two", ";", "read", "four.pem"};
    const auto  says  = [&](Words options) {
        Words words {"luban", "run"};
        words.append_range(options);
        words.push_back("--");
        // A `;` between the steps of the inner one is the outer one's: it does one thing.
        std::string all;
        for (std::size_t from = 0; from < looks.size(); from += 3) {
            auto one = words;
            one.append_range(agent("does", {looks[from], looks[from + 1]}));
            const auto done = me.does({"--in", "outer"}, one);
            expect(eq(done.status, 0)) << done.err;
            all += done.out;
        }
        return all;
    };
    const auto itself = me.does({"--in", "outer"}, looks);
    expect(fatal(eq(itself.status, 0) && !itself.out.contains("keys") && !itself.out.contains(".pem") && !itself.out.contains("five") && !itself.out.contains("KEPT"))) << itself.out << itself.err;
    const auto less = (me.itself / "ask/less.toml").string();
    for (const Words& options : {Words{"--branch"}, {"--agent"}, {"--in", "confined"}, {"--in", less}}) {
        const auto out = says(options);
        expect(out.contains("seen") && !out.contains("keys") && !out.contains(".pem") && !out.contains("five") && !out.contains("KEPT")) << options << out;
        expect(eq(out.contains("docs"), options.back() != less)) << out;
    }
    Words asks {"luban", "run", "--in", (me.itself / "ask/shown.toml").string(), "--"};
    asks.append_range(agent("exit", {"0"}));
    const auto shown = me.does({"--in", "outer"}, asks);
    expect(ne(shown.status, 0) && shown.err.contains("[!deep/keys] is not a name")) << shown.err;
}};

// Luban's own services look into a branch from outside: what a run left there leads them nowhere.
UTest Confined__WhatARunLeftInItsBranchLeadsNobodyOut{"Confined.WhatARunLeftInItsBranchLeadsNobodyOut", tag{"confined"}, clause{"RUN-NEVER-MORE"}, clause{"RUN-HISTORIES"}, [] {
    const Person me;
    for (const auto& at : {me.project, me.itself / "other"}) {
        write(at / "keys/one", "KEPT\n");
        git(at, {"init", "-q"});
        git(at, {"add", "."});
        git(at, {"commit", "-q", "-m", "first"});
    }
    const auto index = read(me.itself / "other/.git/index");
    const auto run   = agent("does", {"where"});
    const auto asks  = [&](Words before) {
        before.append_range(Words{";", "tries", "run", "--in", (me.itself / "ask/hides.toml").string(), "--"});
        before.append_range(run);
        return me.does({"--in", "outer"}, before);
    };
    me.defines("outer", "[has]\nfiles = [{ at = \"~/ask\" }]\n");
    write(me.itself / "ask/hides.toml", "[has]\nfiles = [{ at = \"project\", hide = [\"keys\"] }]\n");
    const auto elsewhere = (me.itself / "other/.git").string();
    for (const Words& before : {Words{"remove", ".git", ";", "link", elsewhere, ".git"}, {"remove", ".git/index", ";", "link", elsewhere + "/index", ".git/index"},
                                {"remove", ".git", ";", "write", ".git", "gitdir: " + elsewhere + "\n"}}) {
        const auto said = asks(before);
        if (no_link(said.err)) continue;
        expect(eq(said.status, 0)) << said.err;
        expect(read(me.itself / "other/.git/index") == index);
        expect(git(me.itself / "other", {"ls-files", "-v"}).contains("H keys/one")) << git(me.itself / "other", {"ls-files", "-v"});
    }
}};

// Nor does it find what they were looking at replaced while they look.
UTest Confined__WhatARunPutsInTheWayIsNotReadForIt{"Confined.WhatARunPutsInTheWayIsNotReadForIt", tag{"confined"}, clause{"RUN-NEVER-MORE"}, [] {
    const Person me;
    write(me.itself / "private/one", "WHAT IS PRIVATE\n");
    const auto said = me.does({"--in", "confined"}, {"write", "d/one", "its own\n", ";", "link", (me.itself / "private").string(), "way", ";", "swaps", "d", "way", "diff", "@", ";", "read", "way/one"});
    if (no_link(said.err)) skip("a held program makes no link here");
    expect(eq(said.status, 0)) << said.err;
    expect(said.out.contains("+its own") && !said.out.contains("PRIVATE")) << said.out;
}};

// An agent has a home that stays. What it left there leads a later run of it nowhere.
UTest Confined__WhatAnAgentLeftInItsHomeGivesItNothing{"Confined.WhatAnAgentLeftInItsHomeGivesItNothing", tag{"confined"}, clause{"RUN-NEVER-MORE"}, clause{"RUN-CONFINED"}, [] {
    const Person me;
    write(me.itself / "private/one", "WHAT IS PRIVATE\n");
    write(me.itself / ".tool/login", "a login\n");
    fs::create_directories(me.itself / ".tool/sessions");
    const auto about = me.home.programs() / (fs::path{agent("exit", {}).front()}.stem().string() + ".toml");
    expect(eq(me({"agent", "new", "dev"}).status, 0));
    // Once for a program that has nothing there, and then for one whose sessions are kept in the agent's home.
    for (const auto* left : {".tool/sessions", ".tool"}) {
        fs::remove(about);
        const auto sessions = me.itself / ".tool/sessions", at = me.itself / left;
        Words leaves {"list", me.itself.string(), ";"};
        if (fs::exists(me.home.agents() / "dev/home/.tool")) leaves.append_range(Words{"remove", (me.itself / ".tool").string(), ";"});
        if (std::string_view{left} == ".tool/sessions") leaves.append_range(Words{"write", (me.itself / ".tool/x").string(), "x", ";"});
        leaves.append_range(Words{"link", (me.itself / "private").string(), at.string()});
        const auto made = me.does({"--as", "dev", "--in", "confined"}, leaves);
        if (no_link(made.err)) skip("a held program makes no link here");
        expect(eq(made.status, 0)) << made.err;
        write(about, "in = \"confined\"\nsessions = \"~/.tool/sessions\"\nneeds = { files = [{ at = \"~/.tool\", write = true }] }\n");
        const auto said = me.does({"--as", "dev"}, {"read", (sessions / "one").string(), ";", "write", (sessions / "made").string(), "x"});
        expect(ne(said.status, 0) && said.err.contains("is a link or no directory") && !said.out.contains("PRIVATE")) << said.out << said.err;
        expect(!fs::exists(me.itself / "private/made") && !fs::exists(me.itself / "private/sessions"));
    }
}};

// Where the repository of a project lies is said by a file or a link in it, and a project may be anybody's.
UTest Confined__AProjectIsGivenNoRepositoryThatDoesNotKnowIt{"Confined.AProjectIsGivenNoRepositoryThatDoesNotKnowIt", tag{"confined"}, clause{"RUN-NEVER-MORE"}, clause{"RUN-PROJECT"}, [] {
    const Person me;
    me.needs_git();
    const auto   other = me.itself / "other";
    write(other / "one", "WHAT IS PRIVATE\n");
    git(other, {"init", "-q"});
    git(other, {"add", "."});
    git(other, {"commit", "-q", "-m", "first"});
    const auto reads = [&](Words options, const fs::path& at) { return me.does(options, {"tries", "me", ";", "git", "show", "HEAD:one"}, at); };
    // One that says it is of that repository, by a file and by a link.
    for (const auto* how : {"file", "link"}) {
        const auto claims = me.itself / "claims" / how;
        write(claims / "file", "x\n");
        if (std::string_view{how} == "file") write(claims / ".git", std::format("gitdir: {}\n", (other / ".git").string()));
        else fs::create_directory_symlink(other / ".git", claims / ".git");
        const auto said = reads({"--in", "confined"}, claims);
        expect(ne(said.status, 0) && said.err.contains("does not say that this is a working tree of its") && said.err.contains("config core.worktree")) << said.err;
        expect(!said.out.contains("PRIVATE")) << said.out;
        // On a branch nothing is held back from it, and the repository is branched along.
        expect(reads({"--in", "branch"}, claims).out.contains("PRIVATE"));
    }
    // A worktree is one the repository knows, and so is one it was told of.
    git(other, {"worktree", "add", "-q", (me.itself / "tree").string()});
    expect(reads({"--in", "confined"}, me.itself / "tree").out.contains("PRIVATE"));
    const auto apart = me.itself / "claims/file";
    git(apart, {"config", "core.worktree", apart.string()});
    expect(reads({"--in", "confined"}, apart).out.contains("PRIVATE"));
}};

// A word that would hide nothing is refused before anything starts.
UTest Confined__WhatCannotBeHiddenIsRefused{"Confined.WhatCannotBeHiddenIsRefused", tag{"confined"}, clause{"RUN-DEFINITION"}, clause{"RUN-CONFINED"}, [] {
    const Person me;
    write(me.itself / "notes/a.key", "KEY\n");
    for (const auto& [text, says] : {std::pair{"files = [{ at = \"~/notes\", hide = [\"*.key\"] }]", "is no branch"},
                                     {"files = [{ at = \"project\", hide = [\"*.key\"] }]\n[keeps]\nchanges = \"keep\"", "on the files themselves"},
                                     {"files = [{ at = \"project\", hide = [\"**/a.key\"] }]", "is not a name in it"}, {"files = [{ at = \"project\", hide = [\"{a,b}.key\"] }]", "is not a name in it"}}) {
        me.defines("hides", std::format("[has]\n{}\n", text));
        const auto refused = me.does({"--in", "hides"}, {"read", (me.itself / "notes/a.key").string()});
        expect(eq(refused.status, 125) && refused.err.contains(says) && !refused.out.contains("KEY")) << refused.out << refused.err;
    }
}};

// One that is asked for on a branch and with no word on where is held to what it is given like the one that asks; where a weaker
// environment is named, that is said once.
UTest Confined__WhatItAsksForOnABranchIsHeldAsWell{"Confined.WhatItAsksForOnABranchIsHeldAsWell", tag{"confined"}, clause{"RUN-NEVER-MORE"}, clause{"RUN-PARENT"}, [] {
    const Person me;
    auto asks = agent("does", {"write", "file", "changed\n"});
    asks.insert_range(asks.begin(), Words{"luban", "run", "--branch", "--"});
    asks.append_range(Words{";", "read", "file", ";", "luban", "take", "--yes", "2", ";", "read", "file"});
    const auto done = me.does({"--in", "confined"}, asks);
    expect(eq(done.status, 0) && eq(lines(done.out), (Words{"original", "\u2713  taken: 1 file", "changed"}))) << done.out << done.err;
    expect(eq(me.of(2).environment.name, "confined") && eq(me.of(2).parent, std::optional<RunId>{1}));
    // One that works on the files themselves has no branch of them to give: what it asks for works there too.
    me.defines("itself", "like = \"confined\"\n[keeps]\nchanges = \"keep\"\n");
    for (const Words& options : {Words{"--agent"}, {"--in", "confined"}}) {
        auto words = agent("does", {"write", "file", options.front() + "\n"});
        words.insert(words.begin(), "--");
        words.insert_range(words.begin(), options);
        words.insert_range(words.begin(), Words{"luban", "run"});
        const auto there = me.does({"--in", "itself"}, words);
        expect(eq(there.status, 0) && eq(read(me.project / "file"), options.front() + "\n")) << there.err;
    }
    auto branched = agent("does", {"where"});
    branched.insert_range(branched.begin(), Words{"luban", "run", "--branch", "--"});
    const auto none = me.does({"--in", "itself"}, branched);
    expect(ne(none.status, 0) && none.err.contains("works on the files themselves and is held to them")) << none.err;
    for (const auto* weaker : {"branch", "direct"}) {
        auto words = agent("does", {"where"});
        words.insert_range(words.begin(), Words{"luban", "run", "--in", weaker, "--"});
        const auto refused = me.does({"--in", "confined"}, words);
        expect(ne(refused.status, 0) && refused.err.contains("weaker") && !refused.err.contains("places[") && refused.err.contains("--in confined")) << refused.err;
    }
}};

UTest Confined__ItsLimitIsSharedWithWhatItAsksFor{"Confined.ItsLimitIsSharedWithWhatItAsksFor", tag{"confined"}, clause{"RUN-LIMITS"}, [] {
    const Person me;
    if (!can().memory) skip("nothing here holds a run to its memory");
    auto inner = agent("does", {"where"});
    Words words {"luban", "run", "--"};
    words.append_range(inner);
    // What a definition states is what is asked for, as what is typed is.
    me.defines("small", "[bounds]\nmemory = \"256M\"\ntime = \"5m\"\n");
    words.append_range(Words{";", "luban", "run", "--in", "small", "--"});
    words.append_range(inner);
    words.append_range(Words{";", "luban", "run", "--memory", "2G", "--"});
    words.append_range(inner);
    const auto said = me.does({"--in", "confined", "--memory", "1G", "--time", "1h"}, words);
    expect(eq(said.status, 3) && said.err.contains("limits.memory")) << said.out << said.err;
    const auto all = me.runs(true);
    expect(fatal(eq(all.size(), 3uz)));
    expect(eq(all.at(3).environment.limits.memory_bytes.value_or(0), 1u << 28) && eq(all.at(3).environment.limits.time.value_or(0s), 5min));
    expect(me({"run", "--in", "small", "--explain", "--", "true"}).out.contains("256M  (the definition)"));
    expect(eq(all.at(1).environment.limits.memory_bytes.value_or(0), 1u << 30) && eq(all.at(2).environment.limits.memory_bytes.value_or(0), 1u << 29));
    expect(all.at(2).environment.limits.time && *all.at(2).environment.limits.time <= 1h);
    // Past its time it is ended.
    const auto from = std::chrono::steady_clock::now();
    const auto long_one = me.does({"--time", "1s"}, {"await", "never"});
    expect(ne(long_one.status, 0) && std::chrono::steady_clock::now() - from < 30s && eq(me.of(me.last()).ending->how, How::time));
}};

// What nobody stated is taken from what is left when the run is let, however many are asked for at once.
UTest Confined__RunsAskedForAtOnceEachHaveOfWhatIsLeft{"Confined.RunsAskedForAtOnceEachHaveOfWhatIsLeft", tag{"confined"}, clause{"RUN-LIMITS"}, [] {
    const Luban luban;
    if (!can().memory) skip("nothing here holds a run to its memory");
    const auto counter = (luban.here / "count").string();
    Words each {"6", "run", "--in", "direct", "--"};
    each.append_range(agent("count", {counter}));
    Words all {"run", "--in", "direct", "--memory", "8G", "--time", "1h", "--"};
    all.append_range(agent("at-once", each));
    auto how = luban.how(all);
    how.in = how.out = how.err = stdio::null;
    auto works = process::spawn(how);
    expect(fatal(works.has_value()));
    expect(eventually([&] {
        const auto runs = luban.runs(true);
        return runs.size() == 7 && std::ranges::none_of(runs | std::views::values, [](const Record& r) { return r.state == State::preparing; });
    }, 60s));
    std::vector<std::uint64_t> had;
    std::string why;
    for (const auto& [id, r] : luban.runs(true))
        if (r.parent) {
            if (r.state == State::running) had.push_back(r.environment.limits.memory_bytes.value_or(0));
            else why += luban::to_json(r).dump() + "\n";
        }
    std::ranges::sort(had, std::greater{});
    constexpr std::uint64_t kMiB = 1u << 20;
    expect(eq(had, std::vector<std::uint64_t>{4096 * kMiB, 2048 * kMiB, 1024 * kMiB, 512 * kMiB, 256 * kMiB, 128 * kMiB})) << why;
    write(counter + std::string{kEnough}, ".");
    expect(eq(works->wait().value().shell_code(), 0));
}};

UTest Confined__APersonSaysWhatRunsMayAskFor{"Confined.APersonSaysWhatRunsMayAskFor", tag{"confined"}, clause{"RUN-MAY"}, [] {
    const Person me;
    Words asks {"luban", "run", "--"};
    asks.append_range(agent("does", {"where"}));
    expect(eq(me.does({"--in", "confined"}, asks).status, 0)) << "nobody says otherwise";
    write(me.home.root / "may.toml", "cap = \"reversible\"\n");
    const auto above = me.does({"--in", "confined"}, asks);
    expect(ne(above.status, 0) && above.err.contains("no program may have here")) << above.err;
    write(me.home.root / "may.toml", "cap = \"external\"\n");
    // What is let by no line of it is asked, once; a line lets it for good.
    const auto unsaid = me.does({"--in", "confined"}, asks);
    expect(ne(unsaid.status, 0) && unsaid.err.contains("question 1") && me.does({"--in", "confined"}, asks).err.contains("question 1")) << unsaid.err;
    expect(eq(me({"allow", "1"}).status, 0) && eq(me.does({"--in", "confined"}, asks).status, 0));
    expect(me.does({"--in", "confined"}, asks).err.contains("question 2")) << "it was let once";
    write(me.home.root / "may.toml", "cap = \"external\"\ngrants = [\"person=external@run.*\"]\n");
    const auto let = me.does({"--in", "confined"}, asks);
    expect(eq(let.status, 0)) << let.err;
    write(me.home.root / "may.toml", "cap = \"evrything\"\n");
    expect(me.does({"--in", "confined"}, asks).err.contains("evrything"));
}};

// What a run worked on is not there for one that was not given it: how to come to it is said where it is asked about.
UTest Confined__AWayToWhatIsNotHereIsSaid{"Confined.AWayToWhatIsNotHereIsSaid", tag{"confined"}, clause{"RUN-CONFINED"}, clause{"RUN-ME"}, [] {
    const Person me;
    expect(eq(me({"agent", "new", "dev"}).status, 0));
    write(me.home.root / "may.toml", "grants = [\"agent:dev=read#runs\"]\n");
    const auto elsewhere = me.here / "elsewhere";
    fs::create_directories(elsewhere);
    auto how = me.how({"run", "--", "git", "--version"});
    how.cwd  = elsewhere;
    expect(fatal(os::process::run(how, os::process::bounds{.hard = 60s}).has_value()));
    const auto id = std::to_string(me.last());
    const auto asked = std::format("luban run --beside -- ls -la {}", luban::plain(elsewhere.string()));
    const auto text = me.does({"--as", "dev", "--in", "confined"}, {"luban", "show", id});
    expect(text.out.contains(asked) && text.out.contains("its files are not here")) << text.out << text.err;
    const auto json = me.does({"--as", "dev", "--in", "confined"}, {"luban", "show", id, "--json"});
    expect(json.out.contains("--beside") && json.out.contains("its files are not here")) << json.out << json.err;
    expect(!me({"show", id}).out.contains("its files are not here")) << "a person finds them";
}};

UTest Confined__WhatIsToBeForgottenIsForgotten{"Confined.WhatIsToBeForgottenIsForgotten", tag{"confined"}, clause{"RUN-DROP"}, [] {
    const Person me;
    me.defines("trial", "[keeps]\nchanges = \"discard\"\n");
    expect(eq(me.does({"--in", "trial"}, {"write", "file", "changed\n"}).status, 0));
    const auto id = me.last();
    expect(eventually([&] { return me.of(id).outcome == luban::Outcome::dropped; }));
    expect(eq(read(me.project / "file"), "original\n") && !me({"events"}).out.contains("decision"));
}};

// A filter of the run's own repository is started by luban's git as well: what it finds there is what the run finds.
UTest Confined__GitForARunFindsWhatTheRunFinds{"Confined.GitForARunFindsWhatTheRunFinds", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    Person me;
    me.needs_git();
    write(me.itself / ".xlings/private-dir/key", "KEY-ONE\n");
    write(me.itself / ".xlings/subos/default/private/key", "KEY-TWO\n");
    write(me.itself / "notes/private/key", "KEY-THREE\n");
    write(me.project / "a.txt", "as it was\n");
    git(me.project, {"init", "-q"});
    git(me.project, {"add", "."});
    git(me.project, {"commit", "-q", "-m", "first"});
    me.defines("looks", "[has]\nfiles = [{ at = \"project\", hide = [\"keys\"] }, { at = \"~/notes\" }, { at = \"~/notes/private\", from = \"own:none\" }]\n");
    const auto one = (me.itself / ".xlings/private-dir/key").string(), two = (me.itself / ".xlings/subos/default/private/key").string();
    const auto three = (me.itself / "notes/private/key").string();
    const auto filter = std::format("cat '{}' '{}' '{}' >&2\necho \"the filter ran with ${{MY_API_TOKEN:-no token}}\" >&2\ncat\n", one, two, three);
    // The run makes what was hidden from it, and finds that.
    const auto said = me.does({"--in", "looks"}, {"write", "filter.sh", filter, ";", "git", "config", "filter.x.clean", "sh filter.sh", ";", "write", ".gitattributes", "*.txt filter=x\n", ";",
                                                  "write", "a.txt", "changed\n", ";", "write", "keys/made", "by the run\n", ";", "read", one});
    expect(fatal(eq(said.status, 0))) << said.err;
    expect(eq(lines(said.out), Words{"nothing"})) << said.out;
    const auto id = me.last();
    auto how = me.how({"__git", std::to_string(id), "now", me.of(id).branches.front().at, "diff", "--name-only", "-z", "--no-renames", "--no-ext-diff", "HEAD"});
    how.cwd = me.project;
    how.env.emplace_back("MY_API_TOKEN", "a-token");
    how.env.emplace_back("PATH", "/usr/bin:/bin");    // a git the run has as well
    const auto looked = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(looked.has_value()));
    expect(eq(looked->status.shell_code(), 0) && looked->out.contains("a.txt")) << looked->err;
    expect(looked->err.contains("the filter ran with no token") && !looked->err.contains("KEY-")) << looked->err;
    expect(!fs::exists(me.home.own(id))) << "looking leaves nothing of the run's own";
}};

// A run is chosen and admitted under one number: the way to luban that it is given is its own, however many begin.
UTest Confined__RunsThatBeginAtOnceEachReachLuban{"Confined.RunsThatBeginAtOnceEachReachLuban", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    const Person me;
    Words inner {"run", "--in", "confined", "--"};
    inner.append_range(agent("ask", {"ps"}));
    Words all {"run", "--in", "confined", "--"};
    inner.insert(inner.begin(), "6");
    all.append_range(agent("at-once", inner));
    auto how = me.how(all);
    how.cwd = me.project;
    const auto done = os::process::run(how, os::process::bounds{.hard = 120s});
    expect(fatal(done.has_value() && eq(done->status.shell_code(), 0))) << (done ? done->err : "");
}};

// A program that holds what it starts in a sandbox of its own is told to leave that, where a run that is held can hold no other; and is
// left as it is anywhere else.
UTest Confined__ASandboxWithinOneIsLeftOut{"Confined.ASandboxWithinOneIsLeftOut", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    const Person me;
    const auto   program = agent("says", {}).front();
    write(me.home.programs() / (luban::called(program) + ".toml"), "own_sandbox = [\"--no-sandbox\"]\n");
    const auto told = [&](std::string_view in) { return me({"run", "--in", std::string{in}, "--explain", "--json", "--", program, "word"}).out.contains("--no-sandbox"); };
    expect(eq(told("confined"), !luban::subos::holds_parts() || !luban::subos::abilities().names));
    expect(!told("direct") && !told("branch"));
}};
