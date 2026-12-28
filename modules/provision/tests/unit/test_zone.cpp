// The time zone of a person, as a rule every system reads.
import std;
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

UTest Zone__WhatWindowsKeepsIsARule{"Zone.WhatWindowsKeepsIsARule", tag{"run"}, clause{"RUN-ZONE"}, [] {
    const auto kept = [](std::string_view bias, std::string_view daylight, std::string_view standard, std::string_view off = "0x0") {
        return std::format("\r\nHKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\TimeZoneInformation\r\n    Bias    REG_DWORD    {}\r\n    DaylightBias    REG_DWORD    0xffffffc4\r\n"
                           "    DaylightName    REG_SZ    @tzres.dll,-111\r\n    DaylightStart    REG_BINARY    {}\r\n    DynamicDaylightTimeDisabled    REG_DWORD    {}\r\n    StandardBias    REG_DWORD    0x0\r\n"
                           "    StandardStart    REG_BINARY    {}\r\n    TimeZoneKeyName    REG_SZ    Eastern Standard Time\r\n\r\n", bias, daylight, off, standard);
    };
    constexpr std::string_view never = "00000000000000000000000000000000";
    expect(eq(rule_of(kept("0x12c", "00000300020002000000000000000000", "00000B00010002000000000000000000")), "<-05>5<-04>4,M3.2.0/2,M11.1.0/2"));
    expect(eq(rule_of(kept("0x12c", "00000300020002000000000000000000", "00000B00010002000000000000000000", "0x1")), "<-05>5"));
    expect(eq(rule_of(kept("0xfffffde4", never, never)), "<+09>-9"));    // Tokyo
    expect(eq(rule_of(kept("0xfffffea7", never, never)), "<+0545>-5:45"));
    expect(eq(rule_of(kept("0x0", never, never)), "<+00>0"));
    for (const std::string_view none : {"", "ERROR: The system was unable to find the specified registry key or value.", "    Bias    REG_DWORD    many"}) expect(rule_of(none).empty()) << none;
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
