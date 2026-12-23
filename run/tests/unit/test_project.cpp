// Where a project begins: by the names git leaves, without git.
import std;
import luban.run.home;
import luban.run.project;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;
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
    write(p.top / "tree/.git", std::format("gitdir: {}\n", p.at("app/.git/worktrees/tree")));
    fs::create_directories(p.top / "tree/src");
    expect(eq(p.of("tree/src"), (Names{p.at("tree"), p.at("app/.git")})));
    // A submodule, whose repository is in the one above it, by a relative name.
    repository(p.top / "app/.git/modules/lib");
    write(p.top / "app/deep/lib/.git", "gitdir: ../../.git/modules/lib\r\n");
    expect(eq(p.of("app/deep/lib"), (Names{p.at("app/deep/lib"), p.at("app/.git/modules/lib")})));
    // A repository beside its files, and beneath them.
    write(p.top / "beneath/.git", "gitdir: repository\n");
    repository(p.top / "beneath/repository");
    expect(eq(p.of("beneath"), Names{p.at("beneath")}));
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
