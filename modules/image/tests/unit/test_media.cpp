// What a computer starts from: each part read as its firmware and its kernel read it.
import std;
import luban.image;
import luban.image.carried;
import luban.image.disk;
import mcpplibs.mtest;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import mcpplibs.os.process;

using namespace mcpplibs::mtest;
using namespace luban;
namespace os = mcpplibs::os;
namespace fs = std::filesystem;
using Kind = Entry::Kind;

namespace {
std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}
void write(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}
std::uint64_t little(std::string_view of, std::size_t at, int width) {
    std::uint64_t out = 0;
    for (int i = width; i-- > 0;) out = out << 8 | static_cast<unsigned char>(of.at(at + static_cast<std::size_t>(i)));
    return out;
}
std::uint64_t big(std::string_view of, std::size_t at, int width) {
    std::uint64_t out = 0;
    for (int i = 0; i < width; ++i) out = out << 8 | static_cast<unsigned char>(of.at(at + static_cast<std::size_t>(i)));
    return out;
}
std::uint32_t sum(std::string_view of) { return crc32({reinterpret_cast<const std::uint8_t*>(of.data()), of.size()}); }

// The partitions of a disk, where both its tables are whole and say the same: where each begins and ends, and its name.
std::vector<std::tuple<std::uint64_t, std::uint64_t, std::string>> partitions(std::string_view disk) {
    const auto last = disk.size() / 512 - 1;
    const auto table = [&](std::uint64_t at, std::uint64_t other) {
        std::string head {disk.substr(at * 512, 92)};
        expect(head.starts_with("EFI PART") && eq(little(head, 24, 8), at) && eq(little(head, 32, 8), other));
        const auto its = little(head, 16, 4);
        head.replace(16, 4, std::string(4, '\0'));
        expect(eq(sum(head), its));
        const auto all = disk.substr(little(head, 72, 8) * 512, little(head, 80, 4) * 128);
        expect(eq(sum(all), little(head, 88, 4)));
        return all;
    };
    const auto one = table(1, last);
    expect(one == table(last, 1) && eq(little(disk, 510, 2), 0xAA55u) && eq(little(disk, 446 + 4, 1), 0xEEu));
    std::vector<std::tuple<std::uint64_t, std::uint64_t, std::string>> out;
    for (std::size_t at = 0; at < one.size() && little(one, at, 8) != 0; at += 128) {
        std::string name;
        for (std::size_t i = at + 56; one[i] != '\0'; i += 2) name += one[i];
        out.emplace_back(little(one, at + 32, 8), little(one, at + 40, 8), name);
    }
    return out;
}

// A file of a FAT16 by the names the firmware compares, large and small alike.
std::optional<std::string> of_fat(std::string_view fat, std::string_view path) {
    const auto each = little(fat, 13, 1), table = little(fat, 14, 2), root = table + 2 * little(fat, 22, 2), data = root + little(fat, 17, 2) * 32 / 512;
    const auto chain = [&](std::uint64_t cluster) {
        std::string out;
        for (; cluster >= 2 && cluster < 0xFFF8; cluster = little(fat, table * 512 + cluster * 2, 2)) out += fat.substr((data + (cluster - 2) * each) * 512, each * 512);
        return out;
    };
    std::string directory {fat.substr(root * 512, (data - root) * 512)};
    for (const auto part : path | std::views::split('/')) {
        std::string name;
        bool        found = false;
        for (std::size_t at = 0; at + 32 <= directory.size() && directory[at] != '\0'; at += 32) {
            const auto r = directory.substr(at, 32);
            if (r[11] == 0x0F) {
                std::string piece;
                for (const auto i : {1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30})
                    if (const auto c = little(r, static_cast<std::size_t>(i), 2); c != 0 && c != 0xFFFF) piece += static_cast<char>(c);
                name = piece + name;
                continue;
            }
            if (name.empty()) {
                name = r.substr(0, 8), name.erase(name.find_last_not_of(' ') + 1);
                if (r[8] != ' ') name += "." + std::string{r.substr(8, 3)}, name.erase(name.find_last_not_of(' ') + 1);
            }
            if (std::exchange(name, {}) != std::string_view{part} || (r[11] & 0x08)) continue;
            directory = chain(little(r, 26, 2)), found = true;
            if (!(r[11] & 0x10)) return directory.substr(0, little(r, 28, 4));
            break;
        }
        if (!found) return std::nullopt;
    }
    return std::nullopt;
}

