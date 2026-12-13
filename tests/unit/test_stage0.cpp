// Stage-0 (luban-init) reads what it boots from strictly (design 2026-10-16 L): the home anchor and a
// system's declared init are read or refused, never guessed.
import luban.testkit;
import std;
import luban.stage0;
import luban.subos.home_view;
import luban.subos.rootfs;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
namespace tk = luban::testkit;
namespace fs = std::filesystem;
namespace st = luban::stage0;
namespace rf = luban::subos::rootfs;
using luban::subos::HomeView;

UTest Stage0__RefusesInvalidAnchorsAndDeclaredInitInsteadOfGuessing{"Stage0.RefusesInvalidAnchorsAndDeclaredInitInsteadOfGuessing", tag{"area:subos"}, clause{"STATE-STRICT"}, clause{"BOOT-STAGE0"}, [] {
    if constexpr (!tk::is_posix) skip((std::ostringstream{} << "stage-0 is a Linux boot boundary").str());
    auto home = tk::Home::isolated("stage0-state");
    const auto anchor = home.root() / "anchor.json";
    expect(eq(st::read_home_anchor(anchor).value(), fs::path("/xlings")));
    for (auto bad : {"{broken", "[]", "{}", R"({"home":7})", R"({"home":""})",
                    R"({"home":"relative"})", R"({"home":"/xlings/../other"})"}) {
        tk::write_file(anchor, bad);
        expect(!static_cast<bool>(st::read_home_anchor(anchor).has_value())) << bad;
    }
    tk::write_file(anchor, R"({"home":"/xlings","future":true})");
    expect(eq(st::read_home_anchor(anchor).value(), fs::path("/xlings")));
    fs::remove(anchor);
    fs::create_symlink("missing-anchor", anchor);
    expect(!static_cast<bool>(st::read_home_anchor(anchor).has_value()));

    const HomeView view{home.dir()};
    const auto init = home.root() / "init";
    tk::write_file(init, "#!/bin/sh\n");
    fs::permissions(init, fs::perms::owner_all);
    const rf::Plan plan{{{"usr/bin/init", init, "test"}}, {}};
    expect(fatal(static_cast<bool>(rf::commit(view.instance("box"), plan, "test init").has_value())));
    expect(eq(st::init_of(view, "box").value(), std::optional<fs::path>{"/sbin/init"}));
    for (auto bad : {"{broken", "[]", R"({"init":7})", R"({"init":""})",
                    R"({"init":"relative"})", R"({"init":"/usr/../bin/init"})"}) {
        tk::write_file(view.instance_file("box"), bad);
        expect(!static_cast<bool>(st::init_of(view, "box").has_value())) << bad;
    }
    tk::write_file(view.instance_file("box"), R"({"init":"/usr/bin/init"})");
    expect(eq(st::init_of(view, "box").value(), std::optional<fs::path>{"/usr/bin/init"}));
    fs::remove(init);
    expect(!static_cast<bool>(st::init_of(view, "box").has_value())) << "a dangling declared init is unreadable, not absent";
    fs::remove(view.instance_file("box"));
    fs::create_symlink("missing-instance", view.instance_file("box"));
    expect(!static_cast<bool>(st::init_of(view, "box").has_value()));
}};
