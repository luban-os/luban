// luban.home: where luban keeps what it keeps: one directory for each person, beneath which each run has
// one of its own. It is as private as the person's home directory is.
export module luban.home;

import std;
import luban.home.terms;

export namespace luban {

// The name a connection is reached at, in the bus's directory and in each run's.
inline constexpr std::string_view kName = "luban";
// The variable by which a program in a run finds the directory of its run's name.
inline constexpr std::string_view kOutside = "LUBAN_OUTSIDE";
inline constexpr std::string_view kHome = "LUBAN_HOME";

struct Home {
    std::filesystem::path root;
    std::string           person_home {};    // the person's own directory, which `~` means; empty where none is known

    // $LUBAN_HOME, else `.luban` beneath the person's home directory.
    static std::expected<Home, std::string> of_this_person();

    std::filesystem::path bus() const { return root / "bus"; }                 // where the bus is met
    std::filesystem::path held() const { return bus() / "init.lock"; }         // by luban-init, one at a time
    std::filesystem::path log(std::string_view service) const { return root / "log" / (std::string{service} + ".log"); }  // what it says to nobody
    std::filesystem::path journal() const { return root / "journal.ndjson"; }  // who did what, and when
    std::filesystem::path runs() const { return root / "runs"; }
    std::filesystem::path run(RunId id) const { return runs() / std::to_string(id); }
    std::filesystem::path record(RunId id) const { return run(id) / "run.json"; }
    std::filesystem::path ending(RunId id) const { return run(id) / "ending.json"; }
    std::filesystem::path last(RunId id) const { return run(id) / "last.txt"; }    // what was on its terminal last
    // Where a program of it leaves word of how it ended, where it did not return, and what was read there (luban.run.reports).
    std::filesystem::path reports(RunId id) const { return run(id) / "reports"; }
    std::filesystem::path reported(RunId id) const { return run(id) / "reports.json"; }
    // All of luban's that the run's programs are given: the name they reach it by.
    std::filesystem::path door(RunId id) const { return run(id) / "door"; }
    // Directories only the run has: its home, its temporary files, what is kept apart for it. They go with it.
    std::filesystem::path own(RunId id) const { return run(id) / "own"; }
    // What git joined while the run's changes are taken: gone with the one that takes them, or with their decision.
    std::filesystem::path taking(RunId id) const { return run(id) / "taking"; }
    std::filesystem::path under_way(RunId id) const { return run(id) / "taking.json"; }    // the versions that were made for it
    // The histories of the directories runs had branches of (luban.xfs), and what stands at that name for the
    // programs of a run that has one: an empty directory.
    std::filesystem::path versions() const { return root / "versions"; }
    std::filesystem::path empty() const { return root / "empty"; }
    std::filesystem::path told(std::string_view what) const { return root / "told" / what; }    // there, once a person was told of it
    // What a person writes: environments, programs, runners, agents, each a file or directory by its name.
    std::filesystem::path environments() const { return root / "environments"; }
    std::filesystem::path programs() const { return root / "programs"; }
    std::filesystem::path agents() const { return root / "agents"; }
    std::filesystem::path standby() const { return root / "standby"; }    // agents of the owner's other nodes, to go on with (luban.standby)
    std::filesystem::path skills() const { return root / "skills"; }    // the system's
    // The keys of this system's subjects (luban.service.runs.keys), and all that is known of others: what was agreed on with them, letters, cards.
    std::filesystem::path keys() const { return root / "keys"; }
    std::filesystem::path node() const { return root / "node"; }
    std::filesystem::path node_settings() const { return root / "node.toml"; }    // what a person says of this node and the others
    std::filesystem::path settings() const { return root / "settings.toml"; }    // what a person chose for all of luban: the language of the help, experiments, and trade-offs (luban.tradeoff)
    std::filesystem::path choices() const { return root / "choices.json"; }    // who chose each trade-off, and when
    std::filesystem::path rules() const { return root / "tradeoffs.toml"; }    // when a trade-off is chosen by itself (luban.tradeoff.rules)
    std::filesystem::path ruled() const { return root / "rules.json"; }    // how each of those stands, and what they choose now
    std::filesystem::path links() const { return root / "links.toml"; }    // the networks between machines (luban.environment.links)
    std::filesystem::path runners() const { return root / "runners"; }
    // What luban knows of the systems of this person's beside their files: what was agreed to, which edition each generation was made from.
    std::filesystem::path systems() const { return root / "systems"; }
    // The disks of the environments that have one (`disk = true`), each by the environment's name.
    std::filesystem::path disks() const { return root / "disks"; }
    // While it is there, the service of that name has something to see to, and is started with the others.
    std::filesystem::path stays(std::string_view service) const { return bus() / (std::string{service} + ".stays"); }
};
// Every name luban makes there, or a person for it: what is removed with luban is these and nothing else, wherever $LUBAN_HOME
// leads.
inline constexpr std::array<std::string_view, 34> kInHome {"agents", "authority.json", "beginning", "bus", "choices.json", "disks", "empty", "environments", "flows" /* of 2027.1.1.1 */, "journal.ndjson", "keys", "links.toml", "log", "may.toml", "memory.json", "node", "node.toml", "notices.json",
                                                          "programs", "relations.json", "rules.json", "runners", "runs", "secrets.key", "secrets.toml", "sessions.json", "settings.toml", "skills", "skills.json", "standby", "systems", "told", "tradeoffs.toml", "versions"};

// An agent that has a name is a directory of that name beneath `agents`, with its home, its work and its skills; the one
// that looks after the system is there without one. Small letters, digits, `-` and `_`.
inline constexpr std::string_view kAdmin = "admin";
bool is_agents_name(std::string_view name);
bool is_agent(const Home& home, std::string_view name);

// The name a system gave this program, with `/` between its parts: beneath a volume (`C:\work`) it is given with the other
// separator, and may be a short one (`C:\Users\RUNNER~1`), which is made whole: what a run is given is known by its name.
std::string plain(std::string name);
// `name` from a root, taken to be beneath `directory` where it is not.
std::string beneath(std::string name, std::string_view directory);

// A file whole, or what kept it from being read; nothing where there is none.
std::expected<std::optional<std::string>, std::string> read_file(const std::filesystem::path& file);
// What a system says of itself: a file by a name that begins at `/`; nothing where there is none, or more than such a file holds. On Windows
// openkal has some of them, and only the C library, which is asked here, knows them by such a name.
std::optional<std::string> of_the_system(const std::filesystem::path& file);
// One of its `/etc`; an application of Android names a directory of its own for that (KAL_ETC).
std::optional<std::string> of_etc(std::string_view name);
// Replaces it as a whole: a reader finds the old text or the new, whenever the writer ends or the power goes, and it is on the disk when
// this returns.
std::expected<void, std::string> write_file(const std::filesystem::path& file, std::string_view text);
// The same for what is of no use after the power was gone, or is made again: not waited for, and then it may be there with nothing in it.
std::expected<void, std::string> write_passing(const std::filesystem::path& file, std::string_view text);
// What was written so is on the disk after all.
std::expected<void, std::string> make_lasting(const std::filesystem::path& file);

std::int64_t now();    // milliseconds since 1970

// As the system calls whoever runs this program; empty where it does not say.
std::string persons_name();
// By what its programs learn where hosts are, the text of `resolv.conf`: in /etc, or where this system has no such file in the directory
// `KAL_ETC` names, as the loader of images reads it; nothing where there is none.
std::optional<std::string> asks_names();

}  // namespace luban