// A file of a disc by its name there.
std::optional<std::string> of_disc(std::string_view disc, std::string_view path) {
    auto record = disc.substr(16 * 2048 + 156, 34);
    for (const auto part : path | std::views::split('/')) {
        const auto directory = disc.substr(little(record, 2, 4) * 2048, little(record, 10, 4));
        expect(eq(little(record, 2, 4), big(record, 6, 4)));
        bool found = false;
        for (std::size_t at = 0; at < directory.size() && !found;) {
            const auto size = little(directory, at, 1);
            if (size == 0) {
                at = (at / 2048 + 1) * 2048;
                continue;
            }
            record = directory.substr(at, size), at += size;
            found  = record.substr(33, little(record, 32, 1)) == std::string_view{part};
        }
        if (!found) return std::nullopt;
    }
    return std::string{disc.substr(little(record, 2, 4) * 2048, little(record, 10, 4))};
}
}  // namespace

UTest Media__ADiskIsReadByAFirmware{"Media.ADiskIsReadByAFirmware", tag{"image"}, clause{"SYSTEM-MEDIUM"}, [] {
    const std::string kernel = [] { std::string t(3'000'001, 'k'); t.back() = 'e'; return t; }();
    const auto        esp = temp_dir() / "esp", root = temp_dir() / "root", disk = temp_dir() / "disk";
    write(root, "the files" + std::string(2 << 20, '\0') + "end");
    std::vector<Partition> parts {{"BIOS boot", kBiosBoot, random_guid(), 1 << 20, {}}, {"EFI system", kEfiSystem, random_guid(), 16 << 20, esp}, {"luban", kLinuxFiles, random_guid(), 5 << 20, root}};
    const auto at = beginnings(parts);
    expect(write_fat(esp, 16 << 20, {{.at = "EFI/BOOT/BOOTX64.EFI", .text = "loader"}, {.at = "boot/vmlinuz", .text = kernel}, {.at = "boot/limine/limine.conf", .text = "timeout: 3\n"}, {.at = "boot/limine/limine-bios.sys", .text = "stage"}}, static_cast<std::uint32_t>(at[1]), "LUBAN").has_value());
    const auto fat = read(esp);
    expect(eq(fat.size(), 16uz << 20) && eq(little(fat, 28, 4), at[1]));
    for (const auto& [name, text] : {std::pair{"EFI/BOOT/BOOTX64.EFI", std::string{"loader"}}, {"boot/vmlinuz", kernel}, {"boot/limine/limine.conf", "timeout: 3\n"}, {"boot/limine/limine-bios.sys", "stage"}}) expect(of_fat(fat, name) == text) << name;
    expect(!of_fat(fat, "boot/none"));
    expect(!write_fat(temp_dir() / "no", 1 << 20, {}, 0, "x") && !write_fat(temp_dir() / "no", 16 << 20, {{.at = "a", .text = std::string(17 << 20, 'a')}}, 0, "x"));

    expect(fatal(write_disk(disk, parts).has_value()));
    const auto all = read(disk);
    const auto those = partitions(all);
    expect(fatal(eq(those.size(), 3uz)));
    for (std::size_t i = 0; i < 3; ++i) expect(eq(std::get<0>(those[i]), at[i]) && at[i] % 2048 == 0 && eq(std::get<1>(those[i]), at[i] + parts[i].bytes / 512 - 1) && eq(std::get<2>(those[i]), parts[i].name));
    expect(all.substr(at[1] * 512, fat.size()) == fat && all.substr(at[2] * 512, 9) == "the files" && all.substr(at[2] * 512 + 9 + (2 << 20), 3) == "end");

    // The same disk as a machine takes it: what is nothing takes no room, and is nothing when it is read.
    const auto small = temp_dir() / "small.qcow2";
    expect(fatal(write_qcow2(small, disk).has_value()));
    const auto q = read(small);
    expect(q.starts_with("QFI\xfb") && eq(big(q, 24, 8), all.size()) && q.size() < all.size() / 2);
    std::string again;
    for (std::uint64_t c = 0; c * 65536 < all.size(); ++c) {
        const auto table = big(q, big(q, 40, 8) + c / 8192 * 8, 8) & ~(1ull << 63);
        const auto where = table ? big(q, table + c % 8192 * 8, 8) & ~(1ull << 63) : 0;
        again += where ? q.substr(where, 65536) : std::string(65536, '\0');
    }
    again.resize(all.size());
    expect(again == all);
    expect(eq(to_string(guid_of(kEfiSystem)), std::string{kEfiSystem}) && to_string(random_guid()) != to_string(random_guid()));
    // Its files do not fit where they are to be.
    parts[2].bytes = 1 << 20;
    expect(!write_disk(disk, parts).has_value());
}};

