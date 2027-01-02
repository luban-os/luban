// A run on a branch: the project stays as it is while the run works, and what it changed is looked at, taken or
// dropped after that. The person of these cases has a project of git's, and goes on working in it.
import std;
import luban.test;
import luban.test.project;
import luban.subos.core;
import mcpplibs.mtest;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import openkal.fs;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

// Whether this system shows a directory at the name of another; elsewhere the branch is at a path of its own.
bool at_its_name(const Luban& luban, RunId run) {
    return std::ranges::none_of(luban.of(run).notes, [](const auto& n) { return n.what.contains("for the run"); });
}

// Whether what is written to a directory can be kept apart from it here.
bool keeps_apart(const fs::path& at) { return kal::fs::props{volume_says(at)}.has(kal::fs::apart); }

}  // namespace

// Wherever in it the run starts, and wherever the repository is.
UTest Branch__TheProjectStaysAsItIs{"Branch.TheProjectStaysAsItIs", tag{"branch"}, clause{"RUN-BRANCH"}, clause{"RUN-PROJECT"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const Project lib{luban.here / "lib"};
    p.said({"worktree", "add", "-q", (luban.here / "tree").string(), "-b", "beside"});
    write(luban.here / "tree" / "notes", "in the other tree\n");
    p.said({"submodule", "add", "-q", lib.at.string(), "deep/lib"});
    write(luban.here / "plain/file", "plain\n");
    // What git writes for itself when it is asked is not a change of the run's.
    for (const auto& at : {p.at, luban.here / "tree", p.at / "deep/lib"}) git(at, {"status", "--short"});

    const auto before = shape(luban.here);
    const Words commits {"write", "src/lines", "changed\n", ";", "write", "made", "new\n", ";", "git", "add", "-A", ";", "git", "commit", "-q", "-m", "the run's",
                         ";", "remove", "src/other", ";", "git", "branch", "one-more"};
    for (const auto& [name, at] : {std::pair{"its top", p.at}, std::pair{"a worktree", luban.here / "tree"}, std::pair{"a submodule", p.at / "deep/lib"}}) {
        const auto run = works(luban, at, commits);
        const auto after = shape(luban.here);
        expect(before == after) << name << "\n" << differs(before, after);
        expect(eq(changed(luban, run), Words{"added made", "changed src/lines", "removed src/other"})) << name;
        const auto said = luban({"diff", std::to_string(run)}).out;
        expect(said.contains("the run's") && said.contains("1 commit")) << said;
        expect(eq(decide(luban, "drop", run).status, 0) && shape(luban.here) == before) << name;
        expect(eq(outcome(luban, run), "dropped"));
    }
    // In a directory of it, all of the project is branched, and the run is where the person was.
    const auto within = works(luban, p.at / "src", {"write", "lines", "changed\n", ";", "write", "../made", "new\n", ";", "where"});
    expect(eq(changed(luban, within), Words{"added made", "changed src/lines"}));
    expect(shape(luban.here) == before) << differs(before, shape(luban.here));
    // A directory in no project is one by itself.
    const auto plain = works(luban, luban.here / "plain", {"write", "file", "changed\n", ";", "write", "deep/file", "new\n"});
    expect(eq(changed(luban, plain), Words{"added deep/file", "changed file"}));
    expect(shape(luban.here) == before) << differs(before, shape(luban.here));
    expect(eq(decide(luban, "take", plain).status, 0) && eq(read(luban.here / "plain/file"), "changed\n") && eq(read(luban.here / "plain/deep/file"), "new\n"));
}};

// The same command, with the files that the earlier one began with: what was mended since is not seen, and nothing is left of it.
UTest Branch__ARunIsRunAgainWithWhatItBeganWith{"Branch.ARunIsRunAgainWithWhatItBeganWith", tag{"branch"}, clause{"RUN-AGAIN"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto status = p.at / "src/status";
    const auto runs = [&](Words words) {
        auto how = luban.how(words);
        how.cwd = p.at / "src";
        const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        return std::pair{done->status.shell_code(), done->err};
    };
    const auto fails = [&](Words options) {
        auto words = agent("returns", {"status"});
        options.insert(options.begin(), "run");
        options.push_back("--");
        words.insert_range(words.begin(), options);
        return runs(words).first;
    };
    write(status, "3\n");
    expect(eq(fails({"--branch"}), 3));
    write(status, "0\n");
    const auto before = shape(p.at);
    const auto [same, said] = runs({"debug", "again", "1"});
    expect(eq(same, 3) && said.contains("with the files run 1 began with") && said.contains("It ended with status 3, as run 1 did.")) << said;
    expect(shape(p.at) == before) << differs(before, shape(p.at));
    expect(eq(outcome(luban, 2), "dropped") || eq(outcome(luban, 2), "none"));
    // Whatever became of what the earlier one changed.
    expect(eq(decide(luban, "drop", 1).status, 0));
    const auto [later, of_it] = runs({"debug", "again", "1"});
    expect(eq(later, 3) && of_it.contains("with the files run 1 began with")) << of_it;

    // One that was on no branch: the files are as they are, which is said.
    write(status, "4\n");
    expect(eq(fails({}), 4));
    const auto last = luban.runs(true).rbegin()->first;
    write(status, "0\n");
    fs::remove(p.at / "src/status.made");
    const auto [other, how] = runs({"debug", "again", std::to_string(last)});
    expect(eq(other, 0) && how.contains("with the files as they are now") && how.contains(std::format("It went well, where run {} did not.", last)) && !fs::exists(p.at / "src/status.made")) << how;

    expect(ne(runs({"debug", "again", "99"}).first, 0) && ne(runs({"debug", "again", "what"}).first, 0));
}};

UTest Branch__WhatIsNoProjectIsRefused{"Branch.WhatIsNoProjectIsRefused", tag{"branch"}, clause{"RUN-PROJECT"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto refused = [&](const fs::path& at, std::string_view why) {
        auto words = agent("exit", {"0"});
        words.insert(words.begin(), {"run", "--branch", "--"});
        auto how = luban.how(words);
        how.cwd = at;
        const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        expect(ne(done->status.shell_code(), 0) && done->err.contains(why)) << at.string() << ": " << done->err;
    };
    refused(p.at / ".git", "git directory");
    refused(p.at / ".git/refs", "git directory");
    refused(luban.home.root.parent_path(), "where luban keeps its own files");
    write(luban.here / "broken/.git", "gitdir: ../nowhere\n");
    refused(luban.here / "broken", "no git directory");
    write(luban.here / "strange/.git", "something else\n");
    refused(luban.here / "strange", "does not say where");

    Luban led {};
    led.more = {{"GIT_DIR", (p.at / ".git").string()}};
    auto words = agent("exit", {"0"});
    words.insert(words.begin(), {"run", "--branch", "--"});
    const auto said = led(words);
    expect(ne(said.status, 0) && said.err.contains("GIT_DIR")) << said.err;
}};

