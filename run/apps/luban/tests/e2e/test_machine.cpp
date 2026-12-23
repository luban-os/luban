// A run whose environment is another kernel's: the same definition with `kernel = "linux"` runs in a machine, and what
// its programs see and what a person does with it are what they are where this system holds a program itself. Where no
// machine can be made these cases are skipped, with what is missing; LUBAN_E2E_MACHINE says that they are not to be.
import std;
import luban.run.test;
import luban.run.terminal;
import luban.subos.core;
import luban.xbus.node;
import mcpplibs.mtest;
import mcpplibs.os.env;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

namespace xbus = luban::xbus;
using Words = std::vector<std::string>;

// What a definition adds to have a machine of its own.
constexpr std::string_view kMachine = "[has]\nkernel = \"linux\"\n";

// Where nothing can make a machine here, what is missing; where something else fails, the case does.
void have_machines(const Luban& me) {
    static const std::string without = [&]() -> std::string {
        if (!fs::exists("/dev/kvm")) return "this system has no /dev/kvm";
        write(me.home.environments() / "box.toml", kMachine);
        auto words = agent("exit", {"0"});
        words.insert(words.begin(), {"run", "--in", "box", "--"});
        auto how = me.how(words);
        how.cwd = me.here;
        const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        if (done->status.success()) return {};
        for (const std::string_view missing : {"has no Linux kernel", "needs mvm", "needs a processors' provider", "cannot be given the loader", "/dev/kvm"})
            if (done->err.contains(missing)) return done->err;
        expect(fatal(false)) << "a machine does not run here: " << done->err;
        return done->err;
    }();
    if (without.empty()) return;
    if (std::getenv("LUBAN_E2E_MACHINE")) expect(fatal(false)) << without;
    else skip(without);
}

struct Person : Luban {
    fs::path itself = scratch->at / "person";
    fs::path project = here / "app";

    Person() {
        const auto can = luban::subos::abilities();
        if (!can.names || !can.confines || !can.holds_off_programs || !can.own_network) skip("nothing here holds a program to what it is given");
        write(itself / "notes/one", "a note\n");
        write(itself / ".ssh/id", "a key\n");
        write(itself / ".gitconfig", "[user]\n\tname = me\n");
        write(itself / "out/.kept", "");
        write(project / "file", "original\n");
        more = {{"HOME", itself.string()}, {"USERPROFILE", itself.string()}};
        if (const auto cache = run::loaders_cache(run::plain(os::env::get("HOME").value_or(""))); !cache.empty()) more.emplace_back(run::kLoadersCache, cache);
        have_machines(*this);
    }
    // The same definition, here and in a machine: `<name>` and `<name>-box`.
    void defines(std::string_view name, const std::string& files, const std::string& more_of_it = {}) const {
        write(home.environments() / std::format("{}.toml", name), std::format("[has]\n{}{}", files, more_of_it));
        write(home.environments() / std::format("{}-box.toml", name), std::format("{}{}{}", kMachine, files, more_of_it));
    }
    Said does(Words options, Words steps) const {
        auto words = agent("does", std::move(steps));
        options.insert(options.begin(), "run");
        options.push_back("--");
        words.insert_range(words.begin(), options);
        auto o = how(words);
        o.cwd = project;
        const auto done = os::process::run(o, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        return {done->status.shell_code(), done->out, done->err};
    }
    RunId last() const { return runs(true).rbegin()->first; }
};

Words lines(const std::string& text) {
    return text | std::views::split('\n') | std::views::transform([](auto part) { return std::string{std::string_view{part}}; })
         | std::views::filter([](const auto& l) { return !l.empty() && l != ".cache"; }) | std::ranges::to<Words>();
}

// A terminal with a person at it, who starts one program there.
class Screen {
public:
    Screen(xbus::Node& bus, const run::Home& home, RunId number, run::TerminalSize size, const Words& command)
        : bus_(bus), at_(run::terminal_of(number)) {
        auto started = run::start_on_a_terminal(home, number, size, command);
        if (!started) skip(started.error());
        program_ = std::move(*started);
    }
    // Whether this is shown, after what was waited for before.
    bool shows(std::string_view text) {
        return eventually([&] {
            if (!there()) return false;
            if (const auto piece = way_->read(20ms)) shown_ += piece->bytes;
            const auto at = shown_.find(text, seen_);
            if (at != shown_.npos) seen_ = at + text.size();
            return at != shown_.npos;
        });
    }
    void types(std::string_view keys) {
        expect(eventually([&] { return there() && way_->write(keys); })) << keys;
    }
    int ends() {
        const auto ended = program_.wait_for(30s);
        return ended && *ended ? (*ended)->shell_code() : -1;
    }
    const std::string& shown() const { return shown_; }

private:
    bool there() {
        if (way_ && !way_->ended()) return true;
        auto way = bus_.open(at_);
        if (!way) return false;
        way_.emplace(std::move(*way));
        shown_.clear();
        seen_ = 0;
        return true;
    }

