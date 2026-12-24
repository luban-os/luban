// A project's keys and a run on a branch. The files are as they are, unless whoever starts the run names those whose
// secrets it is to have as marks; the person's directory and what is taken into it keep the keys.
import std;
import luban.run.test;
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
    expect(eq(std::string{run::name_of(luban.of(first).outcome)}, "none")) << "what was given and not touched is no change";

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
    const auto [run, out] = ran(luban, p.at, {"luban", "run", "--from", run::plain(inner.string()), ";", "luban", "take", std::to_string(outer + 1), "--yes", "--ignored",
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
    expect(!linked.contains(kKey) && linked.contains("API_KEY=<secret:") && std::ranges::contains(luban.of(through).hide_secrets_in, "keys/real.env")) << linked;
    write(luban.here / "beside.env", std::format("API_KEY={}\n", kKey));
    fs::create_symlink(luban.here / "beside.env", p.at / "out.env");
    const auto [out, leads] = ran(luban, p.at, {"where"}, {"--agent", "--hide-secrets-in", "out.env"});
    expect(luban({"show", std::to_string(out)}).out.contains("out.env leads out of the project")) << leads;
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
