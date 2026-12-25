// What is said to git, and to the shell it starts the other side with.
import std;
import luban.changes.git;
import luban.provision.places;
import luban.environment.project;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

UTest Git__WordsComeThroughAShellAsTheyAre{"Git.WordsComeThroughAShellAsTheyAre", tag{"run"}, clause{"RUN-TAKE"}, [] {
    expect(eq(for_a_shell({"git", "a b", "", "it's", "$HOME;`x`\\"}), "'git' 'a b' '' 'it'\\''s' '$HOME;`x`\\'"));
}};

// Whoever asks for git where a run worked may be any program in a run: it says no other words than these.
UTest Git__OnlyWhatTakingAsksIsAsked{"Git.OnlyWhatTakingAsksIsAsked", tag{"run"}, clause{"RUN-TAKE"}, clause{"RUN-NOT-ITS-HANDS"}, [] {
    using Words = std::vector<std::string>;
    const std::string commit(40, 'a'), other(64, 'b');
    const Words log {"log", "--no-show-signature", "--no-color", "--format=%h %s"};
    const Words stashes {"log", "-g", "--no-show-signature", "--no-color", "--format=%H %gs", "refs/stash", "--"};
    const auto more = [](Words words, Words rest) { words.append_range(rest); return words; };
    for (const auto& words : {Words{"upload-pack", "/x"}, Words{"diff", "--name-only", "-z", "--no-renames", "--no-ext-diff", "HEAD"}, Words{"ls-files", "-o", "-z"}, Words{"check-ignore", "-z", "--stdin"},
                              more(log, {commit, "--"}), more(log, {commit, "^" + other, "--"}), stashes})
        expect(is_asked_there(When::now, words)) << words.front();
    expect(is_asked_there(When::began, Words{"upload-pack", "/x"}) && is_asked_there(When::began, stashes) && !is_asked_there(When::now, more(stashes, {"x"})) && !is_asked_there(When::began, more(log, {commit, "--"})));
    for (const auto& words : {Words{}, Words{"upload-pack"}, Words{"upload-pack", "--x", "/x"}, Words{"-c", "alias.x=!sh", "x"}, Words{"diff", "--name-only", "-z", "--no-renames", "--no-ext-diff", "HEAD", "--output=/x"},
                              Words{"check-ignore", "-z", "--stdin", "--no-index"}, Words{"diff", "--ext-diff", "HEAD"}, more(log, {commit}), more(log, {commit, "--", "x"}), more(log, {"--output=/x", "--"}), more(log, {"HEAD", "--"}),
                              more(log, {commit, other, "--"}), Words{"log", "--output=/x", "--no-color", "--format=%h %s", commit, "--"}})
        expect(!is_asked_there(When::now, words)) << words.size();
}};

UTest Git__WhatIsARepositorysOwnIsTold{"Git.WhatIsARepositorysOwnIsTold", tag{"run"}, clause{"RUN-TAKE"}, [] {
    for (const auto own : {".git", ".git/HEAD", "lib/.git", "lib/.git/refs/heads/x"}) expect(of_a_repository(own)) << own;
    for (const auto not_own : {".gitignore", ".github/x", "a.git", "a.git/HEAD", "src/.gitkeep"}) expect(!of_a_repository(not_own)) << not_own;
}};

UTest Git__WhatARunChangedIsCounted{"Git.WhatARunChangedIsCounted", tag{"run"}, clause{"RUN-TAKE"}, [] {
    const auto of = [](std::string_view changes, std::string_view repositories) {
        return summary_of(Json::parse(std::format("{{\"places\": [{{\"changes\": {}}}], \"repositories\": {}}}", changes, repositories))).text;
    };
    expect(eq(of("[]", "[]"), ""));
    expect(eq(of(R"([{"path": "a", "what": "added"}, {"path": "d", "what": "added", "directory": true}, {"path": ".git/index", "what": "changed"}])", "[]"), "1 file"));
    expect(eq(of(R"([{"path": "a"}, {"path": "d/b"}])", R"([{"at": "/x", "moved": true}])"), "2 files and what is committed"));
    expect(eq(of("[]", R"([{"at": "/x", "moved": true}])"), "what is committed"));
}};
