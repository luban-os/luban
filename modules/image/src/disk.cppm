// luban.image.disk: what a computer's firmware and kernel read before there is a system: a table of partitions (GPT), the partition the
// firmware reads (FAT16), a disc it starts from as from a drive (ISO 9660 with El Torito), files for the kernel's memory (cpio), and a disk
// that takes only the room of what is in it (qcow2). Written here, byte for byte, so that no tool of a system is needed for it.
export module luban.image.disk;

import std;
export import luban.image.listing;

export namespace luban {

using Guid = std::array<std::uint8_t, 16>;
Guid        random_guid();
Guid        guid_of(std::string_view text);
std::string to_string(const Guid& guid);
std::uint32_t crc32(std::span<const std::uint8_t> bytes);

inline constexpr std::string_view kBiosBoot = "21686148-6449-6e6f-744e-656564454649", kEfiSystem = "c12a7328-f81f-11d2-ba4b-00a0c93ec93b", kLinuxFiles = "0fc63daf-8483-4772-8e79-3d69d8477de4";

struct Partition {
    std::string           name;
    std::string_view      type;
    Guid                  itself;
    std::uint64_t         bytes { 0 };
    std::filesystem::path content;    // what is in it; empty: nothing yet
};
// Where each begins on the disk, in sectors of 512 bytes: every one at a whole MiB.
std::vector<std::uint64_t> beginnings(std::span<const Partition> partitions);
std::expected<void, std::string> write_disk(const std::filesystem::path& to, std::span<const Partition> partitions);

// The files, each at its name, in a FAT16 of so many bytes; `before`: the sectors of the disk that are before it.
std::expected<void, std::string> write_fat(const std::filesystem::path& to, std::uint64_t bytes, const Listing& files, std::uint32_t before, std::string_view label);

// Which of its files the firmware starts: `bios` patched as limine's is, `efi` a FAT of its own. No `bios`: EFI alone.
struct Starts {
    std::string bios, efi;
};
std::expected<void, std::string> write_disc(const std::filesystem::path& to, const Listing& files, const Starts& starts, std::string_view label);

std::expected<void, std::string> write_cpio(std::ostream& to, const Listing& files, std::stop_token over = {});
std::expected<void, std::string> write_qcow2(const std::filesystem::path& to, const std::filesystem::path& disk);

}  // namespace luban

module :private;