    xbus::Node&                 bus_;
    std::string                 at_;
    process                     program_;
    std::optional<xbus::Stream> way_;
    std::string                 shown_;
    std::size_t                 seen_ { 0 };
};

// As the person at a terminal of luban.run.test's, who is in their project.
const child kAtWork{"at-work", [](std::vector<std::string> a) {
    std::error_code why;
    fs::current_path(a.at(1), why);
    auto command = luban_command();
    spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.args.append_range(a | std::views::drop(2));
    how.env = {{"LUBAN_HOME", a.at(0)}, {"LUBAN_OUTSIDE", std::nullopt}};
    how.in = how.out = how.err = stdio::inherit;
    auto started = process::spawn(how);
    if (why || !started) return 99;
    const auto ended = started->wait();
    return ended ? ended->shell_code() : 98;
}};

struct AtATerminal : Luban {
    run::Outside manager {(static_cast<void>(runs(true)), run::Outside::manager(home).value())};
    mutable RunId last { 100 };    // of this person's own terminals, which are no runs

    AtATerminal() {
        write(home.environments() / "box.toml", kMachine);
        write(here / "app/file", "original\n");
    }
    Screen at(run::TerminalSize size, Words words) const {
        words.insert_range(words.begin(), Words{home.root.string(), (here / "app").string()});
        return {*manager.node(), home, ++last, size, child_command("at-work", words)};
    }
};

}  // namespace

UTest Machine__SeesWhatARunHeldHereSees{"Machine.SeesWhatARunHeldHereSees", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-CONFINED"}, [] {
    const Person me;
    me.defines("plain", "");
    const auto out = (me.itself / ".ssh/id").string(), note = (me.itself / "notes/one").string();
    const Words steps {"where", ";", "read", "file", ";", "write", "file", "changed\n", ";", "read", out, ";", "read", note, ";",
                       "list", me.itself.string(), ";", "write", (me.itself / "left").string(), "x", ";", "read", (me.home.root / "journal.ndjson").string(), ";",
                       "write", (me.here / "beside").string(), "x", ";", "list", me.here.string()};
    const auto here = me.does({"--in", "plain"}, steps);
    const auto first = me.last();
    const auto there = me.does({"--in", "plain-box"}, steps);
    const auto second = me.last();
    expect(eq(here.status, 0) && eq(there.status, 0)) << here.err << there.err;
    expect(eq(lines(there.out), lines(here.out))) << there.out;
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
    Person me;
    write(me.itself / "cache/there", "kept\n");
    write(me.project / "tests/one", "a test\n");
    write(me.project / "secrets/one", "a secret\n");
    me.defines("mine", "files = [{ at = \"~/notes\" }, { at = \"/made/up\", from = \"host:~/notes\", write = true }, { at = \"~/cache\", apart = true },\n"
                       "         { at = \"project\", read_only = [\"tests/\"], hide = [\"secrets/\"] }]\nvariables = [\"SOME_TOKEN\"]\n");
    me.more.insert(me.more.end(), {{"SOME_TOKEN", "passed"}, {"OTHER_API_KEY", "kept back"}, {"PLAIN", "plain"}});
    const Words steps {"read", (me.itself / "notes/one").string(), ";", "write", (me.itself / "notes/two").string(), "x", ";", "write", "/made/up/three", "x", ";",
                       "read", (me.itself / "cache/there").string(), ";", "write", (me.itself / "cache/new").string(), "x", ";", "read", (me.itself / "cache/new").string(), ";",
                       "read", "tests/one", ";", "write", "tests/one", "changed", ";", "read", "tests/one", ";", "read", "secrets/one", ";",
                       "variable", "SOME_TOKEN", ";", "variable", "OTHER_API_KEY", ";", "variable", "PLAIN"};
    const auto here  = me.does({"--in", "mine"}, steps);
    const auto there = me.does({"--in", "mine-box"}, steps);
    expect(eq(here.status, 0) && eq(there.status, 0)) << here.err << there.err;
    expect(eq(lines(there.out), lines(here.out))) << there.out << there.err;
    expect(!fs::exists(me.itself / "notes/two") && fs::exists(me.itself / "notes/three") && !fs::exists(me.itself / "cache/new"));
    expect(there.err.contains("OTHER_API_KEY") && !there.err.contains("SOME_TOKEN") && me({"show", std::to_string(me.last())}).out.contains("OTHER_API_KEY")) << there.err;
}};

