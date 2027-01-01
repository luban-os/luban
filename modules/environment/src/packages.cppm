// luban.environment.packages: packages a person has installed (xlings), as an environment has them: the directories of each and
// of all it was put together with, which is written down beside it, and its programs, each with the words and the
// variables it is started with, which is written down when it is installed. Nothing is installed here.
export module luban.environment.packages;

import std;
export import luban.run.record;

export namespace luban {

struct Program {
    std::string                                      name, file;
    std::vector<std::string>                         arguments;    // before those of whoever starts it
    std::vector<std::pair<std::string, std::string>> variables;
    bool                                             image { false };    // an ok image, which its loader starts
    bool operator==(const Program&) const = default;
};

struct Package {
    std::vector<std::string> directories;    // each found at its own name; one that lies in another is left out
    std::vector<Program>     programs;       // its own, not those of what it needs
};

// What is installed beneath one directory of xlings's.
class Installed {
public:
    explicit Installed(std::string directory) : directory_(std::move(directory)) {}
    static Installed of(const std::string& person_home);    // $XLINGS_HOME, else `~/.xlings`
    const std::string& directory() const { return directory_; }

    // `xim:git`, or `xim:git@2.53.0`; without a version, the newest there is. Else what is wrong, and what brings it.
    std::expected<Package, subos::Problem> package(std::string_view name) const;

private:
    const Json& written() const;    // what is known of each program by its name

    std::string                 directory_;
    mutable std::optional<Json> written_;
};

// The name a path of this system's has where the tools are used, which may be a Linux of its own. The loader is a file among them
// there: no link leads to this system's.
using NameThere = std::function<std::string(std::string_view)>;

// Makes of packages, in the directory `to`, what a root has for its programs: `bin`, `include`, `lib` and the like, of
// each package and of all it needs, as links. In `bin` each program of the packages is started by its name as it is
// meant to be: one that wants words or variables, by a loader of images and the record beside the name (openkal-image,
// docs/names.md). `root` is what this directory is to its programs, `/` where it stands in for the system's.
void make_tools(const std::vector<Package>& packages, const std::filesystem::path& to, const std::string& loader, const std::string& root, const NameThere& there = {});
// What the names of programs end with where this one is a program: `.exe`, or nothing.
std::string ending_of(std::string_view program);

// Whether version `a` comes after `b`: number by number, as people count them.
bool newer(std::string_view a, std::string_view b);

}  // namespace luban

module :private;

import mcpplibs.os.fs;
import luban.home;
import luban.subos.core.path;
import mcpplibs.os.env;