UTest Media__ADiscIsReadByAFirmware{"Media.ADiscIsReadByAFirmware", tag{"image"}, clause{"SYSTEM-MEDIUM"}, [] {
    const auto    file = temp_dir() / "disc";
    const Listing files {{.at = "boot/vmlinuz", .text = std::string(5000, 'k')}, {.at = "boot/limine/bios.bin", .text = std::string(64, '\0') + std::string(4, '\1') + std::string(4, '\2')}, {.at = "boot/limine/efi.bin", .text = std::string(3000, 'e')}, {.at = "EFI/BOOT/BOOTX64.EFI", .text = "loader"}};
    expect(fatal(write_disc(file, files, {.bios = "boot/limine/bios.bin", .efi = "boot/limine/efi.bin"}, "LUBAN").has_value()));
    const auto disc = read(file);
    expect(disc.substr(16 * 2048 + 1, 5) == "CD001" && of_disc(disc, "BOOT/VMLINUZ;1") == files[0].text && of_disc(disc, "EFI/BOOT/BOOTX64.EFI;1") == "loader" && of_disc(disc, "BOOT/LIMINE/EFI.BIN;1") == files[2].text && !of_disc(disc, "BOOT/NONE;1"));
    // From a disc: which each firmware starts.
    const auto catalog = std::string_view{disc}.substr(little(disc, 17 * 2048 + 71, 4) * 2048, 2048);
    std::uint64_t total = 0;
    for (std::size_t i = 0; i < 32; i += 2) total += little(catalog, i, 2);
    expect(eq(total % 0x10000, 0u) && eq(little(catalog, 32, 1), 0x88u) && eq(little(catalog, 64, 2), 0xEF91u) && eq(little(catalog, 96, 1), 0x88u));
    expect(disc.substr(little(catalog, 96 + 8, 4) * 2048, 3000) == files[2].text);
    // A BIOS starts one that was told where it lies.
    const auto bios = std::string_view{disc}.substr(little(catalog, 32 + 8, 4) * 2048, 72);
    expect(eq(little(bios, 8, 4), 16u) && eq(little(bios, 12, 4), little(catalog, 32 + 8, 4)) && eq(little(bios, 16, 4), 72u) && eq(little(bios, 20, 4), 0x01010101u + 0x02020202u));
    // And from a drive, of which the firmware's part is that one file.
    const auto those = partitions(disc);
    expect(fatal(ge(those.size(), 2uz)));
    expect(eq(std::get<2>(those[1]), "EFI system") && disc.substr(std::get<0>(those[1]) * 512, 3000) == files[2].text);
    expect(!write_disc(file, files, {.bios = {}, .efi = "none"}, "x") && write_disc(file, files, {.bios = {}, .efi = "boot/limine/efi.bin"}, "x").has_value());
    const auto alone = read(file);
    expect(eq(little(alone, little(alone, 17 * 2048 + 71, 4) * 2048, 2), 0xEF01u));
}};

UTest Media__TheKernelTakesFilesIntoItsMemory{"Media.TheKernelTakesFilesIntoItsMemory", tag{"image"}, clause{"SYSTEM-MEDIUM"}, [] {
    std::ostringstream out;
    expect(write_cpio(out, {{.kind = Kind::directory, .at = "dev", .mode = 0755}, {.kind = Kind::console, .at = "dev/console", .mode = 0600}, {.at = "init", .text = "abcde", .mode = 0755, .user = 7}, {.kind = Kind::link, .at = "sh", .text = "bin/sh", .mode = 0777}}).has_value());
    const auto text = out.str();
    std::map<std::string, std::pair<std::string, std::string>> all;
    for (std::size_t at = 0; at < text.size();) {
        expect(fatal(eq(text.substr(at, 6), "070701")));
        const auto number = [&](int n) { return std::stoul(text.substr(at + 6 + static_cast<std::size_t>(n) * 8, 8), nullptr, 16); };
        const auto size = number(6), name = number(11);
        const auto data = (at + 110 + name + 3) / 4 * 4;
        all[text.substr(at + 110, name - 1)] = {std::format("{:o} {} {},{}", number(1), number(2), number(9), number(10)), text.substr(data, size)};
        at = (data + size + 3) / 4 * 4;
    }
    expect(eq(all.size(), 5uz) && all.contains("TRAILER!!!") && eq(all["dev"].first, "40755 0 0,0") && eq(all["dev/console"].first, "20600 0 5,1") && eq(all["init"].first, "100755 7 0,0") && eq(all["init"].second, "abcde") && eq(all["sh"].second, "bin/sh"));
}};

