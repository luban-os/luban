// A run whose environment is another kernel's: the same definition with `kernel = "linux"` runs in a machine, and what
// its programs see and what a person does with it are what they are where this system holds a program itself. Where no
// machine can be made these cases are skipped, with what is missing; LUBAN_E2E_MACHINE says that they are not to be.
import std;
import luban.ipc.protocol;
import luban.test.terminal;
import mcpplibs.mtest;
import mcpplibs.os.env;
import luban.test.project;
import mcpplibs.os.fs;
import mcpplibs.os.net;
import mcpplibs.os.process;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

// What a definition adds to have a machine of its own.
constexpr std::string_view kMachine = kOnALinux;
void defines_box(const Luban& me) { write(me.home.environments() / "box.toml", kMachine); }

struct Inside : Person {
    Inside() {
        write(itself / "out/.kept", "");
        have_machines();
    }
    // The same definition, here and in a machine: `<name>` and `<name>-box`.
    void both(std::string_view name, const std::string& files, const std::string& more_of_it = {}) const {
        defines(name, std::format("[has]\n{}{}", files, more_of_it));
        defines(std::format("{}-box", name), std::format("{}{}{}", kMachine, files, more_of_it));
    }
    // The same steps there, where a path of this system's is what a Linux knows it by.
    Said does_there(std::string_view name, Words steps) const { return does({"--in", std::format("{}-box", name)}, as_there(std::move(steps))); }
    static Words as_there(Words words) {
        for (auto& w : words)
            if (w.size() > 2 && w[1] == ':') w = luban::in_a_machine(luban::plain(w));
        return words;
    }
};

// Without what the loader of images keeps in the home of its own,
Words others(const std::string& text) {
    auto out = lines(text);
    std::erase(out, ".cache");
    std::erase(out, "Library");    // and what a person's home has on this system
    return out;
}

// A person in their project on any system: also where it holds no program to what it is given, a machine does.
struct Anywhere : Luban {
    fs::path project = here / "app";
    Anywhere() {
        have_machines();
        defines_box(*this);
        write(project / "file", "original\n");
    }
    Said runs(Words words, std::string_view input = {}) const {
        words.insert(words.begin(), "run");
        auto o = how(words);
        o.cwd  = project;
        const auto done = os::process::run(o, os::process::bounds{.hard = 120s}, input);
        expect(fatal(done.has_value() && !done->timed_out)) << (done ? done->err : done.error().message()) << how_it_stands();
        return {done->status.shell_code(), done->out, done->err};
    }
    Said there(Words words, std::string_view input = {}) const {
        words.insert_range(words.begin(), Words{"--in", "box", "--"});
        return runs(std::move(words), input);
    }
    RunId last() const { return Luban::runs(true).rbegin()->first; }
};

// A person at a terminal, in their project.
struct AtWork : AtATerminal {
    AtWork() {
        defines_box(*this);
        where = here / "app";
        write(where / "file", "original\n");
    }
};

}  // namespace

UTest Machine__SeesWhatARunHeldHereSees{"Machine.SeesWhatARunHeldHereSees", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-CONFINED"}, [] {
    const Inside me;
    me.both("plain", "");
    const auto out = (me.itself / ".ssh/id").string(), note = (me.itself / "notes/one").string();
    const Words steps {"where", ";", "read", "file", ";", "write", "file", "changed\n", ";", "read", out, ";", "read", note, ";",
                       "list", me.itself.string(), ";", "write", (me.itself / "left").string(), "x", ";", "read", (me.home.root / "journal.ndjson").string(), ";",
                       "write", (me.here / "beside").string(), "x", ";", "list", me.here.string()};
    const auto here = me.does({"--in", "plain"}, steps);
    const auto first = me.last();
    const auto there = me.does_there("plain", steps);
    const auto second = me.last();
    expect(eq(here.status, 0) && eq(there.status, 0)) << here.err << there.err;
    auto seen = Inside::as_there(others(here.out));
    if (!can().names) seen.push_back("app");    // a directory it was given a part of is not listed where it is this system's own
    expect(eq(others(there.out), seen)) << there.out;
    expect(eq(read(me.project / "file"), "original\n") && !fs::exists(me.itself / "left") && !fs::exists(me.here / "beside"));
    // What it changed waits on its branch as that of any run does.
    for (const auto id : {first, second}) {
        const auto diff = me({"diff", std::to_string(id), "--json"});
        expect(diff.out.contains("\"path\":\"file\"") && !diff.out.contains("person")) << diff.out << diff.err;
        expect(eventually([&] { return !fs::exists(me.home.own(id)); }));
    }
    const auto taken = me({"take", std::to_string(second), "--yes"});
    expect(eq(taken.status, 0)) << taken.err << taken.out;
    expect(eq(read(me.project / "file"), "changed\n"));
    expect(eq(me({"drop", std::to_string(first), "--yes"}).status, 0));
}};

