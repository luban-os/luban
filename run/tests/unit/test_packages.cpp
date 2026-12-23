// A package as an environment has it: the newest of its versions, every package it was put together with, and each of
// its programs as it is meant to be started.
import std;
import luban.run.home;
import luban.run.packages;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;
namespace fs = std::filesystem;

namespace {
using Words = std::vector<std::string>;
void write(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}
std::string text_of(const fs::path& file) { return read_file(file)->value_or("nothing"); }

struct Store {
    std::string top = plain(fs::canonical(temp_dir()).string());
    Installed   installed {top};
    std::string at(std::string_view name) const { return std::format("{}/data/xpkgs/{}", top, name); }
    bool links() const {
        std::error_code ec;
        if (!fs::is_symlink(top + "/link", ec)) fs::create_symlink(top, top + "/link", ec);
        return !ec;
    }
};
}  // namespace

UTest Packages__OneIsGivenWithAllItNeeds{"Packages.OneIsGivenWithAllItNeeds", tag{"run"}, clause{"RUN-TOOLS"}, [] {
    const Store s;
    const auto  needs = [](const std::string& directory, Words libraries = {}) { return Json{{"install_dir", directory}, {"libdirs", libraries}}; };
    write(s.at("xim-x-gcc/9.4.0/bin/gcc"), "");
    write(s.at("xim-x-gcc/16.1.0/bin/gcc"), "");
    write(s.at("xim-x-gcc/16.1.0/.xlings-resolution.json"),
          Json{{"deps", {needs(s.at("xim-x-binutils/2.42")), needs(s.at("xim-x-glibc/2.44"), {s.top + "/abi", s.at("xim-x-glibc/2.44/lib")})}}}.dump());
    write(s.at("xim-x-binutils/2.42/bin/ld"), "");
    // Those two need each other.
    write(s.at("xim-x-binutils/2.42/.xlings-resolution.json"), Json{{"deps", {needs(s.at("xim-x-gcc/16.1.0"))}}}.dump());
    write(s.at("xim-x-glibc/2.44/lib/libc.so"), "");
    write(s.at("xim-x-runtime/1/lib/libgcc_s.so"), "");
    fs::create_directories(s.top + "/abi");
    std::error_code links;
    fs::create_symlink(s.at("xim-x-runtime/1/lib/libgcc_s.so"), s.top + "/abi/libgcc_s.so", links);

    const auto gcc = s.installed.package("xim:gcc");
    expect(fatal(gcc.has_value())) << (gcc ? "" : gcc.error().what);
    Words want {s.at("xim-x-gcc/16.1.0"), s.at("xim-x-binutils/2.42"), s.at("xim-x-glibc/2.44"), s.top + "/abi"};
    if (!links) want.push_back(s.at("xim-x-runtime/1"));
    expect(eq(gcc->directories, want));
    expect(gcc->programs == std::vector{Program{"gcc", s.at("xim-x-gcc/16.1.0/bin/gcc"), {}, {}, false}}) << "its own, and not those of what it needs";
    expect(eq(s.installed.package("xim:gcc@9.4.0")->directories, Words{s.at("xim-x-gcc/9.4.0")}));

    expect(eq(s.installed.package("xim:gcc@3").error().help, "xlings install xim:gcc@3") && eq(s.installed.package("xim:clang").error().what, "is not installed"));
    for (const auto name : {"gcc", "", ":", "xim:", "xim:@1", "xim:../x", "xim:a/b", "xim:gcc@..", "xim:gcc@../../x"})
        expect(eq(s.installed.package(name).error().what, "is not the name of a package")) << name;
}};