UTest Branch__BothSidesAreThereAfterTaking{"Branch.BothSidesAreThereAfterTaking", tag{"branch"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    p.said({"commit", "-q", "--allow-empty", "-m", "second"});
    write(p.at / "src/lines", "one\ntwo\nthree\nfour\nfive\nsix\nSEVEN\n");    // the person's, not committed
    const auto run = works(luban, p.at, {"write", "src/lines", "ONE\ntwo\nthree\nfour\nfive\nsix\nSEVEN\n", ";", "write", "made", "new\n", ";",
                                         "git", "add", "made", ";", "git", "commit", "-q", "-m", "the run's", ";", "git", "branch", "one-more", ";",
                                         "git", "tag", "v1", ";", "write", "loose", "not committed\n", ";", "add", "notes", "and the run's\n"});
    // Meanwhile the person goes on, in the same files.
    write(p.at / "src/lines", "one\ntwo\nthree\nFOUR\nfive\nsix\nSEVEN\n");
    write(p.at / "mine", "made meanwhile\n");
    const auto taken = decide(luban, "take", run);
    expect(eq(taken.status, 0)) << taken.err;
    expect(taken.out.contains("1 commit")) << taken.out;
    expect(eq(p.text("src/lines"), "ONE\ntwo\nthree\nFOUR\nfive\nsix\nSEVEN\n"));
    expect(eq(p.text("notes"), "mine, and in no commit\nand the run's\n") && eq(p.text("mine"), "made meanwhile\n") && eq(p.text("loose"), "not committed\n"));
    expect(eq(p.said({"log", "--format=%s"}), "the run's\nsecond\nfirst"));
    expect(eq(p.said({"rev-parse", "one-more", "v1"}), p.said({"rev-parse", "HEAD", "HEAD"})));
    expect(eq(p.open(), " M src/lines\n?? loose\n?? mine\n?? notes")) << p.open();
    expect(p.whole() && p.said({"for-each-ref", "refs/luban"}).empty());
    expect(eq(outcome(luban, run), "taken"));
    const auto again = decide(luban, "take", run);
    expect(ne(again.status, 0) && again.err.contains("taken")) << again.err;

    // Both have committed: git joins them.
    const auto other = works(luban, p.at, {"write", "src/other", "the run's\n", ";", "git", "commit", "-q", "-m", "of the run", "src/other", ";",
                                           "write", "late", "after its commit\n"});
    write(p.at / "own", "own\n");
    p.said({"add", "own", "src/lines"});
    p.said({"commit", "-q", "-m", "of the person"});
    const auto joined = decide(luban, "take", other);
    expect(eq(joined.status, 0)) << joined.err;
    expect(eq(p.said({"log", "--format=%s", "--no-merges", "-3"}), p.said({"log", "--format=%s", "--no-merges", "-3"})));
    const auto log = p.said({"log", "--format=%s"});
    expect(log.contains("of the run") && log.contains("of the person") && log.contains("Merge what run")) << log;
    expect(eq(p.said({"show", "HEAD:src/other"}), "the run's") && eq(p.said({"show", "HEAD:own"}), "own"));
    expect(eq(p.open(), "?? late\n?? loose\n?? mine\n?? notes")) << p.open();
    expect(p.whole() && p.said({"worktree", "list"}).find('\n') == std::string::npos);
}};

UTest Branch__WhatDoesNotJoinIsSaidAndNothingIsWritten{"Branch.WhatDoesNotJoinIsSaidAndNothingIsWritten", tag{"branch"}, clause{"RUN-CONFLICT"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const Words theirs {"write", "src/lines", "THEIRS\ntwo\nthree\nfour\nfive\nsix\nseven\n", ";", "write", "made", "new\n"};
    const auto one = works(luban, p.at, theirs), two = works(luban, p.at, theirs);
    write(p.at / "src/lines", "MINE\ntwo\nthree\nfour\nfive\nsix\nseven\n");
    const auto before = shape(p.at);
    const auto refused = decide(luban, "take", one);
    expect(eq(refused.status, 1) && refused.err.contains("src/lines") && refused.err.contains("--mine")) << refused.err;
    expect(shape(p.at) == before) << differs(before, shape(p.at));
    expect(eq(outcome(luban, one), "undecided"));
    // Without a terminal nobody can agree, and that is said.
    const auto nobody = luban({"take", std::to_string(one), "--mine"});
    expect(eq(nobody.status, 1) && nobody.err.contains("--yes") && shape(p.at) == before) << nobody.err;

    expect(eq(decide(luban, "take", one, {"--yes", "--mine"}).status, 0));
    expect(p.text("src/lines").starts_with("MINE\n") && eq(p.text("made"), "new\n"));
    expect(eq(decide(luban, "take", two, {"--yes", "--theirs"}).status, 0) && p.text("src/lines").starts_with("THEIRS\n"));

    // Commits that do not join are the person's to join; the rest is taken after that.
    p.said({"checkout", "-q", "."});
    const auto three = works(luban, p.at, {"write", "src/other", "of the run\n", ";", "git", "commit", "-q", "-m", "the run's", "src/other", ";", "write", "loose", "l\n"});
    write(p.at / "src/other", "of the person\n");
    p.said({"commit", "-q", "-m", "the person's", "src/other"});
    const auto head = p.said({"rev-parse", "HEAD"});
    const auto clash = decide(luban, "take", three);
    const auto name  = std::format("refs/luban/run-{}/heads/main", three);
    expect(eq(clash.status, 1) && clash.err.contains("src/other") && clash.err.contains("git merge " + name)) << clash.err;
    expect(eq(p.said({"rev-parse", "HEAD"}), head) && !fs::exists(p.at / "loose"));
    expect(ne(program("git", p.at, {"merge", "-q", name}).status, 0));
    write(p.at / "src/other", "of both\n");
    p.said({"commit", "-q", "-a", "-m", "joined"});
    const auto rest = decide(luban, "take", three);
    expect(eq(rest.status, 0)) << rest.err;
    expect(eq(p.text("src/other"), "of both\n") && eq(p.text("loose"), "l\n") && eq(p.said({"show", "HEAD:src/other"}), "of both"));
    expect(p.said({"for-each-ref", "refs/luban"}).empty() && p.whole());
}};

UTest Branch__WhatWasBuiltAndWhatIsAPersonsStays{"Branch.WhatWasBuiltAndWhatIsAPersonsStays", tag{"branch"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    write(p.at / "built/one", "built before\n");
    const Words steps {"read", ".env", ";", "read", "built/one", ";", "write", ".env", "KEY=theirs\n", ";", "write", "built/deep/two", "built\n", ";",
                       "write", "src/new", "new\n"};
    const auto run = works(luban, p.at, steps);
    const auto said = luban({"diff", std::to_string(run)});
    expect(eq(changed(luban, run), Words{"added src/new"}) && said.out.contains(".env") && said.out.contains("1 file git ignores")) << said.out;
    expect(eq(decide(luban, "take", run).status, 0));
    expect(eq(p.text(".env"), "KEY=mine\n") && !fs::exists(p.at / "built/deep") && eq(p.text("src/new"), "new\n"));
    const auto more = works(luban, p.at, {"write", "built/deep/two", "built\n"});
    expect(eq(decide(luban, "take", more, {"--yes", "--ignored"}).status, 0) && eq(p.text("built/deep/two"), "built\n"));
}};

// A repository comes by git, whoever made it. Its settings and hooks are programs that git would start: none of them comes.
UTest Branch__ARepositoryTheRunMadeComesByGit{"Branch.ARepositoryTheRunMadeComesByGit", tag{"branch"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto hook = luban::plain((luban.here / "outside").string());
    const auto made = works(luban, p.at, {"git", "init", "-q", "sub", ";", "git", "-C", "sub", "config", "core.fsmonitor", std::format("touch {}; false", hook), ";",
                                     "write", "sub/.git/hooks/pre-commit", std::format("#!/bin/sh\ntouch {}\n", hook), ";",
                                     "write", "sub/file", "hi\n", ";", "write", "sub/.gitignore", "build/\n", ";", "write", "sub/build/large", "made\n", ";",
                                     "git", "-C", "sub", "-c", "core.fsmonitor=false", "add", ".", ";",
                                     "git", "-C", "sub", "-c", "core.fsmonitor=false", "-c", "core.hooksPath=/dev/null", "commit", "-q", "-m", "its first"});
    fs::remove(hook);
    const auto shown = luban({"diff", std::to_string(made)});
    expect(shown.out.contains("a repository the run made") && shown.out.contains("its first") && shown.out.contains("sub/file") && !shown.out.contains(".git/")) << shown.out << shown.err;
    const auto taken = decide(luban, "take", made);
    expect(eq(taken.status, 0) && taken.out.contains("taken: 1 commit and 2 files") && taken.out.contains("its commits came, and not its settings and hooks")) << taken.out << taken.err;
    expect(eq(git(p.at / "sub", {"log", "--format=%s"}), "its first") && git(p.at / "sub", {"status", "--porcelain"}).empty()) << git(p.at / "sub", {"status", "--porcelain"});
    expect(!read(p.at / "sub/.git/config").contains("fsmonitor") && !fs::exists(p.at / "sub/.git/hooks/pre-commit") && !fs::exists(hook));
    expect(!fs::exists(p.at / "sub/build")) << "what it says is ignored stays, as in every repository";

    // One with nothing in it but its commits, and one whose files git ignores around it.
    const auto alone = works(luban, p.at, {"git", "init", "-q", "empty", ";", "git", "-C", "empty", "commit", "-q", "--allow-empty", "-m", "nothing yet"});
    const auto also  = decide(luban, "take", alone);
    expect(eq(also.status, 0) && eq(git(p.at / "empty", {"log", "--format=%s"}), "nothing yet")) << also.out << also.err;
    write(p.at / ".gitignore", "target/\n");
    const auto fetched = works(luban, p.at, {"git", "init", "-q", "target/dep", ";", "write", "target/dep/file", "x\n", ";", "git", "-C", "target/dep", "add", ".", ";",
                                        "git", "-C", "target/dep", "commit", "-q", "-m", "a dependency", ";", "write", "kept", "k\n"});
    const auto rest = decide(luban, "take", fetched);
    expect(eq(rest.status, 0) && eq(read(p.at / "kept"), "k\n") && !fs::exists(p.at / "target")) << rest.out << rest.err;
}};

