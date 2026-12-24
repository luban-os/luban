// A project's keys and a run on a branch. The files are as they are, unless whoever starts the run names those whose
// secrets it is to have as marks; the person's directory and what is taken into it keep the keys.
import std;
import luban.test;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;

// Written in two halves: what looks like a key is not kept in a repository.
const std::string kKey   = std::string{"sk-"} + "proj4fQ9zL2mXc7Vb1NqR8sTyU3wK5jH0gD6";
const std::string kShown = std::string{"sk-"} + "test8aZ2kQ7mWx4Cv9BnM1pLs6DfG3hJ5tY0";

struct Project {
    fs::path at;
    explicit Project(const fs::path& where) : at(where) {
        fs::create_directories(at);
        git(at, {"init", "-q"});
        write(at / ".gitignore", ".env\n");
        write(at / "example.env", std::format("SAMPLE_KEY={}\n", kShown));    // git's: in every clone
        git(at, {"add", "."});
        git(at, {"commit", "-q", "-m", "first"});
        write(at / ".env", std::format("API_KEY={}\nMODE=a\n", kKey));                // git ignores it
        write(at / "local.env", std::format("LOCAL_KEY={}\nSIZE=1\n", kKey));         // git does not have it yet
    }
};

// Of an agent, and where its secrets are to be hidden.
const Words kHiding {"--agent", "--hide-secrets-in", ".env", "--hide-secrets-in", "local.env"};

// `luban run` of an agent that does these steps in `at`: its number and what it said.
std::pair<RunId, std::string> ran(const Luban& luban, const fs::path& at, Words steps, Words options = {"--agent"}) {
    auto words = agent("does", std::move(steps));
    options.insert(options.begin(), "run");
    options.push_back("--");
    words.insert_range(words.begin(), options);
    auto how = luban.how(words);
    how.cwd = at;
    const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(done.has_value() && eq(done->status.shell_code(), 0))) << (done ? done->out + done->err : "it was not started");
    return {luban.runs(true).rbegin()->first, done->out + done->err};
}

std::string mark_in(const std::string& text) {
    const auto from = text.find("<secret:");
    expect(fatal(from != text.npos)) << text;
    return text.substr(from, text.find('>', from) - from + 1);
}

}  // namespace

// What packs, signs or logs in needs what there is: nothing is hidden that nobody named.
UTest Secrets__WhatNobodyNamedIsAsItIs{"Secrets.WhatNobodyNamedIsAsItIs", tag{"secrets"}, clause{"RUN-SECRETS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto [run, seen] = ran(luban, p.at, {"read", ".env", ";", "read", "local.env", ";", "write", ".env", "API_KEY=its\n"});
    expect(seen.contains(std::format("API_KEY={}", kKey)) && seen.contains(std::format("LOCAL_KEY={}", kKey)) && !seen.contains("<secret:")) << seen;
    expect(luban.of(run).branches[0].marked.empty() && luban.of(run).hide_secrets_in.empty());
    expect(eq(read(p.at / ".env"), std::format("API_KEY={}\nMODE=a\n", kKey))) << "a person's keys stay a person's";
    expect(seen.contains(std::format("run {} changed .env, and nothing else: that is a person's, is never taken", run))) << "and that is said: " << seen;
}};

