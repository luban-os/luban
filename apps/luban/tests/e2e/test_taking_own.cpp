// What whoever takes has of their own: work they did meanwhile, a repository they made, a merge they are in, what they staged. Nothing of it
// is lost by a taking, by one that failed on its way, or by taking back; where it cannot be kept beside what comes, nothing is written.
import std;
import luban.test;
import luban.test.project;
import mcpplibs.mtest;
import mcpplibs.os.env;
import mcpplibs.os.process;
import openkal.fs;

// Which an older loader has not (openkal 0.27.6).
extern "C" [[gnu::weak]] int kal_fs_set_writable_at(kal_dir base, const char* name, kal_uintptr length, int writable);

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

const Words kCommits {"git", "commit", "-q", "-a", "-m", "the run's"};

Words then(Words first, const Words& next) {
    first.push_back(";");
    first.append_range(next);
    return first;
}

// The files come and the names of git's do not: something else holds the branch.
void fails_half_way(const Luban& luban, const Project& p, RunId run) {
    const auto lock = p.at / ".git/refs/heads/main.lock";
    write(lock, "");
    const auto taken = decide(luban, "take", run);
    expect(fatal(eq(taken.status, 1) && taken.err.contains("not everything"))) << taken.err;
    fs::remove(lock);
}

}  // namespace

// Taken, taken back, and written again by hand: that is the person's own, and what is taken back the next time is not that.
UTest TakingOwn__WhatWasWrittenByHandStays{"TakingOwn.WhatWasWrittenByHandStays", tag{"branch"}, clause{"RUN-TAKE-UNDONE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto run = works(luban, p.at, {"write", "src/other", "changed\n", ";", "write", "made", "new\n", ";", "write", "last", "l\n"});
    expect(fatal(eq(decide(luban, "take", run).status, 0) && eq(decide(luban, "take", run, {"--yes", "--undo"}).status, 0)));
    write(p.at / "src/other", "changed\n");
    write(p.at / "made", "new\n");
    const auto before = p.files();
    // One that is refused writes nothing, and makes nothing the run's.
    write(p.at / "last", "mine\n");
    expect(fatal(eq(decide(luban, "take", run).status, 1)));
    fs::remove(p.at / "last");
    expect(fatal(eq(decide(luban, "take", run).status, 0) && fs::exists(p.at / "last")));
    const auto back = decide(luban, "take", run, {"--yes", "--undo"});
    expect(eq(back.status, 0) && p.files() == before) << back.err << differs(before, p.files());
}};

// One that failed on its way: it goes back, or the rest of it is taken; and what the person committed between the two stays.
UTest TakingOwn__OneThatFailedHalfWayGoesBack{"TakingOwn.OneThatFailedHalfWayGoesBack", tag{"branch"}, clause{"RUN-TAKE-UNDONE"}, clause{"RUN-DROP"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto run    = works(luban, p.at, then({"write", "src/other", "changed\n"}, then(kCommits, {"write", "made", "new\n"})));
    const auto before = p.files();
    fails_half_way(luban, p, run);
    expect(fs::exists(p.at / "made") && luban({"show", std::to_string(run)}).out.contains("--undo"));
    // What was written of it would be nobody's.
    const auto dropped = decide(luban, "drop", run);
    expect(eq(dropped.status, 1) && dropped.err.contains("--undo") && eq(outcome(luban, run), "undecided")) << dropped.err;
    const auto back = decide(luban, "take", run, {"--yes", "--undo"});
    expect(eq(back.status, 0) && p.files() == before && eq(p.said({"log", "--format=%s"}), "first")) << back.err << differs(before, p.files());
    expect(eq(outcome(luban, run), "undecided"));

    fails_half_way(luban, p, run);
    p.said({"commit", "-q", "--allow-empty", "-m", "between"});
    const auto again = decide(luban, "take", run);
    expect(fatal(eq(again.status, 0) && p.said({"log", "--format=%s"}).contains("the run's"))) << again.err;
    const auto undone = decide(luban, "take", run, {"--yes", "--undo"});
    expect(eq(undone.status, 0) && p.files() == before && eq(p.said({"log", "--format=%s"}), "between\nfirst")) << undone.err << p.said({"log", "--format=%s"});
    expect(eq(decide(luban, "drop", run).status, 0));
}};

