// Luban's own programs in the home of a system: what a release has beside luban-native comes with it whole.
import luban.testkit;
import std;
import luban.service.placed;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
namespace fs = std::filesystem;
namespace svc = luban::service;
namespace tk = luban::testkit;

namespace {

std::set<std::string> names(const fs::path& directory) {
    std::set<std::string> out;
    for (const auto& one : fs::directory_iterator{directory}) out.insert(one.path().filename().string());
    return out;
}

}  // namespace

UTest LubanPlaced__AnImageComesWithItsLoaderAndWhatItStarts{"LubanPlaced.AnImageComesWithItsLoaderAndWhatItStarts", tag{"luban"}, tag{"area:luban"}, clause{"LUBAN-PLACED"}, only{mcpplibs::mtest::platform::linux}, [] {
    auto home = tk::Home::isolated("luban-placed");
    const auto package = home.root() / "package", bin = home.root() / "system/bin";
    fs::create_directories(bin);
    for (const auto& [name, text] : std::map<std::string, std::string>{{"bin/luban-native", "native 1"}, {"bin/okrun", "loader 1"}, {"bin/mvm.oke", "mvm"},
             {"bin/openhal-terminal", "terminal"}, {"bin/luban.okrun", "image ../lib/x86_64/luban.oke\n"}, {"lib/x86_64/luban.oke", "image 1"}, {"lib/x86_64/luban-init.oke", "init 1"},
             {"lib/x86_64/luban-service.oke", "service 1"}, {"lib/x86_64/luban-agent.oke", "agent 1"}, {"bin/other", "not luban's"}})
        tk::write_file(package / name, text);
    fs::create_symlink("okrun", package / "bin/luban");
    auto placed = svc::place_luban(package / "bin/luban-native", bin);
    expect(fatal(placed.has_value())) << (placed ? "" : placed.error());
    const std::set<std::string> all {"luban", "luban-agent.oke", "luban-init", "luban-init.oke", "luban-native", "luban-service.oke", "luban.oke", "luban.okrun", "mvm.oke", "okrun", "openhal-terminal"};
    expect(names(bin) == all);
    expect(eq(fs::read_symlink(bin / "luban").string(), "okrun"));
    expect(eq(tk::read_file(bin / "luban-init"), "native 1") && eq(tk::read_file(bin / "luban.oke"), "image 1") && eq(tk::read_file(bin / "luban-init.oke"), "init 1"));
    expect(tk::read_file(bin / "luban.okrun").contains("\nimage luban.oke\n"));
    expect((fs::status(bin / "okrun").permissions() & fs::perms::others_exec) != fs::perms::none);

    // What is the same stays as it is; what is newer is replaced.
    const auto then = fs::last_write_time(bin / "okrun") - std::chrono::hours{1};
    fs::last_write_time(bin / "okrun", then);
    tk::write_file(package / "lib/x86_64/luban.oke", "image 2");
    expect(svc::place_luban(package / "bin/luban-native", bin).has_value());
    expect(fs::last_write_time(bin / "okrun") == then && eq(tk::read_file(bin / "luban.oke"), "image 2") && names(bin) == all);

    // From a home it was placed in, it goes on to the next.
    const auto next = home.root() / "next/bin";
    fs::create_directories(next);
    expect(svc::place_luban(bin / "luban-native", next).has_value() && names(next) == all && eq(tk::read_file(next / "luban.oke"), "image 2"));
}};

UTest LubanPlaced__WithoutAnImageLubanIsTheProgramItself{"LubanPlaced.WithoutAnImageLubanIsTheProgramItself", tag{"luban"}, tag{"area:luban"}, clause{"LUBAN-PLACED"}, only{mcpplibs::mtest::platform::linux}, [] {
    auto home = tk::Home::isolated("luban-placed-alone");
    const auto package = home.root() / "package", bin = home.root() / "system/bin";
    fs::create_directories(bin);
    tk::write_file(package / "luban-native", "native");
    // An image that was there before goes: the name leads to nothing that is missing.
    fs::create_symlink("okrun", bin / "luban");
    expect(fatal(svc::place_luban(package / "luban-native", bin).has_value()));
    expect(names(bin) == std::set<std::string>{"luban", "luban-init", "luban-native"});
    expect(!fs::is_symlink(bin / "luban") && eq(tk::read_file(bin / "luban"), "native"));

    const auto nowhere = svc::place_luban(package / "luban-native", home.root() / "gone/bin");
    expect(fatal(!nowhere)) << "what could not be placed is said";
    expect(nowhere.error().contains("luban-native could not be placed"));
}};