UTest Secrets__AKeyStaysHereWhileARunWorksOnItsFile{"Secrets.AKeyStaysHereWhileARunWorksOnItsFile", tag{"secrets"}, clause{"RUN-SECRETS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};

    auto options = kHiding;
    options.append_range(Words{"--hide-secrets-in", "example.env", "--hide-secrets-in", ".evn"});
    const auto [first, seen] = ran(luban, p.at, {"read", ".env", ";", "read", "example.env"}, options);
    expect(!seen.contains(kKey) && seen.contains("API_KEY=<secret:openai:") && seen.contains("MODE=a")) << seen;
    expect(seen.contains(kShown) && seen.contains("example.env holds secrets that git has as well")) << "what git has is in every clone: " << seen;
    expect(seen.contains(".evn has no secret that luban knows")) << "a name that hides nothing is said: " << seen;
    expect(eq(std::string{luban::name_of(luban.of(first).outcome)}, "none")) << "what was given and not touched is no change";

    const auto mark = mark_in(seen);
    const auto [second, unused] = ran(luban, p.at, {"write", ".env", std::format("API_KEY={}\nMODE=b\n", mark), ";",
                                                    "write", "local.env", std::format("LOCAL_KEY={}\nSIZE=2\n", mark), ";", "write", "copy", mark + "\n"}, kHiding);
    const auto diff = luban({"diff", std::to_string(second)});
    expect(eq(diff.status, 0) && diff.out.contains("SIZE=2") && diff.out.contains(mark) && !diff.out.contains(kKey)) << diff.out << diff.err;
    const auto taken = luban({"take", std::to_string(second), "--ignored", "--yes"});
    expect(eq(taken.status, 0)) << taken.err;
    expect(eq(read(p.at / ".env"), std::format("API_KEY={}\nMODE=b\n", kKey))) << read(p.at / ".env");
    expect(eq(read(p.at / "local.env"), std::format("LOCAL_KEY={}\nSIZE=2\n", kKey))) << read(p.at / "local.env");
    expect(eq(read(p.at / "copy"), mark + "\n") && taken.out.contains("copy holds " + mark)) << "a mark carried to another file is taken as it stands, and said: " << taken.out;

    // A directory is all that is in it; what is beside it is as it is.
    fs::create_directories(p.at / "deploy");
    write(p.at / "deploy/.env", std::format("API_KEY={}\n", kKey));
    write(p.at / "deploy/site.conf", std::format("API_KEY={}\n", kKey));
    const auto [third, in] = ran(luban, p.at, {"read", "deploy/.env", ";", "read", "deploy/site.conf"}, {"--agent", "--hide-secrets-in", "deploy/"});
    expect(!in.contains(kKey) && in.contains(mark) && eq(luban.of(third).branches[0].marked, Words{"deploy/.env", "deploy/site.conf"})) << in;
    const auto [fourth, beside] = ran(luban, p.at, {"read", ".env"}, {"--agent", "--hide-secrets-in", "deploy/"});
    expect(beside.contains(kKey)) << beside;
}};

// What is hidden from an agent is hidden from what it asks for, which may be given less, and from there to the person.
UTest Secrets__WhatIsHiddenFromAnAgentIsHiddenFromWhatItAsksFor{"Secrets.WhatIsHiddenFromAnAgentIsHiddenFromWhatItAsksFor", tag{"secrets"}, clause{"RUN-SECRETS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto [first, seen] = ran(luban, p.at, {"read", ".env"}, {"--agent", "--hide-secrets-in", ".env"});
    const auto mark = mark_in(seen);

    const auto inner = luban.home.root / "inner.toml";
    write(inner, std::format("program = {}\nagent = true\nhide_secrets_in = [\"local.env\"]\n",
                             Json(agent("does", {"read", ".env", ";", "read", "local.env", ";", "write", ".env", std::format("API_KEY={}\nMODE=c\n", mark)})).dump()));
    const auto outer = first + 1;
    const auto [run, out] = ran(luban, p.at, {"luban", "run", "--from", luban::plain(inner.string()), ";", "luban", "take", std::to_string(outer + 1), "--yes", "--ignored",
                                              ";", "read", ".env"}, {"--agent", "--hide-secrets-in", ".env"});
    expect(fatal(eq(luban.runs(true).size(), 3uz))) << out;
    expect(out.contains(std::format("API_KEY={}\nMODE=c", mark)) && !out.contains(kKey)) << out;
    expect(eq(luban.of(outer).hide_secrets_in, Words{".env"}) && eq(luban.of(outer + 1).hide_secrets_in, Words{"local.env", ".env"}));
    const auto taken = luban({"take", std::to_string(outer), "--ignored", "--yes"});
    expect(eq(taken.status, 0)) << taken.err;
    expect(eq(read(p.at / ".env"), std::format("API_KEY={}\nMODE=c\n", kKey))) << read(p.at / ".env");
}};

// Whether a file is as it is elsewhere is said to whoever works there, and to whoever takes.
UTest Secrets__WhichFilesHaveMarksIsSaid{"Secrets.WhichFilesHaveMarksIsSaid", tag{"secrets"}, clause{"RUN-SECRETS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    const auto [run, me] = ran(luban, p.at, {"luban", "me", "--json", ";", "write", "all.zip", "PK\x03\x04 packed"}, kHiding);
    expect(me.contains("\"marked\":[\".env\",\"local.env\"]") && me.contains(".env, local.env has marks")) << me;
    const auto shown = luban({"show", std::to_string(run)});
    expect(shown.out.contains("with marks in") && shown.out.contains("local.env")) << shown.out;
    const auto taken = luban({"take", std::to_string(run), "--yes"});
    expect(eq(taken.status, 0) && taken.out.contains("all.zip is packed")) << taken.out << taken.err;
    // Where there is no branch, nothing can be hidden, and that is no run.
    auto words = agent("does", {"read", ".env"});
    words.insert_range(words.begin(), Words{"run", "--hide-secrets-in", ".env", "--"});
    auto how = luban.how(words);
    how.cwd = p.at;
    const auto here = os::process::run(how, os::process::bounds{.hard = 60s}).value();
    expect(here.status.shell_code() != 0 && here.err.contains("is for a branch") && !here.out.contains(kKey)) << here.out << here.err;
}};