UTest Media__AFileSystemIsToldWhatIsInIt{"Media.AFileSystemIsToldWhatIsInIt", tag{"image"}, clause{"SYSTEM-MEDIUM"}, [] {
    const auto told = as_told({{.kind = Kind::directory, .at = "a", .mode = 0700, .user = 5, .group = 6, .time = 9}, {.at = "a/say \"hi\"", .from = "/here/x y", .mode = 04755}, {.kind = Kind::link, .at = "sh", .text = "a/b"}});
    expect(fatal(told.has_value()));
    // Each by its whole name: a name alone can be read as the number of a file.
    expect(told->starts_with("mkdir \"/a\"\nsif \"/a\" mode 040700\nsif \"/a\" mtime @9\nsif \"/a\" uid 5\nsif \"/a\" gid 6\nwrite \"/here/x y\" \"/a/say \"\"hi\"\"\"\n") && told->contains("mode 0104755\n") && told->contains("symlink \"/sh\" \"a/b\"\n") && !told->contains("cd ")) << *told;
    // A name of two lines would be a thing of its own to do, and of a line that is too long the rest is read as one.
    expect(!as_told({{.at = "x\nrm y", .from = "/x"}}) && !as_told({{.kind = Kind::link, .at = "x", .text = "a\nrm y"}}) && !as_told({{.at = "x\ry", .from = "/x"}}));
    expect(!as_told({{.kind = Kind::link, .at = "x", .text = std::string(8200, 'a')}}).has_value());
    expect(form_of("box.img") == Form::disk && form_of("a/box.tar.gz") == Form::tar_gz && form_of("box/") == Form::directory && form_of("box.luban") == Form::portable && !form_of("box") && !form_of(".img") && !form_of("a/.iso"));
    expect(bytes_said("8G") == 8ull << 30 && bytes_said("600M") == 600ull << 20 && !bytes_said("8") && !bytes_said("0G") && !bytes_said("-1G") && !bytes_said("x") && !bytes_said("99999999999G"));
    const auto people = residents("root:x:0:0:root:/root:/bin/sh\nann:x:1000:1001::/home/ann:/bin/sh\nnobody:x:65534:65534::/:/bin/false\nbad:x:7:7::/home/../etc:/x\nbroken\n");
    expect(eq(people.size(), 1uz) && eq(people[0].home, "home/ann") && people[0].user == 1000 && people[0].group == 1001);
    expect(eq(package_in("/xlings/data/xpkgs/xim-x-glibc/2.44.3/lib/libc.so.6"), "xim-x-glibc/2.44.3") && package_in("/usr/lib/x").empty() && package_in("/xlings/data/xpkgs/../etc/x").empty() && package_in("/xlings/data/xpkgs/a/../../b").empty());
}};

// What it is told is done as it is meant: by the programs of this computer, where it has them.
UTest Media__ANameThatIsANumberIsAName{"Media.ANameThatIsANumberIsAName", tag{"image"}, clause{"SYSTEM-MEDIUM"}, [] {
    const std::string make = "/usr/sbin/mke2fs", tell = "/usr/sbin/debugfs";
    if (!fs::exists(make) || !fs::exists(tell)) skip("nothing here makes such a file system");
    const auto system = temp_dir() / "root.ext4", script = temp_dir() / "script", text = temp_dir() / "text";
    write(system, ""), write(text, "x");
    fs::resize_file(system, 8 << 20);
    const auto does = [](const std::string& program, std::vector<std::string> words) {
        const auto done = os::process::run({.program = program, .args = std::move(words), .in = os::process::stdio::null}, os::process::bounds{});
        expect(fatal(done.has_value() && done->status.success())) << program << (done ? done->err : done.error().message());
        return done->out;
    };
    does(make, {"-q", "-F", "-t", "ext4", system.string()});
    const Entry directory {.kind = Kind::directory, .mode = 0700, .user = 7};
    const auto  at = [&](Entry e, std::string name) { return e.at = std::move(name), e; };
    // `<2>` is the number of the root.
    const auto told = as_told({at(directory, "<2>"), at(directory, "var"), at(directory, "var/<2>"), {.at = "var/<2>/<3>", .from = text, .mode = 0600}, {.at = "<12>", .from = text}, {.kind = Kind::link, .at = "var/-p \"<2>\"", .text = "<2>"}});
    expect(fatal(told.has_value()));
    write(script, *told);
    does(tell, {"-w", "-f", script.string(), system.string()});
    const auto is = [&](std::string_view name) { return does(tell, {"-R", std::format("stat \"{}\"", name), system.string()}); };
    expect(is("/").contains("Mode:  0755") && is("/").contains("User:     0")) << is("/");
    for (const auto* name : {"/<2>", "/var/<2>"}) expect(is(name).contains("Mode:  0700") && is(name).contains("User:     7")) << name << is(name);
    expect(is("/var/<2>/<3>").contains("Mode:  0600") && is("/<12>").contains("Type: regular") && is("/var/-p \"\"<2>\"\"").contains("Type: symlink"));
}};

