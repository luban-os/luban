// luban.image.medium: a system in the form others take one in: a directory, an archive for a container or for WSL, and what a computer or a
// machine starts from: a file system, a disk, a disc. A computer that starts from one of these comes from its firmware to limine, from there
// to the kernel, and from the kernel to the system's own first program: nothing of luban's stands between them.
export module luban.image.medium;

import std;
export import luban.image.plain;
export import luban.home.finding;

export namespace luban {

enum class Form : std::uint8_t { portable, directory, tar, tar_gz, tar_xz, tar_zst, files, disk, qcow2, disc };
// What each is, by the ending a file of it has.
struct Way {
    std::string_view ending;
    Form             form;
    std::string_view use;                      // for a person
    bool             kernel { false };         // a computer starts with the one in it
    bool             grows { false };          // its files can become more
    bool             drive { false };          // it is put onto one as it is
};
inline constexpr std::string_view kForLuban = "for `luban import`", kForOthers = "for others", kToStart = "to start from";
inline constexpr Way kWays[] {
    {".luban", Form::portable, kForLuban},
    {".tar", Form::tar, kForOthers}, {".tar.gz", Form::tar_gz, kForOthers}, {".tgz", Form::tar_gz, kForOthers}, {".tar.xz", Form::tar_xz, kForOthers}, {".tar.zst", Form::tar_zst, kForOthers}, {"/", Form::directory, kForOthers},
    {".img", Form::disk, kToStart, true, true, true}, {".raw", Form::disk, kToStart, true, true, true}, {".qcow2", Form::qcow2, kToStart, true, true}, {".iso", Form::disc, kToStart, true, false, true}, {".ext4", Form::files, kToStart, false, true},
};
// By the name of a file, `box.img`, `box/`; nothing where it says none.
const Way* way_of(std::string_view file);
// The endings of those that are so, each form once: `.img, .qcow2 and .iso`.
std::string endings(bool (*so)(const Way&));

struct Medium {
    std::filesystem::path to;
    const Way*            way;
    std::filesystem::path kernel;         // else the one of the system
    std::uint64_t         size { 0 };     // of its root; 0: what is in it and as much again
    std::filesystem::path room {};        // a directory it is made in, where the one it is for is slow to work in; else that one
    std::string           called {};      // for a person; else the path
};
// Written whole or not at all; the files that were put into it.
std::expected<std::size_t, Problems> write_medium(const System& system, const Medium& medium, const Finding& finding, const Sink& tell, std::stop_token over);

// Gives a finished file its name, where nothing has that: what came to be there meanwhile stays.
std::expected<void, std::string> put_in_place(const std::filesystem::path& finished, const std::filesystem::path& to);

// Of `8G` its bytes; nothing where it is no size.
std::optional<std::uint64_t> bytes_said(std::string_view size);

// What `debugfs` is told to put a tree into a file system: each file, whose it is and what may be done with it.
std::expected<std::string, std::string> as_told(const Listing& files);

}  // namespace luban

module :private;

import luban.home;
import luban.image.disk;
import luban.image.tar;
import luban.systems.accounts;
import openhal.disk.place;
import openhal.disk.qcow2;
import openhal.disk.raw;
import mcpplibs.os.fs;
import mcpplibs.os.process;

namespace luban {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;
namespace dsk = openhal::disk;

namespace {

constexpr std::uint64_t kMiB = 1 << 20, kFirmware = 64 * kMiB;

std::unexpected<Problems> no(std::string where, std::string what, std::string help = {}) { return std::unexpected(Problems{{std::move(where), std::move(what), std::move(help)}}); }
std::unexpected<Problems> no(const fs::path& where, const std::string& what) { return no(plain(where.string()), what); }

class Writing {
public:
    Writing(const System& system, const Medium& medium, const Finding& finding, const Sink& tell, std::stop_token over)
        : system_(system), medium_(medium), finding_(finding), tell_(tell), over_(std::move(over)), called_(medium.called.empty() ? plain(medium.to.string()) : medium.called), elsewhere_(!medium.room.empty() && medium.way->form != Form::directory),
          room_((elsewhere_ ? medium.room / medium.to.filename() : medium.to).string() + ".making") {}
    // Only what this one made is removed.
    ~Writing() {
        if (made_) static_cast<void>(os::fs::remove_tree(room_));
    }
    Writing(const Writing&) = delete;