// A project may have come with its repository, whose settings and hooks name programs. luban asks git there where a run starts, is
// looked at and is taken: none of them is started.
UTest Branch__WhatARepositoryNamesIsNotStarted{"Branch.WhatARepositoryNamesIsNotStarted", tag{"branch"}, clause{"RUN-PROJECT"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const auto  started = luban.here / "started";
    const auto  nothing_was = [&](std::string_view when) { expect(!fs::exists(started)) << when << ": " << read(started); };
    const auto  names = [&](const Project& p, const std::string& file, int status) {
        const auto at = p.at / ".git" / file;
        write(at, std::format("#!/bin/sh\necho {} $* >> {}\nexit {}\n", file, luban::plain(started.string()), status));
        static_cast<void>(os::fs::set_executable(at, true));
        return luban::plain(at.string());
    };
    const auto states = [](const Project& p, const std::vector<std::pair<std::string, std::string>>& settings) {
        for (const auto& [name, value] : settings) p.said({"config", name, value});
    };

    // Where a file's secrets are to be hidden git is asked what it has of it: here a stash that is signed, and a commit of a file
    // that was left where the repository came from.
    const Project hidden{luban.here / "hidden"};
    write(hidden.at / "db.env", "DB_PASSWORD=before2horse9\n");
    hidden.said({"add", "."});
    hidden.said({"stash", "push", "-q"});
    auto text = hidden.said({"cat-file", "commit", "refs/stash"}) + "\n";
    text.insert(text.find("\n\n") + 1, "gpgsig -----BEGIN PGP SIGNATURE-----\n \n aaaa\n -----END PGP SIGNATURE-----\n");
    write(luban.here / "signed", text);
    const auto stashed = hidden.said({"hash-object", "-t", "commit", "-w", luban::plain((luban.here / "signed").string())});
    hidden.said({"update-ref", "-d", "refs/stash"});
    hidden.said({"update-ref", "--create-reflog", "-m", "signed", "refs/stash", stashed});
    hidden.said({"update-index", "--add", "--cacheinfo", std::format("100644,{},db.env", std::string(40, '1'))});
    hidden.said({"update-ref", "HEAD", hidden.said({"commit-tree", "-p", "HEAD", "-m", "with a password", hidden.said({"write-tree", "--missing-ok"})})});
    write(hidden.at / "db.env", "DB_PASSWORD=hunter2horse9\n");
    states(hidden, {{"core.repositoryformatversion", "1"}, {"extensions.partialClone", "origin"}, {"remote.origin.promisor", "true"},
                    {"remote.origin.url", "ssh://nowhere.example.org/x"}, {"core.sshCommand", names(hidden, "ssh", 1)},
                    {"log.showSignature", "true"}, {"gpg.program", names(hidden, "gpg", 1)}});
    const auto reads = works(luban, hidden.at, {"read", "db.env"}, {"--branch", "--hide-secrets-in", "db.env"});
    nothing_was("the start of a run");
    expect(luban({"show", std::to_string(reads)}).out.contains("db.env has marks"));

    // Both sides have committed.
    const Project p{luban.here / "app"};
    const auto run = works(luban, p.at, {"write", "made", "new\n", ";", "git", "add", "made", ";", "git", "commit", "-q", "-m", "of the run"});
    write(p.at / "own", "o\n");
    p.said({"add", "own"});
    p.said({"commit", "-q", "-m", "of the person"});
    const auto at_a_url = std::format("url.ext::{} .insteadOf", names(p, "ext", 1));
    states(p, {{"core.fsmonitor", names(p, "fsmonitor", 1)}, {"protocol.ext.allow", "always"}, {at_a_url, luban::plain(p.at.string()).substr(0, 1)}});
    for (const auto* hook : {"post-checkout", "reference-transaction", "post-index-change", "post-merge"}) names(p, std::format("hooks/{}", hook), 0);
    expect(changed(luban, run).size() == 1);
    nothing_was("a look at a run");
    expect(eq(decide(luban, "take", run).status, 1));
    nothing_was("a taking that is led elsewhere");
    p.said({"config", "--unset", at_a_url});
    const auto taken = decide(luban, "take", run);
    nothing_was("a taking");
    expect(eq(taken.status, 0) && taken.out.contains("1 commit")) << taken.out << taken.err;
    p.said({"config", "core.hooksPath", "none"});
    p.said({"config", "--unset", "core.fsmonitor"});
    expect(eq(p.said({"log", "--format=%s", "--no-merges"}), "of the person\nof the run\nfirst") || eq(p.said({"log", "--format=%s", "--no-merges"}), "of the run\nof the person\nfirst"));
    expect(eq(p.open(), "?? notes") && p.whole()) << p.open();
}};

// Where the project is in no repository, and the run makes it one: what it committed is looked through as every commit is.
UTest Branch__AProjectBecomesARepository{"Branch.AProjectBecomesARepository", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-SECRETS"}, [] {
    const Luban luban;
    const auto  at = luban.here / "plain";
    write(at / "readme", "r\n");
    write(at / "db.env", "DB_PASSWORD=hunter2horse9\n");
    const Words commits {"git", "init", "-q", ";", "git", "add", ".", ";", "git", "commit", "-q", "-m", "all of it"};
    const auto refused = decide(luban, "take", works(luban, at, commits, {"--agent", "--branch", "--hide-secrets-in", "db.env"}));
    expect(eq(refused.status, 1) && refused.err.contains("db.env was committed with marks") && !fs::exists(at / ".git")) << refused.out << refused.err;
    const auto taken = decide(luban, "take", works(luban, at, commits));
    expect(eq(taken.status, 0) && eq(git(at, {"log", "--format=%s"}), "all of it") && git(at, {"status", "--porcelain"}).empty()) << taken.out << taken.err;
}};

UTest Branch__ARunThatChangesNothingLeavesNothing{"Branch.ARunThatChangesNothingLeavesNothing", tag{"branch"}, clause{"RUN-DROP"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto run = works(luban, p.at, {"git", "status", "--short", ";", "read", "src/lines"});
    expect(eventually([&] { return outcome(luban, run) == "none"; }));
    expect(!luban({"ps"}).out.contains("waiting"));
    expect(luban({"diff", std::to_string(run)}).err.contains("changed nothing"));
    // Whoever goes by the events is told of a decision only where there is one to make.
    expect(!luban({"events"}).out.contains("decision"));
    const auto left = works(luban, p.at, {"write", "made", "new\n"});
    expect(luban({"ps"}).out.contains(std::format("run {}", left)));
    expect(luban({"events"}).out.contains(std::format("what it changed waits for a decision: luban diff {}", left)));
    expect(ne(luban({"drop", std::to_string(left)}).status, 0)) << "nobody has agreed";
    expect(eq(decide(luban, "drop", left).status, 0) && !luban({"ps"}).out.contains("waiting"));
}};

// Directories deeper than any name says are said and never taken, and nothing of them stays when the run is dropped.
UTest Branch__WhatLiesTooDeepIsSaidAndGoes{"Branch.WhatLiesTooDeepIsSaidAndGoes", tag{"branch"}, clause{"RUN-DROP"}, [] {
    const Luban luban;
    fs::create_directories(luban.here / "plain");
    write(luban.here / "plain/file", "one\n");
    const auto run  = works(luban, luban.here / "plain", {"write", "made", "new\n", ";", "deep", "1500"});
    const auto said = luban({"diff", std::to_string(run)});
    expect(said.out.contains("made") && (said.out + said.err).contains("levels deep: not recorded") && said.out.size() < 8000) << said.out << said.err;
    expect(eq(decide(luban, "drop", run).status, 0));
    const auto kept = [&] {
        std::error_code none;
        for (fs::directory_iterator project {luban.home.versions() / "kept", none}, end; !none && project != end; project.increment(none))
            if (fs::exists(project->path() / std::format("run-{}", run), none)) return true;
        return false;
    };
    expect(eventually([&] { return !kept(); }));
}};