UTest Machine__WhatAPersonNamesIsGivenThereAsHere{"Machine.WhatAPersonNamesIsGivenThereAsHere", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-DEFINITION"}, [] {
    Inside me;
    write(me.itself / "cache/there", "kept\n");
    write(me.project / "tests/one", "a test\n");
    write(me.project / "secrets/one", "a secret\n");
    me.both("mine", "files = [{ at = \"~/notes\" }, { at = \"/made/up\", from = \"host:~/notes\", write = true }, { at = \"~/cache\", apart = true },\n"
                       "         { at = \"project\", read_only = [\"tests/\"], hide = [\"secrets/\"] }]\nvariables = [\"SOME_TOKEN\"]\n");
    me.more.insert(me.more.end(), {{"SOME_TOKEN", "passed"}, {"OTHER_API_KEY", "kept back"}, {"PLAIN", "plain"}});
    const Words steps {"read", (me.itself / "notes/one").string(), ";", "write", (me.itself / "notes/two").string(), "x", ";", "write", "/made/up/three", "x", ";",
                       "read", (me.itself / "cache/there").string(), ";", "write", (me.itself / "cache/new").string(), "x", ";", "read", (me.itself / "cache/new").string(), ";",
                       "read", "tests/one", ";", "write", "tests/one", "changed", ";", "read", "tests/one", ";", "read", "secrets/one", ";",
                       "variable", "SOME_TOKEN", ";", "variable", "OTHER_API_KEY", ";", "variable", "PLAIN"};
    const auto here  = me.does({"--in", "mine"}, steps);
    const auto there = me.does_there("mine", steps);
    expect(eq(here.status, 0) && eq(there.status, 0)) << here.err << there.err;
    expect(eq(others(there.out), others(here.out))) << there.out << there.err;
    // Without names of its own a directory given as two is one, and what may be written in it is what may be under either; on Windows no name
    // begins as the second does, and it is given as the first alone.
    expect(eq(fs::exists(me.itself / "notes/two"), !can().names && fs::is_directory("/usr")));
    expect(fs::exists(me.itself / "notes/three") && !fs::exists(me.itself / "cache/new"));
    expect(there.err.contains("OTHER_API_KEY") && !there.err.contains("SOME_TOKEN") && me({"show", std::to_string(me.last())}).out.contains("OTHER_API_KEY")) << there.err;
}};

// A start gives so many directories and a machine has room for so many devices: the environments a person has with xlings may
// be more.
UTest Machine__AnyNumberOfOtherEnvironmentsIsLeftOut{"Machine.AnyNumberOfOtherEnvironmentsIsLeftOut", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-CONFINED"}, [] {
    Inside     me;
    const auto box = [&](int i) { return me.itself / std::format(".xlings/subos/box{}", i); };
    auto       path = os::env::split_list(os::env::get("PATH").value_or(""));
    path.insert(path.begin(), box(39) / "bin");
    me.more.emplace_back("PATH", os::env::join_list(path));
    for (int i = 0; i < 40; ++i) {
        write(box(i) / "home/notes", "a note\n");
        write(box(i) / "tmp/notes", "a note\n");
        write(box(i) / "bin/tool", "a tool\n");
    }
    me.both("plain", "");
    const Words steps {"list", (me.itself / ".xlings/subos").string(), ";", "list", (box(39) / "tmp").string(), ";", "read", (box(39) / "bin/tool").string(), ";", "write", (box(39) / "home/mine").string(), "x"};
    const auto here  = me.does({"--in", "plain"}, steps);
    const auto there = me.does_there("plain", steps);
    expect(eq(lines(there.out), (Words{"box39", "a tool"}))) << there.out << there.err;
    expect(eq(there.out, here.out) && eq(there.status, here.status) && !fs::exists(box(39) / "home/mine")) << here.err << there.err;
}};

// Whoever has many tools has many directories: a machine has room for as many as a run here.
UTest Machine__HasRoomForWhatARunHereHas{"Machine.HasRoomForWhatARunHereHas", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-DEFINITION"}, [] {
    const Inside me;
    std::string  files;
    const int most = can().names ? 40 : 12;    // where a directory has one name, those that lie elsewhere are given at two
    for (int i = 0; i < most; ++i) {
        const auto one = std::format("many/{}", i);
        write(me.itself / one / "file", std::format("the {}th\n", i));
        files += std::format("{{ at = \"~/{}\" }}, ", one);
    }
    me.both("many", std::format("files = [{}]\n", files));
    const Words steps {"read", (me.itself / "many/0/file").string(), ";", "read", (me.itself / "many/11/file").string(), ";", "write", (me.itself / "many/11/new").string(), "x"};
    const auto here  = me.does({"--in", "many"}, steps);
    const auto there = me.does_there("many", steps);
    expect(eq(there.out, "the 0th\nthe 11th\n")) << there.out << there.err;
    expect(eq(there.out, here.out) && eq(there.status, here.status) && !fs::exists(me.itself / "many/11/new")) << here.out << here.status << there.status << here.err << there.err;
}};

