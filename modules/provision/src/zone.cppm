// luban.provision.zone: the time zone of whoever is at this computer, as a rule (POSIX: `JST-9`, `EST5EDT,M3.2.0,M11.1.0`). Every C
// library reads one, and so it holds in a system that has no files of zones and does not know the zone by its name.
export module luban.provision.zone;

import std;

export namespace luban {

// How it is said beside what a program is told, until it is known whether its system says a zone of its own (luban.init.system).
inline constexpr std::string_view kZone = "LUBAN_ZONE";

// `tz`: the person's variable, a rule or a name, or empty: the system's then. Empty where nothing here says one.
std::string zone_rule(std::string_view tz);

// The rule a file of a zone ends with (RFC 9636, 3.3).
std::string rule_in(std::string_view file);
// The same of what Windows keeps, as its `reg query` prints that.
std::string rule_of(std::string_view registry);

}  // namespace luban

module :private;

import mcpplibs.os.fs;
import mcpplibs.os.process;

namespace luban {

namespace {

namespace os = mcpplibs::os;

constexpr std::string_view kFiles = "/usr/share/zoneinfo/", kSystems = "/etc/localtime";
constexpr std::size_t      kMost  = 64u << 10;    // of a file of a zone: the largest there is has some 4 KiB

std::string rule_at(const std::string& file) {
    std::error_code none;
    return std::filesystem::is_regular_file(file, none) ? rule_in(os::fs::read(file, kMost).value_or("")) : std::string{};
}

// `<-05>5`: a name made of the hours it is from UTC, and the offset as a rule has it, which is the other way round.
std::string offset(int minutes_west) {
    const auto far  = std::abs(minutes_west), h = far / 60, m = far % 60;
    const auto name = m ? std::format("{:02}{:02}", h, m) : std::format("{:02}", h);
    return std::format("<{}{}>{}{}{}", minutes_west > 0 ? '-' : '+', name, minutes_west < 0 ? "-" : "", h, m ? std::format(":{:02}", m) : "");
}

}  // namespace

std::string rule_in(std::string_view file) {
    if (!file.starts_with("TZif") || file.size() < 6 || file[4] < '2' || !file.ends_with('\n')) return {};
    file.remove_suffix(1);
    const auto rule = file.substr(file.rfind('\n') + 1);
    return rule.size() < 100 && std::ranges::all_of(rule, [](char c) { return c > ' ' && c < 0x7f; }) ? std::string{rule} : std::string{};
}

std::string rule_of(std::string_view registry) {
    std::map<std::string, std::string, std::less<>> says;
    for (const auto line : registry | std::views::split('\n')) {
        std::istringstream words {std::string{std::string_view{line}}};
        if (std::string name, type, value; words >> name >> type >> value && type.starts_with("REG_")) says[name] = value;
    }
    const auto number = [&](std::string_view name) -> std::optional<int> {
        const auto it = says.find(name);
        if (it == says.end() || !it->second.starts_with("0x")) return std::nullopt;
        std::uint32_t n = 0;
        const auto    end = it->second.data() + it->second.size();
        return std::from_chars(it->second.data() + 2, end, n, 16).ptr == end ? std::optional{std::bit_cast<std::int32_t>(n)} : std::nullopt;
    };
    // When it changes, of any year: the month, which of its weeks, the hour, the minute and the day of the week, two bytes each.
    const auto change = [&](std::string_view name) -> std::string {
        const auto it = says.find(name);
        if (it == says.end() || it->second.size() != 32) return {};
        std::array<int, 8> of {};
        for (std::size_t i = 0; i < of.size(); ++i) {
            unsigned   low = 0;
            const auto at  = it->second.data() + 4 * i;
            if (std::from_chars(at, at + 2, low, 16).ptr != at + 2) return {};
            of[i] = static_cast<int>(low);
        }
        const auto [year, month, week, hour, minute, second, thousandth, weekday] = of;
        if (year != 0 || month < 1 || month > 12 || week < 1 || week > 5 || weekday > 6) return {};
        return std::format(",M{}.{}.{}/{}{}", month, week, weekday, hour, minute ? std::format(":{:02}", minute) : "");
    };
    const auto bias = number("Bias");
    if (!bias || std::abs(*bias) > 24 * 60) return {};
    const auto standard = offset(*bias + number("StandardBias").value_or(0));
    const auto begins = change("DaylightStart"), ends = change("StandardStart");
    if (begins.empty() || ends.empty() || number("DynamicDaylightTimeDisabled").value_or(0) != 0) return standard;
    return standard + offset(*bias + number("DaylightBias").value_or(-60)) + begins + ends;
}

std::string zone_rule(std::string_view tz) {
    if (tz.starts_with(':')) tz.remove_prefix(1);
    if (tz.starts_with(kFiles)) tz.remove_prefix(kFiles.size());
    // A program of a run says it, and no other file is looked at for it.
    if (!tz.empty() && !tz.starts_with('/')) {
        const bool named = !tz.contains("..") && std::ranges::all_of(tz, [](unsigned char c) { return std::isalnum(c) || std::string_view{"/_-+"}.contains(static_cast<char>(c)); });
        if (auto rule = named ? rule_at(std::format("{}{}", kFiles, tz)) : std::string{}; !rule.empty()) return rule;
        if (!tz.contains('/') && std::ranges::any_of(tz, [](unsigned char c) { return std::isdigit(c); })) return std::string{tz};
    }
    if (auto rule = rule_at(std::string{kSystems}); !rule.empty()) return rule;
    // Windows has no such file, and this program of its own.
    os::process::spawn_options how {.program = "reg", .args = {"query", R"(HKLM\SYSTEM\CurrentControlSet\Control\TimeZoneInformation)"}};
    how.in = os::process::stdio::null;
    const auto said = os::process::run(how, os::process::bounds{.hard = std::chrono::seconds{5}});
    return said && said->status.success() ? rule_of(said->out) : std::string{};
}

}  // namespace luban