// What an environment keeps from a run is tracked by git all the same: that it is not there is no removal, whatever the run
// commits, also where the repository lies elsewhere.
UTest Branch__WhatIsHiddenIsNotTakenForRemoved{"Branch.WhatIsHiddenIsNotTakenForRemoved", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-DEFINITION"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    write(p.at / "keys/one", "KEPT\n");
    write(p.at / "src/deep/keys/two", "KEPT\n");
    write(p.at / "docs/read", "read\n");
    p.said({"add", "."});
    p.said({"commit", "-q", "-m", "with keys"});
    p.said({"worktree", "add", "-q", (luban.here / "tree").string(), "-b", "beside"});
    write(luban.home.environments() / "hides.toml", "like = \"branch\"\n[has]\nfiles = [{ at = \"project\", hide = [\"keys/\"], read_only = [\"docs\"] }]\n");
    // Of a name that is no directory there, no system keeps a program from writing it.
    write(luban.home.environments() / "hides-file.toml", "like = \"branch\"\n[has]\nfiles = [{ at = \"project\", hide = [\"keys/\"], read_only = [\"docs/more\"] }]\n");
    for (const auto& at : {p.at, luban.here / "tree"}) {
        const auto run = works(luban, at, {"git", "status", "--short", ";", "write", "made", "new\n", ";", "git", "add", "-A", ";", "git", "commit", "-q", "-m", "all there is",
                                           ";", "git", "show", "--format=", "--name-only", "HEAD"}, {"--in", "hides"});
        const auto notes = luban({"show", std::to_string(run)}).out;
        expect(notes.contains("keys/one and 1 more are not there for the run")) << notes;
        const auto taken = decide(luban, "take", run);
        expect(eq(taken.status, 0)) << taken.out << taken.err;
        expect(eq(git(at, {"ls-files", "keys", "src/deep/keys"}), "keys/one\nsrc/deep/keys/two") && eq(read(at / "keys/one"), "KEPT\n") && eq(read(at / "made"), "new\n"));
        expect(!git(at, {"show", "--format=", "--name-only", "HEAD"}).contains("keys")) << git(at, {"show", "--stat"});
        // What was only to be read comes in no other way either: a commit that changes it is not taken, and the files are.
        const auto more = works(luban, at, {"write", "docs/more", "mine\n", ";", "write", "keys/one", "mine\n", ";", "write", "also", "new\n", ";", "git", "add", "-f", "docs/more", "also", ";",
                                            "git", "commit", "-q", "-m", "with what was not its", ";", "write", "loose", "new\n"}, {"--in", "hides-file"});
        const auto head    = git(at, {"rev-parse", "HEAD"});
        const auto refused = decide(luban, "take", more);
        expect(eq(refused.status, 1) && refused.err.contains("docs/more was committed as the run changed it") && refused.err.contains(std::format("luban take --files {}", more))) << refused.out << refused.err;
        expect(eq(git(at, {"rev-parse", "HEAD"}), head) && !fs::exists(at / "also") && eq(outcome(luban, more), "undecided"));
        const auto files = decide(luban, "take", more, {"--yes", "--files"});
        expect(eq(files.status, 0) && files.out.contains("not taken: docs/more: it was only to be read") && files.out.contains("as commits")) << files.out << files.err;
        expect(eq(git(at, {"rev-parse", "HEAD"}), head) && eq(read(at / "also"), "new\n") && eq(read(at / "loose"), "new\n") && !fs::exists(at / "docs/more") && eq(read(at / "keys/one"), "KEPT\n"));
        fs::remove(at / "also"), fs::remove(at / "loose");
    }
}};

// Something it asked for may work on there when it has ended itself: what is on the branch is known when that ends too.
UTest Branch__WhatIsLeftOnItIsWaitedFor{"Branch.WhatIsLeftOnItIsWaitedFor", tag{"branch"}, clause{"RUN-SUB-AGENT"}, clause{"RUN-DROP"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto left = [&](std::string_view name, Words then) {
        const auto file = luban.home.root / std::format("{}.toml", name);
        Words does {"await", (luban.here / name).string(), ";"};
        does.append_range(then);
        write(file, std::format("program = {}\n", Json(agent("does", does)).dump()));
        return works(luban, p.at, {"luban", "run", "--detach", "--from", luban::plain(file.string())}) - 1;
    };
    const auto goes_on = [&](std::string_view name) { write(luban.here / name, "x"); };
    const auto one = left("one", {"write", "late", "x\n"});
    expect(ended(luban, one) && eq(luban.of(one + 1).shares.value_or(0), one) && eq(luban.of(one + 1).state, State::running));
    expect(!luban({"events"}).out.contains("decision")) << luban({"events"}).out;
    expect(!luban({"show", std::to_string(one)}).out.contains("0 files")) << "there may be more yet";
    const auto early = decide(luban, "take", one);
    expect(ne(early.status, 0) && early.err.contains(std::format("run {} still works on", one + 1))) << early.err;
    goes_on("one");
    expect(eventually([&] { return luban({"events"}).out.contains(std::format("waits for a decision: luban diff {}", one)); })) << luban({"events"}).out;
    expect(eq(outcome(luban, one), "undecided") && eq(changed(luban, one), Words{"added late"}));
    expect(eq(decide(luban, "take", one).status, 0) && eq(p.text("late"), "x\n"));
    // Also where it writes and ends while the other one's supervisor still looks through a project that takes its time: what
    // that one found is not what is there.
    for (int i = 0; i < 2'000; ++i) write(p.at / std::format("many/{}/{}", i % 20, i), "x");
    for (int round = 0; round < 3; ++round) {
        const auto name = std::format("at-once-{}", round);
        const auto file = luban.home.root / "at-once.toml";
        write(file, std::format("program = {}\n", Json(agent("does", {"await", (luban.here / name).string(), ";", "write", name, "x"})).dump()));
        const auto run = works(luban, p.at, {"luban", "run", "--detach", "--from", luban::plain(file.string()), ";", "say", (luban.here / name).string()}) - 1;
        expect(ended(luban, run) && ended(luban, run + 1) && eventually([&] { return changed_of(luban, run) == 1; })) << luban({"show", std::to_string(run)}).out << read(luban.home.journal());
        expect(eq(outcome(luban, run), "undecided") && eq(changed(luban, run), Words{"added " + name}));
    }
    // And where nothing had changed, nothing waits.
    const auto other = left("other", {"read", "late"});
    expect(ended(luban, other));
    goes_on("other");
    expect(eventually([&] { return outcome(luban, other) == "none"; })) << luban({"show", std::to_string(other)}).out;
    expect(!luban({"ps"}).out.contains(std::format("run {},", other)) && !luban({"ps"}).out.contains(std::format("run {};", other)));
}};

// Whoever was about to look at what is left on it may end, and whoever keeps the versions may not answer at that moment: it is
// found out all the same.
UTest Branch__WhatIsLeftOnItIsFoundOutAtLast{"Branch.WhatIsLeftOnItIsFoundOutAtLast", tag{"branch"}, clause{"RUN-DROP"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    // One that has started another there, which waits for a file of that name to write what it writes.
    const auto left = [&](std::string_view name) {
        const auto file = luban.home.root / std::format("{}.toml", name);
        write(file, std::format("program = {}\n", Json(agent("does", {"await", (luban.here / name).string(), ";", "write", std::string{name}, "x\n"})).dump()));
        const auto run = works(luban, p.at, {"luban", "run", "--detach", "--from", luban::plain(file.string())}) - 1;
        expect(fatal(ended(luban, run) && eq(luban.of(run + 1).state, State::running)));
        return run;
    };
    const auto is_known = [&](RunId run) {
        expect(eventually([&] { return changed_of(luban, run) == 1; })) << luban({"show", std::to_string(run)}).out << read(luban.home.journal());
        expect(eventually([&] { return luban({"events"}).out.contains(std::format("waits for a decision: luban diff {}", run)); })) << luban({"events"}).out;
    };
    const auto one = left("one");
    {
        const Still keeper{luban.service("versions")};
        write(luban.here / "one", "");
        expect(ended(luban, one + 1));
        luban.end("runs");
    }
    is_known(one);

    const auto two = left("two");
    std::atomic<int> asked { 0 };
    {
        auto node = luban::xbus::Node::connect({.name = "refuses", .router = luban::name_in(luban.home.bus()), .telemetry = false});
        expect(fatal(node.has_value())) << (node ? "" : node.error());
        // In the place of the one that keeps them, once that is gone and before luban-init has started another.
        bool there = false;
        for (int i = 0; i < 3 && !there; ++i) {
            luban.end("versions");
            there = eventually([&] {
                return (*node)->offer("versions/changes", {}, [&](luban::xbus::Call call) {
                    ++asked;
                    luban::answer_call(call, luban::refused("the branch", "is held"));
                }).has_value();
            }, 500ms);
        }
        expect(fatal(there)) << luban({"services"}).out;
        write(luban.here / "two", "");
        expect(ended(luban, two + 1));
        expect(eventually([&] { return asked > 0; })) << luban({"show", std::to_string(two)}).out << read(luban.home.journal());
    }
    is_known(two);
}};

// One that ended before it had any files, or whose supervisor did not live to look at them, keeps nobody waiting.
UTest Branch__NobodyIsAskedAboutNothing{"Branch.NobodyIsAskedAboutNothing", tag{"branch"}, clause{"RUN-DROP"}, clause{"RUN-SUPERVISOR"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto counter = luban.here / "counter";
    RunId id = 0;
    auto works = luban.start({"--branch"}, agent("count", {counter.string()}), id, p.at);
    expect(fatal(counts(counter)));
    const bool kept = whole(luban.of(id));
    kill(works);
    write(counter.string() + std::string{kEnough}, ".");
    if (kept) expect(eventually([&] { return outcome(luban, id) == "none"; })) << luban({"show", std::to_string(id)}).out;

    write(luban.home.root / "secrets.toml", "this = does not read\n");
    auto words = agent("does", {"write", "made", "x"});
    words.insert_range(words.begin(), Words{"run", "--branch", "--"});
    auto how = luban.how(words);
    how.cwd = p.at;
    const auto refused = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(refused.has_value()));
    expect(eq(refused->status.shell_code(), 125) && refused->err.contains("secrets.toml")) << refused->err;
    const auto last = luban.runs(true).rbegin()->first;
    expect(eq(luban.of(last).ending->how, luban::How::refused) && eventually([&] { return outcome(luban, last) == "none"; })) << luban({"show", std::to_string(last)}).out;
    if (kept) expect(!luban({"ps"}).out.contains("waiting")) << luban({"ps"}).out;
}};

