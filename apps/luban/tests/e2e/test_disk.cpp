// A Linux with a disk of its own: an environment that has one is one machine for whoever works in it, and its files stay when it
// has ended. A person's systems are in such a Linux where this system is none (LUBAN_SYSTEMS=machine says so of any). The disk is
// prepared by packages from the web, so these cases need it.
import std;
import luban.test;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;

constexpr std::string_view kWithADisk = "[has]\nkernel = \"linux\"\ndisk = true\nconnect = \"all\"\n\n[bounds]\nmemory = \"2G\"\n";

struct Whoever : Luban {
    fs::path project = here / "app";
    Whoever() {
        have_machines();
        for (const auto* name : {"mine", "linux"}) write(home.environments() / std::format("{}.toml", name), kWithADisk);
        write(project / "file", "original\n");
    }
    // Passed over where such a Linux cannot be prepared: by the case, and not by one of several that ask at once.
    Said asks(Words words, std::string_view input = {}) const {
        auto said = told(std::move(words), input);
        if (!said.err.contains("a Linux with a disk")) return said;    // what it begins with is no part of what makes a machine
        if (std::getenv("LUBAN_E2E_MACHINE")) expect(fatal(false)) << said.err;
        skip(lines(said.err).back());
        return said;
    }
    Said told(Words words, std::string_view input = {}) const {
        auto o = how(std::move(words));
        o.cwd  = project;
        const auto done = os::process::run(o, os::process::bounds{.hard = 300s}, input);
        expect(fatal(done.has_value() && !done->timed_out)) << (done ? done->out + done->err : done.error().message()) << how_it_stands();
        return {done->status.shell_code(), done->out, done->err};
    }
    // A program of that Linux, as a shell there has it.
    Said there(std::string_view environment, const std::string& does, std::string_view input = {}) const { return asks({"run", "--in", std::string{environment}, "--", "sh", "-c", does}, input); }
};

}  // namespace

UTest Disk__IsOneLinuxForWhoeverWorksThere{"Disk.IsOneLinuxForWhoeverWorksThere", tag{"machine"}, clause{"RUN-DISK"}, clause{"RUN-ZONE"}, [] {
    Whoever me;
    me.more.emplace_back("TZ", "<+0545>-5:45");
    // Two that come at once are in the one that either starts, and find the project they came from.
    std::array<Said, 2> both;
    {
        std::vector<std::jthread> at_once;
        for (auto& one : both) at_once.emplace_back([&] { one = me.told({"run", "--in", "mine", "--", "sh", "-c", "echo $HOME; pwd; cat file"}); });
    }
    if (both[0].err.contains("a Linux with a disk")) static_cast<void>(me.there("mine", "true"));    // which passes over the case
    for (const auto& one : both) expect(eq(one.status, 0) && eq(lines(one.out), (Words{"/home/user", "/given/app", "original"}))) << one.out << one.err;
    // Whoever waits is told what for, and is given no advice on a shell of theirs.
    const auto told = both[0].err + both[1].err;
    expect(told.contains("this is done once") && !told.contains("restart the shell")) << told;
    const auto runs = me.runs(false);
    expect(eq(runs.size(), 1uz) && runs.begin()->second.disk && eq(runs.begin()->second.environment.name, "mine"));

    // What is written in the project is written here; the rest is that Linux's own, and nothing of this system's is there.
    expect(eq(me.there("mine", "cat > file; echo kept > ~/kept; exit 7", "changed\n").status, 7));
    expect(eq(read(me.project / "file"), "changed\n"));
    expect(eq(me.there("mine", std::format("ls -d {}", me.home.root.string())).status, 1));
    expect(eq(me.there("mine", "date +%z").out, "+0545\n")) << "the time of day is the person's";
    // The luban there is its own.
    const auto inside = me.asks({"run", "--in", "mine", "--", "luban", "me", "--json"});
    expect(eq(inside.status, 0) && inside.out.contains("\"owner\":true") && !inside.out.contains("\"run\"")) << inside.out << inside.err;

    // The disk is one machine's.
    const auto second = me.asks({"run", "--in", "mine", "--temp", "--", "sh"});
    expect(ne(second.status, 0) && second.err.contains("on a disk of its own")) << second.err;
    const auto third = me.asks({"run", "--in", "mine", "--memory", "1G", "--", "sh"});
    expect(ne(third.status, 0) && third.err.contains("is another machine's now") && eq(me.runs(false).size(), 1uz)) << third.err;

    // It ends when it is asked to, and at once; what was written is there the next time.
    expect(eq(me({"stop", "mine"}).status, 0) && me.runs(false).empty());
    expect(eq(me.there("mine", "cat ~/kept; echo later > ~/later; sync").out, "kept\n"));
    expect(eq(me({"stop", "mine", "--now"}).status, 0) && me.runs(false).empty());
    const auto after = me.there("mine", "cat ~/kept ~/later");
    expect(eq(after.out, "kept\nlater\n")) << after.err;
}};

