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