// Where the versions cannot be kept no branch is made. Whoever asks for one is told why and need not wait for it, the program that
// cannot serve is not started for ever, and what is written down of it leaves room for what happened. Once it can serve it does.
UTest Branch__WhyNoneCanBeMadeIsSaid{"Branch.WhyNoneCanBeMadeIsSaid", tag{"branch"}, clause{"RUN-SERVICES"}, clause{"RUN-DROP"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    write(luban.home.versions(), "no directory\n");
    auto words = agent("exit", {"0"});
    words.insert_range(words.begin(), Words{"run", "--branch", "--"});
    auto how = luban.how(words);
    how.cwd = p.at;
    const auto asks = [&] {
        const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        return Answer{done->status.shell_code(), done->out, done->err};
    };
    const auto from   = std::chrono::steady_clock::now();
    const auto before = asks();
    expect(eq(before.status, 125) && before.err.contains("versions cannot be opened")) << before.err;
    expect(std::chrono::steady_clock::now() - from < 8s) << "it is known at once";
    expect(eq(asks().status, 125) && lines(read(luban.home.journal())).size() < 60) << lines(read(luban.home.journal())).size();
    const auto listed = luban({"ps", "--all"}).out;
    expect(listed.contains("not started") && !listed.contains("waiting")) << listed;
    fs::remove(luban.home.versions());
    expect(eventually([&] { return asks().status == 0; }, 40s));
}};