// Two runs made a repository where there was none; or the person made one meanwhile. The second is not laid over the first.
UTest TakingOwn__ARepositoryThatIsThereIsNotMadeAgain{"TakingOwn.ARepositoryThatIsThereIsNotMadeAgain", tag{"branch"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const auto at = luban.here / "none";
    write(at / "file", "mine\n");
    const auto makes = [&](const std::string& name) {
        return works(luban, at, {"write", name, name + "\n", ";", "git", "init", "-q", "-b", "main", ";", "git", "add", ".", ";", "git", "commit", "-q", "-m", "by " + name});
    };
    const auto first = makes("one"), second = makes("two");
    expect(fatal(eq(decide(luban, "take", first).status, 0)));
    const auto head = git(at, {"rev-parse", "main"});
    const auto refused = decide(luban, "take", second);
    expect(eq(refused.status, 1) && refused.err.contains("a repository") && refused.err.contains("--files") && !fs::exists(at / "two")) << refused.err;
    expect(eq(git(at, {"rev-parse", "main"}), head));
    const auto files = decide(luban, "take", second, {"--yes", "--files"});
    expect(eq(files.status, 0) && fs::exists(at / "two") && eq(git(at, {"log", "--format=%s"}), "by one")) << files.err;

    const Project p{luban.here / "app"};
    const auto within = works(luban, p.at, {"write", "sub/of-it", "x\n", ";", "git", "init", "-q", "sub"});
    fs::create_directories(p.at / "sub");
    git(p.at / "sub", {"init", "-q"});
    write(p.at / "sub/own", "own\n");
    git(p.at / "sub", {"add", "own"});
    git(p.at / "sub", {"commit", "-q", "-m", "own"});
    const auto kept = decide(luban, "take", within);
    expect(eq(kept.status, 1) && eq(git(p.at / "sub", {"log", "--format=%s"}), "own")) << kept.err;

    // Where a link is at its name, what is made there would be made elsewhere.
    const Project q{luban.here / "linked"};
    const auto leads = works(luban, q.at, {"write", "sub/of-it", "x\n", ";", "git", "init", "-q", "sub"});
    fs::create_directories(luban.here / "elsewhere");
    std::error_code none;
    fs::create_directory_symlink(luban.here / "elsewhere", q.at / "sub", none);
    if (none) return;
    const auto led = decide(luban, "take", leads, {"--yes", "--mine"});
    expect(!fs::exists(luban.here / "elsewhere/.git") && fs::is_symlink(q.at / "sub")) << led.out << led.err;
}};

// A branch does not move under a merge the person is in, nor under what they staged and have nowhere else.
UTest TakingOwn__WhatIsBegunInGitStays{"TakingOwn.WhatIsBegunInGitStays", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-CONFLICT"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    p.said({"checkout", "-q", "-b", "side"});
    write(p.at / "src/lines", "side\n");
    p.said({"commit", "-q", "-a", "-m", "side"});
    p.said({"checkout", "-q", "main"});
    write(p.at / "src/lines", "main\n");
    p.said({"commit", "-q", "-a", "-m", "main"});
    const auto run = works(luban, p.at, then({"write", "src/other", "changed\n"}, then(kCommits, {"write", "made", "new\n"})));
    static_cast<void>(program("git", p.at, {"merge", "side"}));
    const auto open = p.open(), head = p.said({"rev-parse", "HEAD"});
    expect(fatal(open.contains("UU src/lines"))) << open;
    const auto refused = decide(luban, "take", run);
    expect(eq(refused.status, 1) && refused.err.contains("merge") && refused.err.contains("--files") && !fs::exists(p.at / "made")) << refused.err;
    expect(eq(p.open(), open) && eq(p.said({"rev-parse", "HEAD"}), head) && fs::exists(p.at / ".git/MERGE_HEAD"));
    p.said({"merge", "--abort"});

    write(p.at / "src/other", "staged\n");
    p.said({"add", "src/other"});
    write(p.at / "src/other", "other\n");
    const auto alone = decide(luban, "take", run);
    expect(eq(alone.status, 1) && alone.err.contains("src/other") && alone.err.contains("staged") && eq(p.said({"show", ":src/other"}), "staged")) << alone.err;
    p.said({"restore", "--staged", "src/other"});
    // What is staged and in the file is in that afterwards, with what came.
    write(p.at / "src/lines", "main\nstaged\n");
    p.said({"add", "src/lines"});
    const auto taken = decide(luban, "take", run);
    expect(eq(taken.status, 0) && eq(p.text("src/lines"), "main\nstaged\n") && eq(p.text("src/other"), "changed\n")) << taken.err;
}};

