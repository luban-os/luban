// Where a project begins: by the names git leaves, without git.
import std;
import luban.home;
import luban.environment.project;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
namespace fs = std::filesystem;

namespace {

void write(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}
// What git takes for a repository.
void repository(const fs::path& at) {
    write(at / "HEAD", "ref: refs/heads/main\n");
    fs::create_directories(at / "objects");
    fs::create_directories(at / "refs");
}

// In no repository: the directory a test runner gives may lie in this one.
struct Place {
    fs::path top {plain((fs::canonical(fs::temp_directory_path()) / std::format("luban-{:08x}{:08x}", std::random_device{}(), std::random_device{}())).string())};
    Home     home {top / "home/.luban"};
    Place() { fs::create_directories(top); }
    ~Place() {
        std::error_code ignored;
        fs::remove_all(top, ignored);
    }
    std::string at(std::string_view name) const { return plain((top / name).string()); }
    std::vector<std::string> of(std::string_view name) const {
        const auto found = project_of(at(name), home);
        if (!found) return {"refused: " + found.error().where + " " + found.error().what};
        return found->directories;
    }
    // Whether what it was found to have is its own by what lies there.
    bool known(std::string_view name) const {
        const auto found = project_of(at(name), home);
        return found && !found->one_sided;
    }
    bool refused(std::string_view name, std::string_view why) const { return of(name).front().starts_with("refused") && of(name).front().contains(why); }
};
using Names = std::vector<std::string>;

}  // namespace

UTest Project__ItBeginsWhereItsRepositoryDoes{"Project.ItBeginsWhereItsRepositoryDoes", tag{"run"}, clause{"RUN-PROJECT"}, [] {
    const Place p;
    fs::create_directories(p.home.root);
    repository(p.top / "app/.git");
    fs::create_directories(p.top / "app/src/deep");
    fs::create_directories(p.top / "plain/deep");
    for (const auto at : {"app", "app/src", "app/src/deep"}) expect(eq(p.of(at), Names{p.at("app")})) << at;
    expect(eq(p.of("plain/deep"), Names{p.at("plain/deep")}));
    // One git passes by, as git does.
    fs::create_directories(p.top / "app/src/.git");
    expect(eq(p.of("app/src"), Names{p.at("app")}));
    // The innermost one.
    repository(p.top / "app/other/.git");
    expect(eq(p.of("app/other"), Names{p.at("app/other")}));

    // A worktree, whose own directory lies in the repository of the project it is a tree of.
    repository(p.top / "app/.git/worktrees/tree");
    write(p.top / "app/.git/worktrees/tree/commondir", "../..\n");
    write(p.top / "app/.git/worktrees/tree/gitdir", p.at("tree/.git") + "\n");
    write(p.top / "tree/.git", std::format("gitdir: {}\n", p.at("app/.git/worktrees/tree")));
    fs::create_directories(p.top / "tree/src");
    expect(eq(p.of("tree/src"), (Names{p.at("tree"), p.at("app/.git")})) && p.known("tree"));
    // A submodule, whose repository is in the one above it, by a relative name.
    repository(p.top / "app/.git/modules/lib");
    write(p.top / "app/.git/modules/lib/config", "[core]\n\tbare = false\n\tworktree = ../../../deep/lib\n[remote \"origin\"]\n\turl = x\n");
    write(p.top / "app/deep/lib/.git", "gitdir: ../../.git/modules/lib\r\n");
    expect(eq(p.of("app/deep/lib"), (Names{p.at("app/deep/lib"), p.at("app/.git/modules/lib")})) && p.known("app/deep/lib"));
    // A repository beside its files, and beneath them.
    write(p.top / "beneath/.git", "gitdir: repository\n");
    repository(p.top / "beneath/repository");
    expect(eq(p.of("beneath"), Names{p.at("beneath")}) && p.known("beneath"));
}};