    std::expected<std::size_t, Problems> whole() {
        std::error_code why;
        if (!fs::create_directory(room_, why)) return no(plain(room_.string()), why ? why.message() : "is there: another is writing it, or was ended while it did", why ? "" : "remove it, where nobody is writing it");
        made_ = true;
        // The accounts and the files of its users pass through here.
        if (auto done = permit({room_}, "700"); !done) return no(room_, done.error());
        auto plain = plain_of(system_, tell_, over_);
        if (!plain) return std::unexpected(plain.error());
        plain_ = std::move(*plain);
        if (medium_.way->use == kToStart) {
            if (plain_.init.empty()) return no(std::format("the system {}", system_.name()), "has no first program, /sbin/init: nothing would go on after the kernel", std::format("luban run {} -- xlings install busybox, or systemd; or export it as an archive", system_.name()));
            starts_by_itself(plain_, system_);
        }
        const auto done = written();
        if (!done) return std::unexpected(done.error());
        if (*done != medium_.to) {
            // The files of its users are whoever's it is who made it.
            if (medium_.way->form != Form::directory)
                if (auto held = permit({*done}, "600"); !held) return no(*done, held.error());
            const auto finished = elsewhere_ ? brought(*done) : done;
            if (!finished) return std::unexpected(finished.error());
            if (const auto put = put_in_place(*finished, medium_.to); !put) return no(called_, put.error());
        }
        return plain_.files.size();
    }

private:
    void step(std::string text) const {
        if (tell_) tell_({.kind = Progress::Kind::step, .text = std::move(text)});
    }
    void note(std::string text) const {
        if (tell_) tell_({.kind = Progress::Kind::note, .text = std::move(text)});
    }

    // The bytes alone: what may be done with a file is said of all of them at once.
    std::expected<void, std::string> contents(const fs::path& from, const fs::path& to) {
        std::ifstream in {from, std::ios::binary};
        std::ofstream out {to, std::ios::binary | std::ios::trunc};
        while (in && out && !over_.stop_requested()) in.read(piece_.data(), static_cast<std::streamsize>(piece_.size())), out.write(piece_.data(), in.gcount());
        out.close();
        if (over_.stop_requested()) return std::unexpected(std::string{kNoMore});
        return in.eof() && out ? std::expected<void, std::string>{} : std::unexpected("cannot be written: is there room?");
    }
    // Beside where it is to be, whole and under another name.
    std::expected<fs::path, Problems> brought(const fs::path& done) {
        step(std::format("writing {}", called_));
        const fs::path beside {medium_.to.string() + ".partial"};
        if (const auto made = os::fs::publish(beside, ""); !made)
            return no(called_ + ".partial", made.error().code == os::errc::exists ? "is there: another is writing it, or was ended while it did" : made.error().message(), "remove it, where nobody is writing it");
        const auto copied = permit({beside}, "600").and_then([&] { return contents(done, beside); });
        if (copied) return beside;
        std::error_code none;
        fs::remove(beside, none);
        return no(called_, copied.error());
    }

    std::expected<fs::path, Problems> written() {
        switch (medium_.way->form) {
            case Form::directory: return as_directory();
            case Form::tar: return as_archive({}, {});
            case Form::tar_gz: return as_archive("gzip", ".gz");
            case Form::tar_xz: return as_archive("xz", ".xz");
            case Form::tar_zst: return as_archive("zstd", ".zst");
            case Form::files: return as_files(random_guid());
            case Form::disk: return as_disk();
            case Form::qcow2: {
                const auto disk = as_disk();
                if (!disk) return disk;
                step("leaving out what is empty");
                const auto to = room_ / "as.qcow2";
                const auto from = dsk::place_at(*disk, false), into = dsk::place_at(to, true, true);
                if (!from || !into) return no(called_, from ? into.error() : from.error());
                const auto done = dsk::raw().open(*from, false, nullptr).and_then([&](auto one) { return dsk::qcow2().compact(*one, *into); });
                if (!done) return no(called_, done.error());
                return to;
            }
            case Form::disc: return as_disc();
            case Form::portable: break;
        }
        return no(called_, "is not written here");
    }

    // ── what does it ──────────────────────────────────────────────────