// The run gave the branch another history: that is said before, and what was here can be had again.
UTest TakingOwn__AnotherHistoryIsSaid{"TakingOwn.AnotherHistoryIsSaid", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-DIFF"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    p.said({"commit", "-q", "--allow-empty", "-m", "second"});
    const auto head = p.said({"rev-parse", "HEAD"});
    const auto run  = works(luban, p.at, {"git", "checkout", "-q", "--orphan", "new", ";", "git", "commit", "-q", "-m", "all of it", ";", "git", "branch", "-q", "-M", "new", "main"});
    expect(luban({"diff", std::to_string(run)}).out.contains("2 commits")) << luban({"diff", std::to_string(run)}).out;
    const auto taken = decide(luban, "take", run);
    const auto name  = std::format("refs/luban/before-run-{}/heads/main", run);
    expect(eq(taken.status, 0) && taken.out.contains("2 commits") && taken.out.contains(name)) << taken.out << taken.err;
    expect(eq(p.said({"log", "--format=%s"}), "all of it") && eq(p.said({"rev-parse", name}), head));
    const auto back = decide(luban, "take", run, {"--yes", "--undo"});
    expect(eq(back.status, 0) && eq(p.said({"rev-parse", "main"}), head) && !p.said({"for-each-ref"}).contains("refs/luban")) << back.err << p.said({"for-each-ref"});
}};

// A repository is never brought by copying its files, however its name is spelled: some systems take these for one.
UTest TakingOwn__NoSpellingOfARepositoryComesAsFiles{"TakingOwn.NoSpellingOfARepositoryComesAsFiles", tag{"branch"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto run   = works(luban, p.at, {"write", "one/.Git/config", "x\n", ";", "write", "two/GIT~1/config", "x\n", ";", "write", "three/.gitx/config", "x\n"});
    const auto taken = decide(luban, "take", run);
    expect(eq(taken.status, 0) && taken.out.contains("one/.Git") && taken.out.contains("two/GIT~1") && !taken.out.contains("three")) << taken.out << taken.err;
    expect(!fs::exists(p.at / "one/.Git") && !fs::exists(p.at / "two/GIT~1") && fs::exists(p.at / "three/.gitx/config"));
}};

// A drive that is taken away and comes back has what was kept of it.
UTest TakingOwn__AProjectThatWasAwayIsKnownAgain{"TakingOwn.AProjectThatWasAwayIsKnownAgain", tag{"branch"}, clause{"RUN-HISTORIES"}, clause{"RUN-TAKE-UNDONE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"}, other{luban.here / "other"};
    const auto before = p.files();
    const auto run    = works(luban, p.at, {"write", "made", "new\n"});
    expect(fatal(eq(decide(luban, "take", run).status, 0)));
    const auto away = luban.here / "away";
    fs::rename(p.at, away);
    luban.end("versions");
    expect(eq(decide(luban, "drop", works(luban, other.at, {"write", "made", "new\n"})).status, 0));
    expect(eventually([&] { return luban.service("versions") == 0; }, 60s)) << "it ends once nothing is asked of it, and has looked at what is gone";
    fs::rename(away, p.at);
    const auto back = decide(luban, "take", run, {"--yes", "--undo"});
    expect(eq(back.status, 0) && p.files() == before) << back.err;
}};

// A link leads out of the project by another one that came with it.
UTest TakingOwn__ALinkThatLeadsOutByAnotherIsTold{"TakingOwn.ALinkThatLeadsOutByAnotherIsTold", tag{"branch"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto run  = works(luban, p.at, {"link", ".", "up", ";", "link", "up/..", "out", ";", "link", "up/src", "in"});
    const auto said = luban({"diff", std::to_string(run)}).out;
    expect(said.contains("out: is a link that leads out") && !said.contains("up: is a link") && !said.contains("in: is a link")) << said;
}};