UTest Machine__ItsToolsAreThereAsHere{"Machine.ItsToolsAreThereAsHere", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-TOOLS"}, [] {
    Inside me;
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
    // Without the system's directories, the tools are all there is.
    me.both("only", "base = \"none\"\ntools = [\"xim:tool\"]\n");
    const Words steps {"list", "/usr/bin", ";", "read", "/etc/passwd", ";", "read", "file"};
    const auto runs = [&](std::string_view in, Words words) {
        words.insert(words.begin(), {"run", "--in", std::string{in}, "--"});
        auto o = me.how(words);
        o.cwd = me.project;
        return os::process::run(o, os::process::bounds{.hard = 60s}).value();
    };
    Words tool {"tool", "--mtest-child", "does"};
    tool.append_range(steps);
    const auto there = runs("only-box", tool);
    expect(eq(there.status.shell_code(), 0) && eq(others(there.out), (Words{"tool", "tool.okrun", "nothing", "original"}))) << there.out << there.err;
    if (can().names || fs::is_directory("/usr")) {    // on Windows no name begins so
        const auto here = runs("only", tool);
        expect(eq(here.status.shell_code(), 0) && eq(others(here.out), others(there.out))) << here.out << here.err;
    }
    // Beside them they are found first.
    me.both("beside", "tools = [\"xim:tool\", \"xim:greets\"]\n");
    for (const auto& words : {Words{"greets", "you"}, Words{"/bin/sh", "-c", "greets you"}}) {
        const auto greets = runs("beside-box", words);
        expect(greets.out.starts_with("says --root=/") && greets.out.ends_with("/own/tools you\n")) << greets.out << greets.err;
    }
}};

UTest Machine__AHostIsReachedByItsNameFromIt{"Machine.AHostIsReachedByItsNameFromIt", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-NETWORK"}, [] {
    Inside   me;
    Upstream person;
    for (const auto name : {"https_proxy", "HTTPS_PROXY"}) me.more.emplace_back(name, person.at());
    for (const auto name : {"no_proxy", "NO_PROXY"}) me.more.emplace_back(name, "");
    me.both("net", "connect = [\"example.test\", \"*.below.test\"]\n");
    me.both("plain", "");
    const auto port = person.at().substr(person.at().rfind(':') + 1);
    const std::string much(starts_scripts() ? 100'000 : 20'000, 'm');    // Windows has a command line of 32,767
    // By the machine's own network card, and no word about a proxy; the number is this computer's there.
    const Words steps {"variable", "https_proxy", ";", "sends", "example.test", "hello", ";", "sends", "one.below.test", "again", ";", "sends", "below.test", "x", ";",
                       "sends", "10.0.2.2", "x", ";", "sends", "192.0.2.7", "x", ";", "asks", port, ";", "sends", "Example.Test", much};
    const auto there = me.does({"--in", "net-box"}, steps);
    expect(eq(there.status, 0)) << there.err;
    expect(eq(lines(there.out), (Words{"unset", "hello", "again", "not reached", "not reached", "not reached", "nobody", much}))) << there.out.substr(0, 400) << there.err;
    expect(eq(person.asked().size(), 3uz));
    const auto journal = read(me.home.journal());
    for (const auto host : {"below.test", "127.0.0.1", "192.0.2.7"}) expect(std::ranges::any_of(lines(journal), [&](const std::string& l) { return l.contains("not connected") && l.contains(std::format("\"{}\"", host)); })) << host;

    // Where none is named there is no way at all, the person's own loopback among them.
    const auto none = me.does({"--in", "plain-box"}, {"variable", "https_proxy", ";", "asks", port, ";", "sends", "example.test", "x"});
    expect(eq(lines(none.out), (Words{"unset", "nobody", "not reached"}))) << none.out << none.err;
}};

// An ok image is a program there like any other: also for one that knows nothing of images.
UTest Machine__AShellStartsAnImage{"Machine.AShellStartsAnImage", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-RUNNER"}, [] {
    const Anywhere me;
    auto           image = agent("exit", {"7"});
    if (!image.front().ends_with(".oke")) skip("these cases are no image here");
    fs::copy_file(image.front(), me.project / "tool.oke");
    image.front() = "./tool.oke";
    Words words {"/bin/sh", "-c", "\"$@\"; echo it ended with $?", "sh"};
    words.append_range(image);
    const auto said = me.there(std::move(words));
    expect(eq(said.out, "it ended with 7\n")) << said.err;
}};

// Its programs are a Linux's whatever this system is, and one of another system says so instead of being read as a script.
UTest Machine__ItsProgramsAreALinuxs{"Machine.ItsProgramsAreALinuxs", tag{"machine"}, clause{"RUN-MACHINE"}, [] {
    const Anywhere me;
    const auto     by_name = me.there({"cat", "file"});
    expect(eq(by_name.out, "original\n") && eq(by_name.status, 0)) << by_name.err;
    write(me.project / "script", "#!/bin/sh\nhead -c 4 \"$(command -v cat)\" | tail -c 3; echo; id -un | wc -l\n");
    write(me.project / "for-macos", std::string{"\xcf\xfa\xed\xfe\x0c\0\0\x01", 8});
    write(me.project / "for-windows", "MZ and more");
    const auto said = me.there({"sh", "-c", "chmod +x script for-*; ./script; ./for-macos; echo $?; ./for-windows; echo $?"});
    const auto told = lines(said.out);
    expect(fatal(eq(told.size(), 4uz))) << said.out << said.err;
    expect(eq(told[0], "ELF") && eq(told[1], "1")) << said.out;
    if (os::env::system().value_or("") == "linux") return;    // it has this system's programs, and what answers for others is this one's
    expect(eq(told[2], "126") && eq(told[3], "126")) << said.out;
    expect(said.err.contains("for-macos is a program for macOS") && said.err.contains("for-windows is a program for Windows")) << said.err;
    const auto none = me.there({"no-such-program"});
    expect(eq(none.status, 127)) << none.status << none.err;
}};