    // Programs for file systems are not found by their names everywhere.
    std::string tool(std::string_view package, std::string_view name) const {
        if (auto found = finding_.program(package, {name}); !found.empty()) return found;
        std::error_code none;
        for (const std::string_view in : {"/usr/sbin", "/sbin"})
            if (const auto file = std::format("{}/{}", in, name); fs::is_regular_file(file, none)) return file;
        return {};
    }

    std::expected<void, Problems> does(const std::string& name, const std::string& program, std::vector<std::string> words, const std::string& help, bool quiet = false) const {
        if (program.empty()) return no(name, "is needed for this, and is not here", help);
        const auto ended = os::process::run({.program = program, .args = std::move(words), .in = os::process::stdio::null}, os::process::bounds{.hard = std::chrono::hours{2}});
        if (!ended) return no(name, ended.error().message());
        if (over_.stop_requested()) return no(name, std::string{kNoMore});
        // Some of these go on after what they could not do, and end well.
        const auto said = ended->err | std::views::split('\n') | std::views::transform([](auto l) { return std::string_view{l}; }) | std::views::filter([](auto l) { return !l.empty() && !l.starts_with("debugfs "); }) | std::ranges::to<std::vector<std::string_view>>();
        if (!ended->status.success() || (quiet && !said.empty())) return no(name, said.empty() ? std::format("ended with {}", ended->status.shell_code()) : std::string{said.front()});
        return {};
    }

    // ── for a container ───────────────────────────────────────────────

    std::expected<fs::path, Problems> as_archive(const std::string& pack, const std::string& ending) {
        step(std::format("writing {}", called_));
        const auto    to = room_ / "all.tar";
        std::ofstream file {to, std::ios::binary | std::ios::trunc};
        TarWriter     writer {file};
        for (std::size_t i = 0; i < plain_.files.size(); ++i) {
            if (over_.stop_requested()) return no(called_, std::string{kNoMore});
            if (tell_ && i % 64 == 0) tell_({.text = plain_.files[i].at, .part = static_cast<double>(i) / static_cast<double>(plain_.files.size())});
            if (auto done = writer.add(plain_.files[i]); !done) return no(called_, done.error());
        }
        if (auto done = writer.end(); !done) return no(called_, done.error());
        file.close();
        if (pack.empty()) return to;
        step("packing it");
        if (auto done = does(pack, tool(pack, pack), {pack == "gzip" ? "-nf" : pack == "xz" ? "-fT0" : "-qfT0", to.string()}, "the archive without it: name it .tar"); !done) return std::unexpected(done.error());
        return fs::path{to.string() + ending};
    }

    std::expected<fs::path, Problems> as_directory() {
        step(std::format("writing {}", called_));
        const auto                                root = room_ / "root";
        std::map<unsigned, std::vector<fs::path>> modes;
        std::error_code                           why;
        fs::create_directory(root, why);
        for (const auto& e : plain_.files) {
            if (over_.stop_requested()) return no(called_, std::string{kNoMore});
            const auto at = root / e.at;
            if (e.kind == Entry::Kind::directory) fs::create_directory(at, why);
            else if (e.kind == Entry::Kind::link) {
                if (const auto made = os::fs::create_link(e.text, at, false); !made) return no(at, made.error().message());
            } else if (e.kind == Entry::Kind::file) {
                if (!e.from.empty()) {
                    if (const auto done = contents(e.from, at); !done) return no(at, done.error());
                } else if (auto done = write_passing(at, e.text); !done) return no(at, done.error());
            }
            if (why) return no(at, why.message());
            if (e.kind != Entry::Kind::link && e.kind != Entry::Kind::console) modes[e.mode].push_back(at);
        }
        // Whoever has no right to one's own directory cannot move it either: the innermost first.
        for (auto& [mode, files] : modes)
            if (auto done = permit(files | std::views::reverse | std::ranges::to<std::vector>(), std::format("{:o}", mode)); !done) return no(called_, done.error());
        note("its files are yours, and of its root's and its users' only in the other forms");
        return root;
    }

    // ── for a computer ────────────────────────────────────────────────