UTest Media__OnlyAWholeDriveNothingUsesIsWrittenOver{"Media.OnlyAWholeDriveNothingUsesIsWrittenOver", tag{"image"}, clause{"SYSTEM-WRITE"}, [] {
    // As Linux says it: names from `/`, and those udev gives its files, which not every system takes.
    if (std::string_view{os::env::system().value_or("")} == "windows") skip("what a drive is is read as Linux says it");
    const auto   at = fs::canonical(temp_dir());
    const Drives those {.devices = at / "dev", .blocks = at / "block", .mounts = at / "mounts", .swaps = at / "swaps", .btrfs = at / "btrfs", .udev = at / "udev"};
    for (const auto* name : {"sda", "sda1", "sdb", "sdb1", "sdc", "sdc1", "sdd", "sde", "sdf"}) write(at / "dev" / name, "");
    for (const auto* name : {"sda", "sdb", "sdc", "sdd", "sde", "sdf"}) write(at / "block" / name / "size", std::string_view{name} == "sdd" ? "0\n" : "2048\n");
    for (const auto* name : {"sda", "sdb", "sdc"}) write(at / "block" / name / (name + std::string{"1"}) / "partition", "1\n"), write(at / "block" / (name + std::string{"1"}) / "partition", "1\n");
    write(at / "block/sdb/sdb1/holders/dm-0", "");
    write(at / "block/sdf/ro", "1\n");
    write(at / "block/sde/device/model", "  A Drive  \n"), write(at / "block/sde/device/serial", "S1 \n");
    write(at / "mounts", std::format("proc /proc proc rw 0 0\n{} / ext4 rw 0 0\n", (at / "dev/sda1").string()));
    write(at / "swaps", std::format("Filename\tType\n{}\tpartition\n", (at / "dev/sdc1").string()));
    const auto why = [&](std::string_view name) {
        const auto is = drive_at((at / "dev" / name).string(), those);
        return is ? std::string{} : is.error().what;
    };
    expect(why("sda").contains("is mounted") && why("sda1").contains("part of a drive") && why("sdb").contains("part of something else") && why("sdc").contains("swaps to") && why("sdd").contains("nothing in it") && why("sdf").contains("protected") && why("none").contains("not there"));
    write(at / "elsewhere/sde", "");
    expect(!drive_at((at / "elsewhere/sde").string(), those) && !drive_at((at / "mounts").string(), those));
    auto elsewhere = those;
    elsewhere.blocks = at / "no such";
    const auto unknown = drive_at((at / "dev/sde").string(), elsewhere);
    expect(!unknown && unknown.error().help.contains("on Linux"));
    const auto good = drive_at((at / "dev/sde").string(), those);
    expect(fatal(good.has_value()));
    expect(eq(good->name, "sde") && eq(good->model, "A Drive") && eq(good->serial, "S1") && eq(good->bytes, 1048576u));
    // By a link to it it is itself.
    if (os::fs::create_link("sda1", at / "dev/by-name", false)) expect(why("by-name").contains("part of a drive"));
    // A file system of several drives is mounted by one of them, and is on each.
    for (const auto* name : {"sdg", "sdg1"}) write(at / "dev" / name, "");
    write(at / "block/sdg/size", "2048\n"), write(at / "block/sdg/sdg1/partition", "1\n"), write(at / "block/sdg1/partition", "1\n");
    expect(eq(why("sdg"), ""));
    write(at / "btrfs/0f3a/devices/sdg1", "");
    expect(why("sdg").contains("btrfs"));

    // The serial number is the one udev found, by the numbers of the drive; else the kernel's own; else there is none.
    const auto serial = [&] { return drive_at((at / "dev/sde").string(), those).value_or(Drive{}).serial; };
    write(at / "block/sde/dev", "8:64\n");
    write(at / "udev/b8:64", "S:disk/by-id/x\nE:ID_SERIAL=Model_SHORT123\nE:ID_SERIAL_SHORT=SHORT123\n");
    expect(eq(serial(), "SHORT123"));
    write(at / "udev/b8:64", "E:ID_SERIAL=Model_SHORT123\n");
    expect(eq(serial(), "Model_SHORT123"));
    write(at / "udev/b8:64", "E:ID_BUS=usb\n");
    expect(eq(serial(), "S1"));

    // Asked again right before it is written, it is the same one: by its number and its size, and as free as it was.
    expect(still_is(*good, those).has_value());
    write(at / "block/sde/size", "4096\n");
    expect(still_is(*good, those).error().what.contains("another drive"));
    write(at / "block/sde/size", "2048\n"), write(at / "udev/b8:64", "E:ID_SERIAL_SHORT=other\n");
    expect(still_is(*good, those).error().what.contains("another drive"));
    write(at / "udev/b8:64", ""), write(at / "mounts", std::format("{} /x ext4 rw 0 0\n", (at / "dev/sde").string()));
    expect(still_is(*good, those).error().what.contains("is mounted"));

    // A number said beforehand means a drive that has it, and none means one that has none.
    expect(!not_by_serial(*good, "S1") && not_by_serial(*good, "S2")->what.contains("and not S2"));
    write(at / "mounts", ""), write(at / "block/sde/device/serial", "");
    const auto none = drive_at((at / "dev/sde").string(), those);
    expect(fatal(none.has_value()));
    expect(eq(none->serial, "") && not_by_serial(*none, "sde")->what.contains("has no serial number") && not_by_serial(*none, "")->what.contains("has no serial number"));
}};