UTest Machine__ItsStreamsAndStatusAreItsOwn{"Machine.ItsStreamsAndStatusAreItsOwn", tag{"machine"}, clause{"RUN-MACHINE"}, [] {
    Inside me;
    me.both("plain", "variables = [\"MCPP_BIN_LUBAN\"]\n");    // a path of this system's, which a Linux of its own is told where it is named
    auto words = agent("tell", {"a b", ""});
    words.insert(words.begin(), {"run", "--in", "plain-box", "--"});
    const auto there = me(words, "one\ntwo\n");
    words[2] = "plain";
    const auto here = me(words, "one\ntwo\n");
    expect(eq(here.status, 5) && eq(there.status, 5)) << here.err << there.err;
    expect(eq(there.out, here.out)) << there.out;
    expect(there.err.contains("said")) << there.err;
    // One that is not there is not started, and that is said.
    const auto none = me({"run", "--in", "plain-box", "--", (me.project / "none").string()});
    expect(ne(none.status, 0)) << none.out;
    // No further run is asked for from inside it yet; the luban it asks by is where a Linux knows it.
    if (const auto by = Inside::as_there({luban_command().back()}); by.front() != luban_command().back()) me.more.emplace_back("MCPP_BIN_LUBAN", by.front());
    for (const auto& options : {Words{"luban", "run", "--"}, {"luban", "run", "--memory", "64M", "--"}}) {
        auto inner = agent("does", {"where"});
        inner.insert(inner.begin(), options.begin(), options.end());
        const auto refused = me.does({"--in", "plain-box"}, inner);
        expect(ne(refused.status, 0) && refused.err.contains("starts no further run yet")) << refused.out << refused.err;
    }
}};

UTest Machine__ItIsListedHeldAndStoppedAndOthersStartedBesideIt{"Machine.ItIsListedHeldAndStoppedAndOthersStartedBesideIt", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-JOIN"}, clause{"RUN-PAUSE"}, clause{"RUN-STOP"}, [] {
    const Inside me;
    me.both("open", "files = [{ at = \"~/out\", write = true }]\n");
    std::vector<std::pair<How, int>> ends;
    for (const std::string in : {"open", "open-box"}) {
        const auto counter = me.itself / "out" / (in + ".count");
        auto there = me;
        there.here = me.project;
        RunId id = 0;
        auto  first = there.start({"--in", in}, agent("does", {"write", "made", "by it\n", ";", "serves", "port", ";", "await", "enough"}), id);
        const auto beside = Words{"--in", std::to_string(id)};
        // The same files and the same loopback.
        Said last;
        const auto written = [&] { return last = me.does(beside, {"read", "port"}), last.status == 0 && !last.out.starts_with("nothing"); };
        expect(fatal(eventually(written))) << last.status << last.out << last.err;
        auto words = agent("tell", {in});
        words.insert(words.begin(), {"run", "--in", std::to_string(id), "--"});
        const auto told = me(words, "in\n");
        expect(eq(told.status, 5) && eq(lines(told.out), (Words{std::format("[{}]", in), "given in a run", "<in>"}))) << told.out << told.err;
        const auto said = me.does(beside, {"read", "made", ";", "asks", lines(last.out).front()});
        expect(eq(said.status, 0) && eq(lines(said.out), (Words{"by it", "served"}))) << said.out << said.err;
        static_cast<void>(me.does(beside, {"say", "enough"}));    // it ends the run by that, and may be ended with it
        expect(eq(first.wait()->shell_code(), 0));

        RunId counting = 0;
        auto  works = there.start({"--in", in}, in == "open" ? agent("count", {counter.string()}) : agent("count", Inside::as_there({counter.string()})), counting);
        const auto number = std::to_string(counting);
        expect(fatal(counts(counter)));
        expect(me({"ps"}).out.contains(number));
        expect(eq(me({"pause", number}).status, 0));
        expect(comes_to_stay(counter) && eq(me.of(counting).state, State::paused));
        expect(eq(me({"resume", number}).status, 0));
        expect(counts(counter) && eq(me.of(counting).state, State::running));
        const auto stopped = me({"stop", number});
        expect(eq(stopped.status, 0)) << stopped.err;
        expect(fatal(ended(me, counting)));
        expect(stays(counter));
        static_cast<void>(works.wait());
        ends.emplace_back(me.of(counting).ending->how, me.of(counting).ending->status);
    }
    expect(eq(luban::name_of(ends[1].first), luban::name_of(ends[0].first)));
    // The number beside it is a signal's where this system has them, and of no meaning to anybody elsewhere.
    if (ends[0].second < 128) expect(eq(ends[1].second, ends[0].second));
}};

