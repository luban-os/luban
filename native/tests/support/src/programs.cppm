// The programs under test are this repository's builds (design 2026-12-11 supplement three: luban
// is built here; the xlings it runs is $XLINGS_BIN and carries no luban): LUBAN_BIN / LUBAN_OS_BIN
// when set, else the newest build of the package under this checkout's target/ (mcpp build -p
// luban-tool, -p luban-os); xdesk is XDESK_BIN (luban-os/xdesk's build). Never a program beside the
// xlings: that would be a released one. A test home's xlings is place_xlings'.
export module luban.test.support.programs;

import std;
import luban.testkit;

namespace fs = std::filesystem;

namespace {
// The checkout: the nearest directory holding mtest.toml, from where the tests run.
std::optional<fs::path> checkout() {
    std::error_code ec;
    for (auto d = fs::current_path(ec); !ec && !d.empty(); d = d.parent_path()) {
        if (fs::is_regular_file(d / "mtest.toml", ec)) return d;
        if (d == d.root_path()) break;
    }
    return std::nullopt;
}

std::optional<fs::path> built(std::string_view env, std::string_view package, std::string_view name) {
    if (const char* forced = std::getenv(std::string(env).c_str()); forced && *forced) return fs::path(forced);
    const auto root = checkout();
    if (!root || !fs::is_directory(*root / "target")) return std::nullopt;
    const auto exe = std::string(name) + (luban::testkit::is_windows ? ".exe" : "");
    std::optional<fs::path> newest;
    fs::file_time_type at {};
    std::error_code ec;
    // target/<triple>/<fingerprint>/bin/<package>/<name>
    for (auto it = fs::recursive_directory_iterator(*root / "target", fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (it.depth() >= 4) it.disable_recursion_pending();
        const auto& p = it->path();
        if (p.filename() != exe || p.parent_path().filename() != package || p.parent_path().parent_path().filename() != "bin") continue;
        if (!it->is_regular_file(ec)) continue;
        if (const auto t = fs::last_write_time(p, ec); !ec && (!newest || t > at)) { newest = p; at = t; }
    }
    return newest;
}
}  // namespace

export namespace luban_e2e {
std::optional<fs::path> luban_binary() { return built("LUBAN_BIN", "luban-tool", "luban-native"); }
std::optional<fs::path> app_binary() { return built("LUBAN_OS_BIN", "luban-os", "luban-os"); }
// xdesk is luban-os/xdesk's: the integration workflow builds it and names it.
std::optional<fs::path> xdesk_binary() {
    if (const char* forced = std::getenv("XDESK_BIN"); forced && *forced) return fs::path(forced);
    return std::nullopt;
}

// The xlings under test as `home`'s bin/xlings, as a release lays it out: a package as testkit
// places one, else the program with the images beside it (lib/<arch>/xlings.oke), which is what an
// installed xlings' root holds (tools/ci/xlings_root.sh).
void place_xlings(const fs::path& home) {
    const auto xlings = luban::testkit::xlings_binary();
    const auto entry = home / "bin" / (luban::testkit::is_windows ? "xlings.exe" : "xlings");
    if (luban::testkit::xlings_is_package()) return luban::testkit::place_entry(entry);
    // Linked where the file system allows (every test makes a home), else copied.
    const auto place = [](const fs::path& from, const fs::path& to) {
        fs::create_directories(to.parent_path());
        std::error_code ec;
        fs::create_hard_link(from, to, ec);
        if (ec) fs::copy_file(from, to);
    };
    place(xlings, entry);
    for (const auto* arch : {"x86_64", "aarch64"}) {
        const auto image = fs::path("lib") / arch / "xlings.oke";
        if (const auto from = xlings.parent_path().parent_path() / image; fs::is_regular_file(from)) place(from, home / image);
    }
}
}  // namespace luban_e2e