UTest Disk__SystemsAreThereWhereThisSystemIsNoLinux{"Disk.SystemsAreThereWhereThisSystemIsNoLinux", tag{"machine"}, clause{"RUN-DISK"}, clause{"RUN-SYSTEM"}, [] {
    Whoever me;
    me.more.emplace_back("LUBAN_SYSTEMS", "machine");
    write(me.project / "xlings.toml", "[dependencies]\n");
    // Nothing is started to say that there is none.
    expect(eq(me({"ls"}).status, 0) && me.runs(true).empty());
    if (me.there("linux", "grep -q overlay /proc/filesystems").status != 0) skip("this kernel lays no directory over another (CONFIG_OVERLAY_FS): linux-kernel-virt 6.12.112-r4 does");

    const auto made = me.asks({"new", "box", "--edition", "tiny", "--yes"});
    expect(fatal(eq(made.status, 0))) << made.out << made.err;
    expect(made.out.contains("luban enter box")) << made.out;
    // What that Linux is prepared with is no part of the project this was asked in.
    expect(eq(read(me.project / "xlings.toml"), "[dependencies]\n") && !fs::exists(me.project / "xlings.lock"));
    const auto said = me.asks({"run", "box", "--", "sh", "-c", "pwd; cat file; echo from box > file; exit 3"});
    expect(eq(said.status, 3) && eq(lines(said.out), (Words{"/given/app", "original"})) && eq(read(me.project / "file"), "from box\n")) << said.out << said.err;
    expect(me.asks({"status", "box", "--check"}).out.contains("a run in it works"));
    // It is an environment as one is that is here; what is in neither place is said there.
    expect(eq(me.asks({"run", "--in", "box", "--", "sh", "-c", "grep -q box file"}).status, 0) && me.asks({"run", "--in=nowhere", "--", "true"}).err.contains("environment `nowhere` is not known"));

    // A file is one of this system's.
    const auto away = me.asks({"export", "box", "box.luban"});
    expect(eq(away.status, 0) && fs::file_size(me.project / "box.luban") > 1u << 20) << away.err;
    const auto back = me.asks({"import", (me.project / "box.luban").string(), "--name", "again", "--yes"});
    expect(eq(back.status, 0)) << back.out << back.err;
    expect(eq(me.asks({"run", "again", "--", "sh", "-c", "exit 4"}).status, 4));
    expect(eq(me.asks({"rm", "again", "--yes"}).status, 0));
    const auto left = me.asks({"ls"});
    expect(left.out.contains("box") && !left.out.contains("again")) << left.out;
    // What became of them there is told here.
    const auto news = me({"events"}).out;
    expect(news.contains("the system box is made") && news.contains("the system again is removed")) << news;

    expect(eq(me.runs(false).size(), 1uz) && eq(me({"stop", "linux"}).status, 0) && me.runs(false).empty());
    expect(eq(me.asks({"run", "box", "--", "true"}).status, 0));
}};