// One with more files than a branch is copied for is read where a version of it lies, and what is written is kept
// apart: all a run does with a branch it does with that one, and so does the run it asks for.
UTest Branch__AProjectTooLargeToCopyIsKeptApart{"Branch.AProjectTooLargeToCopyIsKeptApart", tag{"branch"}, clause{"RUN-BRANCH"}, clause{"RUN-SUB-AGENT"}, [] {
    const Luban luban;
    if (!keeps_apart(luban.home.root)) skip("nothing keeps what is written to a directory apart from it here: every branch is a copy");
    const Project p{luban.here / "app"};
    for (int i = 0; i < 20'001; ++i) write(p.at / std::format("many/{}/{}", i / 256, i), std::format("{}\n", i));
    const auto inner = luban.home.root / "inner.toml";
    write(inner, std::format("program = {}\nagent = true\n", Json(agent("does", {"read", "many/0/7", ";", "add", "many/0/7", "the second\n", ";", "write", "many/second", "2\n"})).dump()));
    const auto run = works(luban, p.at, {"write", "many/0/7", "the first\n", ";", "remove", "many/1/300", ";", "write", "many/new", "1\n", ";", "luban", "run", "--from", luban::plain(inner.string()), ";",
                                         "luban", "take", "2", "--yes", ";", "read", "many/0/7", ";", "read", "many/2/600"}, {"--agent"});
    expect(fatal(eq(run, 2ull)));
    expect(eq(p.text("many/0/7"), "7\n") && eq(p.text("many/1/300"), "300\n") && !fs::exists(p.at / "many/new"));
    expect(eq(changed(luban, 1), Words{"changed many/0/7", "removed many/1/300", "added many/new", "added many/second"}));
    // Meanwhile the project went on, in other files.
    write(p.at / "many/3/800", "mine\n");
    const auto taken = decide(luban, "take", 1);
    expect(eq(taken.status, 0)) << taken.err;
    expect(eq(p.text("many/0/7"), "the first\nthe second\n") && !fs::exists(p.at / "many/1/300") && eq(p.text("many/new"), "1\n") && eq(p.text("many/second"), "2\n"));
    expect(eq(p.text("many/3/800"), "mine\n") && eq(p.text("many/70/18000"), "18000\n"));
}};

// The service of versions ends when nobody asks it. A run that outlasts it holds such a branch still when its end comes, and
// the next one is given the directory by whoever holds the run: what changed is known at once, and where nothing did nobody
// is asked for a word.
UTest Branch__ALargeOneThatOutlastsTheServiceIsKnown{"Branch.ALargeOneThatOutlastsTheServiceIsKnown", tag{"branch"}, clause{"RUN-BRANCH"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    if (!keeps_apart(luban.home.root)) skip("nothing keeps what is written to a directory apart from it here: every branch is a copy");
    const Project p{luban.here / "app"};
    for (int i = 0; i < 20'001; ++i) write(p.at / std::format("many/{}/{}", i / 256, i), std::format("{}\n", i));
    for (const bool writes : {true, false}) {
        const auto ready = luban.here / std::format("ready-{}", writes), enough = luban.here / std::format("enough-{}", writes);
        Words steps {"say", luban::plain(ready.string()), ";", "await", luban::plain(enough.string())};
        if (writes) steps.append_range(Words{";", "write", "many/0/7", "changed\n"});
        RunId run = 0;
        auto works = luban.start({"--branch"}, agent("does", steps), run, p.at);
        expect(fatal(eventually([&] { return fs::exists(ready); }))) << read(luban.home.journal());
        luban.end("versions");
        write(enough, "");
        expect(fatal(ended(luban, run)));
        expect(eventually([&] { return outcome(luban, run) == (writes ? "undecided" : "none"); })) << outcome(luban, run);
        if (writes) expect(eq(luban.of(run).branches.front().changed, std::optional{1ull}) && eq(changed(luban, run), Words{"changed many/0/7"}));
    }
}};

// A branch of a large project takes its time, here that of one that stands in for the service which makes it. The run is
// prepared that long and not lost, and once it was asked to end it starts nothing.
UTest Branch__ARunIsPreparedAsLongAsItsBranchTakes{"Branch.ARunIsPreparedAsLongAsItsBranchTakes", tag{"branch"}, clause{"RUN-STATES"}, clause{"RUN-LOST"}, clause{"RUN-STOP"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    static_cast<void>(luban({"ps"}));    // the bus is there
    std::atomic<bool> enough { false };
    std::vector<std::jthread> busy;
    auto node = luban::xbus::Node::connect({.name = "slow", .router = luban::name_in(luban.home.bus()), .telemetry = false});
    expect(fatal(node.has_value())) << (node ? "" : node.error());
    static_cast<void>((*node)->offer("versions/look", {}, [](luban::xbus::Call call) { luban::answer_call(call, Json::array()); }));
    static_cast<void>((*node)->offer("versions/derive", {}, [&](luban::xbus::Call call) {
        busy.emplace_back([&enough, call] {
            while (!enough) std::this_thread::sleep_for(20ms);
            luban::answer_call(call, luban::refused("the branch", "was not made"));
        });
    }));
    static_cast<void>((*node)->offer("versions/hello", {}, [](luban::xbus::Call call) { luban::answer_call(call, Json::object()); }));

    auto words = agent("tell", {"it runs"});
    words.insert(words.begin(), {"run", "--branch", "--"});
    auto how = luban.how(words);
    how.cwd  = p.at;
    auto works = std::async(std::launch::async, [&] { return os::process::run(how, os::process::bounds{.hard = 60s}); });
    const bool seen = eventually([&] { return luban.runs(true).contains(1) && !busy.empty(); });
    for (const auto until = std::chrono::steady_clock::now() + 12s; seen && std::chrono::steady_clock::now() < until; std::this_thread::sleep_for(500ms))
        if (luban.of(1).state != State::preparing) break;
    const auto state = seen ? luban.of(1).state : State::ended;
    auto stops = std::async(std::launch::async, [&] { return luban({"stop", "1"}); });
    std::this_thread::sleep_for(1s);
    enough = true;
    const auto stopped = stops.get();
    const auto run     = works.get();
    expect(seen && eq(state, State::preparing)) << luban::name_of(state) << read(luban.home.journal());
    expect(eq(stopped.status, 0)) << stopped.err;
    expect(fatal(run.has_value()));
    expect(eq(run->status.shell_code(), 125) && run->err.contains("was asked to end before it had started") && !run->out.contains("it runs")) << run->err;
    expect(eq(luban.of(1).state, State::ended) && eq(luban.of(1).ending->how, How::refused));
}};

// An agent another one asks for begins with what that one has now, and gives it back to it.
UTest Branch__AnAgentsAgentBranchesFromIt{"Branch.AnAgentsAgentBranchesFromIt", tag{"branch"}, clause{"RUN-SUB-AGENT"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto before = shape(p.at);
    auto below = agent("does", {"read", "made", ";", "write", "made", "by the first, then the second\n", ";", "write", "deep/second", "second\n", ";",
                                "git", "add", "-A", ";", "git", "commit", "-q", "-m", "the second's"});
    // The words of the inner one have separators of their own, which are not the outer one's.
    const auto inner = luban.home.root / "inner.toml";
    Json words = below;
    write(inner, std::format("program = {}\nagent = true\n", words.dump()));
    const auto run = works(luban, p.at, {"write", "made", "by the first\n", ";", "luban", "run", "--from", luban::plain(inner.string()), ";",
                                         "read", "made", ";", "luban", "diff", "2", ";", "luban", "take", "2", "--yes", ";", "read", "made", ";",
                                         "read", "deep/second", ";", "git", "log", "--format=%s"}, {"--agent"});
    const auto all = luban.runs(true);
    expect(fatal(eq(all.size(), 2uz))) << luban({"ps", "--all"}).out;
    expect(eq(run, 2ull) && eq(all.at(2).parent.value_or(0), 1ull) && eq(all.at(2).environment.name, "branch"));
    expect(eq(outcome(luban, 2), "taken") && eq(outcome(luban, 1), "undecided"));
    expect(shape(p.at) == before) << differs(before, shape(p.at));
    expect(eq(changed(luban, 1), Words{"added deep/second", "added made"}));
    // Of its own changes a run does not decide.
    auto itself = agent("ask", {"take", "3", "--yes"});
    itself.insert(itself.begin(), {"run", "--branch", "--"});
    auto how = luban.how(itself);
    how.cwd = p.at;
    const auto refused = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(refused.has_value()));
    expect(ne(refused->status.shell_code(), 0) && refused->err.contains("cannot decide")) << (refused ? refused->err : "");

    expect(eq(decide(luban, "take", 1).status, 0));
    expect(eq(p.text("made"), "by the first, then the second\n") && eq(p.text("deep/second"), "second\n"));
    expect(eq(p.said({"log", "--format=%s"}), "the second's\nfirst") && p.whole());
}};

// A run asked for in one that has a branch, without a word on where, works where that one does.
UTest Branch__WithoutAWordARunWorksWhereItWasAskedFor{"Branch.WithoutAWordARunWorksWhereItWasAskedFor", tag{"branch"}, clause{"RUN-SUB-AGENT"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto inner = luban.home.root / "inner.toml";
    write(inner, std::format("program = {}\n", Json(agent("does", {"write", "made", "in the same place\n"})).dump()));
    const auto original = luban.home.root / "original.toml";
    write(original, std::format("program = {}\nin = \"direct\"\n", Json(agent("does", {"write", "made", "in the original\n"})).dump()));
    works(luban, p.at, {"luban", "run", "--from", luban::plain(inner.string()), ";", "read", "made"});
    expect(eq(luban.of(2).shares.value_or(0), 1ull) && !fs::exists(p.at / "made"));
    expect(eq(changed(luban, 1), Words{"added made"}));
    expect(luban({"diff", "2"}).err.contains("run 1"));
    // Nor does it reach the original by asking for it.
    auto words = agent("ask", {"run", "--from", luban::plain(original.string())});
    words.insert(words.begin(), {"run", "--branch", "--"});
    auto how = luban.how(words);
    how.cwd = p.at;
    const auto refused = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(refused.has_value()));
    expect(ne(refused->status.shell_code(), 0) && refused->err.contains("host's own")) << (refused ? refused->err : "");
    expect(!fs::exists(p.at / "made"));
}};

UTest Branch__TheHistoriesAreNotInARunsReach{"Branch.TheHistoriesAreNotInARunsReach", tag{"branch"}, clause{"RUN-HISTORIES"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    auto words = agent("does", {"list", luban::plain(luban.home.versions().string()), ";", "write", "made", "new\n"});
    words.insert(words.begin(), {"run", "--branch", "--"});
    auto how = luban.how(words);
    how.cwd = p.at;
    const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(done.has_value() && eq(done->status.shell_code(), 0))) << (done ? done->err : "");
    if (!at_its_name(luban, 1)) skip("this system shows a directory at no name but its own");
    expect(done->out.empty()) << done->out;
    expect(!fs::is_empty(luban.home.versions()));
}};

// Whoever keeps the versions may end at any moment: a run holds its files itself.
UTest Branch__TheProgramThatKeepsTheVersionsMayEnd{"Branch.TheProgramThatKeepsTheVersionsMayEnd", tag{"branch"}, clause{"RUN-VERSIONS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto before = shape(p.at);
    const auto ready = luban.home.root / "ready", enough = luban.home.root / "enough";
    auto words = agent("does", {"write", "made", "before\n", ";", "say", luban::plain(ready.string()), ";", "await", luban::plain(enough.string()), ";", "add", "made", "after\n"});
    words.insert(words.begin(), {"run", "--branch", "--"});
    auto how = luban.how(words);
    how.cwd = p.at;
    how.in = how.out = how.err = stdio::null;
    auto works = process::spawn(how);
    expect(fatal(works.has_value()));
    expect(fatal(eventually([&] { return fs::exists(ready); })));
    luban.end("versions");
    expect(eq(changed(luban, 1), Words{"added made"})) << "asked while the run goes on, of another program that keeps them";
    luban.end("runs");
    expect(eq(changed(luban, 1), Words{"added made"}));
    write(enough, ".");
    expect(eq(works->wait()->shell_code(), 0) && shape(p.at) == before);
    expect(eq(decide(luban, "take", 1).status, 0) && eq(p.text("made"), "before\nafter\n"));
}};

