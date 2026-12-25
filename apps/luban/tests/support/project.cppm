// A project of git's, and a person who has agents work on branches of it: what the cases of branches share.
export module luban.test.project;

import std;
export import luban.test;
import mcpplibs.os.fs;

export namespace testing {

using Words = std::vector<std::string>;

// A project with one commit, and a file nobody has committed.
struct Project {
    fs::path at;
    explicit Project(const fs::path& where) : at(where) {
        fs::create_directories(at);
        git(at, {"init", "-q"});
        write(at / ".gitignore", "built/\n.env\n");
        write(at / "src/lines", "one\ntwo\nthree\nfour\nfive\nsix\nseven\n");
        write(at / "src/other", "other\n");
        write(at / ".env", "KEY=mine\n");
        git(at, {"add", "."});
        git(at, {"commit", "-q", "-m", "first"});
        write(at / "notes", "mine, and in no commit\n");
    }
    std::string said(Words words) const { return git(at, std::move(words)); }
    std::string text(std::string_view file) const { return read(at / file); }
    bool        whole() const { return program("git", at, {"fsck", "--strict"}).status == 0; }
    // What is in it, but for what the repository keeps and when a file was written.
    std::map<std::string, std::string> files() const {
        auto out = shape(at);
        std::erase_if(out, [](const auto& f) { return f.first == ".git" || f.first.starts_with(".git/"); });
        for (auto& [_, is] : out)
            if (is != "directory" && !is.starts_with("-> ")) is.erase(0, is.find(' ') + 1);
        return out;
    }
    // What is not committed, a line for each.
    std::string open() const { return said({"status", "--short", "-uall"}); }
};

// `luban run --branch` of an agent that does these steps in `at`; its run's number.
RunId works(const Luban& luban, const fs::path& at, Words steps, Words options = {"--branch"}) {
    auto words = agent("does", std::move(steps));
    options.insert(options.begin(), "run");
    options.push_back("--");
    words.insert_range(words.begin(), options);
    auto how = luban.how(words);
    how.cwd = at;
    const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(done.has_value() && eq(done->status.shell_code(), 0))) << (done ? done->out + done->err : "it was not started");
    return luban.runs(true).rbegin()->first;
}

Said decide(const Luban& luban, const char* what, RunId run, Words options = {"--yes"}) {
    options.insert(options.begin(), {what, std::to_string(run)});
    return luban(options);
}

// The files a run changed, as `luban diff` lists them.
Words changed(const Luban& luban, RunId run) {
    const auto said = luban({"diff", std::to_string(run), "--json"});
    const auto json = Json::parse(said.out, nullptr, false);
    expect(fatal(json.is_object() && json.contains("files"))) << said.out << said.err;
    Words out;
    for (const auto& f : json["files"]) out.push_back(std::format("{} {}", f.value("what", ""), f.value("path", "")));
    return out;
}

std::string outcome(const Luban& luban, RunId run) { return std::string{luban::name_of(luban.of(run).outcome)}; }
std::uint64_t changed_of(const Luban& luban, RunId run) { return luban.of(run).branches.front().changed.value_or(0); }

}  // namespace testing