namespace luban {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kResolved = ".xlings-resolution.json", kWritten = ".xlings.json";
constexpr std::string_view kRoot = "${XLINGS_DYNAMIC_SUBOS_DIR}";    // in words and variables: the root a program looks for headers and libraries in

struct Named { std::string directory, version; };    // `xim-x-git`, `2.53.0`

std::optional<Named> named(std::string_view name) {
    const auto colon = name.find(':');
    if (colon == name.npos || colon == 0) return std::nullopt;
    const auto at = name.find('@', colon);
    if (std::min(at, name.size()) == colon + 1) return std::nullopt;
    Named out {std::format("{}-x-{}", name.substr(0, colon), name.substr(colon + 1, at == name.npos ? at : at - colon - 1)),
               at == name.npos ? std::string{} : std::string{name.substr(at + 1)}};
    if (!subos::plain_path(out.directory) || out.directory.contains('/') || (at != name.npos && (!subos::plain_path(out.version) || out.version.contains('/')))) return std::nullopt;
    return out;
}

bool is_file(const std::string& name) {
    std::error_code ignored;
    return fs::is_regular_file(name, ignored);
}

std::string word_of(const Json& json, const char* name) {
    const auto it = json.find(name);
    return it != json.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

// Every directory a package needs, its own first.
class Gathering {
public:
    explicit Gathering(std::string packages) : packages_(std::move(packages)) {}

    void package(const std::string& directory) {
        if (!seen_.insert(directory).second) return;
        found_.push_back(directory);
        const auto text = read_file(fs::path{directory} / kResolved);
        if (!text || !*text) return;
        const auto json = Json::parse(**text, nullptr, false);
        const auto deps = json.is_object() ? json.find("deps") : json.end();
        if (deps == json.end() || !deps->is_array()) return;
        for (const auto& dep : *deps) {
            if (!dep.is_object()) continue;
            if (const auto at = word_of(dep, "install_dir"); !at.empty()) package(plain(at));
            if (const auto of = dep.find("libdirs"); of != dep.end() && of->is_array())
                for (const auto& one : *of)
                    if (one.is_string()) libraries(plain(one.get<std::string>()));
        }
    }
    std::vector<std::string> done() && {
        std::vector<std::string> out;
        for (const auto& d : found_)
            if (std::ranges::none_of(found_, [&](const auto& other) { return other != d && subos::below(d, other); })) out.push_back(d);
        return out;
    }

private:
    // A directory of links gathers libraries of several packages under one name: those are needed as well.
    void libraries(const std::string& directory) {
        std::error_code ec;
        if (std::ranges::any_of(found_, [&](const auto& d) { return subos::below(directory, d).has_value(); }) || !fs::is_directory(directory, ec)) return;
        if (!seen_.insert(directory).second) return;
        found_.push_back(directory);
        for (fs::directory_iterator it {directory, ec}, end; !ec && it != end; it.increment(ec)) {
            std::error_code none;
            const auto to = fs::read_symlink(it->path(), none);
            if (none) continue;
            const auto leads = beneath(to.string(), directory);
            const auto rest  = subos::below(leads, packages_);
            if (!rest) continue;
            const auto of = rest->find('/'), version = of == rest->npos ? of : rest->find('/', of + 1);
            if (version != rest->npos) package(std::format("{}/{}", packages_, rest->substr(0, version)));
        }
    }

    std::string              packages_;
    std::vector<std::string> found_;
    std::set<std::string>    seen_;
};

bool is_image(std::string_view file) { return file.ends_with(".oke") || file.ends_with(".okb"); }

// One program as it was written down, where it lies in `directory`: a line of plain words, the first of which is a file
// of the package's; or nothing but the file.
std::optional<Program> read_program(const std::string& name, const Json& json, const std::string& directory) {
    const auto at = plain(word_of(json, "path"));
    if (!subos::below(at, directory)) return std::nullopt;
    Program out {.name = name, .file = {}, .arguments = {}, .variables = {}};
    std::vector<std::string> words;
    if (const auto line = json.find("alias"); line != json.end() && line->is_array() && !line->empty() && line->front().is_string()) {
        std::string text = line->front().get<std::string>();
        std::string bare = text;
        for (std::size_t from = 0; (from = bare.find(kRoot, from)) != bare.npos;) bare.erase(from, kRoot.size());
        if (bare.find_first_of("$`'\"\\|;&<>()*?[]{}~#\n") != bare.npos) return std::nullopt;    // for a shell to read
        std::istringstream in {text};
        for (std::string word; in >> word;) words.push_back(std::move(word));
    }
    for (const auto field : {"file", "sourceName"})
        if (words.empty() && !word_of(json, field).empty()) words.push_back(word_of(json, field));
    if (words.empty()) words.push_back(name);
    for (const auto& file : {std::format("{}/{}", at, words.front()), std::format("{}/bin/{}", at, words.front()), std::format("{}/{}.exe", at, words.front())})
        if (out.file.empty() && is_file(file)) out.file = file;
    if (out.file.empty()) return std::nullopt;
    out.image = word_of(json, "format") == "ok" || is_image(out.file);
    out.arguments.assign(words.begin() + 1, words.end());
    if (const auto variables = json.find("envs"); variables != json.end() && variables->is_object())
        for (auto it = variables->begin(); it != variables->end(); ++it)
            if (it->is_string()) out.variables.emplace_back(it.key(), it->get<std::string>());
    return out;
}

void merge(const fs::path& from, const fs::path& to) {
    std::error_code ec;
    for (fs::directory_iterator it {from, ec}, end; !ec && it != end; it.increment(ec)) {
        std::error_code ignored;
        const auto at    = to / it->path().filename();
        const auto there = fs::symlink_status(at, ignored);
        if (there.type() == fs::file_type::not_found) {
            fs::create_symlink(it->path(), at, ignored);
            continue;
        }
        if (!it->is_directory(ignored) || !fs::is_directory(at, ignored)) continue;
        if (there.type() == fs::file_type::symlink) {
            const auto first = fs::read_symlink(at, ignored);
            fs::remove(at, ignored);
            fs::create_directory(at, ignored);
            merge(first, at);
        }
        merge(it->path(), at);
    }
}

std::string with_root(std::string text, const std::string& root) {
    for (std::size_t from = 0; (from = text.find(kRoot, from)) != text.npos; from += root.size()) text.replace(from, kRoot.size(), root);
    return text;
}

// The loader under the program's name, and what it is to start beside it.
void by_record(const Program& p, const fs::path& bin, const std::string& loader, const std::string& root, const NameThere& there) {
    std::string record = std::format("{} {}\n", p.image ? "image" : "program", there ? there(p.file) : p.file);
    for (const auto& a : p.arguments) record += std::format("arg {}\n", with_root(a, root));
    for (const auto& [name, value] : p.variables) {
        const bool list = name.ends_with("PATH") || name.ends_with("DIRS");
        record += std::format("{} {}={}\n", list ? "prepend" : "set", name, with_root(value, root));
    }
    if (!write_passing(bin / (p.name + ".okrun"), record)) return;
    const fs::path  from {loader}, at = bin / (p.name + ending_of(loader));
    std::error_code ec;
    if (!there) fs::create_symlink(from, at, ec);
    if (there || ec) fs::create_hard_link(from, at, ec);
    if (ec) static_cast<void>(mcpplibs::os::fs::copy_file(from, at));
}

}  // namespace

Installed Installed::of(const std::string& person_home) {
    const auto said = mcpplibs::os::env::get("XLINGS_HOME");
    return Installed{said && !said->empty() ? beneath(*said, "/") : person_home + "/.xlings"};
}

const Json& Installed::written() const {
    if (!written_) {
        const auto text = read_file(fs::path{directory_} / kWritten);
        written_        = text && *text ? Json::parse(**text, nullptr, false) : Json::object();
        if (!written_->is_object()) written_ = Json::object();
    }
    return *written_;
}

std::expected<Package, subos::Problem> Installed::package(std::string_view name) const {
    const auto where = std::format("tools[{}]", name);
    const auto which = named(name);
    if (!which) return std::unexpected(subos::Problem{where, "is not the name of a package", "xim:<name>, or xim:<name>@<version>"});
    const auto packages = directory_ + "/data/xpkgs", all = std::format("{}/{}", packages, which->directory);
    std::string version = which->version;
    std::error_code ec;
    if (version.empty())
        for (fs::directory_iterator it {all, ec}, end; !ec && it != end; it.increment(ec)) {
            const auto one = it->path().filename().string();
            if (!one.starts_with('.') && it->is_directory(ec) && (version.empty() || newer(one, version))) version = one;
        }
    const auto directory = std::format("{}/{}", all, version);
    if (version.empty() || !fs::is_directory(directory, ec)) return std::unexpected(subos::Problem{where, "is not installed", std::format("xlings install {}", name)});
    Gathering gathering {packages};
    gathering.package(directory);
    Package out {.directories = std::move(gathering).done(), .programs = {}};

    if (const auto of = written().find("versions"); of != written().end() && of->is_object())
        for (auto entry = of->begin(); entry != of->end(); ++entry) {
            if (!entry->is_object() || word_of(*entry, "type") != "program") continue;
            const auto versions = entry->find("versions");
            if (versions == entry->end() || !versions->is_object()) continue;
            for (const auto& one : *versions) {
                auto program = one.is_object() ? read_program(entry.key(), one, directory) : std::nullopt;
                if (!program) continue;
                out.programs.push_back(std::move(*program));
                break;
            }
        }
    // What was not written down is started by its file.
    for (const std::string_view part : {"/bin", ""}) {
        for (fs::directory_iterator it {std::format("{}{}", directory, part), ec}, end; !ec && it != end; it.increment(ec)) {
            const auto file = it->path().filename().string();
            const bool ends = file.ends_with(".exe") || is_image(file);
            const auto called = ends ? file.substr(0, file.size() - 4) : file;
            if ((ends || !part.empty()) && is_file(plain(it->path().string())) && !std::ranges::contains(out.programs, called, &Program::name))
                out.programs.push_back({called, plain(it->path().string()), {}, {}, is_image(file)});
        }
        ec.clear();
    }
    return out;
}

std::string ending_of(std::string_view program) { return program.ends_with(".exe") ? ".exe" : ""; }

void make_tools(const std::vector<Package>& packages, const fs::path& to, const std::string& loader, const std::string& root, const NameThere& there) {
    std::error_code ignored;
    const auto bin = to / "bin";
    fs::create_directories(bin, ignored);
    for (const auto& p : packages | std::views::transform(&Package::programs) | std::views::join) {
        if (std::ranges::any_of(std::array{p.name, p.name + ending_of(loader)}, [&](const auto& name) { return fs::symlink_status(bin / name, ignored).type() != fs::file_type::not_found; })) continue;
        const bool by_file = p.arguments.empty() && p.variables.empty() && !p.image;
        std::error_code ec;
        if (by_file) fs::create_symlink(p.file, bin / (p.name + ending_of(p.file)), ec);
        if (!by_file || ec) by_record(p, bin, loader, root, there);
    }
    fs::create_directory_symlink(".", to / "usr", ignored);    // as a root it has all of it by this name as well
    for (const auto part : {"bin", "sbin", "include", "lib", "lib64", "libexec", "share"}) {
        fs::create_directories(to / part, ignored);
        for (const auto& d : packages | std::views::transform(&Package::directories) | std::views::join)
            if (fs::is_directory(fs::path{d} / part, ignored)) merge(fs::path{d} / part, to / part);
    }
}

bool newer(std::string_view a, std::string_view b) {
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    while (!a.empty() && !b.empty()) {
        if (digit(a.front()) && digit(b.front())) {
            std::uint64_t m = 0, n = 0;
            const auto ma = std::from_chars(a.data(), a.data() + a.size(), m), nb = std::from_chars(b.data(), b.data() + b.size(), n);
            if (m != n) return m > n;
            a.remove_prefix(static_cast<std::size_t>(ma.ptr - a.data()));
            b.remove_prefix(static_cast<std::size_t>(nb.ptr - b.data()));
        } else {
            // `1.0` comes after `1.0-rc`, and a number after a word.
            if (a.front() != b.front()) return digit(a.front()) || (!digit(b.front()) && a.front() > b.front());
            a.remove_prefix(1);
            b.remove_prefix(1);
        }
    }
    if (a.empty() && b.empty()) return false;
    const auto more = [&](std::string_view rest) { return rest.size() > 1 && rest.front() == '-' && !digit(rest[1]); };    // of a version before it
    return a.empty() ? more(b) : !more(a);
}

}  // namespace luban
