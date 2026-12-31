// luban.image.tar: an archive as `tar` reads and writes one (POSIX ustar, with pax records for what does not fit). One that is read may be
// anybody's: a name that leaves the directory, a device, a file longer than the archive end it before anything of that is written.
export module luban.image.tar;

import std;
export import luban.image.listing;

export namespace luban {

class TarWriter {
public:
    explicit TarWriter(std::ostream& to) : to_(to) {}
    std::expected<void, std::string> add(const Entry& entry);
    // What says that nothing follows.
    std::expected<void, std::string> end();

private:
    void header(std::string_view name, char type, std::uint64_t size, const Entry& of, std::string_view link = {});
    void fill(std::uint64_t size);
    std::ostream& to_;
};

// The entries of one, in their order. Of a file `size` bytes are read after it, by `text` or `unpack`, or passed over by the next.
class TarReader {
public:
    static std::expected<TarReader, std::string> open(const std::filesystem::path& file);
    // Nothing at its end.
    std::expected<std::optional<Entry>, std::string> next();
    std::expected<std::string, std::string>          text(std::size_t most);
    // Into this file, which was not there.
    std::expected<void, std::string>                 unpack(const std::filesystem::path& to);

private:
    std::expected<void, std::string> pass_over();
    std::ifstream in_;
    std::uint64_t left_ { 0 }, padding_ { 0 }, rest_ { 0 };    // of the file being read, what fills its last block, and of the archive
};

// The entries beneath `prefix` of an archive, unpacked into a directory. What is there is replaced; nothing is written through a link, whoever
// made that, and an archive that writes a name twice is refused. `every`: asked of each before it is written, whether it is wanted, and may
// change it. How many there were.
std::expected<std::size_t, std::string> unpack(const std::filesystem::path& archive, std::string_view prefix, const std::filesystem::path& into,
                                               const std::function<bool(Entry&)>& every = {}, std::stop_token over = {});

}  // namespace luban

module :private;

import luban.systems.accounts;
import mcpplibs.os.fs;

namespace luban {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

namespace {

constexpr std::size_t kBlock = 512, kPiece = 1 << 20, kMostSaid = 1 << 20;
constexpr std::uint64_t kMostInField = 077777777777;

using Block = std::array<char, kBlock>;

void octal(Block& into, std::size_t at, std::size_t width, std::uint64_t value) {
    const auto text = std::format("{:0{}o}", value, width - 1);
    std::ranges::copy(text, into.begin() + static_cast<std::ptrdiff_t>(at));
}

std::string_view field(const Block& of, std::size_t at, std::size_t width) {
    const std::string_view all {of.data() + at, width};
    return all.substr(0, all.find('\0'));
}

// A number in octal, or, where its first bit says so, as it is.
std::optional<std::uint64_t> number(const Block& of, std::size_t at, std::size_t width) {
    if (static_cast<unsigned char>(of[at]) & 0x80) {
        std::uint64_t out = static_cast<unsigned char>(of[at]) & 0x7f;
        for (std::size_t i = 1; i < width; ++i) {
            if (out >> 55) return std::nullopt;
            out = out << 8 | static_cast<unsigned char>(of[at + i]);
        }
        return out;
    }
    auto text = field(of, at, width);
    while (text.starts_with(' ')) text.remove_prefix(1);
    while (text.ends_with(' ')) text.remove_suffix(1);
    std::uint64_t out = 0;
    if (text.empty()) return out;
    const auto [end, wrong] = std::from_chars(text.data(), text.data() + text.size(), out, 8);
    return wrong == std::errc{} && end == text.data() + text.size() ? std::optional{out} : std::nullopt;
}

std::uint64_t sum_of(const Block& header) {
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < kBlock; ++i) sum += i >= 148 && i < 156 ? ' ' : static_cast<unsigned char>(header[i]);
    return sum;
}

// `<length> <key>=<value>\n`, of which the length is one part.
std::string record(std::string_view key, std::string_view value) {
    const auto  rest = std::format(" {}={}\n", key, value);
    std::size_t all  = rest.size() + 1;
    while (std::to_string(all).size() + rest.size() != all) all = std::to_string(all).size() + rest.size();
    return std::to_string(all) + rest;
}

std::expected<std::map<std::string, std::string>, std::string> records(std::string_view text) {
    std::map<std::string, std::string> out;
    while (!text.empty()) {
        std::size_t all = 0;
        const auto [end, wrong] = std::from_chars(text.data(), text.data() + text.size(), all);
        const auto head  = static_cast<std::size_t>(end - text.data()) + 1;
        if (wrong != std::errc{} || all <= head || all > text.size()) return std::unexpected("has a record that does not read");
        const auto one   = text.substr(head, all - head - 1);
        const auto equal = one.find('=');
        if (equal == one.npos) return std::unexpected("has a record that does not read");
        out[std::string{one.substr(0, equal)}] = one.substr(equal + 1);
        text.remove_prefix(all);
    }
    return out;
}

}  // namespace