// A project may be anybody's, and say anything of where its repository is. Whether it is one of its working trees is that
// repository's to say.
UTest Project__ARepositoryElsewhereSaysWhoseItIs{"Project.ARepositoryElsewhereSaysWhoseItIs", tag{"run"}, clause{"RUN-PROJECT"}, clause{"RUN-NEVER-MORE"}, [] {
    const Place p;
    repository(p.top / "mine/.git");
    repository(p.top / "mine/.git/worktrees/tree");
    write(p.top / "mine/.git/worktrees/tree/commondir", "../..\n");
    write(p.top / "mine/.git/worktrees/tree/gitdir", p.at("tree/.git") + "\n");
    const auto claims = [&](std::string_view says) {
        write(p.top / "theirs/.git", std::format("gitdir: {}\n", says));
        return !p.known("theirs") && p.of("theirs").size() == 2;
    };
    expect(claims(p.at("mine/.git")) && claims("../mine/.git") && claims(p.at("mine/.git/worktrees/tree")));
    // One that is made in the project says of itself what it likes, and names that repository as the one it is of.
    repository(p.top / "theirs/made");
    write(p.top / "theirs/made/commondir", p.at("mine/.git") + "\n");
    write(p.top / "theirs/made/gitdir", p.at("theirs/.git") + "\n");
    write(p.top / "theirs/made/config", std::format("[core]\nworktree = {}\n", p.at("theirs")));
    expect(claims("made"));
    // What another tree of the repository is told by it is of that one.
    write(p.top / "mine/.git/config", std::format("[core]\n\tworktree = {}\n", p.at("mine")));
    expect(claims(p.at("mine/.git")));
    // It says so by git's own word, however that is written.
    for (const auto& line : {std::format("[core]\n\tworktree = {}\n", p.at("theirs")), std::format("[Core]\nbare=false\n  WorkTree=\"{}\" ; here\n", p.at("theirs")), std::string{"[core]\nworktree = ../../theirs\r\n"}}) {
        write(p.top / "mine/.git/config", line);
        write(p.top / "theirs/.git", std::format("gitdir: {}\n", p.at("mine/.git")));
        expect(p.known("theirs")) << line;
    }
    write(p.top / "mine/.git/config", std::format("[core \"x\"]\nworktree = {}\n[other]\nworktree = {}\n", p.at("theirs"), p.at("theirs")));
    expect(claims(p.at("mine/.git")));
    // A link says as little.
    std::error_code wrong;
    fs::create_directories(p.top / "linked");
    fs::create_directory_symlink(p.top / "mine/.git", p.top / "linked/.git", wrong);
    if (wrong) return;
    expect(eq(p.of("linked"), (Names{p.at("linked"), p.at("mine/.git")})) && !p.known("linked"));
}};

UTest Project__WhatCannotBeBranchedIsRefused{"Project.WhatCannotBeBranchedIsRefused", tag{"run"}, clause{"RUN-PROJECT"}, [] {
    const Place p;
    fs::create_directories(p.home.versions());
    fs::create_directories(p.top / "home/notes");
    expect(p.refused("home", "keeps its own files") && p.refused("home/.luban", "keeps its own files"));
    expect(p.refused("home/.luban/versions", "versions of other directories"));
    expect(eq(p.of("home/notes"), Names{p.at("home/notes")}));
    // The person's home as a repository would take luban's files along.
    repository(p.top / "home/.git");
    expect(p.refused("home/notes", "keeps its own files"));
    expect(p.refused("home/.git", "git directory itself") && p.refused("home/.git/refs", "git directory itself"));
    write(p.top / "lost/.git", "gitdir: ../nowhere\n");
    expect(p.refused("lost", "no git directory"));
    write(p.top / "odd/.git", "what is this\n");
    expect(p.refused("odd", "does not say where"));
    expect(p.refused("absent", "not a directory"));
}};

// By another spelling some systems have the same directory.
UTest Project__ARepositoryIsKnownByEverySpelling{"Project.ARepositoryIsKnownByEverySpelling", tag{"project"}, clause{"RUN-TAKE"}, [] {
    for (const auto& [path, name] : {std::pair<std::string_view, std::string_view>{"a/.Git/config", "a/.Git"}, {".GIT", ".GIT"}, {"git~1/hooks/x", "git~1"}, {"a/GIT~1", "a/GIT~1"}, {".git./x", ".git."},
                                     {".git /x", ".git "}, {"b/.git::$INDEX_ALLOCATION/x", "b/.git::$INDEX_ALLOCATION"}, {".g\u200cit/x", ".g\u200cit"}, {"\ufeff.git", "\ufeff.git"}})
        expect(eq(spelled_as_a_repository(path), name)) << path;
    for (const std::string_view path : {".git/config", "a/.git", ".gitignore", "a/.gitx/b", "git", "git~10", ".github/x", "g\u200cit/x", ""}) expect(spelled_as_a_repository(path).empty()) << path;
}};
