// luban.home.version: which luban this is. A package has its name by it (tools/ci/luban_package.sh), and a release its tag.
export module luban.home.version;

import std;

export namespace luban {

// What a program may count on (docs/94-for-programs.md): it rises when something a program reads is no more, or means another
// thing, and not when something is added.
inline constexpr int kInterface = 1;

inline constexpr std::string_view kVersion = "2026.12.30.1";

// Whether `one` is of before `other`: number by number, as a release has them. What says none is of before every one.
constexpr bool is_before(std::string_view one, std::string_view other) {
    const auto next = [](std::string_view& of) {
        long long number = 0;
        while (!of.empty() && of.front() != '.') {
            if (of.front() >= '0' && of.front() <= '9') number = number * 10 + (of.front() - '0');
            of.remove_prefix(1);
        }
        if (!of.empty()) of.remove_prefix(1);
        return number;
    };
    while (!one.empty() || !other.empty())
        if (const auto a = next(one), b = next(other); a != b) return a < b;
    return false;
}
static_assert(is_before("", kVersion) && is_before("2026.12.25.1", "2026.12.25.2") && is_before("2026.9.30.1", "2026.12.1.1") && is_before("1.2", "1.2.1"));
static_assert(!is_before(kVersion, kVersion) && !is_before("2027.1.1.1", "2026.12.25.1"));

}  // namespace luban