// ── written ──────────────────────────────────────────────────────────

void TarWriter::header(std::string_view name, char type, std::uint64_t size, const Entry& of, std::string_view link) {
    Block h {};
    std::ranges::copy(name.substr(0, 100), h.begin());
    octal(h, 100, 8, of.mode);
    octal(h, 108, 8, of.user);
    octal(h, 116, 8, of.group);
    octal(h, 124, 12, std::min(size, kMostInField));
    octal(h, 136, 12, static_cast<std::uint64_t>(std::max<std::int64_t>(of.time, 0)));
    h[156] = type;
    std::ranges::copy(link.substr(0, 100), h.begin() + 157);
    std::ranges::copy(std::string_view{"ustar\0" "00", 8}, h.begin() + 257);
    if (type == '3') octal(h, 329, 8, 5), octal(h, 337, 8, 1);    // the console
    octal(h, 148, 7, sum_of(h));
    h[155] = ' ';
    to_.write(h.data(), kBlock);
}

void TarWriter::fill(std::uint64_t size) {
    static constexpr Block kNothing {};
    if (const auto rest = size % kBlock) to_.write(kNothing.data(), static_cast<std::streamsize>(kBlock - rest));
}

std::expected<void, std::string> TarWriter::add(const Entry& e) {
    const auto name = e.kind == Entry::Kind::directory ? e.at + "/" : e.at;
    const auto size = e.kind != Entry::Kind::file ? 0 : e.from.empty() ? e.text.size() : e.size;
    const std::string_view link = e.kind == Entry::Kind::link ? std::string_view{e.text} : std::string_view{};
    std::string more;
    if (name.size() > 100) more += record("path", name);
    if (link.size() > 100) more += record("linkpath", link);
    if (size > kMostInField) more += record("size", std::to_string(size));
    if (!more.empty()) {
        header("PaxHeader", 'x', more.size(), Entry{});
        to_.write(more.data(), static_cast<std::streamsize>(more.size()));
        fill(more.size());
    }
    header(name, e.kind == Entry::Kind::directory ? '5' : e.kind == Entry::Kind::link ? '2' : e.kind == Entry::Kind::console ? '3' : '0', size, e, link);
    if (size != 0 && e.from.empty()) to_.write(e.text.data(), static_cast<std::streamsize>(size));
    if (size != 0 && !e.from.empty()) {
        std::ifstream     in {e.from, std::ios::binary};
        std::vector<char> piece(std::min<std::uint64_t>(kPiece, size));
        for (auto left = size; left != 0;) {
            const auto part = std::min<std::uint64_t>(left, piece.size());
            // What was said to be there is there, or this is no archive.
            if (!in.read(piece.data(), static_cast<std::streamsize>(part))) return std::unexpected(std::format("{} changed while it was read", e.from.string()));
            to_.write(piece.data(), static_cast<std::streamsize>(part));
            left -= part;
        }
    }
    fill(size);
    return to_ ? std::expected<void, std::string>{} : std::unexpected("cannot be written: is there room?");
}

std::expected<void, std::string> TarWriter::end() {
    static constexpr Block kNothing {};
    for (int i = 0; i < 2; ++i) to_.write(kNothing.data(), kBlock);
    to_.flush();
    return to_ ? std::expected<void, std::string>{} : std::unexpected("cannot be written: is there room?");
}

// ── read ─────────────────────────────────────────────────────────────

std::expected<TarReader, std::string> TarReader::open(const fs::path& file) {
    TarReader       out;
    std::error_code why;
    out.rest_ = fs::file_size(file, why);
    if (why) return std::unexpected(why == std::errc::no_such_file_or_directory ? "is not there" : why.message());
    out.in_.open(file, std::ios::binary);
    if (!out.in_) return std::unexpected("cannot be read");
    return out;
}

std::expected<void, std::string> TarReader::pass_over() {
    const auto over = std::exchange(left_, 0) + std::exchange(padding_, 0);
    if (over != 0 && !in_.seekg(static_cast<std::streamoff>(over), std::ios::cur)) return std::unexpected("is cut short");
    return {};
}

