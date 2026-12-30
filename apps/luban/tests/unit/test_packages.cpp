// Which words of xlings are done outside for whoever is in a system: those that are about that system and name a package.
import std;
import luban.cli.packages;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

UTest Packages__OnlyWhatIsOfTheSystemIsDoneForIt{"Packages.OnlyWhatIsOfTheSystemIsDoneForIt", tag{"run"}, clause{"RUN-SYSTEM"}, [] {
    using Words = std::vector<std::string>;
    const auto why = [](const Words& words) { return not_of_a_system(words); };
    for (const Words& words : {Words{"install", "make"}, {"install", "-y", "xim:gcc@16.1.0", "c++filt"}, {"remove", "make", "4.3"}, {"use", "node", "22"}, {"remove", "--all", "make"}, {"__store-add", "xim:mcpp@2026.12.26.1", "python@3.13.1"}})
        expect(eq(why(words), "")) << words.back();
    for (const Words& words : {Words{}, {"self", "update"}, {"config"}, {"script", "x"}, {"installs", "x"}, {""}, {"-y", "install", "x"}}) expect(why(words).contains("nothing else"));
    for (const Words& words : {Words{"install"}, {"install", "-y"}, {"use"}, {"__store-add"}}) expect(why(words).contains("none is named"));
    expect(why({"__store-add", "./x.lua"}).contains("is none"));
    for (const auto* option : {"--subos", "--subos=other", "-g", "--global", "--home", "--home=/x", "--system", "--from", "--from=/x", "--all-subos", "--unused", "-yg", "-"})
        expect(why({"install", option, "make"}).contains("is not of it")) << option;
    for (const auto* name : {"./x.lua", "x.lua", "/x", "a/b", "..", ".hidden", "", "a b", "a;b", "$(x)", "x\ny", "https://x"}) expect(why({"install", name}).contains("is none")) << name;
}};