module :private;

import luban.subos.core.path;
import mcpplibs.os.dirs;
import mcpplibs.os.env;
import mcpplibs.os.fs;

namespace luban {

namespace os = mcpplibs::os;

std::expected<Home, std::string> Home::of_this_person() {
    const auto home   = os::dirs::home();
    const auto person = home ? beneath(home->string(), "/") : std::string{};
    if (const auto said = os::env::get(kHome); said && !said->empty()) {
        const auto root = plain(*said);
        if (subos::root_of(root) == 0) return std::unexpected(std::format("{} is not a path from a root: {}", kHome, *said));
        return Home{root, person};
    }
    if (!home) return std::unexpected(std::format("no home directory is known, and {} is not set", kHome));
    return Home{std::filesystem::path{person} / ".luban", person};
}

bool is_agents_name(std::string_view name) {
    return !name.empty() && name.size() <= 64 && std::ranges::all_of(name, [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'; });
}

bool is_agent(const Home& home, std::string_view name) {
    std::error_code none;
    return is_agents_name(name) && (name == kAdmin || std::filesystem::is_directory(home.agents() / name, none));
}

std::string plain(std::string name) {
    if (name.size() < 2 || name[1] != ':') return name;
    std::ranges::replace(name, '\\', '/');
    const auto mark = name.find('~');
    if (mark + 1 >= name.size() || name[mark + 1] < '0' || name[mark + 1] > '9') return name;
    std::error_code none;
    auto whole = std::filesystem::weakly_canonical(name, none).string();
    std::ranges::replace(whole, '\\', '/');
    return none || whole.empty() ? name : whole;
}

std::string beneath(std::string name, std::string_view directory) {
    name = plain(std::move(name));
    std::string all = subos::root_of(name) != 0 ? std::move(name) : std::format("{}/{}", directory, name);
    const auto root = subos::root_of(all);
    std::vector<std::string_view> parts;
    for (const auto part : std::string_view{all}.substr(root) | std::views::split('/')) {
        const std::string_view text {part};
        if (text.empty() || text == ".") continue;
        if (text != "..") parts.push_back(text);
        else if (!parts.empty()) parts.pop_back();
    }
    return all.substr(0, root) + (parts | std::views::join_with('/') | std::ranges::to<std::string>());
}

std::expected<std::optional<std::string>, std::string> read_file(const std::filesystem::path& file) {
    auto text = os::fs::read(file);
    if (text) return std::move(*text);
    if (text.error().code == os::errc::not_found || text.error().code == os::errc::not_directory) return std::nullopt;
    return std::unexpected(text.error().message());
}

std::optional<std::string> of_etc(std::string_view name) { return of_the_system(std::filesystem::path{os::env::get("KAL_ETC").value_or("/etc")} / name); }

std::optional<std::string> of_the_system(const std::filesystem::path& file) {
    constexpr std::size_t kMost = 64 * 1024;
    std::error_code       none;
    if (!std::filesystem::is_regular_file(file, none)) return std::nullopt;
    std::ifstream in {file, std::ios::binary};
    std::string   text(kMost + 1, '\0');
    in.read(text.data(), static_cast<std::streamsize>(text.size()));
    text.resize(static_cast<std::size_t>(in.gcount()));
    return text.size() <= kMost ? std::optional{std::move(text)} : std::nullopt;
}

std::expected<void, std::string> write_file(const std::filesystem::path& file, std::string_view text) {
    if (const auto written = os::fs::write_atomic(file, text); !written) return std::unexpected(written.error().message());
    // What is in it is; that it has this name is the directory's.
    if (const auto named = os::fs::sync(file.parent_path().empty() ? "." : file.parent_path()); !named) return std::unexpected(named.error().message());
    return {};
}

std::expected<void, std::string> make_lasting(const std::filesystem::path& file) {
    if (const auto held = os::fs::sync(file); !held) return std::unexpected(held.error().message());
    if (const auto named = os::fs::sync(file.parent_path().empty() ? "." : file.parent_path()); !named) return std::unexpected(named.error().message());
    return {};
}

std::expected<void, std::string> write_passing(const std::filesystem::path& file, std::string_view text) {
    // A name nobody can foresee: beside a file of a project somebody else may have laid a link, and it would be written through.
    const std::filesystem::path beside {std::format("{}.{:08x}.new", file.string(), std::random_device{}())};
    auto done = os::fs::write(beside, text);
    if (done) done = os::fs::rename(beside, file);
    if (!done) {
        std::error_code none;
        std::filesystem::remove(beside, none);
        return std::unexpected(done.error().message());
    }
    return {};
}

std::string persons_name() {
    for (const auto name : {"USER", "LOGNAME", "USERNAME"})
        if (auto value = os::env::get(name); value && !value->empty()) return std::move(*value);
    return {};
}

std::optional<std::string> asks_names() { return of_etc("resolv.conf"); }

std::int64_t now() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

}  // namespace luban