std::expected<std::optional<Entry>, std::string> TarReader::next() {
    std::map<std::string, std::string> more;
    for (;;) {
        if (auto passed = pass_over(); !passed) return std::unexpected(passed.error());
        Block h {};
        // One that is whole says where it ends.
        if (rest_ < kBlock || !in_.read(h.data(), kBlock)) return std::unexpected("is cut short");
        rest_ -= kBlock;
        if (std::ranges::all_of(h, [](char c) { return c == '\0'; })) return std::nullopt;
        if (std::string_view{h.data() + 257, 5} != "ustar" || number(h, 148, 8) != sum_of(h)) return std::unexpected("is no archive of this kind");
        auto size = number(h, 124, 12);
        const char type = h[156] == '\0' ? '0' : h[156];
        const auto said = [&](const char* name) { const auto it = more.find(name); return it == more.end() ? std::nullopt : std::optional{it->second}; };
        if (const auto whole = type != 'x' && type != 'g' ? said("size") : std::nullopt) {
            std::uint64_t n = 0;
            const auto [end, wrong] = std::from_chars(whole->data(), whole->data() + whole->size(), n);
            size = wrong == std::errc{} && end == whole->data() + whole->size() ? std::optional{n} : std::nullopt;
        }
        // Nothing is longer than what is left of the archive.
        if (!size || *size > rest_) return std::unexpected("holds a file that is longer than the archive");
        left_    = *size;
        padding_ = std::min<std::uint64_t>((kBlock - *size % kBlock) % kBlock, rest_ - *size);
        rest_ -= left_ + padding_;
        if (type == 'g') continue;
        if (type == 'x') {
            auto words = text(kMostSaid);
            if (!words) return std::unexpected(words.error());
            auto read = records(*words);
            if (!read) return std::unexpected(read.error());
            more = std::move(*read);
            continue;
        }
        Entry e;
        const auto prefix = field(h, 345, 155);
        e.at = said("path").value_or(std::format("{}{}{}", prefix, prefix.empty() ? "" : "/", field(h, 0, 100)));
        while (e.at.starts_with("./")) e.at.erase(0, 2);
        while (e.at.size() > 1 && e.at.ends_with('/')) e.at.pop_back();
        if (e.at == ".") {
            more.clear();
            continue;
        }
        if (!stays_beneath(e.at)) return std::unexpected(std::format("holds `{}`, a name that leaves the directory it is unpacked to", e.at));
        const auto mode = number(h, 100, 8), user = number(h, 108, 8), group = number(h, 116, 8), time = number(h, 136, 12);
        if (!mode || !user || !group || !time) return std::unexpected(std::format("does not read at `{}`", e.at));
        e.mode = static_cast<unsigned>(*mode & 07777), e.user = static_cast<std::uint32_t>(*user), e.group = static_cast<std::uint32_t>(*group), e.time = static_cast<std::int64_t>(*time);
        switch (type) {
            case '0': e.size = *size; return e;
            case '5': e.kind = Entry::Kind::directory; return e;
            case '2':
                e.kind = Entry::Kind::link;
                e.text = said("linkpath").value_or(std::string{field(h, 157, 100)});
                if (!leads_beneath(e.at, e.text)) return std::unexpected(std::format("holds `{}`, a link that leaves the directory it is unpacked to", e.at));
                return e;
            default: return std::unexpected(std::format("holds `{}`, which is no file, no directory and no link", e.at));
        }
    }
}

std::expected<std::string, std::string> TarReader::text(std::size_t most) {
    if (left_ > most) return std::unexpected(std::format("says more of itself than is read: {} bytes", left_));
    std::string out(left_, '\0');
    if (left_ != 0 && !in_.read(out.data(), static_cast<std::streamsize>(left_))) return std::unexpected("is cut short");
    left_ = 0;
    return out;
}

std::expected<void, std::string> TarReader::unpack(const fs::path& to) {
    std::ofstream     out {to, std::ios::binary | std::ios::trunc};
    std::vector<char> piece(std::min<std::uint64_t>(kPiece, std::max<std::uint64_t>(left_, 1)));
    while (left_ != 0) {
        const auto part = std::min<std::uint64_t>(left_, piece.size());
        if (!in_.read(piece.data(), static_cast<std::streamsize>(part))) return std::unexpected("is cut short");
        out.write(piece.data(), static_cast<std::streamsize>(part));
        if (!out) break;
        left_ -= part;
    }
    out.close();
    if (!out) return std::unexpected(std::format("cannot be unpacked: {} is not written", to.string()));
    return {};
}