    std::expected<fs::path, Problems> as_files(const Guid& itself) {
        std::uint64_t needs = 0;
        for (const auto& e : plain_.files) needs += (e.size + e.text.size() + 4095) / 4096 * 4096 + 512;
        const auto size = medium_.size != 0 ? medium_.size : std::max((needs * 2 + 256 * kMiB) / kMiB * kMiB, 512 * kMiB);
        if (size < needs + needs / 10 + 32 * kMiB) return no(std::string{"--size"}, std::format("is less than what is in {}: {} MB, and some for the file system", system_.name(), needs / kMiB));
        step(std::format("writing its files, onto {} MB", size / kMiB));
        const auto to = room_ / "root.ext4", script = room_ / "script";
        std::ofstream {to, std::ios::binary | std::ios::trunc};
        std::error_code why;
        fs::resize_file(to, size, why);
        if (why) return no(to, why.message());
        const std::string help = "xlings install e2fsprogs";
        // As many files as its size would have, and never fewer than there are.
        const auto count = std::max<std::uint64_t>(size / 16384, plain_.files.size() * 2);
        if (auto done = does("mke2fs", tool("e2fsprogs", "mke2fs"), {"-q", "-F", "-t", "ext4", "-L", "luban", "-U", to_string(itself), "-m", "1", "-N", std::to_string(count), "-E", "root_owner=0:0", to.string()}, help); !done) return std::unexpected(done.error());
        // What is made here comes from a file as well.
        for (int n = 0; auto& e : plain_.files)
            if (e.kind == Entry::Kind::file && e.from.empty()) {
                e.from = room_ / std::format("text-{}", ++n);
                e.size = e.text.size();
                if (auto done = write_passing(e.from, e.text); !done) return no(e.from, done.error());
            }
        const auto told = as_told(plain_.files);
        if (!told) return no(called_, told.error());
        if (auto done = write_passing(script, *told); !done) return no(script, done.error());
        if (auto done = does("debugfs", tool("e2fsprogs", "debugfs"), {"-w", "-f", script.string(), to.string()}, help, true); !done) return std::unexpected(done.error());
        if (auto done = does("e2fsck", tool("e2fsprogs", "e2fsck"), {"-fn", to.string()}, help); !done) return std::unexpected(done.error());
        return to;
    }

    std::expected<Entry, Problems> kernel() const {
        fs::path file = medium_.kernel;
        if (file.empty())
            for (const auto& e : plain_.files)
                if (e.at.starts_with("usr/lib/modules/") && e.at.ends_with("/vmlinuz"))
                    if (const auto here = system_.leads_to("/" + e.at)) file = *here;
        std::error_code why;
        if (file.empty()) return no(std::format("the system {}", system_.name()), "has no kernel, and a computer starts with one", std::format("luban run {} -- xlings install linux-kernel, or linux-kernel-virt for a virtual machine; or --kernel <file>", system_.name()));
        const auto size = fs::file_size(file, why);
        if (why) return no(file, "is no kernel: " + why.message());
        return Entry{.at = "boot/vmlinuz", .from = file, .size = size};
    }

    // What limine is, of which each firmware starts its own part.
    std::expected<fs::path, Problems> limine() const {
        std::vector<fs::path> in;
        for (const auto& version : finding_.installed("limine")) in.push_back(version / "share/limine");
        in.append_range(std::vector<fs::path>{"/usr/share/limine", "/usr/local/share/limine"});
        std::error_code none;
        for (const auto& d : in)
            if (fs::is_regular_file(d / loader(), none)) return d;
        return no("limine", "is what starts the kernel, and is not here", "xlings install limine");
    }
    bool        bios() const { return plain_.machine == "x86_64"; }
    std::string loader() const { return bios() ? "BOOTX64.EFI" : "BOOTAA64.EFI"; }

    std::expected<Entry, Problems> of_limine(const fs::path& limine, const char* name, std::string at) const {
        std::error_code why;
        const auto      size = fs::file_size(limine / name, why);
        if (why) return no(limine / name, why.message());
        return Entry{.at = std::move(at), .from = limine / name, .size = size};
    }

    // The kernel says what it does on the screen and, for a machine without one, on its first line.
    std::string told_by_limine(std::string_view kernel, std::string_view more) const {
        return std::format("timeout: 3\n\n/{}\n    protocol: linux\n    path: boot():/boot/vmlinuz\n{}    cmdline: console=tty0 console={} {}\n", system_.title().empty() ? system_.name() : system_.title(), more, bios() ? "ttyS0" : "ttyAMA0", kernel);
    }

