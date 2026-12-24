// A run that has nothing but what its environment names: the files, the hosts, the programs beside it, what luban
// lets it ask for, and what a run it asks for in turn may have. The person of these cases has a home of their own.
import std;
import luban.run.test;
import luban.subos.core;
import mcpplibs.mtest;
import mcpplibs.os.env;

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
    std::erase(found, ".cache");
    expect(eq(found, (Words{run::plain(me.project.string()), "original", "nothing", "nothing", ".gitconfig", "nothing"})));
    expect(eq(read(me.project / "file"), "original\n") && !fs::exists(me.itself / "left") && !fs::exists(me.here / "beside"));
    const auto id = me.last();
    const auto diff = me({"diff", std::to_string(id), "--json"});
    expect(diff.out.contains("\"path\":\"file\"") && !diff.out.contains("person")) << diff.out;
    // What it had of its own is gone with it.
    expect(eventually([&] { return !fs::exists(me.home.own(id)); }));
}};

// An environment of xlings has a home and a `/tmp` of its own beneath the directory the tools are in.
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
    for (int i = 0; i < 70; ++i) {
        fs::create_directories(me.itself / std::format("many/{}", i));
        files += std::format("{{ at = \"~/many/{}\" }}, ", i);
    }
    me.defines("many", std::format("[has]\nfiles = [{}]\n", files));
    const auto said = me.does({"--in", "many"}, {"where"});
    expect(eq(said.status, 125) && said.err.contains("a run has room for 60") && said.err.contains("name one that holds several of them")) << said.out << said.err;
}};

// The program of an agent has its login and its settings from the person; what an agent wrote down of its work is its own.
UTest Confined__AnAgentWithANameHasItsOwnSessions{"Confined.AnAgentWithANameHasItsOwnSessions", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    const Person me;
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
    expect(eq(lines(said.out), (Words{"a note", "kept", "x" "a test", "a test", "nothing", "passed", "unset", "plain"}))) << said.out;
    expect(!fs::exists(me.itself / "notes/two") && fs::exists(me.itself / "notes/three") && !fs::exists(me.itself / "cache/new"));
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
    expect(eq(gone.status, 125) && gone.err.contains("~/nowhere") && gone.err.contains("luban new") && gone.err.contains("disk:x")) << gone.err;
    expect(me.does({"--in", "none-such"}, {"where"}).err.contains("confined"));
}};