std::expected<std::size_t, std::string> unpack(const fs::path& archive, std::string_view prefix, const fs::path& into, const std::function<bool(Entry&)>& every, std::stop_token over) {
    auto reader = TarReader::open(archive);
    if (!reader) return std::unexpected(reader.error());
    const auto lead = std::string{prefix} + "/";
    // By their names, what the archive made a directory of or wrote beneath, and what it wrote that is none. No name is in both, and none of the
    // second twice: what was written stays what it is until it has its permissions.
    std::set<std::string>           directories, written;
    const auto twice = [&](std::string_view name) { return std::unexpected(std::format("holds `{}{}` twice", lead, name)); };
    std::map<unsigned, std::vector<fs::path>> modes;
    std::vector<std::pair<fs::path, unsigned>> closed;    // directories, which get theirs last
    const auto make = [&](std::string_view name) -> std::expected<void, std::string> {
        for (std::size_t end = 0; end != name.npos;) {
            end = name.find('/', end + 1);
            const std::string part {name.substr(0, end)};
            if (written.contains(part)) return twice(part);
            if (part.empty() || !directories.insert(part).second) continue;
            const auto      at = into / part;
            std::error_code why;
            // A link in its place would lead what comes beneath it away.
            if (const auto is = fs::symlink_status(at, why).type(); is != fs::file_type::directory && is != fs::file_type::not_found) fs::remove(at, why);
            why.clear();
            fs::create_directory(at, why);
            if (why) return std::unexpected(std::format("cannot be unpacked: {}: {}", at.string(), why.message()));
        }
        return {};
    };
    std::error_code why;
    fs::create_directories(into, why);
    if (why) return std::unexpected(std::format("cannot be unpacked: {}: {}", into.string(), why.message()));
    std::size_t count = 0;
    for (;;) {
        if (over.stop_requested()) return std::unexpected(std::string{kNoMore});
        auto e = reader->next();
        if (!e) return std::unexpected(e.error());
        if (!*e) break;
        if (!(*e)->at.starts_with(lead)) continue;
        auto one = std::move(**e);
        one.at.erase(0, lead.size());
        if (one.kind == Entry::Kind::link && !leads_beneath(one.at, one.text)) return std::unexpected(std::format("holds `{}`, a link that leaves the directory it is unpacked to", one.at));
        if (every && !every(one)) continue;
        const auto at    = into / one.at;
        const auto above = one.at.rfind('/');
        if (above != one.at.npos)
            if (auto made = make(std::string_view{one.at}.substr(0, above)); !made) return std::unexpected(made.error());
        ++count;
        if (one.kind == Entry::Kind::directory) {
            if (auto made = make(one.at); !made) return std::unexpected(made.error());
            closed.emplace_back(at, one.mode | 0700);    // whoever has it opens it, whatever it says: else nobody could export it again, or remove it
            continue;
        } else {
            if (directories.contains(one.at) || !written.insert(one.at).second) return twice(one.at);
            if (fs::exists(fs::symlink_status(at, why)))
                if (const auto gone = os::fs::remove_tree(at); !gone) return std::unexpected(std::format("cannot be unpacked: {}: {}", at.string(), gone.error().message()));
            if (one.kind == Entry::Kind::link) {
                if (const auto made = os::fs::create_link(one.text, at, false); !made) return std::unexpected(std::format("cannot be unpacked: {}: {}", at.string(), made.error().message()));
                continue;
            }
            if (auto done = reader->unpack(at); !done) return std::unexpected(done.error());
        }
        modes[one.mode].push_back(at);
    }
    // Permissions are given to what was written: never through a link, to what that leads to.
    const auto replaced = [](const fs::path& at, fs::file_type written_as) {
        std::error_code none;
        return fs::symlink_status(at, none).type() != written_as;
    };
    for (auto& [mode, files] : modes) {
        std::erase_if(files, [&](const fs::path& at) { return replaced(at, fs::file_type::regular); });
        if (auto done = permit(files, std::format("{:o}", mode)); !done) return std::unexpected(done.error());
    }
    std::erase_if(closed, [&](const auto& d) { return replaced(d.first, fs::file_type::directory); });
    // One that lets nobody in would keep out whoever changes what is beneath it: the innermost first, as many at once as are alike.
    std::ranges::stable_sort(closed, std::ranges::greater{}, [](const auto& d) { return std::ranges::count(d.first.native(), '/'); });
    for (auto from = closed.begin(); from != closed.end();) {
        const auto to = std::ranges::find_if(from, closed.end(), [&](const auto& d) { return d.second != from->second; });
        if (auto done = permit(std::ranges::subrange(from, to) | std::views::keys | std::ranges::to<std::vector<fs::path>>(), std::format("{:o}", from->second)); !done) return std::unexpected(done.error());
        from = to;
    }
    return count;
}

}  // namespace luban