    std::expected<Listing, Problems> firmware_files(const fs::path& limine, std::string says) const {
        Listing out;
        auto    vmlinuz = kernel(), first = of_limine(limine, loader().c_str(), "EFI/BOOT/" + loader());
        if (!vmlinuz) return std::unexpected(vmlinuz.error());
        if (!first) return std::unexpected(first.error());
        out.push_back(std::move(*vmlinuz)), out.push_back(std::move(*first));
        out.push_back({.at = "boot/limine/limine.conf", .text = std::move(says)});
        if (bios()) {
            auto next = of_limine(limine, "limine-bios.sys", "boot/limine/limine-bios.sys");
            if (!next) return std::unexpected(next.error());
            out.push_back(std::move(*next));
        }
        return out;
    }

    // What a computer without EFI starts is put before the partitions by limine's own program.
    void for_a_bios(const fs::path& disk) const {
        if (!bios()) return;
        if (const auto done = does("limine", tool("limine", "limine"), {"bios-install", disk.string()}, "xlings install limine"); !done) note(std::format("it starts with EFI only: limine {}", done.error().front().what));
    }

    std::expected<fs::path, Problems> as_disk() {
        // What it lacks is said before the long part of it.
        const auto its = limine();
        if (!its) return std::unexpected(its.error());
        const auto itself = random_guid();
        auto       firm   = firmware_files(*its, told_by_limine(std::format("root=PARTUUID={} rw rootwait init={}", to_string(itself), plain_.init), ""));
        if (!firm) return std::unexpected(firm.error());
        const auto root = as_files(itself);
        if (!root) return root;
        std::error_code why;
        step("making a disk of it");
        const auto             to = room_ / "disk", esp = room_ / "firmware";
        std::vector<Partition> parts;
        if (bios()) parts.push_back({"BIOS boot", kBiosBoot, random_guid(), kMiB, {}});
        parts.push_back({"EFI system", kEfiSystem, random_guid(), kFirmware, esp});
        parts.push_back({"luban", kLinuxFiles, itself, fs::file_size(*root, why), *root});
        if (auto done = write_fat(esp, kFirmware, *firm, static_cast<std::uint32_t>(beginnings(parts)[parts.size() - 2]), "LUBAN"); !done) return no(called_, done.error());
        if (auto done = write_disk(to, parts); !done) return no(called_, done.error());
        fs::remove(*root, why);
        for_a_bios(to);
        return to;
    }

    // The whole system is in the memory of the computer that starts from it, which a disc cannot be written to for.
    std::expected<fs::path, Problems> as_disc() {
        const auto its = limine();
        if (!its) return std::unexpected(its.error());
        auto firm = firmware_files(*its, told_by_limine("rdinit=" + plain_.init, "    module_path: boot():/boot/system.img\n"));
        if (!firm) return std::unexpected(firm.error());
        Starts how {.bios = {}, .efi = "boot/limine/limine-uefi-cd.bin"};
        if (bios()) how.bios = "boot/limine/limine-bios-cd.bin";
        for (const auto* name : {"limine-uefi-cd.bin", "limine-bios-cd.bin"}) {
            if (!bios() && std::string_view{name}.contains("bios")) continue;
            auto one = of_limine(*its, name, std::format("boot/limine/{}", name));
            if (!one) return std::unexpected(one.error());
            firm->push_back(std::move(*one));
        }
        step("writing its files, for the memory of whatever starts from it");
        // Nothing gives its first program a console there but this.
        plain_.files.insert(std::ranges::find_if(plain_.files, [](const Entry& e) { return e.at > "dev/console"; }), Entry{.kind = Entry::Kind::console, .at = "dev/console", .mode = 0600});
        auto system = room_ / "system.img";
        {
            std::ofstream out {system, std::ios::binary | std::ios::trunc};
            if (auto done = write_cpio(out, plain_.files, over_); !done) return no(called_, done.error());
        }
        if (const auto gzip = tool("gzip", "gzip"); !gzip.empty()) {
            step("packing them");
            if (auto done = does("gzip", gzip, {"-nf", system.string()}, {}); !done) return std::unexpected(done.error());
            system += ".gz";
        }
        std::error_code why;
        firm->push_back({.at = "boot/system.img", .from = system, .size = fs::file_size(system, why)});
        const auto to = room_ / "disc";
        step("making a disc of it");
        if (auto done = write_disc(to, *firm, how, "LUBAN"); !done) return no(called_, done.error());
        for_a_bios(to);
        return to;
    }