UTest Media__WhatIsPutOntoOneIsReadBack{"Media.WhatIsPutOntoOneIsReadBack", tag{"image"}, clause{"SYSTEM-WRITE"}, [] {
    // Drives are found and written on Linux alone, with its `dd` and `cmp`: those of BSD answer otherwise.
    if (std::string_view{os::env::system().value_or("")} != "linux") skip("a drive is written on Linux alone");
    if (!fs::exists("/usr/bin/cmp") || !(fs::exists("/usr/bin/dd") || fs::exists("/bin/dd"))) skip("nothing here copies a drive");
    const auto image = temp_dir() / "image", drive = temp_dir() / "drive";
    write(image, std::string(5'000'000, 'i')), write(drive, std::string(6'000'000, 'd'));
    std::vector<std::string> told;
    const auto done = put_onto(drive.string(), image, [&](const Progress& p) { told.push_back(p.text); });
    expect(done.has_value()) << (done ? "" : done.error().front().what);
    const auto now = read(drive);
    expect(eq(now.size(), 6'000'000uz) && now.starts_with(std::string(5'000'000, 'i')) && now.ends_with(std::string(1'000'000, 'd')) && eq(told.size(), 2uz));
    expect(!put_onto(drive.string(), temp_dir() / "none", {}));

    // Where the kernel says that something holds it, or whoever is asked last says no, nothing is written.
    const auto held = temp_dir() / "blockdev";
    write(held, "#!/bin/sh\necho 'blockdev: ioctl error on BLKRRPART: Device or resource busy' >&2\nexit 1\n");
    static_cast<void>(os::fs::set_executable(held, true));
    write(drive, std::string(6'000'000, 'd'));
    const auto busy = put_onto(drive.string(), image, {}, {}, held.string());
    expect(!busy && busy.error().front().what.contains("something holds it"));
    const auto no = put_onto(drive.string(), image, {}, [] { return std::expected<void, subos::Problem>{std::unexpected(subos::Problem{"it", "is another now", {}})}; });
    expect(!no && no.error().front().what == "is another now");
    expect(!put_onto(drive.string(), image, {}, {}, (temp_dir() / "no-such-program").string()));
    expect(read(drive) == std::string(6'000'000, 'd'));
}};
