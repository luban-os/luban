// luban.image.drive: a drive of this computer as something that is written over. Whatever is on it is lost, so it is one whole drive that
// nothing uses, or it is not touched.
export module luban.image.drive;

import std;
export import luban.systems.xlings;

export namespace luban {

struct Drive {
    std::string   device, name;    // `/dev/sdb`, `sdb`
    std::string   model, serial;   // no serial number where nothing says one
    std::uint64_t bytes { 0 };
};
// Where this system says what drives it has and what is in use of them.
struct Drives {
    std::filesystem::path devices {"/dev"}, blocks {"/sys/class/block"}, mounts {"/proc/self/mounts"}, swaps {"/proc/swaps"};
    std::filesystem::path btrfs {"/sys/fs/btrfs"}, udev {"/run/udev/data"};
};
// The drive at a name, `/dev/sdb` or a link to it, or why it is not to be written over.
std::expected<Drive, subos::Problem> drive_at(const std::string& device, const Drives& drives = {});
// Whether that drive is still to be written over, asked again after whatever took its time.
std::expected<void, subos::Problem> still_is(const Drive& was, const Drives& drives = {});
// Why a serial number that was said beforehand does not mean this drive: it has another, or none at all.
std::optional<subos::Problem> not_by_serial(const Drive& drive, std::string_view said);

// Puts an image onto it from its beginning, and reads it back. Nothing is written where the kernel says that something holds the drive,
// as it does when asked to read its partitions anew (`blockdev`), or where `still`, asked last, says no. Where only the system's
// administrator may, it is asked by `sudo`.
std::expected<void, Problems> put_onto(const std::string& device, const std::filesystem::path& image, const Sink& tell, const std::function<std::expected<void, subos::Problem>()>& still = {},
                                       const std::string& blockdev = {});

}  // namespace luban

module :private;

import luban.home;
import mcpplibs.os.env;
import mcpplibs.os.process;