// A run did not see the secrets in such a file: it neither removes them by taking nor puts their marks into the history.
UTest Secrets__WhatARunDidNotSeeIsNotLostByIt{"Secrets.WhatARunDidNotSeeIsNotLostByIt", tag{"secrets"}, clause{"RUN-SECRETS"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    fs::create_directories(p.at / "deploy");
    write(p.at / "deploy/key.env", std::format("API_KEY={}\n", kKey));
    const Words hiding {"--agent", "--hide-secrets-in", "local.env", "--hide-secrets-in", "deploy/"};
    const auto [removes, unused] = ran(luban, p.at, {"remove", "local.env", ";", "remove", "deploy", ";", "write", "more", "x\n"}, hiding);
    const auto first = luban({"take", std::to_string(removes), "--yes"});
    expect(eq(first.status, 0) && first.out.contains("local.env was removed by the run, which did not see its secrets: it stays")) << first.out << first.err;
    expect(read(p.at / "local.env").contains(kKey) && read(p.at / "deploy/key.env").contains(kKey) && eq(read(p.at / "more"), "x\n"));

    const auto [empties, none] = ran(luban, p.at, {"write", "local.env", "SIZE=3\n"}, hiding);
    const auto second = luban({"take", std::to_string(empties), "--yes"});
    expect(eq(second.status, 0) && second.out.contains("no longer holds 1 of the secrets it has here")) << second.out << second.err;
    write(p.at / "local.env", std::format("LOCAL_KEY={}\nSIZE=1\n", kKey));

    // Committed, the marks would be in the history of the project, and in place of the keys in its files.
    const auto [commits, nothing] = ran(luban, p.at, {"git", "add", "-f", "local.env", ";", "git", "commit", "-q", "-m", "the run's"}, hiding);
    const auto head = git(p.at, {"rev-parse", "HEAD"});
    const auto refused = luban({"take", std::to_string(commits), "--yes"});
    expect(eq(refused.status, 1) && refused.err.contains("local.env was committed with marks in place of secrets") && refused.err.contains("--marks")) << refused.out << refused.err;
    expect(eq(git(p.at, {"rev-parse", "HEAD"}), head) && read(p.at / "local.env").contains(kKey) && git(p.at, {"for-each-ref", "refs/luban"}).empty());
    const auto as_it_is = luban({"take", std::to_string(commits), "--yes", "--marks"});
    expect(eq(as_it_is.status, 0) && ne(git(p.at, {"rev-parse", "HEAD"}), head) && read(p.at / "local.env").contains(kKey)) << as_it_is.out << as_it_is.err << read(p.at / "local.env");
}};

// What git has is in every clone. What was written since is not, and what a name leads to is the file it is of.
UTest Secrets__WhatIsHiddenIsWhatNobodyElseHas{"Secrets.WhatIsHiddenIsWhatNobodyElseHas", tag{"secrets"}, clause{"RUN-SECRETS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    write(p.at / "example.env", std::format("SAMPLE_KEY={}\nNEW_KEY={}\npassword: letmein\n", kShown, kKey));
    const auto [run, seen] = ran(luban, p.at, {"read", "example.env"}, {"--agent", "--hide-secrets-in", "example.env"});
    expect(seen.contains(kShown) && !seen.contains(kKey) && !seen.contains("letmein") && seen.contains("NEW_KEY=<secret:")) << seen;
    expect(seen.contains("example.env holds secrets that git has as well")) << seen;

    write(p.at / "keys/real.env", std::format("API_KEY={}\n", kKey));
    std::error_code wrong;
    fs::create_symlink("keys/real.env", p.at / "link.env", wrong);
    if (wrong) return;    // this system makes no link here
    const auto [through, linked] = ran(luban, p.at, {"read", "link.env"}, {"--agent", "--hide-secrets-in", "link.env"});
    expect(!linked.contains(kKey) && linked.contains("API_KEY=<secret:") && eq(luban.of(through).hide_secrets_in, Words{"link.env", "/keys/real.env"})) << linked;
    expect(!linked.contains("link.env has no secret")) << "what it leads to is what was meant: " << linked;
    write(luban.here / "beside.env", std::format("API_KEY={}\n", kKey));
    fs::create_symlink(luban.here / "beside.env", p.at / "out.env");
    const auto [out, leads] = ran(luban, p.at, {"where"}, {"--agent", "--hide-secrets-in", "out.env"});
    expect(leads.contains("out.env leads out of the project") && !leads.contains("out.env has no secret")) << leads;
    // Only what is hidden is named: nothing is shown again by a name.
    auto words = agent("exit", {"0"});
    words.insert_range(words.begin(), Words{"run", "--agent", "--hide-secrets-in", "!.env", "--"});
    auto how = luban.how(words);
    how.cwd = p.at;
    const auto shows = os::process::run(how, os::process::bounds{.hard = 60s}).value();
    expect(ne(shows.status.shell_code(), 0) && shows.err.contains("names what is hidden")) << shows.err;
}};

