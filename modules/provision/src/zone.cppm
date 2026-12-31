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

}  // namespace luban

module :private;

import mcpplibs.os.fs;

namespace luban {

namespace {

namespace os = mcpplibs::os;

constexpr std::string_view kFiles = "/usr/share/zoneinfo/", kSystems = "/etc/localtime";
constexpr std::size_t      kMost  = 64u << 10;    // of a file of a zone: the largest there is has some 4 KiB

std::string rule_at(const std::string& file) {
    std::error_code none;
    return std::filesystem::is_regular_file(file, none) ? rule_in(os::fs::read(file, kMost).value_or("")) : std::string{};
}

}  // namespace

std::string rule_in(std::string_view file) {
    if (!file.starts_with("TZif") || file.size() < 6 || file[4] < '2' || !file.ends_with('\n')) return {};
    file.remove_suffix(1);
    const auto rule = file.substr(file.rfind('\n') + 1);
    return rule.size() < 100 && std::ranges::all_of(rule, [](char c) { return c > ' ' && c < 0x7f; }) ? std::string{rule} : std::string{};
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
    return rule_at(std::string{kSystems});
}

}  // namespace luban