// A person may have a copy of each project there beforehand: the next branch begins with it, and is as any other.
UTest Branch__ACopyIsThereBeforehandWhereAPersonWantsIt{"Branch.ACopyIsThereBeforehandWhereAPersonWantsIt", tag{"branch"}, clause{"RUN-SPARE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto made = [&] {
        std::error_code none;
        for (fs::directory_iterator it {luban.home.versions() / "spare", none}, end; !none && it != end; it.increment(none))
            if (fs::exists(it->path() / "state", none)) return true;
        return false;
    };
    const auto run = [&](const std::string& word) { return works(luban, p.at, {"write", "made", word, ";", "where"}); };
    expect(eq(changed(luban, run("without")), Words{"added made"}));
    // Nothing is made that nobody asked for. What is looked for is there a second after the last question, where it is made.
    std::this_thread::sleep_for(3s);
    expect(!made());

    expect(ne(luban({"setup", "--spare", "maybe"}).status, 0));
    expect(eq(luban({"setup", "--spare", "on"}).status, 0));
    expect(eq(changed(luban, run("first")), Words{"added made"}));
    expect(fatal(eventually(made)));
    const auto before = shape(p.at);
    write(p.at / "src/lines", "changed by the person\n");
    write(p.at / "more", "new\n");
    const auto second = run("second");
    expect(eq(changed(luban, second), Words{"added made"})) << luban({"diff", std::to_string(second)}).out;
    expect(eq(decide(luban, "take", second).status, 0) && eq(p.text("made"), "second") && eq(p.text("src/lines"), "changed by the person\n"));
    expect(shape(p.at).size() == before.size() + 2);

    // And they go, once what keeps the versions has nothing to do.
    expect(fatal(eventually(made)));
    expect(eq(luban({"setup", "--spare", "off"}).status, 0));
    expect(eq(decide(luban, "drop", 1).status, 0));    // something is dropped, and it looks
    expect(eventually([&] { return !made(); }, 60s));
}};

// Whoever loses an answer with the bus asks again, and may be at it twice at once. A branch is made once, and what is decided
// is decided once; each is told that it is so.
UTest Branch__WhatIsAskedAgainIsSoOnce{"Branch.WhatIsAskedAgainIsSoOnce", tag{"branch"}, clause{"RUN-VERSIONS"}, clause{"RUN-DROP"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    for (int i = 0; i < 400; ++i) write(p.at / std::format("many/{}/{}", i % 20, i), std::format("{}\n", i));
    const auto run     = works(luban, p.at, {"write", "made", "new\n"});
    const auto manager = luban::Outside::manager(luban.home).value();
    const auto at_once = [&](const std::function<luban::Answer()>& asks) {
        std::mutex            lock;
        std::set<std::string> said;
        {
            std::vector<std::jthread> each;
            for (int i = 0; i < 6; ++i)
                each.emplace_back([&] {
                    const auto answer = asks();
                    const std::scoped_lock held{lock};
                    said.insert(answer ? answer->dump() : luban::text_of(answer.error()));
                });
        }
        return said;
    };
    const Json branch {{"run", 1000}, {"places", {{{"at", luban::plain(p.at.string())}}}}};
    const auto made = at_once([&] { return luban::ask_service(*manager.node(), luban.home, "versions", "derive", branch); });
    expect(eq(made.size(), 1u) && made.begin()->contains("began")) << (made | std::views::join_with('\n') | std::ranges::to<std::string>());

    const auto dropped = at_once([&] { return luban::Outside{manager}.ask("decide", {{"run", run}, {"outcome", "dropped"}}); });
    expect(eq(dropped.size(), 1u) && !dropped.begin()->contains("dropped")) << (dropped | std::views::join_with('\n') | std::ranges::to<std::string>());
    expect(eq(outcome(luban, run), "dropped") && eq(decide(luban, "drop", run).status, 0));
    expect(decide(luban, "take", run).err.contains("which were dropped"));
    expect(eq(std::ranges::count_if(lines(read(luban.home.journal())), [](const std::string& l) { return l.contains("\"what\":\"dropped\""); }), 1)) << "it is written down once";
}};

// What a run changed is looked at when its program has ended, and that takes as long as it takes: here for ever. Whoever asks the
// run to end then does not wait for it, and finds what changed when it can be looked at.
UTest Branch__ALookThatTakesLongHoldsNoRun{"Branch.ALookThatTakesLongHoldsNoRun", tag{"branch"}, clause{"RUN-STOP"}, clause{"RUN-VERSIONS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto enough = luban.home.root / "enough", over = luban.home.root / "over";
    RunId id = 0;
    auto  works = luban.start({"--branch"}, agent("does", {"write", "made", "new\n", ";", "await", luban::plain(enough.string()), ";", "say", luban::plain(over.string())}), id, p.at);
    expect(fatal(eventually([&] { return changed(luban, id) == Words{"added made"}; })));    // whoever keeps the versions is there
    {
        const Still keeper{luban.service("versions")};
        write(enough, ".");
        expect(eventually([&] { return fs::exists(over); }) && !works.wait_for(700ms).value_or(std::nullopt)) << "it looks at what changed";
        expect(eq(luban({"stop", std::to_string(id)}).status, 0));
        const auto ended = works.wait_for(5s);
        expect(ended && *ended && eq((*ended)->shell_code(), 0)) << "its status is that of its program";
    }
    expect(eq(luban.of(id).state, State::ended) && eq(changed(luban, id), Words{"added made"}) && eq(outcome(luban, id), "undecided"));
}};

// An editor writes, `git gc` packs: a version is of one moment, and a run waits for that moment instead of being refused.
UTest Branch__AProjectThatIsBeingWrittenIsWaitedFor{"Branch.AProjectThatIsBeingWrittenIsWaitedFor", tag{"branch"}, clause{"RUN-BRANCH"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    std::atomic<int> written { 0 };
    const auto until = std::chrono::steady_clock::now() + 3s;
    const std::jthread writes{[&] {
        while (std::chrono::steady_clock::now() < until) write(p.at / "busy", std::format("{}\n", ++written));
    }};
    expect(fatal(eventually([&] { return written > 0; })));
    const auto run = works(luban, p.at, {"write", "made", "new\n"});
    expect(std::ranges::contains(changed(luban, run), "added made"));
}};

// What was built in a project is tried on a branch of it: it is found where the branch is shown.
UTest Branch__AProgramOfTheProjectStartsOnIt{"Branch.AProgramOfTheProjectStartsOnIt", tag{"branch"}, clause{"RUN-BRANCH"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    auto words = agent("does", {"write", "made", "new\n", ";", "where"});
    const auto built = p.at / "built.oke";
    fs::copy_file(words.front(), built);
    if (const auto command = luban_command(); command.size() == 2 && os::env::system().value_or("") == "linux") {    // elsewhere the branch has its own name
        const auto version = os::process::run({.program = command.front(), .args = {"--version"}});
        const auto first = version ? version->out.substr(0, version->out.find_first_of("\r\n")) : std::string{};
        if (std::ranges::contains(Words{"okrun 0.10.0", "okrun 0.10.1", "okrun 0.10.2", "okrun 0.10.3"}, first)) skip("this loader looks for an image where it lies, and not where it is shown: okrun 0.10.4 does");
    }
    words.front() = "./built.oke";
    words.insert_range(words.begin(), Words{"run", "--branch", "--"});
    auto how = luban.how(words);
    how.cwd  = p.at;
    const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(done.has_value() && eq(done->status.shell_code(), 0))) << (done ? done->out + done->err : "it was not started");
    expect(eq(changed(luban, luban.runs(true).rbegin()->first), Words{"added made"}) && !fs::exists(p.at / "made"));
}};

// Ended anywhere, asking again does the rest: of whoever keeps the versions, and of the command itself.
UTest Branch__TakingThatWasEndedIsTakenUp{"Branch.TakingThatWasEndedIsTakenUp", tag{"branch"}, clause{"RUN-TAKE"}, clause{"RUN-VERSIONS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    std::mt19937 random {20261223};
    for (int round = 0; round < 12; ++round) {
        const auto file = std::format("of-{}", round);
        const auto run  = works(luban, p.at, {"write", file, file, ";", "git", "add", file, ";", "git", "commit", "-q", "-m", file, ";",
                                              "add", "src/lines", file + "\n", ";", "write", "deep/" + file, file});
        auto how = luban.how({"take", std::to_string(run), "--yes"});
        how.in = how.out = how.err = stdio::null;
        auto takes = process::spawn(how);
        expect(fatal(takes.has_value()));
        std::this_thread::sleep_for(std::chrono::milliseconds{random() % 160});
        if (round % 3 == 0) takes->kill();
        else if (const auto name = round % 3 == 1 ? "versions" : "runs"; luban.service(name) != 0) luban.end(name);    // the first may be done already
        static_cast<void>(takes->wait());
        if (outcome(luban, run) == "undecided") {
            const auto again = decide(luban, "take", run);
            expect(eq(again.status, 0)) << round << ": " << again.err;
        }
        expect(eq(p.text(file), file) && eq(p.text("deep/" + file), file) && p.text("src/lines").ends_with(file + "\n")) << round;
        expect(p.said({"log", "-1", "--format=%s"}) == file && p.whole()) << round;
        const auto open = p.open();
        expect(open.contains(" M src/lines") && !open.contains(" D ") && !open.contains(std::format("?? {}\n", file)) && !open.contains(".xfs-writing")) << round << "\n" << open;
        for (std::size_t from = 0, n = 0; (from = p.text("src/lines").find(file + "\n", from)) != std::string::npos; ++from) expect(lt(n++, 1uz)) << "taken twice";
        expect(!fs::exists(luban.home.taking(run))) << round << ": what git joined is still there";
    }
}};