// It is hidden from all that comes of it, also where one between has no branch of its own.
UTest Secrets__WhatIsHiddenStaysHiddenBeneathOneWithoutABranch{"Secrets.WhatIsHiddenStaysHiddenBeneathOneWithoutABranch", tag{"secrets"}, clause{"RUN-SECRETS"}, [] {
    const Luban luban;
    const Project p{luban.here / "app"};
    Words inner {"luban", "run", "--agent", "--branch", "--"};
    inner.append_range(agent("does", {"read", ".env"}));
    Words between {"luban", "run", "--"};
    between.append_range(agent("does", inner));
    const auto [run, seen] = ran(luban, p.at, between, {"--agent", "--hide-secrets-in", ".env"});
    expect(fatal(eq(luban.runs(true).size(), 3uz))) << seen;
    expect(luban.of(run - 1).branches.empty() && eq(luban.of(run - 1).hide_secrets_in, Words{".env"}) && eq(luban.of(run).hide_secrets_in, Words{".env"}));
    expect(!seen.contains(kKey) && seen.contains("API_KEY=<secret:")) << seen;
}};

// A key in the words of a program is a key wherever they are read.
UTest Secrets__TheWordsOfAProgramAreToldWithoutThem{"Secrets.TheWordsOfAProgramAreToldWithoutThem", tag{"secrets"}, clause{"RUN-SECRETS"}, [] {
    const Luban luban;
    Words words {"run", "--"};
    words.append_range(agent("does", {"write", "x", kKey}));
    expect(eq(luban(words).status, 0) && read(luban.here / "x").contains(kKey)) << "the program itself has them as they are";
    for (const Words& tells : {Words{"ps", "--all"}, Words{"ps", "--all", "--json"}, Words{"show", "1"}, Words{"show", "1", "--json"}}) {
        const auto said = luban(tells);
        expect(eq(said.status, 0) && !said.out.contains(kKey)) << said.out;
    }
}};

namespace {

// A project with one password, which nothing but the name before it gives away.
const std::string kWord = "hunter2horse9";
struct Login : Project {
    explicit Login(const fs::path& where) : Project(where) { write(at / ".env", std::format("DB_PASSWORD={}\nMODE=a\n", kWord)); }
};
const Words kOfLogin {"--agent", "--hide-secrets-in", ".env"};
// The step by which a run starts another, on a branch of its own, that does this one step.
Words asks_for(Words step) {
    Words out {"luban", "run", "--agent", "--branch", "--"};
    out.append_range(agent("does", std::move(step)));
    return out;
}

}  // namespace

