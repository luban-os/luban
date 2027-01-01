// luban.environment.systems: the systems a person has, as `luban new` makes them. One is a root of its own with a home for its users,
// the generation of `/usr` in effect, and the packages both lead to by the name its programs have for them. A run that is in one
// is given these as places; where a name in it leads is found here, by its links, which nothing outside can follow. Nothing is made
// or changed.
export module luban.environment.systems;

import std;
export import luban.run.record;

export namespace luban {

// Where luban's own things are for a run in a system: its files, each directory of them by the host's name beneath this one; the
// way to luban; what its loader keeps.
inline constexpr std::string_view kLubansFiles = "/run/luban/files", kLubansDoor = "/run/luban/door", kLoadersFiles = "/run/luban/cache";

class System {
public:
    // `box`, or `box@3`: which one is called, and which generation of its packages; 0 is the one in effect.
    static std::pair<std::string, int> called(std::string_view text);
    // The one that is called so beneath the directory of a person's xlings, or why it cannot be worked in. A generation that is
    // prepared and was never in effect is found by its number as well: so it is tried.
    static std::expected<System, subos::Problem> named(const std::string& xlings, const std::string& called);
    // Whether there is one, whatever it is like.
    static bool there(const std::string& xlings, const std::string& called);

    const std::string& name() const { return name_; }
    int                generation() const { return generation_; }
    // All of it, each directory by the name its programs know: written at `/`, and only read where it was made from packages.
    std::vector<subos::Place> places() const;
    // The directory here that is at this name, no link followed.
    std::string here(std::string_view name) const;
    // The name in it that a name leads to, through every link as its programs follow them; nothing where it leads nowhere. It finds what
    // a run of it finds and no more: what a run covers with an empty directory, or has of its own, is nothing here.
    std::optional<std::string> resolved(std::string_view name) const;
    // The file or directory here at that name.
    std::optional<std::string> leads_to(std::string_view name) const;
    // Where its packages are by the name its programs have for them: the one store all it stands on is in.
    std::string store() const { return seen_ + "/data/xpkgs"; }

    // Whether a directory of the host's can be at this name: nothing of the system's own is there, or was made for it.
    bool has_room_at(std::string_view name) const;

    // The name by which it starts a program that is called so; nothing where it has none.
    std::optional<std::string> program(std::string_view called) const;
    // The shell of whoever is in it.
    std::string shell() const;
    // What it says it is, `Luban Core 2026.10.24.1`; empty where it does not.
    std::string title() const;
    // What a person has settled of it that a run does not hold to; empty where nothing is.
    std::string settled() const;
    // Whether whoever goes into it finds a desktop there first.
    bool has_a_desktop() const;

private:
    std::string setting(const char* what, std::string otherwise) const;
    // How a name lies to what a run of it does not find as it is here: at such a place, beneath one, or neither.
    enum class Hidden : std::uint8_t { no, at, beneath };
    Hidden hidden(std::string_view name) const;

    // Packages lie at one name for its programs and at another here.
    struct Part {
        std::string at, here;
    };
    std::string       name_, xlings_, home_, seen_;    // the directory of xlings's; the domain it is in, here and for its programs
    int               generation_ { 0 };
    std::vector<Part> parts_;                 // its root first, then what lies over a part of one before it
};

// While a system is made this lies beside its lock, in `kept`, luban's own directory for systems. Where it is there and nobody holds the
// lock, the making was not finished: nothing runs in such a system, and `luban rm` removes it.
std::filesystem::path making_of(const std::filesystem::path& kept, std::string_view name);
bool                  not_finished(const std::filesystem::path& kept, std::string_view name);
subos::Problem        unfinished(std::string_view name);    // what is said of it then

// Directories a run has of its own there, empty at its start: what is of the moment.
inline constexpr std::array<std::string_view, 3> kOwnInSystem {"/run", "/tmp", "/var/tmp"};
// And those a machine makes, in its memory.
inline constexpr std::array<std::string_view, 2> kOwnInMachine {"/run", "/tmp"};
// Where its programs look for others.
inline constexpr std::array<std::string_view, 4> kFindsInSystem {"/usr/local/sbin", "/usr/local/bin", "/usr/bin", "/bin"};

}  // namespace luban

module :private;

import luban.home;
import luban.subos.core.path;
import mcpplibs.os.fs;

