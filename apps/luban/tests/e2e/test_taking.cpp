// What a run changed comes into the project so that nothing of the person's is lost by it: a side decides what both changed and
// nothing else, what was in no commit is there or is told of, and what was taken goes back.
import std;
import luban.test;
import luban.test.project;
import mcpplibs.mtest;
import mcpplibs.os.env;
import mcpplibs.os.process;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using os::process::stdio;
using Words = std::vector<std::string>;

const std::string kRun = "RUN\ntwo\nthree\nfour\nfive\nsix\nOF THE RUN\n", kMine = "MINE\ntwo\nthree\nFOUR\nfive\nsix\nseven\n";

// A taking that is ended somewhere in it, by its own end or that of a service it asks.
void ended_in_it(const Luban& luban, RunId run, int by, std::chrono::milliseconds after) {
    auto how = luban.how({"take", std::to_string(run), "--yes"});
    how.in = how.out = how.err = stdio::null;
    auto takes = os::process::process::spawn(how);
    expect(fatal(takes.has_value()));
    std::this_thread::sleep_for(after);
    if (by == 0) takes->kill();
    else if (const auto name = by == 1 ? "versions" : "runs"; luban.service(name) != 0) luban.end(name);    // the first may be done already
    static_cast<void>(takes->wait());
}

}  // namespace

UTest Taking__ASideDecidesWhatBothChangedAndNothingElse{"Taking.ASideDecidesWhatBothChangedAndNothingElse", tag{"branch"}, clause{"RUN-CONFLICT"}, [] {
    const Luban luban;
    for (const auto& [side, first] : {std::pair{"--mine", "MINE"}, std::pair{"--theirs", "RUN"}}) {
        const Project p{luban.here / side};
        write(p.at / "gone/one", "1\n");
        p.said({"add", "gone"});
        p.said({"commit", "-q", "-m", "second"});
        const auto run = works(luban, p.at, {"write", "src/lines", kRun, ";", "remove", "gone", ";", "write", "made", "new\n"});
        write(p.at / "src/lines", kMine);
        write(p.at / "gone/two", "the run never saw it\n");
        const auto refused = decide(luban, "take", run);
        expect(eq(refused.status, 1) && refused.err.contains("src/lines")) << refused.err;
        const auto taken = decide(luban, "take", run, {"--yes", side});
        expect(eq(taken.status, 0)) << taken.err;
        expect(eq(p.text("src/lines"), std::format("{}\ntwo\nthree\nFOUR\nfive\nsix\nOF THE RUN\n", first))) << side;
        expect(eq(p.text("gone/two"), "the run never saw it\n") && eq(p.text("made"), "new\n")) << side;
        expect(eq(fs::exists(p.at / "gone/one"), false)) << side;
    }
}};