UTest Machine__IsTheSameOnEverySystem{"Machine.IsTheSameOnEverySystem", tag{"machine"}, clause{"RUN-MACHINE"}, [] {
    const Anywhere me;
    const auto     project = luban::in_a_machine(luban::plain(me.project.string()));
    const auto     said    = me.there(agent("does", {"where", ";", "read", "file", ";", "write", "file", "changed\n", ";", "write", "made", "there\n", ";", "read", "file", ";",
                                                     "variable", "HOME", ";", "variable", "LUBAN_HOME"}));
    expect(fatal(eq(said.status, 0))) << said.out << said.err;
    const auto told = lines(said.out);
    expect(fatal(eq(told.size(), 5uz))) << said.out;
    expect(eq(told[0], project) && eq(told[1], "original") && eq(told[2], "changed") && told[3].starts_with('/')) << said.out;
    expect(eq(project != luban::plain(me.project.string()), said.err.contains(std::format("at {}", project)))) << "it is said where the project is: " << said.err;
    // What it changed is on its branch, and comes with a word.
    const auto id = std::to_string(me.last());
    expect(eq(read(me.project / "file"), "original\n") && !fs::exists(me.project / "made"));
    const auto diff = me({"diff", id, "--names"});
    expect(diff.out.contains("file") && diff.out.contains("made")) << diff.out << diff.err;
    expect(eq(me({"take", id, "--yes"}).status, 0) && eq(read(me.project / "file"), "changed\n") && eq(read(me.project / "made"), "there\n"));
    // Its streams and its status are the program's.
    const auto tells = me.there(agent("tell", {"a b", ""}), "one\ntwo\n");
    expect(eq(tells.status, 5) && tells.out.contains("[a b]") && tells.out.contains("<one>") && tells.err.contains("said")) << tells.out << tells.err;
    // It is held still, let go and stopped as any run.
    RunId counting = 0;
    auto  there = me;
    there.here  = me.project;
    auto works  = there.start({"--in", "box"}, agent("count", {"tally"}), counting);
    const auto number = std::to_string(counting);
    for (const auto& [verb, state] : {std::pair{"pause", State::paused}, {"resume", State::running}}) {
        const auto done = me({verb, number});
        expect(eq(done.status, 0) && eq(me.of(counting).state, state)) << verb << done.err;
    }
    const auto stopped = me({"stop", number});
    expect(eq(stopped.status, 0) && ended(me, counting)) << stopped.out << stopped.err << me({"show", number}).out;
    static_cast<void>(works.wait());
}};

// A machine has a clock, as far from this computer's as its environment says.
UTest Machine__ItsClockIsAsFarAsIsSaid{"Machine.ItsClockIsAsFarAsIsSaid", tag{"machine"}, clause{"RUN-CLOCK"}, clause{"RUN-ZONE"}, [] {
    Anywhere me;
    me.more.emplace_back("TZ", "CST-8");
    const auto     now = [] { return static_cast<std::int64_t>(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now())); };
    for (const auto& [clock, by] : {std::pair{"", 0}, {"clock = \"+40d\"\n", 40 * 86400}, {"clock = \"-90m\"\n", -90 * 60}}) {
        write(me.home.environments() / "box.toml", std::format("{}{}", kMachine, clock));
        const auto from = now();
        const auto said = me.there(agent("does", {"date", ";", "variable", "TZ"}));
        expect(fatal(eq(said.status, 0))) << said.out << said.err;
        const auto there = std::strtoll(said.out.c_str(), nullptr, 10) - by;
        expect(eq(lines(said.out).back(), "CST-8")) << "and the zone is the person's";
        expect(there >= from - 2 && there <= now() + 2) << clock << there << " and " << from;
        auto words = agent("does", {"date"});
        words.insert_range(words.begin(), Words{"--explain", "--in", "box", "--"});
        const auto shown = me.runs(words).out;
        expect(eq(shown.contains("40 days ahead of"), by > 0) && eq(shown.contains("90 minutes behind"), by < 0)) << shown;
    }
}};

// Its kernel counts from what the clock said when it started, and is told nothing where the computer slept meanwhile: it is set right
// within seconds. A time set there by its root is as wrong as that.
UTest Machine__ItsTimeIsKeptAtItsClocks{"Machine.ItsTimeIsKeptAtItsClocks", tag{"machine"}, clause{"RUN-CLOCK"}, [] {
    const Inside me;
    me.defines("apart", std::format("{}user = \"root\"\nclock = \"+40d\"\n", kMachine));
    const auto now  = [] { return static_cast<std::int64_t>(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now())); };
    const auto said = me({"run", "--in", "apart", "--", "sh", "-c", "date -s @1000000 > /dev/null; date +%s; for i in $(seq 40); do sleep 0.5; [ $(date +%s) -lt 2000000 ] || break; done; date +%s"});
    const auto told = lines(said.out);
    expect(fatal(eq(told.size(), 2uz))) << said.out << said.err;
    expect(std::strtoll(told[0].c_str(), nullptr, 10) < 1000010) << "it was set: " << said.err;
    const auto then = std::strtoll(told[1].c_str(), nullptr, 10) - 40 * 86400;
    expect(then >= now() - 10 && then <= now() + 2) << then << " and " << now();
}};