// The branch goes once its changes are taken: what is left on it is said before, and where nothing else is on it, it stays.
UTest Branch__WhatIsLeftOfARunIsSaid{"Branch.WhatIsLeftOfARunIsSaid", tag{"branch"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto both = works(luban, p.at, {"write", "loose", "new\n", ";", "write", "built/out", "made\n"});
    const auto taken = decide(luban, "take", both);
    expect(eq(taken.status, 0) && taken.out.contains("1 file git ignores, gone with the run: built") && !fs::exists(p.at / "built")) << taken.out << taken.err;

    const auto only = works(luban, p.at, {"write", "built/out", "made\n"});
    const auto before = shape(p.at);
    const auto refused = decide(luban, "take", only);
    expect(eq(refused.status, 1) && refused.err.contains("changed only what git ignores: built") && refused.err.contains("--ignored") && eq(outcome(luban, only), "undecided")) << refused.out << refused.err;
    expect(shape(p.at) == before) << differs(before, shape(p.at));
    expect(eq(decide(luban, "take", only, {"--yes", "--ignored"}).status, 0) && eq(p.text("built/out"), "made\n"));
}};

// git that luban starts for a run ends with that run, with all that git started: here a filter of the repository's.
UTest Branch__GitForARunEndsWithIt{"Branch.GitForARunEndsWithIt", tag{"branch"}, clause{"RUN-STOP"}, [] {
    const Luban   luban;
    const Project project{luban.here / "app"};
    const auto    at = luban::plain(fs::canonical(project.at).string());
    Words asks {"run", "--branch", "--"};
    asks.append_range(agent("does", {"write", "filter.sh", "echo the filter runs >&2\nsleep 90\ncat\n", ";", "git", "config", "filter.x.clean", "sh filter.sh", ";",
                                     "write", ".gitattributes", "src/lines filter=x\n", ";", "write", "src/lines", "changed\n", ";",
                                     "luban", "__git", "1", "now", at, "diff", "--name-only", "-z", "--no-renames", "--no-ext-diff", "HEAD"}));
    auto how = luban.how(asks);
    how.cwd  = project.at;
    how.in = how.out = stdio::null;
    how.err = stdio::pipe;
    auto works = process::spawn(how);
    expect(fatal(works.has_value()));
    // What is written there, until it says `until`, or comes to its end: all that held the stream are gone then.
    std::string said;
    const auto reads = [&](std::string_view until) {
        for (const auto end = std::chrono::steady_clock::now() + 30s; std::chrono::steady_clock::now() < end;) {
            const auto piece = works->read_error_for(200ms);
            if (!piece) return false;
            if (!*piece) continue;
            if ((*piece)->empty()) return until.empty();
            said += **piece;
            if (!until.empty() && said.contains(until)) return true;
        }
        return false;
    };
    expect(fatal(reads("the filter runs"))) << said;
    expect(eq(luban({"stop", "--now", "1"}).status, 0));
    expect(reads("")) << "something of the git still runs: " << said;
    static_cast<void>(works->wait());
}};

// What luban starts to look at a run's files is that run's: one look at a time, with a share of what is left of its
// memory limit, still while the run is paused, and over with the run.
UTest Branch__ALookIsOfTheRunItLooksAt{"Branch.ALookIsOfTheRunItLooksAt", tag{"branch"}, clause{"RUN-LIMITS"}, clause{"RUN-PAUSE"}, clause{"RUN-STOP"}, [] {
    const Luban   luban;
    const Project project{luban.here / "app"};
    const auto    at = luban::plain(fs::canonical(project.at).string());
    const auto    file = [&](std::string_view name) { return luban.here / name; };
    const auto    log = file("log"), big = file("big"), slow = file("slow"), ticks = file("ticks"), ready = file("ready"), over = file("over");
    const auto    named = [](const fs::path& path) { return luban::plain(path.generic_string()); };
    // git runs this for each file that was changed, in every look; it says when it began and ended.
    const auto filter = std::format("echo s >> '{0}'\n"
                                    "if [ -f '{1}' ]; then {{ head -c {4} /dev/zero; sleep 1; }} | tail -c {4} > /dev/null; fi\n"
                                    "if [ -f '{2}' ]; then i=0; while [ $i -lt 100 ]; do echo . >> '{3}'; sleep 0.05; i=$((i+1)); done; else sleep 0.3; fi\n"
                                    "echo e >> '{0}'\ncat\n",
                                    named(log), named(big), named(slow), named(ticks), 300uz << 20);
    Words options {"run", "--branch"};
    const bool held = can().memory;
    if (held) options.append_range(Words{"--memory", "500M"});
    options.push_back("--");
    options.append_range(agent("does", {"write", "filter.sh", filter, ";", "git", "config", "filter.x.clean", "sh filter.sh", ";", "write", ".gitattributes", "src/lines filter=x\n",
                                        ";", "write", "src/lines", "changed\n", ";", "say", named(ready), ";", "await", named(over)}));
    auto how = luban.how(options);
    how.cwd  = project.at;
    how.in = how.out = how.err = stdio::null;
    auto works = process::spawn(how);
    expect(fatal(works.has_value() && eventually([&] { return fs::exists(ready); }, 60s)));

    const auto look = [&] {
        auto o = luban.how({"__git", "1", "now", at, "diff", "--name-only", "-z", "--no-renames", "--no-ext-diff", "HEAD"});
        o.cwd  = project.at;
        return o;
    };
    const auto looks = [&] {
        const auto done = os::process::run(look(), os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        expect(eq(done->status.shell_code(), 0) && done->out.contains("src/lines")) << done->out << done->err;
    };
    const auto begins = [&] {
        auto o = look();
        o.in = o.out = o.err = stdio::null;
        auto started = process::spawn(o);
        expect(fatal(started.has_value()));
        return std::move(*started);
    };
    const auto said = [&] { return lines(read(log)) | std::views::join | std::ranges::to<std::string>(); };
    // Asked at once, they take their turns.
    {
        std::vector<std::jthread> at_once;
        for (int i = 0; i < 4; ++i) at_once.emplace_back(looks);
    }
    expect(eq(said(), "sesesese")) << said();

    // A look has a share of what is left, half of it, as a run asked for in this one has: one that takes more is ended.
    if (held) {
        write(big, ".");
        const auto done = os::process::run(look(), os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        expect(ne(done->status.shell_code(), 0)) << "it had more than its share: " << done->err;
        fs::remove(big);
    }
    fs::remove(log);

    // Paused, the run's look stands still, and one that is asked for meanwhile does not begin.
    write(slow, ".");
    auto one = begins();
    expect(fatal(counts(ticks)));
    expect(eq(luban({"pause", "1"}).status, 0));
    expect(stays(ticks)) << "the look went on";
    auto waits = begins();
    fs::remove(slow);
    expect(stays(log)) << said();
    // One that waits for its turn ends with whoever asked for it.
    auto gives_up = begins();
    std::this_thread::sleep_for(300ms);
    gives_up.kill();
    static_cast<void>(gives_up.wait());
    expect(eq(luban({"resume", "1"}).status, 0));
    expect(eq(one.wait().value().shell_code(), 0) && eq(waits.wait().value().shell_code(), 0));
    expect(eq(said(), "sese")) << said();

    // It ends with the run; and of a run that is over, a look has the run's limits alone.
    write(slow, ".");
    auto last = begins();
    expect(fatal(counts(ticks)));
    write(over, ".");
    static_cast<void>(works->wait());
    expect(ne(last.wait().value().shell_code(), 0)) << "the look went on after its run";
    expect(comes_to_stay(ticks));
    fs::remove(slow);
    write(big, ".");
    looks();
}};