// Several are taken one after another, each by itself: one that does not join stays, and the others are taken. They go back in the other order.
UTest Taking__SeveralAreTakenEachByItself{"Taking.SeveralAreTakenEachByItself", tag{"branch"}, clause{"RUN-SEVERAL"}, [] {
    const Luban   luban;
    const Project p{luban.here / "app"};
    const auto one = works(luban, p.at, {"write", "one", "1\n"}), clash = works(luban, p.at, {"write", "src/lines", kRun}), two = works(luban, p.at, {"write", "two", "2\n"});
    write(p.at / "src/lines", kMine);
    const auto does = [&](Words words) {
        auto how = luban.how(words);
        how.cwd = p.at;
        const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        return Said{done->status.shell_code(), done->out, done->err};
    };
    const auto named = [](RunId id) { return std::to_string(id); };
    const auto waiting = std::format("{}\n{}\n{}\n", named(one), named(clash), named(two));
    expect(eq(luban({"ps", "--undecided", "--ids"}).out, waiting));
    // Nobody is there to ask: nothing of it is done.
    const auto asked = does({"take", named(one), named(two)});
    expect(ne(asked.status, 0) && asked.err.contains("--yes") && asked.err.contains(std::format("run {}:", one)) && asked.err.contains(std::format("run {}:", two)) && !fs::exists(p.at / "one")) << asked.out << asked.err;
    const auto taken = does({"take", "--yes", "--json", named(one), named(clash), named(two)});
    const auto told  = Json::parse(taken.out, nullptr, false);
    expect(fatal(told.is_object())) << taken.out << taken.err;
    expect(eq(taken.status, 1) && eq(told["done"].size(), 2uz) && eq(told["done"][0]["files"], 1) && eq(told["failed"][0]["run"], clash) && told["why"].dump().contains("src/lines")) << taken.out << taken.err;
    expect(eq(p.text("one"), "1\n") && eq(p.text("two"), "2\n") && eq(p.text("src/lines"), kMine));
    const auto back = does({"take", "--undo", "--yes", named(one), named(two)});
    expect(eq(back.status, 0) && !fs::exists(p.at / "one") && !fs::exists(p.at / "two") && back.out.find(std::format("run {}", two)) < back.out.find(std::format("run {}", one))) << back.out << back.err;
    const auto gone = does({"drop", "--yes", named(one), named(clash), named(two)});
    expect(eq(gone.status, 0) && luban({"ps", "--undecided", "--ids"}).out.empty()) << gone.out << gone.err;
}};

// Files, commits, branches and tags, and what was in no commit; and the run's changes wait for a word again.
UTest Taking__WhatWasTakenGoesBack{"Taking.WhatWasTakenGoesBack", tag{"branch"}, clause{"RUN-TAKE-UNDONE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    write(p.at / "src/other", "not committed\n");
    write(p.at / "staged", "staged\n");
    p.said({"add", "staged"});
    const Words all {"write", "src/lines", "changed\n", ";", "write", "made", "new\n", ";", "git", "add", "src", "made", ";", "git", "commit", "-q", "-m", "the run's", ";",
                     "git", "branch", "one-more", ";", "git", "tag", "v1", ";", "remove", "notes", ";", "write", "deep/loose", "l\n"};
    const auto run    = works(luban, p.at, all);
    const auto before = p.files();
    const auto names  = p.said({"for-each-ref"}), open = p.open();
    const auto taken  = decide(luban, "take", run);
    expect(fatal(eq(taken.status, 0))) << taken.err;
    expect(taken.out.contains(std::format("luban take --undo {}", run)) && eq(p.said({"log", "-1", "--format=%s"}), "the run's")) << taken.out;
    expect(luban({"show", std::to_string(run)}).out.contains("--undo"));

    // Without a terminal nobody can agree to that either.
    expect(eq(luban({"take", "--undo", std::to_string(run)}).status, 1));
    write(p.at / "after", "written after it\n");
    const auto back = decide(luban, "take", run, {"--yes", "--undo"});
    expect(fatal(eq(back.status, 0))) << back.err;
    expect(eq(p.text("after"), "written after it\n"));
    fs::remove(p.at / "after");
    expect(p.files() == before) << differs(before, p.files());
    expect(eq(p.said({"for-each-ref"}), names) && eq(p.open(), open) && p.whole()) << p.open();
    expect(eq(outcome(luban, run), "undecided"));
    // Once more all of it, and what the run has is there to be looked at.
    expect(luban({"diff", std::to_string(run)}).out.contains("the run's"));
    const auto again = decide(luban, "take", run);
    expect(eq(again.status, 0) && eq(p.text("src/lines"), "changed\n") && eq(p.said({"rev-parse", "one-more", "v1"}), p.said({"rev-parse", "HEAD", "HEAD"}))) << again.err;
    expect(eq(decide(luban, "take", run, {"--yes", "--undo"}).status, 0) && p.files() == before) << differs(before, p.files());
    expect(eq(decide(luban, "drop", run).status, 0) && p.files() == before);
    const auto none = decide(luban, "take", run, {"--yes", "--undo"});
    expect(eq(none.status, 1) && none.err.contains("dropped")) << none.err;
}};