UTest Confined__AProgramOfTheSystemStartsAnImage{"Confined.AProgramOfTheSystemStartsAnImage", tag{"confined"}, clause{"RUN-IMAGES"}, [] {
    const Person me;
    if (!luban::subos::abilities().images) skip("nothing here starts an image as a program");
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
    fs::permissions(script, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add);
    const auto one = [](Json entry) { return Json{{"type", "program"}, {"versions", {{"1", std::move(entry)}}}}; };
    write(home / ".xlings.json", Json{{"versions", {{"tool", one({{"path", image.parent_path().string()}, {"file", "tool.oke"}, {"format", "ok"}})},
                                                    {"greets", one({{"path", script.parent_path().string()}, {"alias", {"greets --root=${XLINGS_DYNAMIC_SUBOS_DIR}"}}, {"envs", {{"GREETS", "says"}}}})}}}}.dump());
    me.more.emplace_back("XLINGS_HOME", run::plain(home.string()));
    const auto runs = [&](std::string_view in, Words words) {
        words.insert(words.begin(), {"run", "--in", std::string{in}, "--"});
        auto o = me.how(words);
        o.cwd = me.project;
        return os::process::run(o, os::process::bounds{.hard = 60s}).value();
    };
    // Without the system's directories, the tools are all there is.
    me.defines("only", "[has]\nbase = \"none\"\ntools = [\"xim:tool\"]\n");
    const auto said = runs("only", {"tool", "--mtest-child", "does", "list", "/usr/bin", ";", "read", "/etc/passwd", ";", "read", "file"});
    expect(eq(said.status.shell_code(), 0) && eq(lines(said.out), (Words{"tool", "tool.okrun", "nothing", "original"}))) << said.out << said.err;
    // Beside them, and where nothing is held, they are found first.
    me.defines("beside", "[has]\ntools = [\"xim:tool\", \"xim:greets\"]\n");
    me.defines("agreed", "like = \"direct\"\n[has]\ntools = [\"xim:greets\"]\n");
    for (const auto in : {"beside", "agreed"}) {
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
    const std::string much(100'000, 'm');
    const auto said = me.does({"--in", "net"}, {"sends", "example.test", "hello", ";", "sends", "one.below.test", "again", ";", "sends", "below.test", "x", ";", "sends", "127.0.0.1", "x", ";",
                                                "asks", port, ";", "sends", "Example.Test", much});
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
                                     {"partly", "/kept would be shown"}, {"cased", "/kept would be shown"}}) {
        const auto refused = asks(name, {"where"});
        expect(ne(refused.status, 0) && refused.err.contains(says)) << name << refused.out << refused.err;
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
    auto       itself  = agent("raw", {"start", run::Json{{"path", program.front()}, {"arguments", program}, {"work", me.itself.string()}, {"line", run::Json::object()}, {"own_guard", true}}.dump()});
    itself.insert_range(itself.begin(), Words{"run", "--in", "outer", "--"});
    const auto held = me(itself);
    expect(eq(held.status, 1) && held.out.contains("its guard is luban's to start")) << held.out << held.err;
}};

// One that is asked for on a branch and with no word on where is held to what it is given like the one that asks; where a weaker
// environment is named, that is said once.
UTest Confined__WhatItAsksForOnABranchIsHeldAsWell{"Confined.WhatItAsksForOnABranchIsHeldAsWell", tag{"confined"}, clause{"RUN-NEVER-MORE"}, clause{"RUN-PARENT"}, [] {
    const Person me;
    auto asks = agent("does", {"write", "file", "changed\n"});
    asks.insert_range(asks.begin(), Words{"luban", "run", "--branch", "--"});
    asks.append_range(Words{";", "read", "file", ";", "luban", "take", "--yes", "2", ";", "read", "file"});
    const auto done = me.does({"--in", "confined"}, asks);
    expect(eq(done.status, 0) && eq(lines(done.out), (Words{"original", "taken: 1 file", "changed"}))) << done.out << done.err;
    expect(eq(me.of(2).environment.name, "confined") && eq(me.of(2).parent, std::optional<RunId>{1}));
    for (const auto* weaker : {"branch", "direct"}) {
        auto words = agent("does", {"where"});
        words.insert_range(words.begin(), Words{"luban", "run", "--in", weaker, "--"});
        const auto refused = me.does({"--in", "confined"}, words);
        expect(ne(refused.status, 0) && refused.err.contains("weaker") && !refused.err.contains("places[") && refused.err.contains("--in confined")) << refused.err;
    }
}};

UTest Confined__ItsLimitIsSharedWithWhatItAsksFor{"Confined.ItsLimitIsSharedWithWhatItAsksFor", tag{"confined"}, clause{"RUN-LIMITS"}, [] {
    const Person me;
    if (luban::subos::abilities().memory == luban::subos::Held::no) skip("nothing here holds a run to its memory");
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
    if (luban::subos::abilities().memory == luban::subos::Held::no) skip("nothing here holds a run to its memory");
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
            else why += run::to_json(r).dump() + "\n";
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
    const auto asked = std::format("luban run --beside -- ls -la {}", run::plain(elsewhere.string()));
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
    expect(eventually([&] { return me.of(id).outcome == run::Outcome::dropped; }));
    expect(eq(read(me.project / "file"), "original\n") && !me({"events"}).out.contains("decision"));
}};

// A filter of the run's own repository is started by luban's git as well: what it finds there is what the run finds.
UTest Confined__GitForARunFindsWhatTheRunFinds{"Confined.GitForARunFindsWhatTheRunFinds", tag{"confined"}, clause{"RUN-CONFINED"}, [] {
    Person me;
    write(me.itself / ".xlings/private-dir/key", "KEY-ONE\n");
    write(me.itself / ".xlings/subos/default/private/key", "KEY-TWO\n");
    write(me.project / "a.txt", "as it was\n");
    git(me.project, {"init", "-q"});
    git(me.project, {"add", "."});
    git(me.project, {"commit", "-q", "-m", "first"});
    me.defines("looks", "[has]\nfiles = [{ at = \"project\", hide = [\"keys\"] }, { at = \"~/notes\", hide = [\"private\"] }]\n");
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
    // A directory of the person's that a place hides, and that was made since: it stays hidden, and what cannot be held
    // so is not looked at.
    write(me.itself / "notes/private/key", "KEY-THREE\n");
    const auto since = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(since.has_value()));
    expect(!since->err.contains("KEY-") && !since->out.contains("KEY-")) << since->err;
    expect(ne(since->status.shell_code(), 0) && since->err.contains("is in the directory given for the place")) << since->err;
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
