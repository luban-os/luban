// The time zone of a person, as a rule every system reads.
import std;
import luban.home;
import luban.provision.zone;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

UTest Zone__AFileOfOneEndsWithItsRule{"Zone.AFileOfOneEndsWithItsRule", tag{"run"}, clause{"RUN-ZONE"}, [] {
    using namespace std::literals;
    expect(eq(rule_in("TZif2\0\0\0 the times\n more of them\nEST5EDT,M3.2.0,M11.1.0\n"sv), "EST5EDT,M3.2.0,M11.1.0"));
    expect(eq(rule_in("TZif3\0\0\0\n<+0545>-5:45\n"sv), "<+0545>-5:45"));
    for (const auto none : {""sv, "TZif"sv, "TZif\0\0\0\nJST-9\n"sv, "TZif2\0\0\0\n\n"sv, "TZif2\0\0\0\nJST-9"sv, "a text\nJST-9\n"sv, "TZif2\0\0\0\nJST -9\n"sv}) expect(rule_in(none).empty());
}};

UTest Zone__WhatThePersonSaysComesFirst{"Zone.WhatThePersonSaysComesFirst", tag{"run"}, clause{"RUN-ZONE"}, [] {
    expect(eq(zone_rule("CST-8"), "CST-8") && eq(zone_rule(":EST5EDT,M3.2.0,M11.1.0"), "EST5EDT,M3.2.0,M11.1.0"));
    // A program of a run may say anything: no file but those of zones is looked at.
    const auto file = temp_dir() / "zone";
    std::ofstream{file, std::ios::binary} << "TZif2 a zone of a run's own\nMINE-1\n";
    for (const auto& one : {file.string(), std::format("../../..{}", file.string()), std::string{"/dev/zero"}}) expect(eq(zone_rule(one), zone_rule("")) && ne(zone_rule(one), "MINE-1")) << one;
    if (!std::filesystem::exists("/usr/share/zoneinfo/Asia/Shanghai")) skip("this system has no files of zones");
    expect(eq(zone_rule("Asia/Shanghai"), "CST-8") && eq(zone_rule(":Asia/Shanghai"), "CST-8") && eq(zone_rule("/usr/share/zoneinfo/Asia/Shanghai"), "CST-8"));
}};

// What a system says of itself lies beneath `/etc`; on Windows openkal has that, under a name that is none of Windows' own.
UTest Zone__TheSystemsIsFound{"Zone.TheSystemsIsFound", tag{"run"}, clause{"RUN-ZONE"}, [] {
    std::error_code none;
    for (const auto name : {"localtime", "locale.conf", "resolv.conf"})
        if (std::filesystem::is_regular_file(std::filesystem::path{"/etc"} / name, none)) expect(!of_etc(name).value_or("").empty()) << name;
    expect(!of_etc("no such file") && !of_etc("."));
    if (!std::filesystem::is_regular_file("/etc/localtime", none)) skip("this system keeps no zone");
    const auto rule = zone_rule("");
    expect(std::ranges::any_of(rule, [](unsigned char c) { return std::isdigit(c); })) << rule;
}};