// What came after it is nobody's to undo.
UTest Taking__WhatCameAfterItStays{"Taking.WhatCameAfterItStays", tag{"branch"}, clause{"RUN-TAKE-UNDONE"}, clause{"RUN-CONFLICT"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto run = works(luban, p.at, {"write", "src/lines", kRun, ";", "write", "made", "new\n", ";", "write", "more", "more\n"});
    expect(fatal(eq(decide(luban, "take", run).status, 0)));
    write(p.at / "src/lines", "after\ntwo\nthree\nfour\nFIVE\nsix\nOF THE RUN\n");
    write(p.at / "made", "new\nand more\n");
    const auto before = p.files();
    const auto refused = decide(luban, "take", run, {"--yes", "--undo"});
    expect(eq(refused.status, 1) && refused.err.contains("src/lines") && refused.err.contains("made") && refused.err.contains("--mine") && p.files() == before) << refused.err;
    expect(eq(outcome(luban, run), "taken"));
    expect(eq(decide(luban, "take", run, {"--yes", "--undo", "--mine"}).status, 0));
    expect(eq(p.text("src/lines"), "after\ntwo\nthree\nfour\nFIVE\nsix\nseven\n") && eq(p.text("made"), "new\nand more\n") && !fs::exists(p.at / "more")) << p.text("src/lines");

    // Commits that others are on by now stay, and the files go back without them.
    const Project q{luban.here / "other"};
    const auto commits = works(luban, q.at, {"write", "src/other", "of the run\n", ";", "git", "commit", "-q", "-m", "the run's", "src/other", ";", "write", "made", "new\n"});
    expect(fatal(eq(decide(luban, "take", commits).status, 0)));
    write(q.at / "own", "own\n");
    q.said({"add", "own"});
    q.said({"commit", "-q", "-m", "after it"});
    const auto on_it = decide(luban, "take", commits, {"--yes", "--undo"});
    expect(eq(on_it.status, 1) && on_it.err.contains("main") && on_it.err.contains("--files") && eq(q.text("src/other"), "of the run\n") && fs::exists(q.at / "made")) << on_it.err;
    const auto files = decide(luban, "take", commits, {"--yes", "--undo", "--files"});
    expect(eq(files.status, 0) && eq(q.text("src/other"), "other\n") && !fs::exists(q.at / "made") && eq(q.said({"log", "--format=%s"}), "after it\nthe run's\nfirst")) << files.err;
}};

// One that was ended and taken up again goes back whole, with what the person wrote between the two.
UTest Taking__AnEndedOneGoesBackWhole{"Taking.AnEndedOneGoesBackWhole", tag{"branch"}, clause{"RUN-TAKE-UNDONE"}, clause{"RUN-VERSIONS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    std::mt19937 random {20261225};
    for (int round = 0; round < 9; ++round) {
        Words steps {"add", "src/lines", "of the run\n", ";", "git", "commit", "-q", "-a", "-m", "the run's"};
        for (int i = 0; i < 12; ++i) steps.append_range(Words{";", "write", std::format("deep/{}", i), "new\n"});
        const auto run    = works(luban, p.at, steps);
        const auto before = p.files();
        ended_in_it(luban, run, round % 3, std::chrono::milliseconds{random() % 160});
        write(p.at / "between", "written between\n");
        const auto left = outcome(luban, run);
        Said again;
        if (left == "undecided") {
            again = decide(luban, "take", run);
            // What was ended is finished by itself as well, and may be before this asks.
            expect(again.status == 0 || outcome(luban, run) == "taken") << round << ": " << again.err;
        }
        expect(eq(p.said({"log", "-1", "--format=%s"}), "the run's")) << round << ": it was " << left << "; " << again.out << again.err << luban.how_it_stands();
        expect(fs::exists(p.at / "deep/11")) << round << ": it was " << left << "; " << again.out << again.err << luban.how_it_stands();
        const auto back = decide(luban, "take", run, {"--yes", "--undo"});
        expect(eq(back.status, 0)) << round << ": " << back.err;
        expect(eq(p.text("between"), "written between\n")) << round;
        fs::remove(p.at / "between");
        expect(p.files() == before) << round << "\n" << differs(before, p.files());
        expect(eq(p.said({"log", "-1", "--format=%s"}), "first") && eq(decide(luban, "drop", run).status, 0)) << round;
    }
}};

