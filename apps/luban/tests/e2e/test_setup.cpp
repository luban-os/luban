// What luban keeps of a person's goes when they say so, and not before they were told what cannot be had again.
import std;
import luban.test;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace testing;

namespace {

using Words = std::vector<std::string>;

}  // namespace

UTest Setup__UndoLeavesNothingOfLubans{"Setup.UndoLeavesNothingOfLubans", tag{"run"}, clause{"RUN-GONE"}, [] {
    Luban luban;
    // What an administrator prepared here is for every case: nobody finds a way to be one.
    luban.more.emplace_back("PATH", luban.here.string());
    write(luban.here / "app/file", "original\n");
    write(luban.home.environments() / "mine.toml", "like = \"direct\"\n");
    Words made {"agent", "new", "dev", "--"}, goes_on {"run", "--detach", "--"}, changes {"run", "--branch", "--"};
    made.append_range(agent("exit", {"0"}));
    goes_on.append_range(agent("does", {"await", (luban.here / "never").string()}));
    changes.append_range(agent("does", {"write", "file", "changed\n"}));
    auto in_app = luban.how(changes);
    in_app.cwd  = luban.here / "app";
    expect(eq(luban(made).status, 0) && eq(luban({"remember", "--shared", "one thing"}).status, 0) && eq(luban({"notify", "another"}).status, 0));
    expect(os::process::run(in_app).has_value() && eq(luban(goes_on).status, 0));
    // What runs is ended by whoever says that.
    const auto runs = luban({"setup", "--undo", "--yes"});
    expect(ne(runs.status, 0) && runs.err.contains("still runs") && runs.err.contains("luban stop --all") && fs::exists(luban.home.root)) << runs.out << runs.err;
    expect(eq(luban({"stop", "--all", "--now"}).status, 0));
    // A person is told what goes, and nobody else is taken for them.
    const auto asked = luban({"setup", "--undo"});
    expect(ne(asked.status, 0) && asked.err.contains("--yes") && fs::exists(luban.home.root)) << asked.out << asked.err;
    expect(asked.out.contains("what run 1 changed") && asked.out.contains("dev") && asked.out.contains("environments/mine")) << asked.out;
    // Whatever else is in the directory is not luban's to remove.
    write(luban.home.root / "letter", "of the person\n");
    const auto kept = luban({"setup", "--undo", "--yes"});
    expect(ne(kept.status, 0) && kept.err.contains("letter") && eq(read(luban.home.root / "letter"), "of the person\n")) << kept.err;
    std::error_code none;
    std::vector<std::string> left;
    for (const auto& one : fs::directory_iterator{luban.home.root, none}) left.push_back(one.path().filename().string());
    expect(eq(left, Words{"letter"}));
    fs::remove(luban.home.root / "letter");
    // Luban is as on its first day, and goes again.
    expect(eq(luban([&] { Words w {"run", "--"}; w.append_range(agent("exit", {"0"})); return w; }()).status, 0) && !luban({"agent"}).out.contains("dev"));
    static_cast<void>(luban({"setup", "--undo", "--yes"}));
    expect(!fs::exists(luban.home.root));
    expect(eq(read(luban.here / "app/file"), "original\n"));
}};

// What a person chooses may be the first thing luban keeps of theirs.
UTest Setup__ItIsChosenBeforeAnythingElseIsThere{"Setup.ItIsChosenBeforeAnythingElseIsThere", tag{"run"}, clause{"RUN-EXPERIMENTS"}, [] {
    for (const auto& [option, word] : {std::pair{"--try", "aflow"}, {"--language", "zh"}, {"--spare", "off"}}) {
        const Luban luban;
        fs::remove_all(luban.home.root);
        const auto said = luban({"setup", option, word});
        expect(eq(said.status, 0) && fs::exists(luban.home.root / "settings.toml")) << option << said.err;
    }
}};

// What is no more than tried is off, and in no list, until the person turns it on; no program in a run does.
UTest Setup__AnExperimentIsOffUntilItIsTurnedOn{"Setup.AnExperimentIsOffUntilItIsTurnedOn", tag{"run"}, clause{"RUN-EXPERIMENTS"}, [] {
    const Luban luban;
    write(luban.here / "flow.ts", "return 1\n");
    const auto runs  = [&](Words words) { return luban(std::move(words)); };
    const auto lists = [&](std::string_view word) { return runs({"help", "runs"}).out.contains(word) && runs({"help", "--json"}).out.contains(std::format("luban {}\"", word)); };
    const auto off   = runs({"aflow", "flow.ts"});
    expect(eq(off.status, 1) && off.err.contains("is an experiment, and is off") && off.err.contains("luban setup --try aflow") && !lists("aflow") && !lists("move")) << off.err;
    expect(ne(runs({"setup", "--try", "flying"}).status, 0) && ne(runs({"setup", "--try", ""}).status, 0));
    const auto inner = luban({"run", "--agent", "--in", "direct", "--", luban_command().back(), "setup", "--try", "aflow"});
    expect(ne(inner.status, 0) && !lists("aflow")) << inner.out << inner.err;
    expect(eq(runs({"setup", "--try", "aflow"}).status, 0) && eq(runs({"aflow", "flow.ts"}).status, 0) && lists("aflow") && !lists("move"));
    // Whoever asks in a run finds it there as well.
    const auto told = luban({"run", "--", luban_command().back(), "help", "--json"});
    expect(told.out.contains("aflow.run") && !told.out.contains("run.move")) << told.err;
    const auto both = runs({"setup", "--try", "move,aflow", "--json"});
    expect(eq(Json::parse(both.out, nullptr, false).value("try", Json{}), Json({"move", "aflow"})) && lists("move") && lists("aflow")) << both.out;
    expect(eq(runs({"setup", "--try", "none"}).status, 0) && !lists("aflow") && ne(runs({"aflow", "flow.ts"}).status, 0));
}};