UTest Machine__ItsToolsAreThereAsHere{"Machine.ItsToolsAreThereAsHere", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-TOOLS"}, [] {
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
    // Without the system's directories, the tools are all there is.
    me.defines("only", "base = \"none\"\ntools = [\"xim:tool\"]\n");
    const Words steps {"list", "/usr/bin", ";", "read", "/etc/passwd", ";", "read", "file"};
    const auto runs = [&](std::string_view in, Words words) {
        words.insert(words.begin(), {"run", "--in", std::string{in}, "--"});
        auto o = me.how(words);
        o.cwd = me.project;
        return os::process::run(o, os::process::bounds{.hard = 60s}).value();
    };
    Words tool {"tool", "--mtest-child", "does"};
    tool.append_range(steps);
    const auto here = runs("only", tool), there = runs("only-box", tool);
    expect(eq(here.status.shell_code(), 0) && eq(there.status.shell_code(), 0)) << here.err << there.err;
    expect(eq(lines(there.out), lines(here.out))) << there.out << there.err;
    // Beside them they are found first.
    me.defines("beside", "tools = [\"xim:tool\", \"xim:greets\"]\n");
    for (const auto& words : {Words{"greets", "you"}, Words{"/bin/sh", "-c", "greets you"}}) {
        const auto greets = runs("beside-box", words);
        expect(greets.out.starts_with("says --root=/") && greets.out.ends_with("/own/tools you\n")) << greets.out << greets.err;
    }
}};

UTest Machine__AHostIsReachedByItsNameFromIt{"Machine.AHostIsReachedByItsNameFromIt", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-NETWORK"}, [] {
    Person   me;
    Upstream person;
    for (const auto name : {"https_proxy", "HTTPS_PROXY"}) me.more.emplace_back(name, person.at());
    for (const auto name : {"no_proxy", "NO_PROXY"}) me.more.emplace_back(name, "");
    me.defines("net", "connect = [\"example.test\", \"*.below.test\"]\n");
    me.defines("plain", "");
    const auto port = person.at().substr(person.at().rfind(':') + 1);
    const std::string much(100'000, 'm');
    const Words steps {"sends", "example.test", "hello", ";", "sends", "one.below.test", "again", ";", "sends", "below.test", "x", ";", "sends", "127.0.0.1", "x", ";",
                       "asks", port, ";", "sends", "Example.Test", much};
    const auto here  = me.does({"--in", "net"}, steps);
    const auto there = me.does({"--in", "net-box"}, steps);
    expect(eq(here.status, 0) && eq(there.status, 0)) << here.err << there.err;
    expect(lines(there.out) == lines(here.out)) << there.out.substr(0, 400) << there.err;
    expect(eq(person.asked().size(), 6uz));
    expect(read(me.home.journal()).contains("not connected"));

    // Where none is named there is no way at all, the person's own loopback among them.
    const auto none = me.does({"--in", "plain-box"}, {"variable", "https_proxy", ";", "asks", port});
    expect(eq(lines(none.out), (Words{"unset", "nobody"}))) << none.out << none.err;
}};

