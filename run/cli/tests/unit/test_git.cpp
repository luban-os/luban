// What is said to git, and to the shell it starts the other side with.
import std;
import luban.run.git;
import luban.run.places;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;

UTest Git__WordsComeThroughAShellAsTheyAre{"Git.WordsComeThroughAShellAsTheyAre", tag{"run"}, clause{"RUN-TAKE"}, [] {
    expect(eq(for_a_shell({"git", "a b", "", "it's", "$HOME;`x`\\"}), "'git' 'a b' '' 'it'\\''s' '$HOME;`x`\\'"));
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
    expect(eq(of("[]", R"([{"at": "/x", "moved": true}])"), "commits or branches"));
}};