namespace luban {

namespace {

namespace fs = std::filesystem;

// What lies beside the packages of a system and is an empty directory for its programs: the other systems, but for its own, and what
// xlings keeps for itself.
constexpr std::array<std::string_view, 8> kCovered {"subos", "domains", "config", "logs", "run", "state", "tmp", ".cache"};
// And what a run has of its own, or has of the kernel.
constexpr std::array<std::string_view, 6> kOfTheMoment {"/run", "/tmp", "/var/tmp", "/proc", "/sys", "/dev"};

// Beneath a directory of xlings's, each of its domains has a home of its own.
std::vector<std::string> domains_of(const std::string& xlings) {
    std::vector<std::string> out;
    std::error_code none;
    for (fs::directory_iterator it {fs::path{xlings} / "domains", none}, end; !none && it != end; it.increment(none))
        if (auto home = it->path() / "private"; fs::is_directory(home, none)) out.push_back(plain(home.string()));
    return out;
}

// Nothing for what is no file: whoever reads a pipe that was left there waits for ever.
std::string text_of(const fs::path& file) {
    std::error_code none;
    if (!fs::is_regular_file(file, none)) return {};
    auto text = read_file(file);
    return text && *text ? std::move(**text) : std::string{};
}

Json json_of(const fs::path& file) {
    auto json = Json::parse(text_of(file), nullptr, false);
    return json.is_object() ? json : Json::object();
}

// Its parts, of which there is always one.
std::vector<std::string> split(std::string_view text, char at) {
    if (text.empty()) return {{}};
    return text | std::views::split(at) | std::views::transform([](auto&& part) { return std::string{std::string_view{part}}; }) | std::ranges::to<std::vector>();
}

}  // namespace

fs::path making_of(const fs::path& kept, std::string_view name) { return kept / (std::string{name} + ".making"); }

bool not_finished(const fs::path& kept, std::string_view name) {
    std::error_code none;
    if (!may_be_a_name(name) || !fs::exists(making_of(kept, name), none)) return false;
    // Whoever makes it holds the lock from before this is written until after it is gone.
    return mcpplibs::os::fs::lock::acquire(kept / (std::string{name} + ".lock"), mcpplibs::os::fs::lock::kind::shared, false).has_value();
}

subos::Problem unfinished(std::string_view name) { return {std::format("the system {}", name), "was not finished when it was made: nothing runs in it", std::format("luban rm {}", name)}; }

std::pair<std::string, int> System::called(std::string_view text) {
    const auto at = text.rfind('@');
    int        n  = 0;
    if (at == text.npos) return {std::string{text}, 0};
    const auto number = text.substr(at + 1);
    const auto [end, wrong] = std::from_chars(number.data(), number.data() + number.size(), n);
    return wrong == std::errc{} && end == number.data() + number.size() && n > 0 ? std::pair{std::string{text.substr(0, at)}, n} : std::pair{std::string{text}, 0};
}

bool System::there(const std::string& xlings, const std::string& text) {
    std::error_code none;
    const auto name = called(text).first;
    if (!may_be_a_name(name)) return false;
    const auto is = [&](const std::string& home) { return fs::is_directory(std::format("{}/subos/{}/rootfs", home, name), none); };
    return is(xlings) || std::ranges::any_of(domains_of(xlings), is);
}

std::expected<System, subos::Problem> System::named(const std::string& xlings, const std::string& text) {
    const auto [name, number] = called(text);
    const auto refuse = [&](std::string what, std::string help) { return std::unexpected(subos::Problem{std::format("the system {}", name), std::move(what), std::move(help)}); };
    if (!there(xlings, name)) return refuse("is none of yours", "luban ls, luban new " + name);
    std::error_code none;
    for (const auto& home : domains_of(xlings)) {
        const auto instance = std::format("{}/subos/{}", home, name);
        if (!fs::is_directory(instance + "/rootfs", none)) continue;
        System out;
        out.name_ = name, out.xlings_ = xlings, out.home_ = home;
        out.seen_ = json_of(home + "/.xlings-domain.json").value("logical_home", std::string{"/xlings"});
        // Without a number the generation in effect now: one that comes after is that of the next run.
        fs::path generation;
        if (number == 0) generation = fs::canonical(instance + "/root", none);
        else
            for (const auto& at : {std::format("{}/root.gen/{}", instance, number), std::format("{}/root.gen/.{}-prepared", instance, number)})
                if (generation.empty() && fs::is_directory(at, none)) generation = at;
        if (generation.empty() || !fs::is_directory(generation / "usr", none)) return refuse(number == 0 ? "has no generation in effect" : std::format("has no generation {}", number), "luban history " + name);
        const auto last = generation.filename().string();
        out.generation_ = number;
        if (number == 0) std::from_chars(last.data(), last.data() + last.size(), out.generation_);
        out.parts_ = {{"/", instance + "/rootfs"}, {"/usr", plain((generation / "usr").string())}, {out.seen_, home}};
        // Directories of `/usr` that are a package's as a whole: beside the generation, one in a line, with where it leads.
        for (const auto& line : split(text_of(generation / "mounts.tsv"), '\n')) {
            const auto words = split(line, '\t');
            if (words.size() != 2 || !words[0].starts_with("usr/") || !subos::plain_path(words[0])) continue;
            const auto to = out.leads_to(words[1]);
            if (!to || !fs::is_directory(*to, none)) return refuse(std::format("finds nothing at /{}: {} is not there", words[0], words[1]), "luban status " + name + " --check");
            out.parts_.push_back({"/" + words[0], *to});
        }
        return out;
    }
    return refuse("was made before a system had packages of its own, and nothing runs in it now", std::format("export it with the luban that made it, or make another: luban new {}-2", name));
}

std::vector<subos::Place> System::places() const {
    const auto of = [&](const std::string& at) { return std::format("{}{}{}", kOfSystem, name_, subos::is_root(at) ? "" : at); };
    std::vector<subos::Place> out;
    for (const auto& p : parts_) out.push_back({.at = p.at, .from = of(p.at), .write = p.at == "/"});
    std::error_code none;
    for (const auto other : kCovered)
        if (const auto at = std::format("{}/{}", seen_, other); fs::is_directory(here(at), none)) out.push_back({.at = at, .from = "empty:" + at});
    const auto own = std::format("{}/subos/{}", seen_, name_);
    out.push_back({.at = own, .from = of(own)});
    return out;
}

std::string System::here(std::string_view name) const {
    const Part* innermost = nullptr;
    for (const auto& p : parts_)
        if (subos::below(name, p.at) && (!innermost || p.at.size() > innermost->at.size())) innermost = &p;
    const auto rest = *subos::below(name, innermost->at);
    return rest.empty() ? innermost->here : std::format("{}/{}", innermost->here, rest);
}

System::Hidden System::hidden(std::string_view name) const {
    const auto lies = [&](std::string_view top) -> std::optional<Hidden> {
        const auto rest = subos::below(name, top);
        return rest ? std::optional{rest->empty() ? Hidden::at : Hidden::beneath} : std::nullopt;
    };
    for (const auto top : kOfTheMoment)
        if (const auto is = lies(top)) return *is;
    std::error_code none;
    for (const auto other : kCovered) {
        const auto top = std::format("{}/{}", seen_, other);
        const auto is  = lies(top);
        if (is && fs::is_directory(here(top), none) && !subos::below(name, std::format("{}/subos/{}", seen_, name_))) return *is;
    }
    return Hidden::no;
}

std::optional<std::string> System::leads_to(std::string_view name) const {
    return resolved(name).transform([&](const std::string& at) { return here(at); });
}

std::optional<std::string> System::resolved(std::string_view name) const {
    constexpr int kMostLinks = 40;
    if (!name.starts_with('/')) return std::nullopt;
    std::vector<std::string> done, todo = split(name, '/') | std::views::reverse | std::ranges::to<std::vector>();
    const auto path = [&] { return "/" + (done | std::views::join_with('/') | std::ranges::to<std::string>()); };
    for (int links = 0; !todo.empty();) {
        const auto part = std::move(todo.back());
        todo.pop_back();
        if (part.empty() || part == ".") continue;
        if (part == "..") {
            if (!done.empty()) done.pop_back();
            continue;
        }
        done.push_back(part);
        // Of what a run covers or has of its own nothing here is looked at: it may be passed, as to `..` or to its own beside the others.
        const auto is_hidden = hidden(path());
        if (is_hidden == Hidden::beneath) return std::nullopt;
        if (is_hidden == Hidden::at) continue;
        std::error_code none;
        const auto at = here(path());
        const auto is = fs::symlink_status(at, none).type();
        if (is == fs::file_type::none || is == fs::file_type::not_found) return std::nullopt;
        if (is != fs::file_type::symlink) continue;
        if (++links > kMostLinks) return std::nullopt;
        const auto to = plain(fs::read_symlink(at, none).string());
        if (none) return std::nullopt;
        if (to.starts_with('/')) done.clear();
        else done.pop_back();
        todo.append_range(split(to, '/') | std::views::reverse);
    }
    return hidden(path()) == Hidden::no ? std::optional{path()} : std::nullopt;
}

bool System::has_room_at(std::string_view name) const {
    constexpr std::size_t kMost = 1000;
    if (std::ranges::any_of(kOwnInSystem, [&](auto own) { return subos::below(name, own).has_value(); })) return true;
    if (subos::is_root(name) || !subos::below(here(name), parts_.front().here)) return false;    // what is made from packages has none to give
    const auto at = leads_to(name);
    if (!at) return true;
    std::error_code none;
    std::size_t     seen = 0;
    for (fs::recursive_directory_iterator it {*at, none}, end; !none && it != end; it.increment(none))
        if (!it->is_directory(none) || it->is_symlink(none) || ++seen > kMost) return false;
    return !none;
}

std::optional<std::string> System::program(std::string_view called) const {
    std::error_code none;
    const auto is_one = [&](const std::string& name) {
        const auto file = leads_to(name);
        return file && fs::is_regular_file(*file, none);
    };
    if (called.starts_with('/')) return is_one(std::string{called}) ? std::optional{std::string{called}} : std::nullopt;
    if (called.empty() || called.contains('/')) return std::nullopt;
    for (const auto directory : kFindsInSystem)
        if (auto name = std::format("{}/{}", directory, called); is_one(name)) return name;
    return std::nullopt;
}

std::string System::shell() const {
    // Who is in it is said beside its users; else it is root.
    const auto text = [&](const char* name) { return text_of(leads_to(name).value_or("")); };
    auto       who  = split(text("/etc/luban/login"), '\n').front();
    if (who.empty()) who = "root";
    for (const auto& line : split(text("/etc/passwd"), '\n'))
        if (const auto entry = split(line, ':'); entry.size() == 7 && entry.front() == who && program(entry.back()) && entry.back().starts_with('/')) return entry.back();
    return "/bin/sh";
}

std::string System::title() const {
    constexpr std::string_view kSays = "PRETTY_NAME=";
    for (const auto& line : split(text_of(leads_to("/etc/os-release").value_or("")), '\n'))
        if (line.starts_with(kSays)) {
            auto title = line.substr(kSays.size());
            std::erase(title, '"');
            return title;
        }
    return {};
}

// One of its settings: what a person said, else what its edition does, else what it was made with.
std::string System::setting(const char* what, std::string otherwise) const {
    const auto made = json_of(std::format("{}/subos/{}/.xlings.json", home_, name_)).value("luban", Json::object());
    for (const auto& all : {json_of(std::format("{}/config/subos/{}/machine.json", xlings_, name_)), json_of(std::format("{}/config/subos/{}/machine.json", home_, name_)), json_of(leads_to("/usr/share/luban/settings.json").value_or("")),
                            made.is_object() ? made.value("settings", Json::object()) : Json::object()})
        if (const auto it = all.is_object() ? all.find(what) : all.end(); it != all.end() && it->is_string()) return it->get<std::string>();
    return otherwise;
}

std::string System::settled() const {
    std::error_code none;
    if (fs::exists(std::format("{}/config/subos/{}/policy.json", home_, name_), none)) return "a policy";
    if (const auto mode = setting("mode", "sandbox"); mode != "sandbox") return "mode = " + mode;
    if (const auto persist = setting("persist", "all"); persist != "all") return "persist = " + persist;
    return {};
}

bool System::has_a_desktop() const {
    std::error_code none;
    if (setting("enter", "") == "console" || setting("desktop", "") == "none") return false;
    const auto sessions = leads_to("/usr/share/wayland-sessions");
    return !setting("desktop", "").empty() || (sessions && !fs::is_empty(*sessions, none) && !none);
}

}  // namespace luban