// Whoever writes it may end when all is written and before anybody was told: asked again it says the same, and nobody takes what is
// written already for what was there before.
UTest Taking__WhatIsWrittenIsSaidAgain{"Taking.WhatIsWrittenIsSaidAgain", tag{"branch"}, clause{"RUN-TAKE-UNDONE"}, clause{"RUN-VERSIONS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto run    = works(luban, p.at, {"write", "src/lines", kRun, ";", "write", "made", "new\n"});
    const auto before = p.files();
    {
        auto outside = luban::Outside::manager(luban::Home{luban.home.root});
        expect(fatal(outside.has_value()));
        const auto met = outside->ask("meet", {{"run", run}});
        expect(fatal(met.has_value()));
        Json what {{"run", run}, {"ours", met->at("ours")}, {"theirs", met->at("theirs")}};
        const auto one = outside->ask("merge", what);
        expect(fatal(one.has_value()));
        what["merged"] = one->at("merged");
        const auto first = outside->ask("write", what);
        expect(fatal(first.has_value()));
        const auto written = p.files();
        expect(written != before);
        luban.end("versions");
        const auto second = outside->ask("write", what);
        expect(second && *second == *first) << (second ? second->dump() : second.error().front().what);
        expect(p.files() == written) << differs(written, p.files());
    }
    expect(eq(decide(luban, "take", run).status, 0));
    const auto back = decide(luban, "take", run, {"--yes", "--undo"});
    expect(eq(back.status, 0)) << back.err;
    expect(p.files() == before) << differs(before, p.files());
}};

// Of a repository the run made the second one finds what the first has made of it.
UTest Taking__AnEndedOneFinishesARepository{"Taking.AnEndedOneFinishesARepository", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-VERSIONS"}, [] {
    const Luban luban;
    std::mt19937 random {20261226};
    for (int round = 0; round < 6; ++round) {
        const auto at = luban.here / std::format("new-{}", round);
        write(at / "file", "mine\n");
        const auto run = works(luban, at, {"write", "made", "new\n", ";", "git", "init", "-q", ";", "git", "add", ".", ";", "git", "commit", "-q", "-m", "the run's"});
        ended_in_it(luban, run, round % 3, std::chrono::milliseconds{random() % 160});
        if (outcome(luban, run) == "undecided") {
            const auto again = decide(luban, "take", run);
            expect(eq(again.status, 0)) << round << ": " << again.err;
        }
        expect(eq(git(at, {"log", "--format=%s"}), "the run's") && eq(git(at, {"status", "--short"}), "") && fs::exists(at / "made")) << round;
    }
}};

// It can be had for a while, and what it takes to have it goes after that.
UTest Taking__ItCanBeHadForAWhile{"Taking.ItCanBeHadForAWhile", tag{"branch"}, clause{"RUN-TAKE-UNDONE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto run = works(luban, p.at, {"write", "made", "new\n"});
    expect(fatal(eq(decide(luban, "take", run).status, 0)));
    const auto record = [&] { return Json::parse(read(luban.home.record(run)), nullptr, false); };
    auto then = record();
    expect(fatal(then.contains("undo")));
    luban.end_services();
    then["undo"]["until"] = 1;
    write(luban.home.record(run), then.dump());
    const auto late = decide(luban, "take", run, {"--yes", "--undo"});
    expect(eq(late.status, 1) && late.err.contains("taken") && eq(p.text("made"), "new\n")) << late.err;
    expect(eventually([&] { return !record().contains("undo"); })) << record().dump(1);
}};

