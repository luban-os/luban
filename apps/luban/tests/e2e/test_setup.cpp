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
    for (const auto& [option, word] : {std::pair{"--try", "move"}, {"--language", "zh"}, {"--spare", "off"}}) {
        const Luban luban;
        fs::remove_all(luban.home.root);
        const auto said = luban({"setup", option, word});
        expect(eq(said.status, 0) && fs::exists(luban.home.root / "settings.toml")) << option << said.err;
    }
}};

// What is no more than tried is off, and in no list, until the person turns it on; no program in a run does.
UTest Setup__AnExperimentIsOffUntilItIsTurnedOn{"Setup.AnExperimentIsOffUntilItIsTurnedOn", tag{"run"}, clause{"RUN-EXPERIMENTS"}, [] {
    const Luban luban;
    const auto runs  = [&](Words words) { return luban(std::move(words)); };
    const auto lists = [&] { return runs({"help", "runs"}).out.contains("move") && runs({"help", "--json"}).out.contains("luban move\""); };
    expect(!lists() && runs({"help", "move"}).out.contains("luban setup --try move"));
    expect(ne(runs({"setup", "--try", "flying"}).status, 0) && ne(runs({"setup", "--try", ""}).status, 0));
    const auto inner = luban({"run", "--agent", "--in", "direct", "--", luban_command().back(), "setup", "--try", "move"});
    expect(ne(inner.status, 0) && !lists()) << inner.out << inner.err;
    const auto on = runs({"setup", "--try", "move", "--json"});
    expect(eq(Json::parse(on.out, nullptr, false).value("try", Json{}), Json({"move"})) && lists()) << on.out;
    // Whoever asks in a run finds it there as well.
    const auto told = luban({"run", "--", luban_command().back(), "help", "--json"});
    expect(told.out.contains("run.move")) << told.err;
    expect(eq(runs({"setup", "--try", "none"}).status, 0) && !lists());
}};

// A settings file may name what is no experiment of this luban: that is read over, and asking for it says which there are.
UTest Setup__AWordThatIsNoExperimentIsReadOver{"Setup.AWordThatIsNoExperimentIsReadOver", tag{"run"}, clause{"RUN-EXPERIMENTS"}, [] {
    const Luban luban;
    write(luban.home.settings(), "try = [\"aflow\"]\n");
    const auto ps = luban({"ps"});
    expect(eq(ps.status, 0) && ps.err.empty()) << ps.err;
    const auto help = luban({"help", "move"});
    expect(eq(help.status, 0) && help.out.contains("luban setup --try move") && !help.out.contains("aflow")) << help.out << help.err;
    const auto asked = luban({"setup", "--try", "aflow"});
    expect(ne(asked.status, 0) && asked.err.contains("`aflow` is no experiment") && asked.err.contains("move, or none")) << asked.err;
    expect(eq(luban({"setup", "--try", "move"}).status, 0) && !read(luban.home.settings()).contains("aflow"));
}};