namespace luban {

namespace fs = std::filesystem;

namespace {

constexpr std::uint64_t kSector = 512, kWhole = 2048, kDiscBlock = 2048;    // of a partition's beginning, in sectors; of a disc

using Bytes = std::vector<std::uint8_t>;

void little(Bytes& b, std::size_t at, std::uint64_t value, int width) {
    for (int i = 0; i < width; ++i) b[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(value >> (8 * i));
}
void big(Bytes& b, std::size_t at, std::uint64_t value, int width) {
    for (int i = 0; i < width; ++i) b[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(value >> (8 * (width - 1 - i)));
}
void text(Bytes& b, std::size_t at, std::string_view what) { std::ranges::copy(what, b.begin() + static_cast<std::ptrdiff_t>(at)); }

constexpr std::uint64_t up(std::uint64_t v, std::uint64_t to) { return (v + to - 1) / to * to; }

std::unexpected<std::string> no(std::string why) { return std::unexpected(std::move(why)); }

void put(std::ostream& to, const Bytes& b) { to.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size())); }

std::uint64_t size_of(const Entry& e) { return e.kind != Entry::Kind::file ? 0 : e.from.empty() ? e.text.size() : e.size; }

// What is in a file, all of it, in pieces.
std::expected<void, std::string> pour(std::ostream& to, const Entry& e) {
    if (e.from.empty()) {
        to.write(e.text.data(), static_cast<std::streamsize>(e.text.size()));
        return {};
    }
    std::ifstream     in {e.from, std::ios::binary};
    std::vector<char> piece(std::min<std::uint64_t>(1 << 20, std::max<std::uint64_t>(e.size, 1)));
    for (auto left = e.size; left != 0;) {
        const auto part = std::min<std::uint64_t>(left, piece.size());
        if (!in.read(piece.data(), static_cast<std::streamsize>(part))) return no(std::format("{} changed while it was read", e.from.string()));
        to.write(piece.data(), static_cast<std::streamsize>(part));
        left -= part;
    }
    return {};
}

std::expected<Bytes, std::string> bytes_of(const Entry& e) {
    std::ostringstream out;
    if (auto done = pour(out, e); !done) return no(done.error());
    const auto all = std::move(out).str();
    return Bytes{all.begin(), all.end()};
}

bool nothing(const std::vector<char>& piece, std::streamsize n) {
    static const std::vector<char> kNothing(1 << 20);
    return std::memcmp(piece.data(), kNothing.data(), static_cast<std::size_t>(n)) == 0;
}

// One that is written over, of so many bytes.
std::expected<std::fstream, std::string> sized(const fs::path& to, std::uint64_t bytes) {
    std::ofstream {to, std::ios::binary | std::ios::trunc};
    std::error_code why;
    fs::resize_file(to, bytes, why);
    if (why) return no(std::format("{}: {}", to.string(), why.message()));
    std::fstream out {to, std::ios::binary | std::ios::in | std::ios::out};
    if (!out) return no(std::format("{} cannot be written", to.string()));
    return out;
}

}  // namespace

// ── names and sums ───────────────────────────────────────────────────

namespace {
// As it is written: the first three fields the other way round.
constexpr std::array<std::size_t, 16> kOrder {3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15};
}

Guid guid_of(std::string_view said) {
    Guid        raw {}, out {};
    std::size_t n = 0;
    for (std::size_t i = 0; i + 1 < said.size() && n < raw.size(); i += 2) {
        if (said[i] == '-') ++i;
        std::from_chars(said.data() + i, said.data() + i + 2, raw[n++], 16);
    }
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = raw[kOrder[i]];
    return out;
}

std::string to_string(const Guid& guid) {
    std::string out;
    for (std::size_t i = 0; i < guid.size(); ++i) out += std::format("{}{:02x}", i == 4 || i == 6 || i == 8 || i == 10 ? "-" : "", guid[kOrder[i]]);
    return out;
}

Guid random_guid() {
    std::random_device chance;
    Guid               out;
    for (auto& b : out) b = static_cast<std::uint8_t>(chance());
    out[7] = static_cast<std::uint8_t>((out[7] & 0x0f) | 0x40);    // of the fourth kind: by chance
    out[8] = static_cast<std::uint8_t>((out[8] & 0x3f) | 0x80);
    return out;
}

std::uint32_t crc32(std::span<const std::uint8_t> bytes) {
    static const auto table = [] {
        std::array<std::uint32_t, 256> t {};
        for (std::uint32_t i = 0; i < 256; ++i) {
            t[i] = i;
            for (int k = 0; k < 8; ++k) t[i] = (t[i] & 1) ? 0xEDB88320u ^ (t[i] >> 1) : t[i] >> 1;
        }
        return t;
    }();
    auto crc = ~std::uint32_t{0};
    for (const auto b : bytes) crc = table[(crc ^ b) & 0xff] ^ (crc >> 8);
    return ~crc;
}

// ── partitions ───────────────────────────────────────────────────────

namespace {

struct Listed {
    Guid          type, itself;
    std::uint64_t first, last, attributes;
    std::string   name;
};

// The table at the beginning of a disk and once more at its end, and the sector before it that says to older programs that all is taken.
// What that sector starts on a computer without EFI stays as it is.
void write_table(std::iostream& f, std::uint64_t sectors, std::uint64_t first, std::uint64_t last, std::uint32_t room, std::span<const Listed> those) {
    Bytes table(static_cast<std::size_t>(room) * 128);
    for (std::size_t i = 0; i < those.size(); ++i) {
        const auto  at = i * 128;
        const auto& p  = those[i];
        std::ranges::copy(p.type, table.begin() + static_cast<std::ptrdiff_t>(at));
        std::ranges::copy(p.itself, table.begin() + static_cast<std::ptrdiff_t>(at + 16));
        little(table, at + 32, p.first, 8), little(table, at + 40, p.last, 8), little(table, at + 48, p.attributes, 8);
        for (std::size_t k = 0; k < p.name.size() && k < 36; ++k) little(table, at + 56 + k * 2, static_cast<std::uint8_t>(p.name[k]), 2);
    }
    const auto disk = random_guid();
    const auto its  = table.size() / kSector;
    const auto head = [&](std::uint64_t here, std::uint64_t other, std::uint64_t where) {
        Bytes h(kSector);
        text(h, 0, "EFI PART");
        little(h, 8, 0x00010000, 4), little(h, 12, 92, 4), little(h, 24, here, 8), little(h, 32, other, 8), little(h, 40, first, 8), little(h, 48, last, 8);
        std::ranges::copy(disk, h.begin() + 56);
        little(h, 72, where, 8), little(h, 80, room, 4), little(h, 84, 128, 4), little(h, 88, crc32(table), 4);
        little(h, 16, crc32(std::span{h}.first(92)), 4);
        return h;
    };
    Bytes before(kSector);
    f.seekg(0);
    f.read(reinterpret_cast<char*>(before.data()), 440);
    f.clear();
    before[446 + 2] = 0x02, before[446 + 4] = 0xEE;
    for (int i = 5; i < 8; ++i) before[446 + static_cast<std::size_t>(i)] = 0xFF;
    little(before, 446 + 8, 1, 4), little(before, 446 + 12, std::min<std::uint64_t>(sectors - 1, 0xFFFFFFFF), 4);
    before[510] = 0x55, before[511] = 0xAA;
    const auto at = [&](std::uint64_t sector, const Bytes& b) { f.seekp(static_cast<std::streamoff>(sector * kSector)), put(f, b); };
    at(0, before), at(1, head(1, sectors - 1, 2)), at(2, table), at(sectors - 1 - its, table), at(sectors - 1, head(sectors - 1, 1, sectors - 1 - its));
}

}  // namespace

std::vector<std::uint64_t> beginnings(std::span<const Partition> partitions) {
    std::vector<std::uint64_t> out;
    for (std::uint64_t at = kWhole; const auto& p : partitions) {
        out.push_back(at);
        at = up(at + up(p.bytes, kSector) / kSector, kWhole);
    }
    return out;
}

std::expected<void, std::string> write_disk(const fs::path& to, std::span<const Partition> partitions) {
    const auto at      = beginnings(partitions);
    const auto sectors = up(at.back() + up(partitions.back().bytes, kSector) / kSector, kWhole) + kWhole;    // the other table in the last MiB
    auto       out     = sized(to, sectors * kSector);
    if (!out) return no(out.error());
    std::vector<Listed> those;
    for (std::size_t i = 0; i < partitions.size(); ++i) those.push_back({guid_of(partitions[i].type), partitions[i].itself, at[i], at[i] + up(partitions[i].bytes, kSector) / kSector - 1, 0, partitions[i].name});
    write_table(*out, sectors, 34, sectors - 34, 128, those);
    std::vector<char> piece(1 << 20);
    for (std::size_t i = 0; i < partitions.size(); ++i) {
        const auto& p = partitions[i];
        if (p.content.empty()) continue;
        std::error_code none;
        if (fs::file_size(p.content, none) > p.bytes || none) return no(std::format("{} does not fit where it is to be", p.content.string()));
        std::ifstream in {p.content, std::ios::binary};
        for (std::uint64_t where = at[i] * kSector; in; where += piece.size()) {
            in.read(piece.data(), static_cast<std::streamsize>(piece.size()));
            const auto n = in.gcount();
            // What is nothing is not written, and takes no room here.
            if (n == 0 || nothing(piece, n)) continue;
            out->seekp(static_cast<std::streamoff>(where));
            out->write(piece.data(), n);
        }
    }
    out->flush();
    return *out ? std::expected<void, std::string>{} : no(std::format("{} cannot be written: is there room?", to.string()));
}

// ── the firmware's partition ─────────────────────────────────────────

namespace {

struct Node {
    std::string                 name;
    const Entry*                file { nullptr };    // none: a directory
    std::map<std::string, Node> within;
    std::array<char, 11>        short_name {};
    bool                        long_one { false };
    std::uint32_t               cluster { 0 }, size { 0 };
    std::size_t                 records() const { return 1 + (long_one ? (name.size() + 12) / 13 : 0); }
};

// Eight letters, a dot and three, all large: what a FAT calls a file. The others have a name of this kind made up, and their own beside it.
void name_all(Node& directory) {
    const auto plain = [](char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; };
    int        n     = 0;
    for (auto& [name, one] : directory.within) {
        const auto dot  = name.rfind('.');
        const auto stem = name.substr(0, dot), rest = dot == name.npos ? std::string{} : name.substr(dot + 1);
        one.long_one = stem.empty() || stem.size() > 8 || rest.size() > 3 || !std::ranges::all_of(stem + rest, plain);
        const auto large = [&](std::string text) {
            for (auto& c : text) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : plain(c) ? c : '_';
            return text;
        };
        one.short_name.fill(' ');
        std::ranges::copy(one.long_one ? std::format("{}~{}", large(stem.substr(0, 5)), ++n) : stem, one.short_name.begin());
        std::ranges::copy(large(rest.substr(0, 3)), one.short_name.begin() + 8);
        name_all(one);
    }
}

void record(Bytes& img, std::size_t& at, const Node& n, bool directory, std::uint32_t cluster, std::uint32_t size) {
    if (n.long_one) {
        std::uint8_t sum = 0;
        for (const char c : n.short_name) sum = static_cast<std::uint8_t>(((sum & 1) << 7) + (sum >> 1) + static_cast<std::uint8_t>(c));
        const auto parts = n.records() - 1;
        for (auto k = parts; k-- > 0; at += 32) {
            img[at] = static_cast<std::uint8_t>((k + 1) | (k + 1 == parts ? 0x40 : 0)), img[at + 11] = 0x0F, img[at + 13] = sum;
            constexpr std::array<std::size_t, 13> where {1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30};
            for (std::size_t j = 0; j < where.size(); ++j) {
                const auto c = k * 13 + j;
                little(img, at + where[j], c < n.name.size() ? static_cast<std::uint8_t>(n.name[c]) : c == n.name.size() ? 0 : 0xFFFF, 2);
            }
        }
    }
    text(img, at, {n.short_name.data(), n.short_name.size()});
    img[at + 11] = directory ? 0x10 : 0x20;
    little(img, at + 16, 0x5A21, 2), little(img, at + 24, 0x5A21, 2), little(img, at + 26, cluster, 2), little(img, at + 28, size, 4);
    at += 32;
}

}  // namespace

std::expected<void, std::string> write_fat(const fs::path& to, std::uint64_t bytes, const Listing& files, std::uint32_t before, std::string_view label) {
    constexpr std::uint32_t kReserved = 4, kAtRoot = 512, kRootSectors = kAtRoot * 32 / kSector;
    const auto    sectors = static_cast<std::uint32_t>(bytes / kSector);
    std::uint32_t each = 1, table = 1;    // sectors of a cluster, and of the table that says which follows which
    while (sectors / each > 65524) each *= 2;
    const auto clusters = [&] { return (sectors - kReserved - 2 * table - kRootSectors) / each; };
    while ((clusters() + 2) * 2 > table * kSector) ++table;
    if (bytes < 8 << 20 || each > 64 || clusters() < 4085) return no("a partition for the firmware has 8 MiB to 2 GiB");

    Node root;
    for (const auto& f : files) {
        auto* at = &root;
        for (const auto part : f.at | std::views::split('/')) {
            const std::string name {std::string_view{part}};
            at       = &at->within[name];
            at->name = name;
        }
        if (size_of(f) > 0xFFFFFFFF) return no(std::format("{} is longer than a firmware reads", f.at));
        at->file = &f, at->size = static_cast<std::uint32_t>(size_of(f));
    }
    name_all(root);

    std::vector<std::uint16_t> next(clusters() + 2);
    next[0] = 0xFFF8, next[1] = 0xFFFF;
    std::uint32_t free = 2;
    const auto    room = [&](this auto&& self, Node& directory) -> bool {
        for (auto& one : directory.within | std::views::values) {
            std::size_t need = one.size;
            if (!one.file) need = 32 * std::ranges::fold_left(one.within | std::views::values | std::views::transform(&Node::records), std::size_t{2}, std::plus{});
            const auto count = static_cast<std::uint32_t>(up(need, each * kSector) / (each * kSector));
            if (count == 0) continue;
            if (free + count > next.size()) return false;
            one.cluster = free;
            for (std::uint32_t k = 0; k < count; ++k) next[free + k] = k + 1 == count ? 0xFFFF : static_cast<std::uint16_t>(free + k + 1);
            free += count;
            if (!self(one)) return false;
        }
        return true;
    };
    if (!room(root)) return no("what the firmware starts is longer than its partition");

    Bytes img(static_cast<std::size_t>(sectors) * kSector);
    img[0] = 0xEB, img[1] = 0x3C, img[2] = 0x90;
    text(img, 3, "LUBAN   ");
    little(img, 11, kSector, 2), little(img, 13, each, 1), little(img, 14, kReserved, 2), little(img, 16, 2, 1), little(img, 17, kAtRoot, 2);
    little(img, 19, sectors < 65536 ? sectors : 0, 2), little(img, 21, 0xF8, 1), little(img, 22, table, 2), little(img, 24, 63, 2), little(img, 26, 255, 2);
    little(img, 28, before, 4), little(img, 32, sectors < 65536 ? 0 : sectors, 4), little(img, 36, 0x80, 1), little(img, 38, 0x29, 1), little(img, 39, 0x4C55424E, 4);
    const auto called = std::format("{:<11}", label.substr(0, 11));
    text(img, 43, called), text(img, 54, "FAT16   ");
    img[510] = 0x55, img[511] = 0xAA;
    for (std::size_t copy = 0; copy < 2; ++copy)
        for (std::size_t i = 0; i < next.size(); ++i) little(img, (kReserved + copy * table) * kSector + i * 2, next[i], 2);
    const auto at_root = (kReserved + 2 * table) * kSector;
    const auto where   = [&](std::uint32_t cluster) { return at_root + (kRootSectors + (cluster - 2) * each) * kSector; };
    const auto fill    = [&](this auto&& self, const Node& directory, std::size_t at, std::uint32_t above) -> std::expected<void, std::string> {
        if (&directory == &root) {
            text(img, at, called), img[at + 11] = 0x08;
            at += 32;
        } else {
            Node dot;
            dot.short_name.fill(' '), dot.short_name[0] = '.';
            record(img, at, dot, true, directory.cluster, 0);
            dot.short_name[1] = '.';
            record(img, at, dot, true, above, 0);
        }
        for (const auto& one : directory.within | std::views::values) {
            record(img, at, one, !one.file, one.cluster, one.size);
            if (!one.file) {
                if (auto done = self(one, where(one.cluster), directory.cluster); !done) return done;
            } else if (one.size != 0) {
                const auto content = bytes_of(*one.file);
                if (!content) return no(content.error());
                std::ranges::copy(*content, img.begin() + static_cast<std::ptrdiff_t>(where(one.cluster)));
            }
        }
        return {};
    };
    if (auto done = fill(root, at_root, 0); !done) return done;
    std::ofstream out {to, std::ios::binary | std::ios::trunc};
    put(out, img);
    out.close();
    return out ? std::expected<void, std::string>{} : no(std::format("{} cannot be written", to.string()));
}

// ── a disc ───────────────────────────────────────────────────────────

namespace {

struct On_disc {
    std::string                    name;
    const Entry*                   file { nullptr };
    std::map<std::string, On_disc> within;
    std::uint64_t                  block { 0 }, bytes { 0 };
    std::size_t                    number { 0 };    // among the directories
};

// A number as a disc has it: little first, then big first.
void both(Bytes& b, std::size_t at, std::uint64_t value, int width) { little(b, at, value, width), big(b, at + static_cast<std::size_t>(width), value, width); }

Bytes disc_record(std::string_view name, const On_disc& of) {
    Bytes r(up(33 + name.size(), 2));
    r[0] = static_cast<std::uint8_t>(r.size());
    both(r, 2, of.block, 4), both(r, 10, of.bytes, 4);
    r[18] = 125, r[19] = 1, r[20] = 1;    // the first of January 2025, a date that is not now
    r[25] = of.file ? 0 : 2;
    both(r, 28, 1, 2);
    r[32] = static_cast<std::uint8_t>(name.size());
    text(r, 33, name);
    return r;
}

Bytes disc_directory(const On_disc& of, const On_disc& above) {
    Bytes      out;
    const auto add = [&](const Bytes& r) {
        if (out.size() % kDiscBlock + r.size() > kDiscBlock) out.resize(up(out.size(), kDiscBlock));
        out.append_range(r);
    };
    add(disc_record(std::string_view{"\0", 1}, of));
    add(disc_record("\1", above));
    for (const auto& one : of.within | std::views::values) add(disc_record(one.file ? one.name + ";1" : one.name, one));
    out.resize(up(out.size(), kDiscBlock));
    return out;
}

}  // namespace

std::expected<void, std::string> write_disc(const fs::path& to, const Listing& files, const Starts& starts, std::string_view label) {
    On_disc root;
    std::map<std::string, On_disc*> by_name;
    for (const auto& f : files) {
        auto* at = &root;
        for (const auto part : f.at | std::views::split('/')) {
            std::string name {std::string_view{part}};
            for (auto& c : name) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
            at       = &at->within[name];
            at->name = name;
        }
        if (size_of(f) > 0xFFFFFFFF - kDiscBlock) return no(std::format("{} is longer than a disc holds in one: 4 GiB", f.at));
        at->file = &f, at->bytes = size_of(f), by_name[f.at] = at;
    }
    if (!by_name.contains(starts.efi) || (!starts.bios.empty() && !by_name.contains(starts.bios))) return no("what the firmware starts is not among the files");

    // The directories, each after the one it is in; then the files.
    std::vector<std::pair<On_disc*, On_disc*>> directories {{&root, &root}};
    for (std::size_t i = 0; i < directories.size(); ++i)
        for (auto& one : directories[i].first->within | std::views::values)
            if (!one.file) directories.emplace_back(&one, directories[i].first);
    constexpr std::uint64_t kCatalog = 19, kPathsLittle = 20, kPathsBig = 21;
    std::uint64_t free = 22;
    for (std::size_t i = 0; i < directories.size(); ++i) {
        auto& d = *directories[i].first;
        d.number = i + 1, d.block = free, d.bytes = disc_directory(d, d).size();
        free += d.bytes / kDiscBlock;
    }
    for (auto* one : by_name | std::views::values) one->block = free, free += up(one->bytes, kDiscBlock) / kDiscBlock;
    const auto data = free * (kDiscBlock / kSector), sectors = data + 64;    // and the other table of partitions
    auto       out  = sized(to, sectors * kSector);
    if (!out) return no(out.error());
    const auto at = [&](std::uint64_t block, const Bytes& b) { out->seekp(static_cast<std::streamoff>(block * kDiscBlock)), put(*out, b); };

    Bytes paths[2];
    for (const bool other : {false, true})
        for (const auto& [d, above] : directories) {
            const auto name = d == &root ? std::string(1, '\0') : d->name;
            Bytes      r(up(8 + name.size(), 2));
            r[0] = static_cast<std::uint8_t>(name.size());
            (other ? big : little)(r, 2, d->block, 4), (other ? big : little)(r, 6, above->number, 2);
            text(r, 8, name);
            paths[other].append_range(r);
        }
    if (paths[0].size() > kDiscBlock) return no("has more directories than are written here");

    Bytes says(kDiscBlock);
    says[0] = 1, text(says, 1, "CD001"), says[6] = 1;
    text(says, 8, std::string(32, ' ')), text(says, 40, std::format("{:<32}", label.substr(0, 32)));
    both(says, 80, free, 4), both(says, 120, 1, 2), both(says, 124, 1, 2), both(says, 128, kDiscBlock, 2), both(says, 132, paths[0].size(), 4);
    little(says, 140, kPathsLittle, 4), big(says, 148, kPathsBig, 4);
    std::ranges::copy(disc_record(std::string_view{"\0", 1}, root), says.begin() + 156);
    text(says, 190, std::string(623, ' '));
    for (const auto when : {813, 830, 847, 864}) text(says, static_cast<std::size_t>(when), std::string(16, '0'));
    says[881] = 1;
    Bytes starting(kDiscBlock), last(kDiscBlock);
    text(starting, 1, "CD001"), starting[6] = 1, text(starting, 7, "EL TORITO SPECIFICATION"), little(starting, 71, kCatalog, 4);
    last[0] = 0xFF, text(last, 1, "CD001"), last[6] = 1;
    at(16, says), at(17, starting), at(18, last), at(kPathsLittle, paths[0]), at(kPathsBig, paths[1]);

    // Which to start: that of a BIOS first, where there is one, and EFI's after it.
    const auto& efi       = *by_name.at(starts.efi);
    const auto  efi_long  = up(efi.bytes, kSector) / kSector;
    const bool  bios      = !starts.bios.empty();
    if (efi_long == 0 || efi_long > 0xFFFF) return no(std::format("{} is no image a firmware starts", starts.efi));
    Bytes catalog(kDiscBlock);
    catalog[0] = 1, catalog[1] = bios ? 0 : 0xEF, catalog[30] = 0x55, catalog[31] = 0xAA;
    std::uint32_t sum = 0;
    for (std::size_t i = 0; i < 32; i += 2) sum += static_cast<std::uint32_t>(catalog[i] | catalog[i + 1] << 8);
    little(catalog, 28, 0x10000 - (sum & 0xFFFF), 2);
    const auto entry = [&](std::size_t where, std::uint64_t count, std::uint64_t block) { catalog[where] = 0x88, little(catalog, where + 6, count, 2), little(catalog, where + 8, block, 4); };
    if (bios) {
        entry(32, 4, by_name.at(starts.bios)->block);
        catalog[64] = 0x91, catalog[65] = 0xEF, little(catalog, 66, 1, 2);
        entry(96, efi_long, efi.block);
    } else entry(32, efi_long, efi.block);
    at(kCatalog, catalog);

    for (const auto& [d, above] : directories) at(d->block, disc_directory(*d, *above));
    for (const auto& [name, one] : by_name) {
        out->seekp(static_cast<std::streamoff>(one->block * kDiscBlock));
        if (name != starts.bios || !bios) {
            if (auto done = pour(*out, *one->file); !done) return done;
            continue;
        }
        // It is told where it lies, which it cannot find out.
        auto all = bytes_of(*one->file);
        if (!all) return no(all.error());
        if (all->size() < 64) return no(std::format("{} is no image a firmware starts", name));
        all->resize(up(all->size(), 4));
        std::uint32_t words = 0;
        for (std::size_t i = 64; i < all->size(); i += 4) words += static_cast<std::uint32_t>((*all)[i]) | static_cast<std::uint32_t>((*all)[i + 1]) << 8 | static_cast<std::uint32_t>((*all)[i + 2]) << 16 | static_cast<std::uint32_t>((*all)[i + 3]) << 24;
        little(*all, 8, 16, 4), little(*all, 12, one->block, 4), little(*all, 16, one->bytes, 4), little(*all, 20, words, 4);
        put(*out, *all);
    }

    // On a drive it is a disk with partitions, of which the firmware's is that one file.
    constexpr std::uint64_t kNeededAndRead = (1ull << 60) | 1, kFirst = 64;
    constexpr std::string_view kData = "ebd0a0a2-b9e5-4433-87c0-68b6b72699c7";
    const auto begins = efi.block * (kDiscBlock / kSector), ends = begins + efi_long - 1;
    std::vector<Listed> those {{guid_of(kData), random_guid(), kFirst, begins - 1, kNeededAndRead, "ISO9660"}, {guid_of(kEfiSystem), random_guid(), begins, ends, kNeededAndRead, "EFI system"}};
    if (ends + 1 < data) those.push_back({guid_of(kData), random_guid(), ends + 1, data - 1, kNeededAndRead, "ISO9660"});
    write_table(*out, sectors, kFirst, data, 248, those);
    out->flush();
    return *out ? std::expected<void, std::string>{} : no(std::format("{} cannot be written: is there room?", to.string()));
}

// ── for the kernel's memory, and for a machine ───────────────────────

std::expected<void, std::string> write_cpio(std::ostream& to, const Listing& files, std::stop_token over) {
    std::uint32_t number = 0;
    const auto    one    = [&](std::string_view name, unsigned mode, std::uint64_t size, const Entry& e) {
        const bool console = e.kind == Entry::Kind::console;
        const auto head    = std::format("070701{:08X}{:08X}{:08X}{:08X}{:08X}{:08X}{:08X}{:08X}{:08X}{:08X}{:08X}{:08X}{:08X}", ++number, mode, e.user, e.group, 1, static_cast<std::uint32_t>(e.time), size, 0, 0, console ? 5 : 0, console ? 1 : 0, name.size() + 1, 0);
        to << head << name << '\0';
        for (auto n = head.size() + name.size() + 1; n % 4 != 0; ++n) to.put('\0');
    };
    for (const auto& e : files) {
        if (over.stop_requested()) return no(std::string{kNoMore});
        const auto size = e.kind == Entry::Kind::link ? e.text.size() : size_of(e);
        if (size > 0xFFFFFFFF) return no(std::format("{} is longer than what a kernel takes into its memory: 4 GiB", e.at));
        const unsigned kind = e.kind == Entry::Kind::directory ? 0040000 : e.kind == Entry::Kind::link ? 0120000 : e.kind == Entry::Kind::console ? 0020000 : 0100000;
        one(e.at, kind | (e.mode & 07777), size, e);
        if (e.kind == Entry::Kind::link) to << e.text;
        else if (e.kind == Entry::Kind::file)
            if (auto done = pour(to, e); !done) return done;
        for (auto n = size; n % 4 != 0; ++n) to.put('\0');
    }
    one("TRAILER!!!", 0, 0, Entry{});
    to.flush();
    return to ? std::expected<void, std::string>{} : no("cannot be written: is there room?");
}

std::expected<void, std::string> write_qcow2(const fs::path& to, const fs::path& disk) {
    // A cluster of 64 KiB; one table says where 8192 of them are, and one counts 32768.
    constexpr std::uint64_t kCluster = 1 << 16, kInTable = kCluster / 8, kCounted = kCluster / 2, kOnce = 1ull << 63;
    std::error_code why;
    const auto      size = fs::file_size(disk, why);
    std::ifstream   in {disk, std::ios::binary};
    if (why || !in) return no(std::format("{} cannot be read", disk.string()));
    const auto        clusters = up(size, kCluster) / kCluster, tables = std::max<std::uint64_t>(1, up(clusters, kInTable) / kInTable);
    std::vector<char> piece(kCluster);
    // What is nothing is not there.
    std::vector<bool> used(clusters), table_used(tables);
    std::uint64_t     kept = 0;
    for (std::uint64_t c = 0; c < clusters; ++c) {
        in.read(piece.data(), static_cast<std::streamsize>(kCluster));
        if (nothing(piece, in.gcount())) continue;
        used[c] = table_used[c / kInTable] = true, ++kept;
    }
    const auto its = static_cast<std::uint64_t>(std::ranges::count(table_used, true)), first = up(tables * 8, kCluster) / kCluster;
    // What counts is counted as well.
    std::uint64_t counts = 1, of_counts = 1;
    const auto    total = [&] { return 1 + first + of_counts + counts + its + kept; };
    while (up(total(), kCounted) / kCounted > counts || up(counts * 8, kCluster) / kCluster > of_counts) counts = std::max(counts, up(total(), kCounted) / kCounted), of_counts = up(counts * 8, kCluster) / kCluster;
    const auto at_counts = 1 + first, at_blocks = at_counts + of_counts, at_tables = at_blocks + counts, at_data = at_tables + its;

    Bytes head(kCluster), first_table(first * kCluster), count_table(of_counts * kCluster), blocks(counts * kCluster);
    text(head, 0, "QFI\xfb");
    big(head, 4, 3, 4), big(head, 20, 16, 4), big(head, 24, size, 8), big(head, 36, tables, 4), big(head, 40, kCluster, 8), big(head, 48, at_counts * kCluster, 8), big(head, 56, of_counts, 4), big(head, 96, 4, 4), big(head, 100, 104, 4);
    for (std::uint64_t i = 0; i < counts; ++i) big(count_table, i * 8, (at_blocks + i) * kCluster, 8);
    for (std::uint64_t i = 0; i < total(); ++i) big(blocks, i * 2, 1, 2);
    std::ofstream out {to, std::ios::binary | std::ios::trunc};
    if (!out) return no(std::format("{} cannot be written", to.string()));
    for (std::uint64_t t = 0, next = at_tables; t < tables; ++t)
        if (table_used[t]) big(first_table, t * 8, next++ * kCluster | kOnce, 8);
    put(out, head), put(out, first_table), put(out, count_table), put(out, blocks);
    for (std::uint64_t t = 0, next = at_data; t < tables; ++t) {
        if (!table_used[t]) continue;
        Bytes table(kCluster);
        for (std::uint64_t i = 0; i < kInTable && t * kInTable + i < clusters; ++i)
            if (used[t * kInTable + i]) big(table, i * 8, next++ * kCluster | kOnce, 8);
        put(out, table);
    }
    for (std::uint64_t c = 0; c < clusters; ++c) {
        if (!used[c]) continue;
        in.clear();
        in.seekg(static_cast<std::streamoff>(c * kCluster));
        std::ranges::fill(piece, '\0');
        in.read(piece.data(), static_cast<std::streamsize>(kCluster));
        out.write(piece.data(), static_cast<std::streamsize>(kCluster));
    }
    out.close();
    return out ? std::expected<void, std::string>{} : no(std::format("{} cannot be written: is there room?", to.string()));
}

}  // namespace luban