// What a run puts away with `git stash` is not lost with the run.
UTest Taking__WhatWasStashedComes{"Taking.WhatWasStashedComes", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-TAKE-UNDONE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    write(p.at / "src/other", "worked on for a day\n");
    p.said({"stash", "-q"});    // one that was there before
    write(p.at / "src/lines", "worked on since\n");
    const auto before = p.files();
    const auto kept   = p.said({"stash", "list"});
    const auto run = works(luban, p.at, {"git", "stash", "-q", "-u", ";", "write", "src/other", "put away\n", ";", "git", "stash", "push", "-q", "-m", "the second", ";", "write", "made", "new\n"});
    const auto taken = decide(luban, "take", run);
    expect(eq(taken.status, 0) && taken.out.contains("stash")) << taken.out << taken.err;
    const auto stashes = lines(p.said({"stash", "list"}));
    expect(eq(stashes.size(), 3uz) && stashes.front().contains("the second")) << p.said({"stash", "list"});
    expect(eq(p.said({"show", "stash@{1}:src/lines"}), "worked on since") && eq(p.said({"show", "stash@{1}^3:notes"}), "mine, and in no commit"));
    expect(eq(p.said({"show", "stash@{0}:src/other"}), "put away") && p.said({"for-each-ref", "refs/luban"}).empty() && p.whole());
    expect(eq(decide(luban, "take", run, {"--yes", "--undo"}).status, 0));
    expect(eq(p.said({"stash", "list"}), kept) && eq(p.text("src/lines"), "worked on since\n") && eq(p.text("notes"), "mine, and in no commit\n"));
    expect(p.files() == before) << differs(before, p.files());
}};

// What was in no commit here and is in one of the run's, or is as it was committed again.
UTest Taking__WhatWasInNoCommitIsToldOf{"Taking.WhatWasInNoCommitIsToldOf", tag{"branch"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    write(p.at / "src/lines", "one\ntwo\nthree\nfour\nfive\nsix\nmine, not committed\n");
    write(p.at / "src/other", "mine too\n");
    const auto run = works(luban, p.at, {"write", "src/lines", "RUN\ntwo\nthree\nfour\nfive\nsix\nmine, not committed\n", ";", "git", "commit", "-q", "-m", "the run's", "src/lines", ";",
                                         "git", "checkout", "-q", "--", "src/other", ";", "remove", "notes"});
    const auto taken = decide(luban, "take", run);
    expect(eq(taken.status, 0)) << taken.err;
    expect(taken.out.contains("src/lines: what was not committed here is in the run's commits")) << taken.out;
    expect(taken.out.contains("src/other: what was not committed here was taken back by the run")) << taken.out;
    expect(taken.out.contains("notes: is in no commit, and the run removed it")) << taken.out;
    expect(eq(decide(luban, "take", run, {"--yes", "--undo"}).status, 0) && eq(p.text("src/other"), "mine too\n") && eq(p.text("notes"), "mine, and in no commit\n"));

    // Nothing is told where there is nothing of it.
    const Project q{luban.here / "clean"};
    const auto other = works(luban, q.at, {"write", "src/lines", "changed\n", ";", "git", "commit", "-q", "-a", "-m", "the run's"});
    const auto plain = decide(luban, "take", other);
    expect(eq(plain.status, 0) && !plain.out.contains("not committed") && !plain.out.contains("no commit")) << plain.out;
}};

