// luban.image.listing: files as they are written into an archive or onto a disk: each by its name there, with what this system says of
// it. A program that is an image is told of a file whether it can be started and no more, so the system's own `stat` says the rest.
export module luban.image.listing;

import std;

export namespace luban {

struct Entry {
    enum class Kind : std::uint8_t { file, directory, link, console } kind { Kind::file };
    std::string           at;      // `etc/passwd`: beneath the root it is written to
    std::filesystem::path from;    // what is in it; or `text`, where this is empty
    std::string           text;    // of a link, where it leads
    std::uint64_t         size { 0 };
    unsigned              mode { 0644 };
    std::uint32_t         user { 0 }, group { 0 };
    std::int64_t          time { 0 };    // when it was last written, in seconds since 1970
};
using Listing = std::vector<Entry>;

// Whoever waits wants no more of it: the reason it ended.
inline constexpr std::string_view kNoMore = "was ended before it was done";

struct Adding {
    std::set<std::string, std::less<>> without {};    // names beneath the tree, `etc/machine-id`, that are left out with all beneath
    std::string                        never;         // a name left out wherever it is, `.git`
};
// All beneath a directory of this system, at `at` there. Links are links; what is neither a file, a directory nor one of those is left out.
std::expected<void, std::string> add_tree(Listing& to, const std::filesystem::path& directory, const std::string& at, const Adding& how = {});

// The permissions of each that is a file here, `4755` among them.
std::expected<void, std::string> read_modes(Listing& of, std::stop_token over = {});

// Whether a name in an archive stays beneath the directory it is unpacked to; and whether what a link says does, from that name.
bool stays_beneath(std::string_view name);
bool leads_beneath(std::string_view name, std::string_view to);

}  // namespace luban

module :private;

import mcpplibs.os.process;

namespace luban {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

std::expected<void, std::string> add_tree(Listing& to, const fs::path& directory, const std::string& at, const Adding& how) {
    const auto seconds = [](const fs::path& file) -> std::int64_t {
        std::error_code none;
        const auto      written = fs::last_write_time(file, none);
        return none ? 0 : std::chrono::duration_cast<std::chrono::seconds>(std::chrono::file_clock::to_sys(written).time_since_epoch()).count();
    };
    std::error_code why;
    std::vector<fs::path> names;
    for (fs::directory_iterator it {directory, why}, end; !why && it != end; it.increment(why)) names.push_back(it->path());
    if (why) return std::unexpected(std::format("{}: {}", directory.string(), why.message()));
    std::ranges::sort(names);
    for (const auto& one : names) {
        const auto name = one.filename().string();
        const auto here = at.empty() ? name : at + "/" + name;
        if (name == how.never || how.without.contains(here)) continue;
        const auto is = fs::symlink_status(one, why).type();
        Entry e {.at = here, .from = one};
        if (is == fs::file_type::symlink) {
            e.kind = Entry::Kind::link, e.mode = 0777, e.from.clear();
            e.text = fs::read_symlink(one, why).string();
        } else if (is == fs::file_type::directory) {
            e.kind = Entry::Kind::directory, e.mode = 0755, e.time = seconds(one);
        } else if (is == fs::file_type::regular) {
            e.size = fs::file_size(one, why), e.time = seconds(one);
        } else if (!why) continue;
        if (why) return std::unexpected(std::format("{}: {}", one.string(), why.message()));
        const bool within = e.kind == Entry::Kind::directory;
        to.push_back(std::move(e));
        if (within)
            if (auto done = add_tree(to, one, here, how); !done) return done;
    }
    return {};
}

std::expected<void, std::string> read_modes(Listing& of, std::stop_token over) {
    // So many at once as a command line surely holds; they answer in the order they are named.
    constexpr std::size_t kAtOnce = 100'000;
    std::vector<Entry*>   asked;
    for (auto& e : of)
        if (!e.from.empty() && e.kind != Entry::Kind::link) asked.push_back(&e);
    for (std::size_t next = 0; next < asked.size();) {
        if (over.stop_requested()) return std::unexpected(std::string{kNoMore});
        os::process::spawn_options how {.program = "stat", .args = {"-c", "%a", "--"}};
        const auto first = next;
        for (std::size_t size = 0; next < asked.size() && size < kAtOnce; ++next) {
            how.args.push_back(asked[next]->from.string());
            size += how.args.back().size() + 1;
        }
        how.in = os::process::stdio::null;
        const auto said = os::process::run(how, os::process::bounds{});
        if (!said) return std::unexpected(std::format("stat: {}", said.error().message()));
        if (!said->status.success()) return std::unexpected(std::format("stat: {}", said->err.substr(0, said->err.find('\n'))));
        std::size_t at = first;
        for (const auto line : said->out | std::views::split('\n')) {
            const std::string_view text {line};
            if (text.empty()) continue;
            unsigned mode = 0;
            if (at == next || std::from_chars(text.data(), text.data() + text.size(), mode, 8).ec != std::errc{}) return std::unexpected("stat answers another thing than it was asked");
            asked[at++]->mode = mode;
        }
        if (at != next) return std::unexpected("stat does not answer for every file");
    }
    return {};
}

bool stays_beneath(std::string_view name) {
    if (name.empty() || name.starts_with('/') || name.contains('\0') || name.contains('\\')) return false;
    return std::ranges::none_of(name | std::views::split('/'), [](auto part) { const std::string_view text {part}; return text.empty() || text == ".." || text == "."; });
}

bool leads_beneath(std::string_view name, std::string_view to) {
    if (to.empty() || to.contains('\0')) return false;
    // From a root it is one of the root this will be.
    if (to.starts_with('/')) return true;
    auto deep = std::ranges::count(name, '/');
    for (const auto part : to | std::views::split('/')) {
        const std::string_view text {part};
        if (text == "..") {
            if (--deep < 0) return false;
        } else if (!text.empty() && text != ".") ++deep;
    }
    return true;
}

}  // namespace luban