UTest Machine__ItsStreamsAndStatusAreItsOwn{"Machine.ItsStreamsAndStatusAreItsOwn", tag{"machine"}, clause{"RUN-MACHINE"}, [] {
    const Person me;
    me.defines("plain", "");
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
    // No further run is asked for from inside it yet.
    auto inner = agent("does", {"where"});
    inner.insert(inner.begin(), {"luban", "run", "--"});
    const auto refused = me.does({"--in", "plain-box"}, inner);
    expect(ne(refused.status, 0) && refused.err.contains("starts no further run yet")) << refused.out << refused.err;
}};

UTest Machine__ItIsListedHeldAndStoppedAndOthersStartedBesideIt{"Machine.ItIsListedHeldAndStoppedAndOthersStartedBesideIt", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-JOIN"}, clause{"RUN-PAUSE"}, clause{"RUN-STOP"}, [] {
    const Person me;
    me.defines("open", "files = [{ at = \"~/out\", write = true }]\n");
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
        const auto said = me.does(beside, {"read", "made", ";", "asks", lines(last.out).front(), ";", "say", "enough"});
        expect(eq(said.status, 0) && eq(lines(said.out), (Words{"by it", "served"}))) << said.out << said.err;
        expect(eq(first.wait()->shell_code(), 0));

        RunId counting = 0;
        auto  works = there.start({"--in", in}, agent("count", {counter.string()}), counting);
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
    expect(eq(static_cast<int>(ends[1].first), static_cast<int>(ends[0].first)) && eq(ends[1].second, ends[0].second));
}};

UTest Machine__ATerminalProgramWorksInIt{"Machine.ATerminalProgramWorksInIt", tag{"machine"}, clause{"RUN-MACHINE"}, clause{"RUN-TERMINAL"}, [] {
    { const Person me; }    // machines can be had
    const AtATerminal me;
    {
        // Started at a terminal: the program in the machine has one of its own, which follows its size.
        auto words = agent("talks", {});
        words.insert(words.begin(), {"run", "--in", "box", "--"});
        auto screen = me.at({70, 20}, words);
        expect(fatal(screen.shows("at a terminal: true"))) << screen.shown();
        screen.types("one\r");
        expect(screen.shows("<one> 70x20")) << screen.shown();
        screen.types("end\r");
        expect(eq(screen.ends(), 7)) << screen.shown();
    }
    // Left and come to again.
    auto words = agent("talks", {});
    words.insert(words.begin(), {"run", "--detach", "--in", "box", "--"});
    auto how = me.how(words);
    how.cwd = me.here / "app";
    const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(done.has_value()));
    const Said said {done->status.shell_code(), done->out, done->err};
    expect(fatal(eq(said.status, 0))) << said.err;
    const auto id = std::string{lines(said.out).front()};
    RunId number = 0;
    std::from_chars(id.data(), id.data() + id.size(), number);
    {
        auto screen = me.at({70, 20}, {"attach", id});
        expect(fatal(screen.shows("at a terminal: true"))) << screen.shown();
        screen.types("one\r");
        expect(screen.shows("<one> 70x20")) << screen.shown();
        screen.types("\x1c");
        expect(eq(screen.ends(), 0));
    }
    auto screen = me.at({81, 25}, {"attach", id});
    expect(screen.shows("<one> 70x20")) << screen.shown();
    std::this_thread::sleep_for(500ms);    // the size goes to the guard, and from it into the machine
    screen.types("two\r");
    expect(screen.shows("<two> 81x25")) << screen.shown();
    // Another program, at a terminal of its own beside it.
    {
        auto more_words = agent("talks", {});
        more_words.insert(more_words.begin(), {"run", "--in", id, "--"});
        auto other = me.at({60, 15}, more_words);
        expect(fatal(other.shows("at a terminal: true"))) << other.shown();
        other.types("there\r");
        expect(other.shows("<there> 60x15")) << other.shown();
        other.types("end\r");
        expect(eq(other.ends(), 7)) << other.shown();
    }
    screen.types("end\r");
    expect(eq(screen.ends(), 7)) << screen.shown();
    expect(fatal(ended(me, number)));
    expect(eq(me.of(number).ending->status, 7));
}};

UTest Machine__ItsStartToTheFirstProgramIsMeasured{"Machine.ItsStartToTheFirstProgramIsMeasured", tag{"machine"}, clause{"RUN-MACHINE"}, [] {
    const Person me;
    me.defines("plain", "");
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