UTest Taking__AnotherBranchIsCheckedOutHere{"Taking.AnotherBranchIsCheckedOutHere", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-CONFLICT"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const Words both {"write", "src/other", "of the run\n", ";", "git", "commit", "-q", "-m", "the run's", "src/other", ";", "write", "loose", "l\n"};
    const auto run = works(luban, p.at, both);
    p.said({"checkout", "-q", "-b", "feature"});
    const auto before  = p.files();
    const auto refused = decide(luban, "take", run);
    expect(eq(refused.status, 1) && refused.err.contains("feature") && refused.err.contains("git switch main") && refused.err.contains("--files")) << refused.err;
    expect(p.files() == before && eq(p.said({"rev-parse", "main"}), p.said({"rev-parse", "feature"}))) << differs(before, p.files());
    const auto files = decide(luban, "take", run, {"--yes", "--files"});
    expect(eq(files.status, 0) && eq(p.text("src/other"), "of the run\n") && eq(p.said({"log", "-1", "--format=%s"}), "first") && files.out.contains("feature")) << files.out << files.err;

    // Another repository at the same name is not the project.
    const auto more = works(luban, p.at, both);
    fs::remove_all(p.at / ".git");
    git(p.at, {"init", "-q"});
    git(p.at, {"add", "src"});
    git(p.at, {"commit", "-q", "-m", "another first"});
    const auto other = decide(luban, "take", more);
    expect(eq(other.status, 1) && other.err.contains("another repository") && eq(p.said({"log", "--format=%s"}), "another first")) << other.err;
}};

// A link is told of as one, and where it leads.
UTest Taking__ALinkIsToldOfAsOne{"Taking.ALinkIsToldOfAsOne", tag{"branch"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto outside = (luban.here / "elsewhere").string();
    fs::create_directories(outside);
    const auto run = works(luban, p.at, {"link", outside, "out", ";", "link", "src", "within"});
    const auto said = luban({"diff", std::to_string(run)}).out;
    expect(said.contains(std::format("out -> {}", outside)) && said.contains("within -> src") && !said.contains("+" + outside)) << said;
    expect(said.contains("out: is a link that leads out of the project") && !said.contains("within: is a link")) << said;
    const auto taken = decide(luban, "take", run);
    expect(eq(taken.status, 0) && taken.out.contains("out: is a link that leads out of the project") && eq(fs::read_symlink(p.at / "within").string(), "src")) << taken.out << taken.err;
}};

UTest Taking__AFileThatMayNotBeReadHoldsUpNoRun{"Taking.AFileThatMayNotBeReadHoldsUpNoRun", tag{"branch"}, clause{"RUN-BRANCH"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    write(p.at / "closed", "of somebody else\n");
    // The permission of a file is nothing openkal speaks of: a program of the system's changes it.
    if (!os::env::find_executable("chmod")) skip("nothing here keeps a file from this program");
    const auto permit = [&](const char* mode) { static_cast<void>(program("chmod", p.at, {mode, "closed"})); };
    permit("000");
    if (std::ifstream{p.at / "closed"}.good()) skip("a file cannot be kept from this program here");
    const auto run   = works(luban, p.at, {"write", "made", "new\n"});
    const auto taken = decide(luban, "take", run);
    expect(eq(taken.status, 0) && eq(p.text("made"), "new\n") && fs::exists(p.at / "closed")) << taken.err;
    permit("600");
    expect(eq(p.text("closed"), "of somebody else\n"));
}};

// Who may use a file stays when the run's has taken its place, and when its own is back.
UTest Taking__WhoMayUseAFileStays{"Taking.WhoMayUseAFileStays", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-TAKE-UNDONE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    // Windows says it by a list of its own, which the `chmod` of the shell git comes with leaves as it is.
    const bool by_list = os::env::find_executable("icacls").has_value();
    if (!by_list && (!os::env::find_executable("chmod") || !os::env::find_executable("ls"))) skip("nothing here says who may use a file");
    // KAL_FS_PROP_RENAME_KEEP_ACCESS.
    if ((volume_says(p.at) >> 21 & 1) == 0) skip("this loader, or this volume, does not carry over who may use a file");
    write(p.at / "secret", "mine\n");
    p.said({"add", "secret"});
    p.said({"commit", "-q", "-m", "secret"});
    const auto may = [&] { return by_list ? program("icacls", p.at, {"secret"}).out : program("ls", p.at, {"-l", "secret"}).out.substr(0, 10); };
    // Something no file has by itself: everybody may read it (S-1-1-0), and here the group may not.
    const auto before = may();
    const auto said   = by_list ? program("icacls", p.at, {"secret", "/grant", "*S-1-1-0:(R)"}) : program("chmod", p.at, {"604", "secret"});
    const auto given  = may();
    expect(fatal(given != before && !given.empty())) << said.out << said.err << given;
    const auto run   = works(luban, p.at, {"write", "secret", "of the run\n"});
    const auto taken = decide(luban, "take", run);
    expect(eq(taken.status, 0) && eq(p.text("secret"), "of the run\n") && eq(may(), given)) << taken.err << may();
    const auto back = decide(luban, "take", run, {"--yes", "--undo"});
    expect(eq(back.status, 0) && eq(p.text("secret"), "mine\n") && eq(may(), given)) << back.err << may();
}};

