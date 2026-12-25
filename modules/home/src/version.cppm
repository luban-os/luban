// luban.home.version: which luban this is. A package has its name by it (tools/ci/luban_package.sh), and a release its tag.
export module luban.home.version;

import std;

export namespace luban {

inline constexpr std::string_view kVersion = "2026.12.25.1";

}  // namespace luban
