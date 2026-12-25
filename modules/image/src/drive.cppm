// luban.image.drive: a drive of this computer as something that is written over. Whatever is on it is lost, so it is one whole drive that
// nothing uses, or it is not touched.
export module luban.image.drive;

import std;
export import luban.systems.xlings;

export namespace luban {

struct Drive {
    std::string   device, name;    // `/dev/sdb`, `sdb`
    std::string   model, serial;   // its name again where it has none
    std::uint64_t bytes { 0 };
};
// Where this system says what drives it has and what is in use of them.
struct Drives {
    std::filesystem::path devices {"/dev"}, blocks {"/sys/class/block"}, mounts {"/proc/self/mounts"}, swaps {"/proc/swaps"};
};
// The drive at a name, `/dev/sdb` or a link to it, or why it is not to be written over.
std::expected<Drive, subos::Problem> drive_at(const std::string& device, const Drives& drives = {});

// Puts an image onto it from its beginning, and reads it back. Where only the system's administrator may, it is asked by `sudo`.
std::expected<void, Problems> put_onto(const std::string& device, const std::filesystem::path& image, const Sink& tell);

}  // namespace luban

module :private;

import luban.home;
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
    out.model = line_in(block / "device/model"), out.serial = line_in(block / "device/serial");
    if (out.serial.empty()) out.serial = out.name;
    return out;
}

std::expected<void, Problems> put_onto(const std::string& device, const fs::path& image, const Sink& tell) {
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
    const auto from = plain(image.string());
    if (auto done = does("writing it", {"dd", "if=" + from, "of=" + device, "bs=4M", "conv=fsync,notrunc", "status=none"}); !done) return done;
    return does("reading it back", {"cmp", "-n", std::to_string(size), from, device});
}

}  // namespace luban
