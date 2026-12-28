// luban.systems.accounts: who somebody is in a system, as its own files say it: `/etc/passwd`, `/etc/group`, `/etc/shadow`. A run
// needs none of it; `login` in a machine that starts the system does.
export module luban.systems.accounts;

import std;
export import luban.home.terms;

export namespace luban {

struct Account {
    std::string                name;
    std::optional<std::string> password;    // its text; nothing where there is none, and then nobody logs in with one
    bool                       open { false };    // with no password asked for: at a login, nor by `sudo`
};
// As `useradd` takes them: small letters, digits, `_` and `-`, at most 32.
bool is_a_users_name(std::string_view name);

// The lines of one file that is read with `:` between its fields.
class Lines {
public:
    static Lines of(std::string_view text);
    std::string text() const;
    std::vector<std::string>* find(std::string_view name);    // by its first field
    std::vector<std::vector<std::string>> all;
};

// Adds the account to the files beneath `root`, with a home, in the group of those who may act as root; `number` is the one it
// has where nobody has that already.
std::expected<void, std::string> add_account(const std::filesystem::path& root, const Account& account, const std::string& shell, std::uint32_t number);
// Of the account that is there.
std::expected<void, std::string> set_shell(const std::filesystem::path& root, std::string_view name, const std::string& shell);
// The accounts a person made: no program's, and not root.
std::vector<std::string> accounts_in(const std::filesystem::path& root);

// Whether somebody else may read a file, and more: these permissions, as `chmod` writes them.
std::expected<void, std::string> permit(const std::vector<std::filesystem::path>& files, const std::string& mode);
// The number of the user of this program, as its kernel has it; nothing where it is not told.
std::optional<std::uint32_t> own_number();

}  // namespace luban

module :private;

import luban.home;
import luban.sha.sha512;
import mcpplibs.os.fs;
import mcpplibs.os.process;

