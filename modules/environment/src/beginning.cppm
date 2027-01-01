// luban.environment.beginning: the least there is of a Linux, for programs that find nothing of this system: a busybox, which is a shell
// and the tools of one, the certificates of the web, and the files that say who somebody is and where names are asked. Packages of a
// system are laid out in it before the system has a program of its own (luban.systems.domain).
export module luban.environment.beginning;

import std;
export import luban.home.finding;
import luban.home;
import luban.home.terms;

export namespace luban {

// Two files of a directory: luban's package has them, `LUBAN_MACHINE` may name another.
inline constexpr std::string_view kBeginsBusybox = "busybox", kBeginsCertificates = "ca-certificates.crt";

// The directory with what a Linux begins with: `LUBAN_MACHINE`, else `machine` beside luban's programs, or in the package of it.
std::string begins_in(const Finding& find = Finding{});

// The loader of images for a Linux that is none of this system's: `LUBAN_LOADER`, else beside those files.
std::string loader_there(const std::string& from = begins_in());

// Its `/`, as a directory luban keeps, made of the files in `from` if there is none of them yet; where those are not there, one that is.
std::expected<std::string, Problems> beginning(const Home& home, const std::string& from = begins_in());

// What of it a script finds on every Linux, in a root that is there: `/bin`, `/usr/bin`, the certificates, and who `root` is where
// nobody is known yet.
std::expected<void, Problems> least_in(const std::filesystem::path& root, const std::string& from);

}  // namespace luban

module :private;

import luban.home.programs;
import luban.sha.sha256;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import mcpplibs.os.process;