// A machine that is ended from outside, with no word to the programs in it, is over at once: nobody waits for what they
// would have said.
UTest Machine__OneThatIsEndedOutrightIsOver{"Machine.OneThatIsEndedOutrightIsOver", tag{"machine"}, clause{"RUN-MACHINE"}, [] {
    const Anywhere me;
    auto  there = me;
    there.here  = me.project;
    RunId counting = 0;
    auto  works  = there.start({"--in", "box"}, agent("count", {"tally"}), counting);
    const auto number = std::to_string(counting);
    // Once its program has started its supervisor waits for how that ends.
    expect(fatal(eventually([&] { return read(me.home.run(counting) / "machine/log").contains("first program after"); })));
    std::this_thread::sleep_for(1s);
    const auto began  = std::chrono::steady_clock::now();
    const auto said   = me({"stop", "--now", number});
    const auto took   = std::chrono::steady_clock::now() - began;
    expect(eq(said.status, 0) && eq(me.of(counting).state, State::ended)) << said.out << said.err;
    expect(took < 4s) << std::chrono::duration_cast<std::chrono::milliseconds>(took).count() << " ms";
    static_cast<void>(works.wait());
}};

// The programs a person works with know no way but the network: git by its own protocol, curl, and ssh.
UTest Machine__GitCurlAndSshReachAHostFromIt{"Machine.GitCurlAndSshReachAHostFromIt", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-NETWORK"}, [] {
    if (os::env::system().value_or("") != "linux") skip("a machine has these of this system's where it is a Linux");
    const auto sshd = os::env::find_executable("sshd").value_or("/usr/sbin/sshd");
    for (const auto name : {"git", "curl", "ssh", "ssh-keygen", "id"})
        if (!os::env::find_executable(name)) skip(std::format("there is no {} here", name));
    if (!fs::exists(sshd) || !fs::exists("/usr/bin/git") || !fs::exists("/usr/bin/curl") || !fs::exists("/usr/bin/ssh")) skip("this system's programs are not all of them where a machine finds them");
    Anywhere me;
    const auto free = [] { return os::net::loopback_listener::listen().value().port(); };
    const auto of_git = free(), of_ssh = free();

    // Each at a port of this computer's, which no machine reaches.
    const Project shared{me.here / "shared/app"};
    for (const auto* key : {"host", "app/key"}) expect(fatal(eq(program("ssh-keygen", me.here, {"-q", "-t", "ed25519", "-N", "", "-f", key}).status, 0)));
    write(me.here / "sshd.conf", std::format("Port {}\nListenAddress 127.0.0.1\nHostKey {}\nPidFile none\nAuthorizedKeysFile {}\nStrictModes no\nUsePAM no\nPasswordAuthentication no\n"
                                             "Subsystem sftp internal-sftp\nForceCommand internal-sftp\n",
                                             of_ssh, (me.here / "host").string(), (me.project / "key.pub").string()));
    std::vector<process> servers;
    const auto serves = [&](const std::string& name, Words words) {
        os::process::spawn_options how {.program = name, .args = std::move(words)};
        how.cwd = me.here;
        how.in = how.out = how.err = os::process::stdio::null;
        how.own_unit = true;
        auto one = process::spawn(how);
        expect(fatal(one.has_value())) << name;
        servers.push_back(std::move(*one));
    };
    serves("git", {"daemon", "--reuseaddr", "--export-all", "--listen=127.0.0.1", std::format("--port={}", of_git), std::format("--base-path={}", (me.here / "shared").string())});
    serves(sshd.string(), {"-D", "-f", (me.here / "sshd.conf").string()});
    auto       web    = os::net::loopback_listener::listen().value();
    const auto of_web = web.port();
    const std::string much(3'000'000, 'w');
    std::thread([&web, &much] {
        while (auto one = web.accept()) {
            std::string head;
            while (!head.contains("\r\n\r\n"))
                if (const auto piece = one->read(); piece && !piece->empty()) head += *piece;
                else break;
            static_cast<void>(one->write(std::format("HTTP/1.0 200 OK\r\nContent-Length: {}\r\n\r\n{}", much.size(), much)));
            one->shutdown_write();
        }
    }).detach();
    for (const auto port : {of_git, of_ssh}) expect(fatal(eventually([&] { return os::net::connect_loopback(port).has_value(); })));

    Upstream person{{{"git.test:9418", of_git}, {"ssh.test:22", of_ssh}, {"web.test:80", of_web}}};
    for (const auto name : {"https_proxy", "HTTPS_PROXY"}) me.more.emplace_back(name, person.at());
    for (const auto name : {"no_proxy", "NO_PROXY"}) me.more.emplace_back(name, "");
    write(me.home.environments() / "work.toml", std::format("{}connect = [\"git.test\", \"ssh.test\", \"web.test\"]\n", kMachine));
    const auto who  = lines(program("id", me.here, {"-un"}).out).at(0);
    const auto said = me.runs({"--in", "work", "--", "/bin/sh", "-c", std::format(R"(
git ls-remote git://git.test/app main | cut -f2
curl -sS http://web.test/ | wc -c
umask 077; cp key /tmp/key
ssh -F none -i /tmp/key -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -l {} -s ssh.test sftp </dev/null && echo in
curl -sS --max-time 5 http://other.test/ || echo no other)", who)});
    expect(eq(lines(said.out), (Words{"refs/heads/main", std::to_string(much.size()), "in", "no other"}))) << said.out << said.err;
    web.close();
    for (auto& one : servers) one.kill();
}};

// It has no network of this system's: where its environment may reach all of it, every host is reached as one that is named is.
UTest Machine__ReachesEveryHostWhereItMay{"Machine.ReachesEveryHostWhereItMay", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-NETWORK"}, [] {
    Anywhere me;
    Upstream person;
    for (const auto name : {"https_proxy", "HTTPS_PROXY"}) me.more.emplace_back(name, person.at());
    for (const auto name : {"no_proxy", "NO_PROXY"}) me.more.emplace_back(name, "");
    write(me.home.environments() / "open.toml", std::format("{}connect = \"all\"\n", kMachine));
    // This computer is no host among them: a machine is kept from what listens here.
    auto words = agent("does", {"sends", "any.test", "hello", ";", "sends", "another.test", "again", ";", "sends", "10.0.2.2", "x"});
    words.insert_range(words.begin(), Words{"--in", "open", "--"});
    const auto said = me.runs(std::move(words));
    expect(eq(said.status, 0) && eq(lines(said.out), (Words{"hello", "again", "not reached"}))) << said.out << said.err;
    expect(eq(person.asked().size(), 2uz));
    auto what = agent("exit", {"0"});
    what.insert_range(what.begin(), Words{"--in", "open", "--explain", "--"});
    const auto told = me.runs(std::move(what));
    expect(told.out.contains("every host, and nothing that listens on this computer")) << told.out << told.err;
}};

// Machines that are on a network with one another: by name and by address on their link, from behind a router as that, and not into it;
// one that is moved is where it was moved to.
UTest Machine__ThoseOnALinkFindEachOther{"Machine.ThoseOnALinkFindEachOther", tag{"machine"}, clause{"RUN-LINK"}, [] {
    const Anywhere me;
    write(me.home.links(), "[home]\nbehind = \"city\"\n");
    write(me.home.environments() / "box.toml", std::format("{}[keeps]\nchanges = \"keep\"\n", kMachine));    // they wait for one another by files
    const auto on = [&](std::string link, Words steps) {
        auto words = agent("does", steps);
        words.insert_range(words.begin(), Words{"--in", "box", "--link", std::move(link), "--"});
        return me.runs(std::move(words));
    };
    // One in the city takes four connections, and one at home a datagram.
    Said server, hears;
    std::jthread serving {[&] { server = on("city:server", {"echoes", "there", "4"}); }}, hearing {[&] { hears = on("home:desk", {"hears", "hears", "said"}); }};
    expect(fatal(eventually([&] { return fs::exists(me.project / "there") && fs::exists(me.project / "hears"); }, 60s))) << me.how_it_stands();
    const auto links = Json::parse(me({"link", "--json"}).out);
    const auto of = [&](std::string_view link) { return *std::ranges::find_if(links, [&](const Json& one) { return one["link"] == link; }); };
    const auto address = of("city")["machines"][0]["address"].get<std::string>(), desk = of("home")["machines"][0]["address"].get<std::string>();
    expect(eq(of("home").value("behind", std::string{}), "city") && eq(of("city")["machines"][0]["as"].get<std::string>(), "server"));
    // Beside it, by its name and its address; and from home, which a router is before.
    const auto beside = on("city", {"sends", "server:4430", "hello", ";", "sends", address + ":4430", "again", ";", "sends", "desk:4430", "x", ";", "sends", desk + ":4430", "x"});
    expect(eq(lines(beside.out), (Words{"hello", "again", "not reached", "not reached"}))) << beside.err;
    const auto home = on("home", {"sends", "server:4430", "from home", ";", "tells", desk, "psst"});
    expect(eq(lines(home.out), (Words{"from home", "told"}))) << home.err;
    hearing.join();
    expect(eq(hears.out, std::format("psst from {}\n", of("home")["range"].get<std::string>() + ".3"))) << hears.err;
    // On no link nobody is found; and neither where its cable is out, until it is on one again.
    auto alone = agent("does", {"sends", "server:4430", "x"});
    alone.insert_range(alone.begin(), Words{"--in", "box", "--"});
    expect(eq(me.runs(alone).out, "not reached\n"));
    Said carried;
    std::jthread away {[&] { carried = on("none-yet", {"say", "up", ";", "await", "out", ";", "sends", "server:4430", "x", ";", "say", "was", ";", "await", "in", ";", "sends", "server:4430", "at last"}); }};
    expect(fatal(eventually([&] { return fs::exists(me.project / "up"); }, 60s)));
    const auto run = std::to_string(me.last());
    expect(eq(me({"link", "move", run, "none"}).status, 0));
    write(me.project / "out", "");
    expect(eventually([&] { return fs::exists(me.project / "was"); }, 60s));
    expect(eq(me({"link", "move", run, "city"}).status, 0));
    write(me.project / "in", "");
    away.join(), serving.join();
    expect(eq(lines(carried.out), (Words{"not reached", "at last"}))) << carried.err;
    // Whoever is beside it is seen as they are, and whoever comes through a router as that.
    const auto range = of("city")["range"].get<std::string>();
    expect(eq(lines(server.out).size(), 4uz) && eq(lines(server.out)[2], range + ".200")) << server.out << server.err;
    // Its name is one machine's there, and a link is of machines.
    auto twice = agent("exit", {"0"});
    twice.insert_range(twice.begin(), Words{"--in", "direct", "--link", "home", "--"});
    expect(me.runs(twice).err.contains("a link is a network of machines"));
}};

// Where the system is a Linux it is started as any program is; elsewhere its run has a machine, and it is the same program.
UTest Machine__AProgramForLinuxRunsHere{"Machine.AProgramForLinuxRunsHere", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-RUNNER"}, [] {
    const Anywhere me;
    const auto* loader = std::getenv("LUBAN_LOADER");
    if (!loader) skip("LUBAN_LOADER names no loader of images for Linux: one file that needs no other");
    fs::copy_file(loader, me.project / "tool");
    static_cast<void>(os::fs::set_executable(me.project / "tool", true));
    const auto said = me.runs({"--", "./tool", "--version"});
    expect(eq(said.status, 0) && said.out.contains("okrun")) << said.out << said.err;
    const auto kernel = me({"show", std::to_string(me.last())}).out.contains("a Linux of the run's own");
    expect(eq(kernel, os::env::system().value_or("") != "linux")) << said.err;
}};