namespace luban {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

namespace {

std::string line_in(const fs::path& file) {
    std::string line;
    std::ifstream in {file};
    std::getline(in, line);
    const auto from = line.find_first_not_of(" \t");
    return from == line.npos ? std::string{} : line.substr(from, line.find_last_not_of(" \t") - from + 1);
}

// As udev found it, by the numbers of the drive: of one on SATA or USB the kernel's own tree says none.
std::string serial_of(const fs::path& block, const Drives& drives) {
    std::string short_one, whole;
    if (const auto numbers = line_in(block / "dev"); !numbers.empty()) {
        std::ifstream in {drives.udev / ("b" + numbers)};
        for (std::string line; std::getline(in, line);) {
            if (line.starts_with("E:ID_SERIAL_SHORT=")) short_one = line.substr(line.find('=') + 1);
            if (line.starts_with("E:ID_SERIAL=")) whole = line.substr(line.find('=') + 1);
        }
    }
    return !short_one.empty() ? short_one : !whole.empty() ? whole : line_in(block / "device/serial");
}

}  // namespace

std::expected<Drive, subos::Problem> drive_at(const std::string& device, const Drives& drives) {
    const auto      refuse = [&](std::string what, std::string help = {}) { return std::unexpected(subos::Problem{device, std::move(what), std::move(help)}); };
    std::error_code none;
    if (!fs::is_directory(drives.blocks, none)) return refuse("is written where Linux says what a drive is and what uses it, which is not so here", "on Linux: luban write; elsewhere the .img or .iso, by a program of this system");
    const auto      itself = fs::canonical(device, none);
    if (none) return refuse("is not there", "lsblk shows which there are");
    const Drive     named {.device = plain(itself.string()), .name = itself.filename().string(), .model = {}, .serial = {}, .bytes = 0};
    const auto      block = drives.blocks / named.name;
    if (itself.parent_path() != fs::canonical(drives.devices, none) || !fs::exists(block, none)) return refuse("is no drive of this computer", "lsblk shows which there are");
    if (fs::exists(block / "partition", none)) return refuse("is a part of a drive, and the whole drive is written", "lsblk shows of which");

    std::vector<std::string> parts {named.name};
    for (fs::directory_iterator it {block, none}, end; !none && it != end; it.increment(none))
        if (std::error_code no; fs::exists(it->path() / "partition", no)) parts.push_back(it->path().filename().string());
    for (const auto& part : parts) {
        const auto holders = (part == named.name ? block : block / part) / "holders";
        if (fs::is_directory(holders, none) && !fs::is_empty(holders, none)) return refuse(std::format("is in use: {} is part of something else", part));
    }
    // A file system of several drives is mounted by the name of one of them, and has no holder on any.
    for (fs::directory_iterator it {drives.btrfs, none}, end; !none && it != end; it.increment(none))
        for (const auto& part : parts)
            if (std::error_code no; fs::exists(fs::symlink_status(it->path() / "devices" / part, no))) return refuse(std::format("is in use: {} is of a btrfs that is at work", part), "lsblk -f shows which, umount it");
    for (const auto& [file, use] : {std::pair{drives.mounts, "is mounted"}, std::pair{drives.swaps, "is what this computer swaps to"}}) {
        std::ifstream in {file};
        for (std::string line; std::getline(in, line);) {
            const auto source = line.substr(0, line.find_first_of(" \t"));
            if (!source.starts_with('/')) continue;
            auto real = fs::canonical(source, none);
            if (none) real = source;
            if (std::ranges::contains(parts, real.filename().string())) return refuse(std::format("is in use: {} {}", source, use), std::format("umount {}", source));
        }
    }
    auto out = named;
    const auto size = line_in(block / "size");
    const auto read = std::from_chars(size.data(), size.data() + size.size(), out.bytes);
    out.bytes *= 512;
    if (read.ec != std::errc{} || out.bytes == 0) return refuse("has nothing in it to write to");
    if (line_in(block / "ro") == "1") return refuse("cannot be written: it is protected");
    out.model = line_in(block / "device/model"), out.serial = serial_of(block, drives);
    return out;
}

std::expected<void, subos::Problem> still_is(const Drive& was, const Drives& drives) {
    const auto is = drive_at(was.device, drives);
    if (!is) return std::unexpected(is.error());
    if (is->serial != was.serial || is->bytes != was.bytes) return std::unexpected(subos::Problem{was.device, "is another drive now than the one that was meant", "lsblk shows which there are"});
    return {};
}

std::optional<subos::Problem> not_by_serial(const Drive& drive, std::string_view said) {
    if (drive.serial.empty()) return subos::Problem{drive.device, "has no serial number, so none says that it is meant", "without --yes and --serial, at a terminal: write its name when asked"};
    if (said != drive.serial) return subos::Problem{drive.device, std::format("has the serial number {}, and not {}", drive.serial, said), "lsblk -o NAME,MODEL,SERIAL"};
    return std::nullopt;
}

std::expected<void, Problems> put_onto(const std::string& device, const fs::path& image, const Sink& tell, const std::function<std::expected<void, subos::Problem>()>& still, const std::string& blockdev) {
    std::error_code why;
    const auto      size = fs::file_size(image, why);
    if (why) return std::unexpected(Problems{{plain(image.string()), why.message(), {}}});
    const bool ours = [&] { return std::fstream{device, std::ios::binary | std::ios::in | std::ios::out}.good(); }();
    const auto does = [&](std::string what, std::vector<std::string> words) -> std::expected<void, Problems> {
        if (tell) tell({.kind = Progress::Kind::step, .text = std::format("{}{}", what, ours ? "" : ", as the administrator")});
        if (!ours) words.insert(words.begin(), "sudo");
        // It asks for a password where it wants one: at the terminal, whoever reads what it says.
        const auto ended = os::process::run({.program = words.front(), .args = {words.begin() + 1, words.end()}}, os::process::bounds{.hard = std::chrono::hours{12}});
        if (!ended) return std::unexpected(Problems{{words.front(), ended.error().message(), {}}});
        if (ended->status.success()) return {};
        const auto said = ended->err + ended->out;
        return std::unexpected(Problems{{device, std::format("is not written: {}", said.empty() ? std::format("{} ended with {}", words.front(), ended->status.shell_code()) : said.substr(0, said.find('\n'))), {}}});
    };
    // Whatever holds it without saying so where `drive_at` looks, as a pool of ZFS does: the kernel does not read the partitions of a drive
    // that is held. With the rights it is written with, and in words that are not the person's language.
    auto asks = blockdev.empty() ? std::string{"blockdev"} : blockdev;
    if (ours && blockdev.empty() && !os::env::find_executable(asks))
        for (const auto* there : {"/usr/sbin/blockdev", "/sbin/blockdev"})
            if (fs::exists(there, why)) asks = there;
    std::vector<std::string> words {"env", "LC_ALL=C", asks, "--rereadpt", device};
    if (!ours) words.insert(words.begin(), "sudo");
    if (!ours && tell) tell({.kind = Progress::Kind::step, .text = "asking whether it is free, as the administrator"});
    const auto asked = os::process::run({.program = words.front(), .args = {words.begin() + 1, words.end()}}, os::process::bounds{.hard = std::chrono::minutes{10}});
    if (!asked) return std::unexpected(Problems{{words.front(), asked.error().message(), {}}});
    const auto answer = asked->err + asked->out;
    if (answer.contains("busy")) return std::unexpected(Problems{{device, "is in use: something holds it, as a pool of ZFS would, and nothing is written", "lsblk -f shows what is on it"}});
    // That it has no partitions to read, as a file has none, is no reason; that nothing was asked is one.
    if (const auto ended = asked->status.shell_code(); ended == 126 || ended == 127 || (!ours && answer.starts_with("sudo:")))
        return std::unexpected(Problems{{device, std::format("is not written: whether it is free cannot be asked: {}", answer.substr(0, answer.find('\n'))), "blockdev, of util-linux, is needed"}});
    if (still)
        if (const auto is = still(); !is) return std::unexpected(Problems{is.error()});
    const auto from = plain(image.string());
    if (auto done = does("writing it", {"dd", "if=" + from, "of=" + device, "bs=4M", "conv=fsync,notrunc", "status=none"}); !done) return done;
    return does("reading it back", {"cmp", "-n", std::to_string(size), from, device});
}

}  // namespace luban