// Whoever has the mark can write other words around it: it is hidden by its value from all that comes of the run.
UTest Secrets__WhatIsHiddenStaysHiddenWhateverStandsAroundIt{"Secrets.WhatIsHiddenStaysHiddenWhateverStandsAroundIt", tag{"secrets"}, clause{"RUN-SECRETS"}, [] {
    const Luban luban;
    const Login p{luban.here / "app"};
    const auto mark = mark_in(ran(luban, p.at, {"read", ".env"}, kOfLogin).second);
    for (const auto& text : {std::format("note {}\n", mark), std::format("x{}y{}\n", mark, mark), std::format("API=no\n# {}\n", mark)}) {
        Words steps {"write", ".env", text, ";"};
        steps.append_range(asks_for({"read", ".env"}));
        const auto [run, seen] = ran(luban, p.at, steps, kOfLogin);
        expect(seen.contains(mark) && !seen.contains(kWord)) << text << seen;
    }
    // And with what makes it no text.
    Words nul {"zero", ".env", ";"};
    nul.append_range(asks_for({"read", ".env"}));
    const auto [binary, none] = ran(luban, p.at, nul, kOfLogin);
    expect(none.contains(mark) && !none.contains(kWord)) << none;
    // Nor does it come back by what it asks for: one of them wrote around it, another took it out and was taken first, and
    // whoever kept what was hidden ended meanwhile.
    const auto outer = luban.runs(true).rbegin()->first + 1;
    const auto taken = luban::plain((luban.home.root / "taken").string()), on = luban::plain((luban.home.root / "on").string());
    auto       steps = asks_for({"write", ".env", std::format("note {}\n", mark)});
    steps.push_back(";");
    steps.append_range(asks_for({"write", ".env", "MODE=b\n"}));
    steps.append_range(Words{";", "luban", "take", std::to_string(outer + 2), "--yes", "--ignored", ";", "read", ".env", ";", "say", taken, ";", "await", on, ";",
                             "luban", "take", std::to_string(outer + 1), "--yes", "--ignored", "--theirs", ";", "read", ".env", ";", "luban", "diff", std::to_string(outer)});
    std::jthread ends {[&] {
        if (!eventually([&] { return fs::exists(taken); }, 60s)) return;
        luban.end("versions");
        write(on, ".");
    }};
    const auto [run, seen] = ran(luban, p.at, steps, kOfLogin);
    expect(eq(run, outer + 2) && seen.contains("MODE=b") && seen.contains("note " + mark) && !seen.contains(kWord)) << seen;
    // The person has it as it is.
    expect(eq(luban({"take", std::to_string(outer), "--yes", "--ignored"}).status, 0) && eq(read(p.at / ".env"), std::format("note {}\n", kWord))) << read(p.at / ".env");
}};

// One that hides less from itself than from what it asks for: that one has marks, and what it changed comes back whole.
UTest Secrets__OneMayHideWhatItSeesItself{"Secrets.OneMayHideWhatItSeesItself", tag{"secrets"}, clause{"RUN-SECRETS"}, clause{"RUN-SUB-AGENT"}, [] {
    const Luban luban;
    const Login p{luban.here / "app"};
    // Its steps are its own, not those of the one that asks: they are in a file.
    const auto inner = luban.home.root / "inner.toml";
    write(inner, std::format("program = {}\nagent = true\nfiles = \"branch\"\nhide_secrets_in = [\".env\"]\n", Json(agent("does", {"read", ".env", ";", "add", ".env", "MORE=1\n"})).dump()));
    const Words steps {"luban", "run", "--from", luban::plain(inner.string()), ";", "luban", "take", "2", "--yes", "--ignored", ";", "read", ".env"};
    const auto [run, seen] = ran(luban, p.at, steps, {"--agent", "--branch"});
    expect(seen.contains("DB_PASSWORD=<secret:") && !seen.contains(".env has no secret")) << seen;
    expect(seen.contains(std::format("DB_PASSWORD={}\nMODE=a\nMORE=1\n", kWord))) << "whoever asked has it as it was, with what was added: " << seen;
}};

// What lies in a directory that is named, or is found by a pattern, may be a link; and a name may go through one.
UTest Secrets__NamesAreFollowedThroughLinks{"Secrets.NamesAreFollowedThroughLinks", tag{"secrets"}, clause{"RUN-SECRETS"}, [] {
    const Luban luban;
    const Login p{luban.here / "app"};
    write(p.at / "private/real.env", std::format("DB_PASSWORD={}\n", kWord));
    fs::create_directories(p.at / "conf");
    std::error_code wrong;
    fs::create_symlink("../private/real.env", p.at / "conf/app.env", wrong);
    if (wrong) skip("this system makes no link here");
    fs::create_symlink("private/real.env", p.at / "prod.env");
    fs::create_directory_symlink("private", p.at / "current");
    // What is above a directory that is a link is above what that leads to.
    fs::create_directories(p.at / "private/sub");
    fs::create_directory_symlink("private/sub", p.at / "deep");
    fs::create_symlink("deep/../real.env", p.at / "up.env");
    for (const auto& name : {"conf/", "prod*", "current/real.env", "current", "conf/app.env", "up.env"}) {
        const auto [run, seen] = ran(luban, p.at, {"read", "conf/app.env", ";", "read", "private/real.env", ";", "read", "prod.env"}, {"--agent", "--hide-secrets-in", name});
        expect(!seen.contains(kWord) && seen.contains("DB_PASSWORD=<secret:") && !seen.contains("has no secret")) << name << ": " << seen;
        expect(luban.of(run).branches[0].marked == Words{"private/real.env"} && std::ranges::contains(luban.of(run).hide_secrets_in, "/private/real.env") == (std::string_view{name} != "current")) << name;
    }
}};