UTest Machine__ATerminalProgramWorksInIt{"Machine.ATerminalProgramWorksInIt", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-TERMINAL"}, [] {
    { const Anywhere me; }    // machines can be had
    const AtWork me;
    {
        // Started at a terminal: the program in the machine has one of its own, which follows its size.
        auto words = agent("talks", {});
        words.insert(words.begin(), {"run", "--in", "box", "--"});
        auto screen = me.at({70, 20}, words);
        expect(fatal(screen.shows("at a terminal: true"))) << screen.shown();
        screen.types("one\r");
        expect(screen.shows("<one> 70x20")) << screen.shown();
        // What it writes there is obeyed, on a system that has to be asked for that as well.
        screen.types("red\r");
        expect(screen.shows("\x1b[31m") && screen.shows("red")) << screen.shown();
        screen.types("end\r");
        expect(eq(screen.ends(), 7)) << screen.shown();
    }
    // The size of who comes to it goes to the supervisor, and from it into the machine, while what is typed goes there: it is known soon.
    const auto follows = [](auto& screen, const std::string& word, const std::string& size) {
        for (int i = 0; i < 30; ++i) {
            screen.types(word + "\r");
            if (screen.shows(std::format("<{}> {}", word, size), 500ms)) return true;
        }
        return false;
    };
    // Left and come to again.
    const auto number = me.leaves(agent("talks", {}), {"--in", "box"});
    const auto id     = std::to_string(number);
    {
        auto screen = me.at({70, 20}, {"attach", id});
        expect(fatal(screen.shows("at a terminal: true"))) << screen.shown();
        expect(follows(screen, "one", "70x20")) << screen.shown();
        screen.types("\x1c");
        expect(eq(screen.ends(), 0));
    }
    auto screen = me.at({81, 25}, {"attach", id});
    expect(screen.shows("<one> 70x20")) << screen.shown();
    expect(follows(screen, "two", "81x25")) << screen.shown();
    // Another program, at a terminal of its own beside it.
    {
        auto more_words = agent("talks", {});
        more_words.insert(more_words.begin(), {"run", "--in", id, "--"});
        auto other = me.at({60, 15}, more_words);
        expect(fatal(other.shows("at a terminal: true"))) << other.shown();
        other.types("there\r");
        expect(other.shows("<there> 60x15")) << other.shown();
        other.types("red\r");
        expect(other.shows("\x1b[31m") && other.shows("red")) << other.shown();
        other.types("end\r");
        expect(eq(other.ends(), 7)) << other.shown();
    }
    // One that would go on ends with the run, and that is said at a terminal that is as it was.
    auto left_words = agent("talks", {});
    left_words.insert(left_words.begin(), {"run", "--in", id, "--"});
    auto left = me.at({60, 15}, left_words);
    expect(fatal(left.shows("at a terminal: true"))) << left.shown();
    screen.types("end\r");
    expect(eq(screen.ends(), 7)) << screen.shown();
    expect(fatal(ended(me, number)));
    expect(eq(me.of(number).ending->status, 7));
    // A sentence is broken to the width of the terminal, and what it says is asked for by its parts.
    expect(left.shows("started beside")) << left.shown();
    expect(eq(left.ends(), 137)) << left.shown();
}};

UTest Machine__ItsStartToTheFirstProgramIsMeasured{"Machine.ItsStartToTheFirstProgramIsMeasured", tag{"machine"}, clause{"RUN-MACHINE"}, [] {
    const Inside me;
    me.both("plain", "");
    std::vector<int> times;
    for (int k = 0; k < 3; ++k) {
        const auto said = me.does({"--in", "plain-box"}, {"where"});
        expect(fatal(eq(said.status, 0))) << said.err;
        const auto log = read(me.home.run(me.last()) / "machine/log");
        constexpr std::string_view kSaid = "first program after ";
        const auto at = log.find(kSaid);
        expect(fatal(at != log.npos)) << log.substr(log.size() > 2000 ? log.size() - 2000 : 0);
        int ms = 0;
        std::from_chars(log.data() + at + kSaid.size(), log.data() + log.size(), ms);
        times.push_back(ms);
    }
    std::println(std::cerr, "a machine's first program after {} ms, {} ms, {} ms", times[0], times[1], times[2]);
    expect(lt(std::ranges::min(times), 30'000));
}};