UTest Packages__AProgramIsStartedAsItWasWrittenDown{"Packages.AProgramIsStartedAsItWasWrittenDown", tag{"run"}, clause{"RUN-TOOLS"}, [] {
    const Store s;
    const auto  of = s.at("xim-x-gcc/16.1.0");
    for (const auto file : {"gcc", "cpp", "gcov"}) write(of + "/bin/" + file, "");
    const auto one = [&](Json entry, std::string_view type = "program") { return Json{{"type", type}, {"versions", {{"16.1.0", entry}, {"9", {{"path", s.at("xim-x-gcc/9/bin")}}}}}}; };
    write(s.top + "/.xlings.json",
          Json{{"versions", {{"gcc", one({{"path", of + "/bin"}, {"alias", {"gcc --sysroot=${XLINGS_DYNAMIC_SUBOS_DIR} -B x"}}, {"envs", {{"PKG_CONFIG_PATH", "${XLINGS_DYNAMIC_SUBOS_DIR}/pc"}, {"CC_NAME", "gcc"}}}})},
                             {"cc", one({{"path", of}, {"alias", {"gcc --sysroot=${XLINGS_DYNAMIC_SUBOS_DIR}"}}})},
                             {"cpp", one({{"path", of + "/bin"}, {"sourceName", "cpp"}})},
                             // For a shell to read, not of this package, no program, and nothing that reads.
                             {"gcov", one({{"path", of + "/bin"}, {"alias", {"gcov $HOME | x"}}})}, {"ld", one({{"path", s.at("xim-x-binutils/2/bin")}})},
                             {"stdio.h", one({{"path", of + "/bin"}}, "files")}, {"odd", 3}, {"odder", {{"type", "program"}, {"versions", {{"1", 4}}}}}}}}.dump());
    const auto found = s.installed.package("xim:gcc");
    expect(fatal(found.has_value()));
    const auto program = [&](std::string_view name) {
        const auto it = std::ranges::find(found->programs, name, &Program::name);
        return it == found->programs.end() ? Program{} : *it;
    };
    expect(eq(found->programs.size(), 4uz));
    expect(eq(program("gcc").file, of + "/bin/gcc") && eq(program("gcc").arguments, (Words{"--sysroot=${XLINGS_DYNAMIC_SUBOS_DIR}", "-B", "x"})) && eq(program("gcc").variables.size(), 2uz));
    expect(eq(program("cc").file, of + "/bin/gcc") && eq(program("cc").arguments.size(), 1uz));
    expect(program("cpp") == Program{"cpp", of + "/bin/cpp", {}, {}, false} && program("gcov") == Program{"gcov", of + "/bin/gcov", {}, {}, false});

    write(s.top + "/okrun", "the loader");
    make_tools({*found}, s.top + "/beside", s.top + "/okrun", "/x/beside");
    expect(eq(text_of(s.top + "/beside/bin/gcc.okrun"), std::format("program {}/bin/gcc\narg --sysroot=/x/beside\narg -B\narg x\nset CC_NAME=gcc\nprepend PKG_CONFIG_PATH=/x/beside/pc\n", of)));
    expect(eq(text_of(s.top + "/beside/bin/gcc"), "the loader"));
    if (s.links()) expect(!fs::exists(s.top + "/beside/bin/cpp.okrun") && fs::is_symlink(s.top + "/beside/bin/cpp"));
}};

UTest Packages__AnImageIsStartedByItsLoader{"Packages.AnImageIsStartedByItsLoader", tag{"run"}, clause{"RUN-TOOLS"}, [] {
    const Store s;
    write(s.at("xim-x-mcpp/2/mcpp.okb"), "");
    write(s.at("xim-x-plain/1/tool.oke"), "");
    write(s.top + "/.xlings.json", Json{{"versions", {{"mcpp", {{"type", "program"}, {"versions", {{"2", {{"path", s.at("xim-x-mcpp/2")}, {"file", "mcpp.okb"}, {"format", "ok"}, {"sourceName", "mcpp"}}}}}}}}}}.dump());
    write(s.top + "/okrun", "the loader");
    for (const auto& [name, called, file] : {std::tuple{"xim:mcpp", "mcpp", s.at("xim-x-mcpp/2/mcpp.okb")}, {"xim:plain", "tool", s.at("xim-x-plain/1/tool.oke")}}) {
        const auto found = s.installed.package(name);
        expect(fatal(found.has_value() && eq(found->programs.size(), 1uz))) << name;
        expect(found->programs.front() == Program{called, file, {}, {}, true}) << name;
        make_tools({*found}, s.top + "/" + called, s.top + "/okrun", "/");
        expect(eq(text_of(std::format("{0}/{1}/bin/{1}.okrun", s.top, called)), std::format("image {}\n", file)));
    }
}};

UTest Packages__ARootIsMadeOfThem{"Packages.ARootIsMadeOfThem", tag{"run"}, clause{"RUN-TOOLS"}, [] {
    const Store s;
    if (!s.links()) skip("this system makes no links for an ordinary program");
    const auto at = [&](std::string_view name) { return std::format("{}/{}", s.top, name); };
    write(at("one/include/stdio.h"), "one");
    write(at("one/include/scsi/sg.h"), "one");
    write(at("one/include/same.h"), "one");
    write(at("two/include/linux/fs.h"), "two");
    write(at("two/include/scsi/cdrom.h"), "two");
    write(at("two/include/same.h"), "two");
    write(at("two/bin/ld"), "two");
    write(at("two/other/not"), "two");
    make_tools({{.directories = {at("one"), at("two")}, .programs = {}}}, s.top + "/root", s.top + "/okrun", "/");
    for (const auto& [name, whose] : {std::pair{"stdio.h", "one"}, {"scsi/sg.h", "one"}, {"scsi/cdrom.h", "two"}, {"linux/fs.h", "two"}, {"same.h", "one"}})
        expect(eq(text_of(at("root/include/") + name), whose)) << name;
    expect(eq(text_of(at("root/usr/include/stdio.h")), "one")) << "as a system's root has them";
    expect(eq(text_of(at("root/bin/ld")), "two") && fs::is_directory(at("root/lib64")) && !fs::exists(at("root/other")));
    expect(!fs::exists(at("one/include/scsi/cdrom.h"))) << "nothing is written into a package";
}};

UTest Packages__VersionsAreCounted{"Packages.VersionsAreCounted", tag{"run"}, clause{"RUN-TOOLS"}, [] {
    constexpr std::string_view order[] = {"0.9", "1.0-rc1", "1.0-rc2", "1.0", "1.0-1", "1.0.1", "1.2", "1.10", "2026.10.2", "2026.12.13.2"};
    for (std::size_t i = 0; i < std::size(order); ++i)
        for (std::size_t k = 0; k < std::size(order); ++k) expect(eq(newer(order[i], order[k]), i > k)) << order[i] << order[k];
}};