// What was given to git and is in no commit is in the repository a run has: that is said, for it cannot be hidden there.
UTest Secrets__WhatGitWasGivenIsSaid{"Secrets.WhatGitWasGivenIsSaid", tag{"secrets"}, clause{"RUN-SECRETS"}, [] {
    const Luban luban;
    const Login p{luban.here / "app"};
    write(p.at / "example.env", std::format("DB_PASSWORD={}\n", kWord));
    const Words hiding {"--agent", "--hide-secrets-in", "example.env"};
    expect(!ran(luban, p.at, {"where"}, hiding).second.contains("was given to git")) << "it is in the directory only";
    git(p.at, {"add", "example.env"});
    const auto staged = ran(luban, p.at, {"read", "example.env"}, hiding).second;
    expect(staged.contains("example.env was given to git with its secrets") && !staged.contains(kWord)) << staged;
    git(p.at, {"stash", "push", "-q"});
    write(p.at / "example.env", std::format("DB_PASSWORD={}\nA=1\n", kWord));
    expect(ran(luban, p.at, {"where"}, hiding).second.contains("example.env was given to git with its secrets")) << "by a stash as well";
}};

// Every commit that comes is one of the project's history: also one whose marks the next takes out, and what is said of it.
UTest Secrets__NoCommitBringsAMark{"Secrets.NoCommitBringsAMark", tag{"secrets"}, clause{"RUN-SECRETS"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Login p{luban.here / "app"};
    write(p.at / "local.env", std::format("DB_PASSWORD={}\n", kWord));
    const Words hiding {"--agent", "--hide-secrets-in", "local.env"};
    const auto mark = mark_in(ran(luban, p.at, {"read", "local.env"}, hiding).second);
    const auto [both, unused] = ran(luban, p.at, {"write", "setting", "a = " + mark + "\n", ";", "git", "add", "setting", ";", "git", "commit", "-q", "-m", "one", ";",
                                                  "write", "setting", "a = 1\n", ";", "git", "commit", "-q", "-a", "-m", "two"}, hiding);
    const auto files = luban({"take", std::to_string(both), "--yes"});
    expect(eq(files.status, 1) && files.err.contains("setting was committed with marks in place of secrets")) << files.out << files.err;
    const auto [says, none] = ran(luban, p.at, {"write", "other", "x\n", ";", "git", "add", "other", ";", "git", "commit", "-q", "-m", "with " + mark}, hiding);
    const auto message = luban({"take", std::to_string(says), "--yes"});
    expect(eq(message.status, 1) && message.err.contains("has marks in what it says")) << message.out << message.err;
    const auto [tags, no] = ran(luban, p.at, {"git", "commit", "-q", "--allow-empty", "-m", "three", ";", "git", "tag", "-a", "v1", "-m", "the password is " + mark}, hiding);
    const auto tag = luban({"take", std::to_string(tags), "--yes"});
    expect(eq(tag.status, 1) && tag.err.contains("tag v1 has marks in what it says") && git(p.at, {"tag"}).empty()) << tag.out << tag.err;
    const auto [plain, nothing] = ran(luban, p.at, {"write", "other", "x\n", ";", "git", "add", "other", ";", "git", "commit", "-q", "-m", "no <secret:key:0000>"}, hiding);
    const auto taken = luban({"take", std::to_string(plain), "--yes"});
    expect(eq(taken.status, 0)) << "one that stands for none of its secrets is a text like any: " << taken.err;
    // Also where the commits cannot come to the branch, and would be left for whoever takes to join.
    const auto [aside, one] = ran(luban, p.at, {"write", "setting", "a = " + mark + "\n", ";", "git", "add", "setting", ";", "git", "commit", "-q", "-m", "aside"}, hiding);
    git(p.at, {"commit", "-q", "--allow-empty", "-m", "here as well"});
    git(p.at, {"checkout", "-q", "-b", "elsewhere"});
    const auto left = luban({"take", std::to_string(aside), "--yes"});
    expect(eq(left.status, 1) && left.err.contains("setting was committed with marks") && git(p.at, {"for-each-ref", "refs/luban"}).empty()) << left.out << left.err;
}};