    const System&   system_;
    const Medium&   medium_;
    const Finding&  finding_;
    const Sink&     tell_;
    std::stop_token over_;
    std::string     called_;
    bool            elsewhere_;
    fs::path        room_;    // gone with this
    bool            made_ { false };
    std::vector<char> piece_ = std::vector<char>(1 << 20);
    Plain           plain_;
};

// As `debugfs` reads a word.
std::string in_words(std::string_view word) {
    std::string out = "\"";
    for (const char c : word) out += c == '"' ? "\"\"" : std::string(1, c);
    return out + '"';
}

}  // namespace

const Way* way_of(std::string_view file) {
    for (const auto& w : kWays)
        if (file.size() > w.ending.size() && file.ends_with(w.ending) && (w.form == Form::directory || !file.substr(0, file.size() - w.ending.size()).ends_with('/'))) return &w;
    return nullptr;
}

std::string endings(bool (*so)(const Way&)) {
    std::vector<const Way*> all;
    for (const auto& w : kWays)
        if (so(w) && std::ranges::none_of(all, [&](const Way* other) { return other->form == w.form; })) all.push_back(&w);
    std::string out;
    for (std::size_t i = 0; i < all.size(); ++i) out += std::format("{}{}", i == 0 ? "" : i + 1 == all.size() ? " and " : ", ", all[i]->form == Form::directory ? "a directory/" : all[i]->ending);
    return out;
}

std::optional<std::uint64_t> bytes_said(std::string_view size) {
    std::uint64_t n = 0;
    const auto [end, wrong] = std::from_chars(size.data(), size.data() + size.size(), n);
    const std::string_view unit {end, size.data() + size.size()};
    if (wrong != std::errc{} || n == 0 || n > 1 << 20) return std::nullopt;
    if (unit == "M" || unit == "MB") return n << 20;
    if (unit == "G" || unit == "GB") return n << 30;
    return std::nullopt;
}

std::expected<std::string, std::string> as_told(const Listing& files) {
    constexpr std::size_t kLongest = 8000;    // of a line: a longer one is read as two
    const auto of_more = [](std::string_view text) { return text.find_first_of("\r\n") != text.npos; };
    std::string out;
    for (const auto& e : files) {
        if (e.kind == Entry::Kind::console) continue;
        // One line is one thing to do.
        if (of_more(e.at) || (e.kind == Entry::Kind::link && of_more(e.text)) || of_more(e.from.string())) return std::unexpected(std::format("holds a name of more than one line, `{}`, which this form cannot have", e.at));
        // Each by its whole name: `<2>` by itself would be read as the second file there is, which is the root.
        const auto  word = in_words("/" + e.at);
        std::string told;
        unsigned    kind = 0100000;
        switch (e.kind) {
            // It begins with one of these.
            case Entry::Kind::directory: kind = 0040000, told = std::format("mkdir {}\n", word); break;
            case Entry::Kind::link: kind = 0120000, told = std::format("symlink {} {}\n", word, in_words(e.text)); break;
            default: told = std::format("write {} {}\n", in_words(e.from.string()), word);
        }
        if (e.kind != Entry::Kind::link) told += std::format("sif {} mode 0{:o}\nsif {} mtime @{}\n", word, kind | (e.mode & 07777), word, e.time);
        told += std::format("sif {} uid {}\nsif {} gid {}\n", word, e.user, word, e.group);
        for (const auto line : told | std::views::split('\n'))
            if (std::string_view{line}.size() > kLongest) return std::unexpected(std::format("holds a name that is too long for this form, `{}`", e.at.substr(0, 200)));
        out += told;
    }
    return out;
}

std::expected<void, std::string> put_in_place(const fs::path& finished, const fs::path& to) {
    auto            put = os::fs::rename(finished, to, false);
    std::error_code none;
    // A volume that has no such renaming, as one shared with a machine: nothing is there a moment before.
    if (!put && put.error().code == os::errc::not_supported && !fs::exists(fs::symlink_status(to, none))) put = os::fs::rename(finished, to, true);
    if (put) return {};
    return std::unexpected(put.error().code == os::errc::exists ? "is there, and stays as it is" : put.error().message());
}

std::expected<std::size_t, Problems> write_medium(const System& system, const Medium& medium, const Finding& finding, const Sink& tell, std::stop_token over) {
    return Writing{system, medium, finding, tell, std::move(over)}.whole();
}

}  // namespace luban