namespace luban {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

namespace {

constexpr std::uint32_t kFirst = 1000, kLast = 60000;    // of persons
constexpr std::string_view kMayActAsRoot = "wheel";

std::vector<std::string> split(std::string_view text, char at) {
    if (text.empty()) return {};
    return text | std::views::split(at) | std::views::transform([](auto&& part) { return std::string{std::string_view{part}}; }) | std::ranges::to<std::vector>();
}

std::optional<std::uint32_t> number_in(std::string_view text) {
    std::uint32_t n = 0;
    const auto [end, wrong] = std::from_chars(text.data(), text.data() + text.size(), n);
    return wrong == std::errc{} && end == text.data() + text.size() && !text.empty() ? std::optional{n} : std::nullopt;
}

// A file of the root's own; one that leads elsewhere is a package's, and is none to write to. A program of the system may have left
// anything at its name or its directory's: a link is not followed from here, and a pipe would be read for ever.
std::expected<Lines, std::string> read_lines(const fs::path& file) {
    std::error_code none;
    const auto      is = fs::symlink_status(file, none).type();
    if (fs::is_symlink(fs::symlink_status(file.parent_path(), none)) || is == fs::file_type::symlink || is == fs::file_type::fifo || is == fs::file_type::socket)
        return std::unexpected(std::format("{} is not the system's own file", file.string()));
    const auto text = read_file(file);
    if (!text) return std::unexpected(std::format("{}: {}", file.string(), text.error()));
    return Lines::of(text->value_or(""));
}

std::expected<void, std::string> write_lines(const fs::path& file, const Lines& lines) {
    return write_file(file, lines.text()).transform_error([&](const std::string& why) { return std::format("{}: {}", file.string(), why); });
}

// One nobody else may read: that is so before anything is in it.
std::expected<void, std::string> write_kept(const fs::path& file, std::string_view text, const std::string& mode) {
    const fs::path beside {std::format("{}.{:08x}.new", file.string(), std::random_device{}())};    // nobody has laid a link there
    if (const auto made = os::fs::write(beside, ""); !made) return std::unexpected(std::format("{}: {}", beside.string(), made.error().message()));
    if (auto held = permit({beside}, "600"); !held) return held;
    auto done = os::fs::write(beside, text);
    if (done) done = os::fs::sync(beside);
    if (done) done = os::fs::rename(beside, file);
    if (done) done = os::fs::sync(file.parent_path());
    if (!done) return std::unexpected(std::format("{}: {}", file.string(), done.error().message()));
    return mode == "600" ? std::expected<void, std::string>{} : permit({file}, mode);
}

}  // namespace

bool is_a_users_name(std::string_view name) {
    const auto small = [](char c) { return (c >= 'a' && c <= 'z') || c == '_'; };
    return !name.empty() && name.size() <= 32 && small(name.front()) && std::ranges::all_of(name, [&](char c) { return small(c) || (c >= '0' && c <= '9') || c == '-'; });
}

Lines Lines::of(std::string_view text) {
    Lines out;
    for (const auto& line : split(text, '\n'))
        if (!line.empty()) out.all.push_back(split(line, ':'));
    return out;
}

std::string Lines::text() const {
    std::string out;
    for (const auto& line : all) out += (line | std::views::join_with(':') | std::ranges::to<std::string>()) + "\n";
    return out;
}

std::vector<std::string>* Lines::find(std::string_view name) {
    const auto it = std::ranges::find_if(all, [&](const auto& line) { return !line.empty() && line.front() == name; });
    return it == all.end() ? nullptr : &*it;
}

std::expected<void, std::string> permit(const std::vector<fs::path>& files, const std::string& mode) {
    // So many at once as a command line surely holds.
    constexpr std::size_t kAtOnce = 60'000;
    for (auto next = files.begin(); next != files.end();) {
        // To BSD's `chmod` a `--` after the mode is a file. So none is given, and each name begins so that it is no option.
        os::process::spawn_options how {.program = "chmod", .args = {mode}};
        for (std::size_t size = 0; next != files.end() && size < kAtOnce; ++next) size += next->native().size() + 3, how.args.push_back(next->is_absolute() ? next->string() : "./" + next->string());
        how.in = os::process::stdio::null;
        const auto done = os::process::run(how, os::process::bounds{});
        if (!done) return std::unexpected(std::format("chmod: {}", done.error().message()));
        if (!done->status.success()) return std::unexpected(std::format("chmod: {}", done->err.substr(0, done->err.find('\n'))));
    }
    return {};
}

std::optional<std::uint32_t> own_number() {
    const auto text = read_file("/proc/self/status");
    if (!text || !*text) return std::nullopt;
    for (const auto& line : split(**text, '\n'))
        // Of several the second is meant: whom it acts as.
        if (const auto words = split(line, '\t'); words.size() > 2 && words[0] == "Uid:") return number_in(words[2]);
    return std::nullopt;
}

std::expected<void, std::string> add_account(const fs::path& root, const Account& account, const std::string& shell, std::uint32_t number) {
    if (!is_a_users_name(account.name)) return std::unexpected(std::format("`{}` is no name of a user: small letters, digits, `_` and `-`", account.name));
    const auto etc = root / "etc";
    auto users = read_lines(etc / "passwd"), groups = read_lines(etc / "group"), hashes = read_lines(etc / "shadow");
    for (const auto* one : {&users, &groups, &hashes})
        if (!*one) return std::unexpected(one->error());
    if (users->find(account.name)) return std::unexpected(std::format("there is a user {} in it already", account.name));

    std::set<std::uint32_t> taken;
    for (const auto* file : {&*users, &*groups})
        for (const auto& line : file->all)
            if (const auto n = line.size() > 2 ? number_in(line[2]) : std::nullopt) taken.insert(*n);
    if (number < kFirst || number >= kLast) number = kFirst;
    while (taken.contains(number)) ++number;
    const auto id = std::to_string(number);
    const auto home = "/home/" + account.name;
    users->all.push_back({account.name, "x", id, id, "", home, shell});
    groups->all.push_back({account.name, "x", id, ""});
    auto* wheel = groups->find(kMayActAsRoot);
    if (!wheel) wheel = &groups->all.emplace_back(std::vector<std::string>{std::string{kMayActAsRoot}, "x", "10", ""});
    wheel->resize(4);
    (*wheel)[3] += ((*wheel)[3].empty() ? "" : ",") + account.name;
    // `!` is no hash of any word: there is no password to log in with.
    const auto hash = account.password ? sha512::crypt(*account.password, sha512::random_salt()) : std::string{account.open ? "" : "!"};
    if (!hashes->find("root")) hashes->all.push_back({"root", "!", "20000", "0", "99999", "7", "", "", ""});
    hashes->all.push_back({account.name, hash, "20000", "0", "99999", "7", "", "", ""});

    if (auto kept = write_kept(etc / "shadow", hashes->text(), "600"); !kept) return kept;
    if (auto written = write_lines(etc / "group", *groups); !written) return written;
    if (auto written = write_lines(etc / "passwd", *users); !written) return written;
    if (account.open) {
        std::error_code none;
        fs::create_directories(etc / "sudoers.d", none);
        if (auto kept = write_kept(etc / "sudoers.d" / std::format("luban-{}", account.name), std::format("{} ALL=(ALL:ALL) NOPASSWD: ALL\n", account.name), "440"); !kept) return kept;
    }
    std::error_code why;
    fs::create_directories(root / home.substr(1), why);
    if (why) return std::unexpected(std::format("{}: {}", home, why.message()));
    return {};
}

std::expected<void, std::string> set_shell(const fs::path& root, std::string_view name, const std::string& shell) {
    auto users = read_lines(root / "etc/passwd");
    if (!users) return std::unexpected(users.error());
    auto* line = users->find(name);
    if (!line || line->size() < 7) return std::unexpected(std::format("there is no user {} in it", name));
    if ((*line)[6] == shell) return {};
    (*line)[6] = shell;
    return write_lines(root / "etc/passwd", *users);
}

std::vector<std::string> accounts_in(const fs::path& root) {
    std::vector<std::string> out;
    const auto users = read_lines(root / "etc/passwd");
    if (!users) return out;
    for (const auto& line : users->all)
        if (const auto n = line.size() == 7 ? number_in(line[2]) : std::nullopt; n && *n >= kFirst && *n < kLast) out.push_back(line[0]);
    return out;
}

}  // namespace luban