// All that a run was not shown is known as long as its branch is there: what one it started took out, whoever kept it ended since,
// and what came with the changes of another.
UTest Secrets__WhatWasTakenOutStaysHidden{"Secrets.WhatWasTakenOutStaysHidden", tag{"secrets"}, clause{"RUN-SECRETS"}, clause{"RUN-SUB-AGENT"}, [] {
    const Luban luban;
    const Login p{luban.here / "app"};
    write(p.at / "db.env", std::format("DB_PASSWORD={}\nMODE=a\n", kWord));    // no history has it yet, and git does not ignore it
    write(p.at / "two.env", "API_PASSWORD=zebra4stripes77\n");
    const Words hiding {"--agent", "--hide-secrets-in", "db.env"};
    const auto  mark = mark_in(ran(luban, p.at, {"read", "db.env"}, hiding).second);
    const auto  outer = luban.runs(true).rbegin()->first + 1;
    const auto  taken = luban::plain((luban.home.root / "taken").string()), on = luban::plain((luban.home.root / "on").string());
    auto        steps = asks_for({"write", "db.env", "MODE=a\n"});
    steps.append_range(Words{";", "luban", "take", std::to_string(outer + 1), "--yes", ";", "say", taken, ";", "await", on, ";", "luban", "diff", std::to_string(outer)});
    std::jthread ends {[&] {
        if (!eventually([&] { return fs::exists(taken); }, 60s)) return;
        luban.end("versions");
        write(on, ".");
    }};
    const auto seen = ran(luban, p.at, steps, hiding).second;
    expect(seen.contains("-DB_PASSWORD=" + mark) && !seen.contains(kWord)) << seen;
    // It wrote the mark of what is there no more: that is said, and it is put back where it stands.
    const auto told = luban({"take", std::to_string(outer), "--yes"});
    expect(eq(told.status, 0) && told.out.contains("db.env no longer holds 1 of the secrets it has here")) << told.out << told.err;

    // What one it started wrote down is a secret to the next, whatever it writes around the mark of it.
    const auto zebra = mark_in(ran(luban, p.at, {"read", "two.env"}, {"--agent", "--hide-secrets-in", "two.env"}).second);
    const auto next  = luban.runs(true).rbegin()->first + 1;
    auto       more  = asks_for({"write", "db.env", "API_PASSWORD=zebra4stripes77\n"});
    more.append_range(Words{";", "luban", "take", std::to_string(next + 1), "--yes", ";", "write", "db.env", std::format("note {}\n", zebra), ";"});
    more.append_range(asks_for({"read", "db.env"}));
    const auto third = ran(luban, p.at, more, hiding).second;
    expect(third.contains("note " + zebra) && !third.contains("note zebra")) << third;
}};

// The person is told what is lost and what holds a mark also where the run saw the file change under its hands.
UTest Secrets__WhatAChildTookOutIsSaidToThePerson{"Secrets.WhatAChildTookOutIsSaidToThePerson", tag{"secrets"}, clause{"RUN-SECRETS"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Login p{luban.here / "app"};
    write(p.at / ".env", std::format("DB_PASSWORD={}\nAPI_PASSWORD=zebra4stripes77\n", kWord));
    write(p.at / "one.env", std::format("DB_PASSWORD={}\n", kWord));
    const auto mark = mark_in(ran(luban, p.at, {"read", "one.env"}, {"--agent", "--hide-secrets-in", "one.env"}).second);
    const auto with = [&](Words last) {
        const auto outer = luban.runs(true).rbegin()->first + 1;
        auto       steps = asks_for({"without", ".env", "DB_PASSWORD"});
        steps.append_range(Words{";", "luban", "take", std::to_string(outer + 1), "--yes", "--ignored", ";", "write", "setting", std::format("password = {}\n", mark)});
        steps.append_range(last);
        ran(luban, p.at, steps, kOfLogin);
        return luban({"take", std::to_string(outer), "--yes", "--ignored"});
    };
    const auto committed = with({";", "git", "add", "setting", ";", "git", "commit", "-q", "-m", "s"});
    expect(eq(committed.status, 1) && committed.err.contains("setting was committed with marks")) << committed.out << committed.err;
    const auto written = with({});
    expect(eq(written.status, 0) && written.out.contains(".env no longer holds 1 of the secrets it has here") && written.out.contains("setting holds " + mark)) << written.out << written.err;
    expect(!written.out.contains(".git/")) << "what is a repository's own is not taken, and not told: " << written.out;
}};