// The run left its commits on no branch, and the person has gone on: they have a name of luban's.
UTest Taking__CommitsOnNoBranchAreNotLost{"Taking.CommitsOnNoBranchAreNotLost", tag{"branch"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto run = works(luban, p.at, {"git", "checkout", "-q", "--detach", ";", "write", "made", "new\n", ";", "git", "add", "made", ";", "git", "commit", "-q", "-m", "on none"});
    p.said({"commit", "-q", "--allow-empty", "-m", "the person's"});
    const auto taken = decide(luban, "take", run);
    const auto name  = std::format("refs/luban/run-{}/HEAD", run);
    expect(eq(taken.status, 0) && taken.out.contains("git merge " + name)) << taken.out << taken.err;
    expect(eq(p.said({"log", "-1", "--format=%s", name}), "on none") && eq(p.said({"log", "-1", "--format=%s"}), "the person's"));
}};

// A project that had no commit has none again, and a file of the run's own branch goes with that.
UTest Taking__AFirstCommitGoesBack{"Taking.AFirstCommitGoesBack", tag{"branch"}, clause{"RUN-TAKE-UNDONE"}, [] {
    const Luban luban;
    const auto at = luban.here / "new";
    fs::create_directories(at);
    git(at, {"init", "-q"});
    write(at / "mine", "mine\n");
    const auto first = git(at, {"symbolic-ref", "HEAD"});
    const auto run   = works(luban, at, {"git", "add", "mine", ";", "git", "commit", "-q", "-m", "the first", ";", "git", "checkout", "-q", "-b", "other", ";", "write", "made", "new\n"});
    expect(fatal(eq(decide(luban, "take", run).status, 0)));
    expect(eq(git(at, {"log", "--format=%s"}), "the first") && eq(git(at, {"symbolic-ref", "HEAD"}), "refs/heads/other"));
    const auto back = decide(luban, "take", run, {"--yes", "--undo"});
    expect(eq(back.status, 0)) << back.err;
    expect(eq(git(at, {"for-each-ref"}), ""));
    expect(eq(git(at, {"symbolic-ref", "HEAD"}), first));
    expect(eq(git(at, {"status", "--short"}), "?? mine") && !fs::exists(at / "made"));
}};

// What was kept of a project that is gone goes, once nothing of a run's waits there.
UTest Taking__NothingIsKeptOfAProjectThatIsGone{"Taking.NothingIsKeptOfAProjectThatIsGone", tag{"branch"}, clause{"RUN-HISTORIES"}, [] {
    const Luban luban;
    const Project gone{luban.here / "gone"}, there{luban.here / "there"};
    const std::string much(1 << 20, 'x');
    for (int i = 0; i < 4; ++i) write(gone.at / std::format("large-{}", i), std::format("{}{}", i, much));
    const auto run = works(luban, gone.at, {"write", "made", "new\n"});
    expect(eq(decide(luban, "drop", run).status, 0));
    const auto kept = [&] {
        // Another program works there meanwhile.
        const auto size = [](this auto&& self, const fs::path& at) -> std::uintmax_t {
            std::uintmax_t  all = 0;
            std::error_code gone;
            for (fs::directory_iterator it {at, gone}, end; !gone && it != end; it.increment(gone)) {
                const auto kind = it->symlink_status(gone).type();
                all += kind == fs::file_type::directory ? self(it->path()) : kind == fs::file_type::regular ? size_of(it->path()) : 0;
            }
            return all;
        };
        return size(luban.home.versions());
    };
    expect(ge(kept(), 4uz << 20)) << kept();
    fs::remove_all(gone.at);
    // The next one that has a branch, of whatever project, has the histories looked through.
    luban.end("versions");
    expect(eq(decide(luban, "take", works(luban, there.at, {"write", "made", "new\n"})).status, 0));
    expect(eventually([&] { return kept() < (1uz << 20); }, 60s)) << kept();
}};

