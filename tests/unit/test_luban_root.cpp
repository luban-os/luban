// A root's presentation (interface B; xlings convergence design §5.4): `luban __present` commits /usr's
// generation from the content table and lays the root out; a step that fails leaves the root at the
// generation it had.
import luban.testkit;
import std;
import nlohmann.json;
import luban.subos.root;
import luban.subos.roles;
import luban.subos.rootfs;
import luban.service.root;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
namespace tk = luban::testkit;
namespace fs = std::filesystem;
namespace rf = luban::subos::rootfs;

namespace {
void write_table(const fs::path& box, const rf::Inputs& links) {
    tk::write_file(box / "content/next.json", nlohmann::json{{"schema", 1}, {"links", rf::to_json(links)}}.dump());
}
}  // namespace

UTest LubanRoot__APresentationThatFailsLeavesThePreviousGeneration{"LubanRoot.APresentationThatFailsLeavesThePreviousGeneration", tag{"luban"}, tag{"area:luban"}, clause{"ROOT-PRESENT-FAIL"}, only{mcpplibs::mtest::platform::linux}, [] {
    auto home = tk::Home::isolated("luban-present-fail");
    const auto box = home.dir() / "subos/box";
    expect(fatal(static_cast<bool>(luban::subos::root::declare_kind(home.dir(), "box", luban::subos::roles::Kind::Rootfs))));
    write_table(box, {});
    const auto first = luban::service::root::present(box);
    expect(fatal(static_cast<bool>(first))) << first.error();
    const auto before = rf::current(box);
    expect(fatal(static_cast<bool>(before.has_value())));

    // The next one cannot lay the root out: a file someone put where /usr is mounted.
    const auto payload = home.dir() / "data/xpkgs/demo-x-probe/1";
    tk::write_file(payload / "bin/probe", "probe sentinel");
    fs::remove_all(box / "rootfs/usr");
    tk::write_file(box / "rootfs/usr", "user data obstructing the root's /usr");
    rf::Inputs links;
    links.programs.push_back({.name = "probe", .target = payload / "bin/probe"});
    links.payloads.push_back(payload);
    write_table(box, links);
    const auto failed = luban::service::root::present(box);
    expect(fatal(!static_cast<bool>(failed)));
    expect(eq(rf::current(box), before)) << failed.error();
    expect(!static_cast<bool>(fs::exists(box / "root/usr/bin/probe")));
    expect(eq(tk::read_file(box / "rootfs/usr"), "user data obstructing the root's /usr"));
}};

UTest LubanRoot__AnInstanceThatIsNotARootHasNothingToPresent{"LubanRoot.AnInstanceThatIsNotARootHasNothingToPresent", tag{"luban"}, tag{"area:luban"}, clause{"ROOT-PRESENT-FAIL"}, [] {
    auto home = tk::Home::isolated("luban-present-view");
    const auto box = home.dir() / "subos/box";
    fs::create_directories(box);
    const auto presented = luban::service::root::present(box);
    expect(fatal(static_cast<bool>(presented))) << presented.error();
    expect(!static_cast<bool>(rf::current(box).has_value()));
    expect(!static_cast<bool>(luban::service::root::present(home.dir() / "elsewhere/box")));
}};