// A file that stays leaves no room for a directory of its name: what is in that is not left without a word.
UTest Secrets__AFileThatBecameADirectoryIsSaid{"Secrets.AFileThatBecameADirectoryIsSaid", tag{"secrets"}, clause{"RUN-SECRETS"}, clause{"RUN-CONFLICT"}, [] {
    const Luban luban;
    const Login p{luban.here / "app"};
    write(p.at / "local.env", std::format("DB_PASSWORD={}\n", kWord));
    const auto [run, unused] = ran(luban, p.at, {"remove", "local.env", ";", "write", "local.env/notes", "work\n", ";", "write", "more", "x\n"}, {"--agent", "--hide-secrets-in", "local.env"});
    for (const Words& how : {Words{"--yes"}, Words{"--yes", "--theirs"}}) {
        Words words {"take", std::to_string(run)};
        words.append_range(how);
        const auto refused = luban(words);
        expect(eq(refused.status, 1) && refused.err.contains("local.env is a directory in the run, and a file with secrets here, which stays") && refused.err.contains("--mine")) << refused.out << refused.err;
        expect(!fs::exists(p.at / "more") && read(p.at / "local.env").contains(kWord));
    }
    const auto mine = luban({"take", std::to_string(run), "--yes", "--mine"});
    expect(eq(mine.status, 0) && eq(read(p.at / "more"), "x\n") && read(p.at / "local.env").contains(kWord)) << mine.err;
}};

// Of a file as large as any it is said what became of its secrets; and only of what is taken.
UTest Secrets__WhatIsSaidIsOfWhatIsTaken{"Secrets.WhatIsSaidIsOfWhatIsTaken", tag{"secrets"}, clause{"RUN-SECRETS"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const Login p{luban.here / "app"};
    std::string large;
    while (large.size() < (5u << 20)) large += "0123456789 0123456789 0123456789 0123456789 0123456789 0123456789 \n";
    write(p.at / "large.env", large + std::format("DB_PASSWORD={}\n", kWord));
    const Words hiding {"--agent", "--hide-secrets-in", "large.env", "--hide-secrets-in", ".env"};
    const auto mark = mark_in(ran(luban, p.at, {"read", ".env"}, hiding).second);
    const auto [run, unused] = ran(luban, p.at, {"copy", "large.env", "copy", ";", "without", "large.env", "DB_PASSWORD", ";", "write", ".env", "MODE=b\n"}, hiding);
    const auto taken = luban({"take", std::to_string(run), "--yes"});
    expect(eq(taken.status, 0) && taken.out.contains("copy holds " + mark) && taken.out.contains("large.env no longer holds 1 of the secrets")) << taken.out.substr(0, 2000) << taken.err;
    expect(!std::ranges::contains(lines(taken.out), true, [](const std::string& l) { return l.starts_with(".env no longer"); })) << "it is git's to ignore, and is not taken: " << taken.out;
}};

// A directory that holds a file the run did not see whole does not become something else by taking.
UTest Secrets__ADirectoryOfWhatStaysStays{"Secrets.ADirectoryOfWhatStaysStays", tag{"secrets"}, clause{"RUN-SECRETS"}, clause{"RUN-CONFLICT"}, [] {
    const Luban luban;
    const Login p{luban.here / "app"};
    write(p.at / "conf/key", std::format("DB_PASSWORD={}\n", kWord));
    const auto [run, unused] = ran(luban, p.at, {"remove", "conf", ";", "write", "conf", "a file\n", ";", "write", "more", "x\n"}, {"--agent", "--hide-secrets-in", "conf/"});
    for (const Words& how : {Words{"--yes"}, Words{"--yes", "--theirs"}}) {
        Words words {"take", std::to_string(run)};
        words.append_range(how);
        const auto refused = luban(words);
        expect(eq(refused.status, 1) && refused.err.contains("conf is no directory any more in the run, and holds conf/key here") && refused.err.contains("--mine") && !refused.err.contains("--theirs takes")) << refused.err;
        expect(!fs::exists(p.at / "more"));
    }
    const auto mine = luban({"take", std::to_string(run), "--yes", "--mine"});
    expect(eq(mine.status, 0) && eq(read(p.at / "more"), "x\n") && read(p.at / "conf/key").contains(kWord)) << mine.err;
}};
