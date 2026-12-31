// luban.home.finding: the programs luban does not consist of and uses: a loader, a kernel, the providers of processors, terminals
// and graphics cards. One is where a variable says, beside the loader of images as a package of luban has it, in a
// package xlings installed, or on PATH. An application of Android holds its programs as `lib<name>.so`, the loader among them.
export module luban.home.finding;

import std;

export namespace luban {

bool there(const std::filesystem::path& file);
// Whether luban runs in an application of Android, whose programs are its own files alone and where nobody is an administrator.
bool in_an_application();
std::vector<std::filesystem::path> entries(const std::filesystem::path& directory);

// The package that has every provider of this system's devices (luban-os/ohal), and the one with what a Linux in a machine begins with.
inline constexpr std::string_view kProvidersPackage = "openhal", kMachinePackage = "luban-machine";

class Finding {
public:
    // `said`: the variables of the person who asks; `person`: their home directory. This program's own come after.
    explicit Finding(std::vector<std::string> said = {}, std::string person = {}) : said_(std::move(said)), person_(std::move(person)) {}

    std::optional<std::string> set(std::string_view name) const;
    // The installed versions of a package, the newest first.
    std::vector<std::filesystem::path> installed(std::string_view package) const;
    // The file of a program that has one of these names; empty where there is none.
    std::string program(std::string_view package, std::initializer_list<std::string_view> names) const;

private:
    std::vector<std::string> said_;
    std::string              person_;
};

}  // namespace luban

module :private;

import luban.home;
import mcpplibs.os.env;

namespace luban {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

namespace {

// The numbers in a version, in their order: what one is compared by.
std::vector<std::uint64_t> numbers(std::string_view version) {
    std::vector<std::uint64_t> out;
    for (std::size_t i = 0; i < version.size();) {
        if (version[i] < '0' || version[i] > '9') {
            ++i;
            continue;
        }
        std::uint64_t n = 0;
        for (; i < version.size() && version[i] >= '0' && version[i] <= '9'; ++i) n = n * 10 + static_cast<std::uint64_t>(version[i] - '0');
        out.push_back(n);
    }
    return out;
}

}  // namespace

bool in_an_application() {
    const auto loader = os::env::loader();
    const auto itself = loader ? loader->filename().string() : std::string{};
    return itself.starts_with("lib") && itself.ends_with(".so");
}

bool there(const fs::path& file) {
    std::error_code ignored;
    return fs::is_regular_file(file, ignored);
}

std::vector<fs::path> entries(const fs::path& directory) {
    std::vector<fs::path> out;
    std::error_code why;
    for (fs::directory_iterator it {directory, why}, end; !why && it != end; it.increment(why)) out.push_back(it->path());
    return out;
}

std::optional<std::string> Finding::set(std::string_view name) const {
    for (const auto& v : said_)
        if (v.size() > name.size() + 1 && v.starts_with(name) && v[name.size()] == '=') return v.substr(name.size() + 1);
    if (auto value = os::env::get(name); value && !value->empty()) return *value;
    return std::nullopt;
}

std::vector<fs::path> Finding::installed(std::string_view package) const {
    const auto home = set("XLINGS_HOME").value_or(person_.empty() ? std::string{} : person_ + "/.xlings");
    if (home.empty()) return {};
    auto all = entries(fs::path{home} / "data/xpkgs" / std::format("xim-x-{}", package));
    std::ranges::sort(all, [](const fs::path& a, const fs::path& b) { return numbers(a.filename().string()) > numbers(b.filename().string()); });
    return all;
}

std::string Finding::program(std::string_view package, std::initializer_list<std::string_view> names) const {
    std::vector<fs::path> in;
    if (const auto loader = os::env::loader()) {
        in = {loader->parent_path(), loader->parent_path().parent_path() / "programs"};
        if (in_an_application())
            for (const auto name : names)
                if (const auto file = in.front() / std::format("lib{}.so", name); there(file)) return plain(file.string());
    }
    for (const auto of : {package, kProvidersPackage})
        for (const auto& version : installed(of)) in.push_back(version / "bin"), in.push_back(version);
    for (const auto name : names)
        for (const auto& directory : in)
            if (there(directory / name)) return plain((directory / name).string());
    for (const auto name : names)
        if (const auto found = os::env::find_executable(name)) return plain(found->string());
    return {};
}

}  // namespace luban
