// Parts that work something out of what they are given: two versions of a file are made one by what they say, and what came of the
// work of another is found to hold or not. They are beside the programs of luban, or in the environment it is installed in.
import std;
import luban.test;
import luban.test.project;
import mcpplibs.mtest;
import mcpplibs.os.env;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;

// Those luban comes with are built by a script (tools/ci/plugins.sh), and are not there for whoever builds this repository alone.
fs::path plugin_of(std::string_view interface, std::string_view name) {
    for (const auto& at : directories())
        if (const auto file = at / "plugins" / interface / std::format("{}.okso", name); fs::exists(file)) return file;
    if (std::getenv("LUBAN_E2E_PLUGINS")) expect(fatal(false)) << "the plugins are not beside " << directories().front().string();
    skip("the plugins luban comes with are not here (tools/ci/plugins.sh)");
    return {};
}

}  // namespace

UTest Plugin__AFileIsJoinedByWhatItSays{"Plugin.AFileIsJoinedByWhatItSays", tag{"branch"}, clause{"RUN-PLUGINS"}, clause{"RUN-CONFLICT"}, [] {
    static_cast<void>(plugin_of("luban.xfs.merging.Merging", "xfs-data"));
    Luban         luban;
    const Project p{luban.here / "app"};
    // In one line: whoever goes by the lines finds that both changed the same.
    write(p.at / "package.json", R"({"name": "app", "version": "1", "needs": {"a": "1", "c": "1"}})" "\n");
    p.said({"add", "package.json"});
    p.said({"commit", "-q", "-m", "second"});
    const auto of_the_run = R"({"name": "app", "version": "1", "needs": {"a": "2", "c": "1"}})" "\n", mine = R"({"name": "app", "version": "2", "needs": {"a": "1", "c": "1"}})" "\n";
    const auto run = works(luban, p.at, {"write", "package.json", of_the_run});
    write(p.at / "package.json", mine);
    // One that is no plugin is in the environment: it is said where it stands, and all goes on without it.
    const auto installed = luban.here / "lib";
    write(installed / "openkal/plugins/luban.xfs.merging.Merging/broken.okso", "no image\n");
    luban.end_services();
    luban.more.emplace_back("XLINGS_SUBOS_LIB", installed.string());
    const auto taken = decide(luban, "take", run);
    expect(fatal(eq(taken.status, 0))) << taken.err << luban.how_it_stands();
    expect(eq(p.text("package.json"), R"({"name": "app", "version": "2", "needs": {"a": "2", "c": "1"}})" "\n"));
    expect(read(luban.home.journal()).contains("broken.okso")) << luban.how_it_stands();

    // What both changed to something else is a clash as ever, and a side that is chosen has that and nothing more.
    const auto again = works(luban, p.at, {"write", "package.json", R"({"name": "app", "version": "3", "needs": {"a": "2", "c": "1", "d": "1"}})" "\n"});
    write(p.at / "package.json", R"({"name": "app", "version": "4", "needs": {"a": "2", "c": "2"}})" "\n");
    const auto refused = decide(luban, "take", again);
    expect(eq(refused.status, 1) && refused.err.contains("package.json")) << refused.err;
    expect(eq(decide(luban, "take", again, {"--yes", "--mine"}).status, 0));
    expect(eq(p.text("package.json"), R"({"name": "app", "version": "4", "needs": {"a": "2", "c": "2", "d": "1"}})" "\n"));
}};

UTest Plugin__AWorkIsDoneAgainByItsCriterion{"Plugin.AWorkIsDoneAgainByItsCriterion", tag{"agents"}, clause{"RUN-PLUGINS"}, clause{"RUN-NETWORK"}, [] {
    const auto  criterion = plugin_of("openanet.Criterion", "oanet-files");
    const Luban luban;
    write(luban.here / "patch", "a change that holds\n");
    const auto published = [&](std::string_view conditions) {
        const auto said = luban({"work", "publish", "--result", "patch", "--criterion", criterion.string(), "--with", std::string{conditions}, "a", "patch"});
        expect(fatal(eq(said.status, 0))) << said.err;
        return lines(said.out).front();
    };
    const auto holds = published(R"({"files": {"patch": {"has": ["that holds"]}}, "only": true})"), not_so = published(R"({"files": {"patch": {"has": ["and is tested"]}}})"), unknown = published(R"({"weight": 3})");
    const auto who   = Json::parse(luban({"node", "--json"}).out, nullptr, false)["owner"].get<std::string>();
    const auto redone = [&](const std::string& work, Words more = {}) {
        Words words {"work", "redo", who, work.substr(0, 10), "--result", "patch"};
        words.append_range(std::move(more));
        return luban(words);
    };
    const auto passes = redone(holds);
    expect(eq(passes.status, 0) && passes.out.starts_with("pass")) << passes.out << passes.err << luban.how_it_stands();
    const auto fails = redone(not_so);
    expect(eq(fails.status, 1) && fails.out.starts_with("fail") && fails.out.contains("and is tested")) << fails.out << fails.err;
    expect(redone(unknown).out.starts_with("unclear")) << "what it does not know it says";
    // It is that criterion and that result, and no other.
    write(luban.here / "another", "no image\n");
    const auto by_another = redone(holds, {"--criterion", "another"});
    expect(eq(by_another.status, 1) && by_another.err.contains("is another than the one the work names")) << by_another.err;

    // And what was found is told to everybody where that is said.
    const auto told = redone(holds, {"--attest", "--json"});
    expect(eq(told.status, 0) && Json::parse(told.out, nullptr, false).contains("digest")) << told.out << told.err;
    write(luban.here / "patch", "a change that is another\n");
    const auto other = redone(holds);
    expect(eq(other.status, 1) && other.err.contains("is not what came of that work")) << other.err;
}};
