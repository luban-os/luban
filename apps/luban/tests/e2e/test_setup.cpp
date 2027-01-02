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

// What has two sides is said with both of them, and is as luban has it until a person chooses; then it says who did.
UTest Tradeoff__APersonSeesBothSidesAndChooses{"Tradeoff.APersonSeesBothSidesAndChooses", tag{"run"}, clause{"RUN-TRADEOFF"}, [] {
    Luban      luban;
    const auto  one = [&](const std::string& name) { return Json::parse(luban({"tradeoff", name, "--json"}).out, nullptr, false); };
    const auto  all = luban({"tradeoff"});
    for (const auto* said : {"xfs.spare", "xfs.age", "xfs.size", "7d", "10G", "the next branch is there at once", "as much room on the disk"}) expect(all.out.contains(said)) << said << all.out << all.err;
    expect(!fs::exists(luban.home.settings()) && eq(one("xfs.spare").value("is", std::string{}), "off"));
    luban.more = {{"LUBAN_LANG", "zh"}};
    const auto chinese = luban({"tradeoff", "xfs.spare"});
    luban.more.clear();
    expect(chinese.out.contains("下一个分支立即就有") && chinese.out.contains("没有人") && luban({"tradeoff"}).out.contains("7d")) << chinese.out << chinese.err;

    const auto set = luban({"tradeoff", "set", "xfs.spare", "on"});
    expect(eq(set.status, 0) && set.out.contains("xfs.spare is on") && set.out.contains("as much room on the disk")) << set.out << set.err;
    const auto told = one("xfs.spare");
    expect(eq(told.value("is", std::string{}), "on") && told.value("chosen", false) && told.value("by", std::string{}).starts_with("person") && eq(told.value("was", std::string{}), "off")) << told.dump();
    expect(luban({"tradeoff", "xfs.spare"}).out.contains("luban tradeoff set xfs.spare default"));
    // The same by the words of setup.
    expect(eq(luban({"setup", "--spare", "off"}).status, 0) && eq(one("xfs.spare").value("is", std::string{}), "off"));

    // What the system prefers moves those nobody chose, and is told to what is started; whoever starts it has the last word.
    expect(eq(luban({"tradeoff", "set", "xfs.spare", "default"}).status, 0));
    const auto speed = luban({"tradeoff", "set", "luban.prefer", "speed"});
    expect(eq(speed.status, 0) && speed.out.contains("xfs.spare") && speed.out.contains("40G")) << speed.out << speed.err;
    expect(eq(one("xfs.spare").value("is", std::string{}), "on") && luban({"tradeoff", "xfs.spare"}).out.contains("it follows luban.prefer, which is speed"));
    const auto finds = [&](std::vector<std::string> options) {
        auto words = agent("does", {"variable", "KAL_RESOURCES"});
        options.insert(options.begin(), "run");
        options.push_back("--");
        words.insert_range(words.begin(), options);
        return luban(words).out;
    };
    expect(finds({}).contains("performance") && finds({"--in", "confined"}).contains("performance"));
    luban.more = {{"KAL_RESOURCES", "economy"}};
    expect(finds({}).contains("economy"));
    luban.more.clear();
    expect(eq(luban({"tradeoff", "set", "luban.prefer", "default"}).status, 0) && finds({}).contains("unset"));

    // What it cannot be is not written, and it says what it can.
    const auto before = read(luban.home.settings());
    const auto never  = luban({"tradeoff", "set", "xfs.age", "soon"});
    expect(ne(never.status, 0) && never.err.contains("cannot be `soon`") && never.err.contains("7d")) << never.err;
    const auto none = luban({"tradeoff", "set", "xfs.color", "red"});
    expect(ne(none.status, 0) && none.err.contains("luban tradeoff") && ne(luban({"tradeoff", "xfs.color"}).status, 0)) << none.err;
    expect(eq(read(luban.home.settings()), before));
    expect(eq(luban({"tradeoff", "set", "xfs.spare", "default"}).status, 0) && !read(luban.home.settings()).contains("xfs.spare"));
}};

// What a person wrote holds while it is so, and what they chose themselves stands before it.
UTest Tradeoff__ARuleChoosesWhileItIsSo{"Tradeoff.ARuleChoosesWhileItIsSo", tag{"run"}, clause{"RUN-RULES"}, [] {
    const Luban luban;
    const auto  is = [&](const std::string& name) { return Json::parse(luban({"tradeoff", name, "--json"}).out, nullptr, false); };
    expect(luban({"tradeoff", "rules"}).out.contains("There is no rule"));
    const auto wrong = luban({"tradeoff", "rule", "x", "--on", "run.started", "--if", "run.weather is fine", "--set", "xfs.spare=on"});
    expect(ne(wrong.status, 0) && wrong.err.contains("run.weather") && !fs::exists(luban.home.rules())) << wrong.err;
    const auto added = luban({"tradeoff", "rule", "those that count", "--on", "run.started", "--if", "run.command is *count*", "--set", "xfs.spare=on", "--set", "xfs.age=2d"});
    expect(eq(added.status, 0)) << added.err;

    RunId      id = 0;
    const auto at = luban.here / "a";
    auto       counts_on = luban.start({}, agent("count", {at.string()}), id);
    expect(eventually([&] { return is("xfs.spare").value("is", std::string{}) == "on"; }, 20s)) << is("xfs.spare").dump();
    expect(eq(is("xfs.spare").value("rule", std::string{}), "those that count") && eq(is("xfs.age").value("is", std::string{}), "2d"));
    const auto listed = luban({"tradeoff", "rules"});
    expect(listed.out.contains("holds") && listed.out.contains("xfs.age=2d, xfs.spare=on") && listed.out.contains("1 / 1")) << listed.out;
    expect(luban({"tradeoff"}).out.contains("those that count"));
    // Written otherwise while it holds, it is soon as it is written now.
    auto text = read(luban.home.rules());
    expect(fatal(text.contains("\"2d\"")));
    write(luban.home.rules(), text.replace(text.find("\"2d\""), 4, "\"4d\""));
    expect(eventually([&] { return is("xfs.age").value("is", std::string{}) == "4d"; }, 20s)) << is("xfs.age").dump();
    expect(eq(luban({"tradeoff", "set", "xfs.age", "3d"}).status, 0) && eq(is("xfs.age").value("is", std::string{}), "3d"));

    std::ofstream{at.string() + std::string{kEnough}} << ".";
    expect(eq(counts_on.wait()->shell_code(), 0));
    expect(eventually([&] { return is("xfs.spare").value("is", std::string{}) == "off"; }, 20s)) << is("xfs.spare").dump();
    const auto events = luban({"events"}).out;
    expect(events.contains("the trade-off xfs.spare is no longer on: the rule `those that count` holds no more") && !events.contains("xfs.age is no longer")) << events;
    expect(eq(luban({"tradeoff", "rule", "those that count", "--remove"}).status, 0) && luban({"tradeoff", "rules"}).out.contains("There is no rule"));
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