// Of several who take the same at the same moment one does, and the others are told so: none finds the half of another's.
UTest Taking__OneOfManyTakes{"Taking.OneOfManyTakes", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-VERSIONS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    for (int round = 0; round < 3; ++round) {
        const auto file = std::format("of-{}", round);
        const auto run  = works(luban, p.at, {"add", "src/lines", file + "\n", ";", "write", file, file});
        std::array<Said, 4> said;
        {
            std::vector<std::jthread> all;
            for (auto& one : said) all.emplace_back([&] { one = decide(luban, "take", run); });
        }
        for (const auto& one : said) expect(eq(one.status, 0) || one.err.contains("another taking of it began") || one.err.contains("were taken") || one.err.contains("not kept")) << one.err;
        expect(eq(std::ranges::count(said, 0, &Said::status) > 0, true) && eq(outcome(luban, run), "taken"));
        const auto text = p.text("src/lines");
        expect(eq(p.text(file), file) && text.ends_with(file + "\n") && text.find(file + "\n") == text.rfind(file + "\n")) << text;
    }
}};

// The branches of a run that was decided about go after that is written down. Whoever sees to it may end on its way: the next one
// goes on, and where what was taken goes back meanwhile, nothing that is missing there was removed by the run.
UTest Taking__WhatWasToGoGoesOrIsWholeAgain{"Taking.WhatWasToGoGoesOrIsWholeAgain", tag{"branch"}, clause{"RUN-TAKE-UNDONE"}, clause{"RUN-VERSIONS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto before = p.files();
    const auto branch_of = [&](RunId run) {
        for (const auto& one : fs::recursive_directory_iterator{luban.home.versions()})
            if (one.is_directory() && one.path().filename() == std::format("run-{}", run) && fs::exists(one.path() / "state")) return one.path();
        return fs::path{};
    };
    // As it is when the program that removes it ends with the half of it gone.
    const auto half_gone = [&](const char* verb, RunId run) {
        luban.end_services();
        const auto at = branch_of(run), apart = luban.here / std::format("apart-{}", run);
        expect(fatal(!at.empty()));
        fs::copy(at, apart, fs::copy_options::recursive);
        expect(fatal(eq(decide(luban, verb, run).status, 0)));
        expect(!fs::exists(at));
        luban.end_services();
        fs::copy(apart, at, fs::copy_options::recursive);
        expect(fatal(fs::remove(at / "files/src/lines")));
        auto record = Json::parse(read(luban.home.record(run)));
        record["going"] = true;
        write(luban.home.record(run), record.dump());
        return at;
    };
    const auto one   = works(luban, p.at, {"write", "made", "new\n"});
    const auto there = half_gone("take", one);
    const auto after = p.files();
    const auto back  = decide(luban, "take", one, {"--yes", "--undo"});
    expect(eq(back.status, 0) && p.files() == before) << back.err << differs(before, p.files());
    const auto said = luban({"diff", std::to_string(one)}).out;
    expect(said.contains("made") && !said.contains("lines") && fs::exists(there)) << said;
    expect(eq(decide(luban, "take", one).status, 0) && p.files() == after) << differs(after, p.files());

    for (const auto* verb : {"take", "drop"}) {
        const auto at = half_gone(verb, works(luban, p.at, {"write", "more", verb}));
        works(luban, p.at, {"write", "another", "new\n"});    // the next one that has a run managed
        expect(eventually([&] { return !fs::exists(at); }, 60s)) << verb << luban.how_it_stands();
    }
}};