namespace luban {

namespace {

namespace fs = std::filesystem;
namespace os = mcpplibs::os;

// The names a program of a Linux is found by, and where packages are laid out.
constexpr std::string_view kDirectories[] = {"carried", "dev", "proc", "root", "run", "sys", "tmp", "var", "xlings"};
constexpr std::pair<std::string_view, std::string_view> kLinks[] = {{"sbin", "bin"}, {"var/tmp", "../tmp"}};
constexpr std::string_view kLeast[] = {"bin", "etc/ssl/certs", "usr"};
constexpr std::pair<std::string_view, std::string_view> kLeastLinks[] = {{"usr/bin", "../bin"}, {"usr/sbin", "../bin"}, {"etc/ssl/cert.pem", "certs/ca-certificates.crt"}};

constexpr auto kPast = std::chrono::days{7};

// Whatever was begun of one goes with this.
struct Room {
    fs::path at;
    ~Room() { static_cast<void>(os::fs::remove_tree(at)); }
};

std::unexpected<Problems> no(const fs::path& what, std::string text) { return std::unexpected(Problems{{plain(what.string()), std::move(text), {}}}); }

std::expected<void, Problems> directories_and_links(const fs::path& at, std::span<const std::string_view> directories, std::span<const std::pair<std::string_view, std::string_view>> links) {
    std::error_code why;
    for (const auto name : directories)
        if (fs::create_directories(at / name, why); why) return no(at / name, why.message());
    for (const auto& [name, to] : links)
        if (!fs::exists(fs::symlink_status(at / name, why)))
            if (const auto done = os::fs::create_link(std::string{to}, at / name, false); !done) return no(at / name, done.error().message());
    return {};
}

std::expected<void, Problems> least(const fs::path& at, const std::string& busybox, const std::string& certificates) {
    if (auto done = directories_and_links(at, kLeast, kLeastLinks); !done) return done;
    std::error_code why;
    const auto program = at / "bin/busybox";
    if (const auto done = write_file(program, busybox); !done) return no(program, done.error());
    if (const auto can = os::fs::set_executable(program, true); !can) return no(program, can.error().message());
    // It says itself what else it is.
    const auto names = os::process::run({.program = program, .args = {"--list"}, .cwd = at}, os::process::bounds{.hard = std::chrono::seconds{20}});
    if (!names || !names->status.success()) return no(program, names ? std::format("ended with {}", names->status.shell_code()) : names.error().message());
    for (const auto part : names->out | std::views::split('\n'))
        if (const std::string_view name {part}; !name.empty() && name != "busybox" && !name.contains('/') && !fs::exists(fs::symlink_status(at / "bin" / name, why)))
            if (const auto done = os::fs::create_link("busybox", at / "bin" / name, false); !done) return no(at / "bin" / name, done.error().message());
    for (const auto& [name, text] : {std::pair<std::string_view, std::string>{"etc/passwd", "root:x:0:0:root:/root:/bin/sh\n"}, {"etc/group", "root:x:0:\n"}, {"etc/ssl/certs/ca-certificates.crt", certificates}})
        if (name.ends_with(".crt") || !fs::exists(at / name, why))
            if (const auto done = write_file(at / name, text); !done) return no(at / name, done.error());
    return {};
}

std::expected<void, Problems> make(const fs::path& at, const std::string& busybox, const std::string& certificates) {
    if (auto done = directories_and_links(at, kDirectories, kLinks); !done) return done;
    return least(at, busybox, certificates);
}

std::unexpected<Problems> not_both(const std::string& from) {
    return std::unexpected(Problems{{"a system", std::format("is made with a busybox and certificates, and {} has not both", from), "luban's package has them; or name a directory with them in LUBAN_MACHINE"}});
}

}  // namespace

std::expected<void, Problems> least_in(const fs::path& root, const std::string& from) {
    const auto busybox = read_file(fs::path{from} / kBeginsBusybox), certificates = read_file(fs::path{from} / kBeginsCertificates);
    if (!busybox || !*busybox || !certificates || !*certificates) return not_both(from);
    return least(root, **busybox, **certificates);
}

std::string begins_in(const Finding& find) {
    if (const auto named = find.set("LUBAN_MACHINE")) return plain(*named);
    const auto beside = fs::path{file_of(Part::init)}.parent_path() / "machine";
    std::error_code none;
    if (!fs::is_directory(beside, none))
        for (const auto& version : find.installed(kMachinePackage)) return plain((version / "machine").string());
    return plain(beside.string());
}

std::string loader_there(const std::string& from) { return plain(os::env::get("LUBAN_LOADER").value_or((fs::path{from} / "okrun").string())); }

std::expected<std::string, Problems> beginning(const Home& home, const std::string& from) {
    const auto      kept = home.root / "beginning";
    std::error_code none;
    const auto      busybox = read_file(fs::path{from} / kBeginsBusybox), certificates = read_file(fs::path{from} / kBeginsCertificates);
    if (!busybox || !*busybox || !certificates || !*certificates) {
        for (fs::directory_iterator it {kept, none}, end; !none && it != end; it.increment(none))
            if (!it->path().has_extension()) return plain(it->path().string());
        return not_both(from);
    }
    // Of its contents, so one that is there is never written again while something works in it.
    const auto at = kept / sha256::hex(sha256::hex(**busybox) + sha256::hex(**certificates)).substr(0, 16);
    if (fs::is_directory(at, none)) return fs::last_write_time(at, fs::file_time_type::clock::now(), none), plain(at.string());    // it is in use
    const Room room {kept / std::format("{}.{}", at.filename().string(), std::random_device{}())};
    if (const auto done = make(room.at, **busybox, **certificates); !done) return std::unexpected(done.error());
    if (const auto done = os::fs::rename(room.at, at); !done && !fs::is_directory(at, none)) return std::unexpected(Problems{{plain(at.string()), done.error().message(), {}}});
    // Those of other contents are of a luban before this one, or were never finished. Nothing that was begun in one of them takes so long.
    std::vector<fs::path> past;
    for (fs::directory_iterator it {kept, none}, end; !none && it != end; it.increment(none))
        if (std::error_code untold; it->path() != at && fs::file_time_type::clock::now() - it->last_write_time(untold) > kPast && !untold) past.push_back(it->path());
    for (const auto& one : past) static_cast<void>(os::fs::remove_tree(one));
    return plain(at.string());
}

}  // namespace luban