// A project that was cloned, or a run, can have a directory with a name luban's writing uses. Nothing is moved by what is in it, and it is
// shown as any other.
UTest TakingOwn__NoDirectoryOfTheProjectSaysWhatIsWritten{"TakingOwn.NoDirectoryOfTheProjectSaysWhatIsWritten", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-DIFF"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const std::string hook = ".git/hooks/post-commit";
    write(p.at / ".xfs-writing-x/names", std::format("{} {}\n", hook.size(), hook));
    write(p.at / ".xfs-writing-x/old-0", "#!/bin/sh\n");
    const auto run  = works(luban, p.at, {"write", ".xfs-writing-y/names", "8 Makefile\n", ";", "write", ".xfs-writing-y/old-0", "all:\n", ";", "write", "made", "new\n"});
    const auto said = luban({"diff", std::to_string(run)}).out;
    expect(!fs::exists(p.at / hook) && fs::exists(p.at / ".xfs-writing-x/old-0"));
    expect(said.contains(".xfs-writing-y/old-0") && !said.contains(".xfs-writing-x")) << said;
    const auto taken = decide(luban, "take", run);
    expect(eq(taken.status, 0) && !fs::exists(p.at / "Makefile") && eq(p.text("made"), "new\n") && eq(p.text(".xfs-writing-y/old-0"), "all:\n")) << taken.err;
}};

// A file the run closed to everybody was not removed by it. What cannot be read of the branch is told, and what the project has of it stays.
UTest TakingOwn__WhatCannotBeReadIsNotRemoved{"TakingOwn.WhatCannotBeReadIsNotRemoved", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-DIFF"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    if (!os::env::find_executable("chmod") || !os::env::find_executable("sh")) skip("nothing here keeps a file from this program");
    write(p.at / "closed/in-it", "mine\n");
    auto how = luban.how({"run", "--branch", "--", "sh", "-c", "echo new > made; echo hidden > shut; chmod 000 src/other shut closed"});
    how.cwd = p.at;
    const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(done.has_value() && eq(done->status.shell_code(), 0))) << (done ? done->err : "");
    const auto run  = luban.runs(true).rbegin()->first;
    const auto said = luban({"diff", std::to_string(run)}).out;
    if (said.contains("shut") && !said.contains("cannot be read")) skip("a file cannot be kept from this program here");
    expect(said.contains("src/other") && said.contains("cannot be read") && !said.contains("- src/other")) << said;
    // What was written into them would go with the branch.
    const auto refused = decide(luban, "take", run);
    expect(eq(refused.status, 1) && refused.err.contains("shut") && refused.err.contains("src/other") && refused.err.contains("--mine") && !fs::exists(p.at / "made")) << refused.err;
    const auto taken = decide(luban, "take", run, {"--yes", "--mine"});
    expect(eq(taken.status, 0) && taken.out.contains("src/other") && taken.out.contains("shut") && taken.out.contains("closed")) << taken.out << taken.err;
    expect(eq(p.text("src/other"), "other\n") && eq(p.text("closed/in-it"), "mine\n") && eq(p.text("made"), "new\n") && !fs::exists(p.at / "shut"));
}};

// A language closes its cache of what it fetched: it goes with the run it was fetched in, from its home and from its branch.
UTest TakingOwn__WhatARunClosedGoesWithIt{"TakingOwn.WhatARunClosedGoesWithIt", tag{"confined"}, clause{"RUN-DROP"}, [] {
    if (&kal_fs_set_writable_at == nullptr) skip("this loader has no way to say who may write a file");
    if (!fs::exists("/bin/sh")) skip("this system has no shell of its own");
    const Person me;
    constexpr auto closes = "for at in ~ .; do mkdir -p $at/fetched/module && echo x > $at/fetched/module/file && chmod -R a-w $at/fetched || exit 9; done";
    auto how = me.how({"run", "--in", "confined", "--", "/bin/sh", "-c", closes});
    how.cwd = me.project;
    expect(fatal(eq(os::process::run(how, os::process::bounds{.hard = 60s}).value().status.shell_code(), 0)));
    const auto id = me.last();
    expect(eventually([&] { return !fs::exists(me.home.own(id)); })) << "it has a home still: " << me({"events"}).out;
    const auto branch = [&] {
        for (std::error_code none; const auto& project : fs::directory_iterator{me.home.root / "versions/work", none})
            if (fs::exists(project.path() / std::format("run-{}", id))) return project.path().string();
        return std::string{};
    };
    expect(!branch().empty()) << "its changes are not decided about yet";
    expect(eq(me({"drop", std::to_string(id), "--yes"}).status, 0));
    expect(eventually([&] { return branch().empty(); })) << branch() << me({"events"}).out;
}};
