// luban.provision.places: the directories a run works in, in the hands of whoever starts something there: its
// supervisor while the run goes on, and git when its changes are taken. They are given to a program at the names the
// run knows them by. Where a system shows a directory at no name but its own, they are where they are, and that is
// said.
export module luban.provision.places;

import std;
export import luban.ipc.client;
export import luban.home;
export import luban.run.record;
import luban.subos.core;

export namespace luban {

class Places {
public:
    // What a handle was given for: the name it has for the run, and where it lies when it has a name of its own.
    struct Held {
        std::string at;
        Handle      directory;
        std::string lies;
        bool        only_read { false };    // it was to be written, and what is written cannot be kept apart here
    };
    std::vector<Held> held;
    std::vector<Held> leads;    // directories of the run's home that hold links to those above, `at` being where each lies
    Problems          notes;

    std::vector<subos::Given> given() const;
    // Whether what is written at a place of the environment is had: also where the environment says so, it may be only read here.
    bool written(const subos::Place& place) const;
    // For another program: the name of each, and where it lies if elsewhere; and a handle of each beside them.
    Answer given_away(Handles& out) const;
    // Where the run's program finds what the run calls `name`.
    std::string where(std::string_view name) const;
};

// Those of a run's environment. A branch is asked of the manager, and made when it is asked for first; so is what a
// run holds that this one was asked for in, and what it shares with another. The rest is opened here.
std::expected<Places, Problems> places_of(const Home& home, Outside& manager, const Record& record);
// Of the names that are only read in a branch, those stay that can be held so: directories that are there. A change of any
// other is found when the branch is taken, and stays behind. Nobody looks at another directory again: there all of them stay.
void only_what_is_held(subos::Environment& environment, const Places& places);

// To look at what a run left, as a program of the run finds it: its branches and what programs of the system need, with
// all that the run's environment covers, hides or holds to be read still so, within the run's limits and at most ten
// minutes; all of it only read, and no network. Its places as they are, or with `began` as they were when it began.
// `room`: a directory of the caller's for what stands in the way, gone once it has looked.
subos::Environment              to_read(const Record& record);
std::expected<Places, Problems> places_to_read(const Home& home, Outside& manager, const Record& record, bool began, const std::filesystem::path& room);
// `to_read` with the places as they are now: what the run made at a name that was kept from its branch, it finds there
// all the same, and what is gone needs no cover.
void as_it_is_now(subos::Environment& environment, const Places& places);

// What a run had of its own, removed, or why not.
std::expected<void, std::string> forget_own(const Home& home, RunId run);
// All luban keeps there, whatever its files allow, and the home where nothing else is in it. Nobody works in it any more.
std::expected<void, std::string> forget_all(const Home& home);

// The directory of that name in the system; an invalid one where there is none that can be opened.
Handle open_directory(const std::string& name);

// The directory `path` beneath one, `.` for that itself, by names that are directories: no link is followed, also
// when somebody changes the names meanwhile. `make`: those that are missing are made.
Handle beneath(const Handle& directory, std::string_view path, bool make = false);

// The end of the file `path` beneath a directory, at most so many bytes, and whether they are all it has: a file itself,
// reached in the same way; nothing where it is none.
struct End {
    std::string text;
    bool        whole { false };
};
std::optional<End> end_of(const std::string& directory, std::string_view path, std::size_t most);

// An environment with its places. `elsewhere`: the ones that are not found at their names.
struct Opened {
    subos::Running           running;
    std::vector<std::string> elsewhere;
};
std::expected<Opened, Problems> open_in(const subos::Environment& environment, const Places& places, Problems& notes);

// How this system holds an environment, or all that is missing, with what a person does about it: in the words of luban and
// of a definition, where those of the plan are its library's.
std::expected<subos::Plan, Problems> planned(const subos::Environment& environment);

// What a plan leaves to whoever starts the environment, without what luban does: its tools, its devices and its hosts, and a directory that is
// at no name but its own, which is said of each that is so.
Problems notes_of(const subos::Plan& plan);

// What a run changed, from what the manager says of it (`changes`).
struct Summary {
    std::uint64_t files { 0 };        // of the project, without what its repositories keep for themselves
    bool          commits { false };  // what they say of commits and branches
    std::string   text;               // for a person: `3 files and its commits`
    std::vector<std::string> kept;    // files it changed that are never taken: they are a person's
};
Summary summary_of(const Json& changes);

}  // namespace luban

module :private;

import mcpplibs.os.fs;
import luban.home.programs;
import luban.ipc.wire;
import luban.environment.project;
import luban.environment.beginning;
import luban.environment.catalog;
import luban.environment.contents;
import luban.ipc.protocol;
import luban.runner.format;
import luban.subos.core.path;
import luban.xfs.files;
import luban.xfs.names;
import openkal.fs;
import openkal.types;

// Resolved by a loader that has it (openkal 0.27.4): an older one gives none, and that is said.
extern "C" [[gnu::weak]] int kal_fs_dir_apart(struct kal_dir base, struct kal_dir kept, struct kal_dir* out);

namespace luban {

namespace {

namespace fs = std::filesystem;

kal_dir directory_of(const Handle& handle) { return kal_dir{static_cast<std::uintptr_t>(handle.value())}; }

// What a name in a directory is, itself.
std::optional<kal_node_info> node_at(kal_dir directory, std::string_view name) {
    kal_node_info info = kal::fs::info_for_caller();
    const int e = kal_fs_info(directory, name.data(), name.size(), kal::fs::no_resolve, kal::fs::field::kind | kal::fs::field::identity, &info);
    return e == kal_ok ? std::optional{info} : std::nullopt;
}

// The names in a directory, and of each whether it is a directory itself: what a link leads to is not looked at.
std::vector<std::pair<std::string, bool>> names_in(const Handle& directory) {
    std::vector<std::pair<std::string, bool>> out;
    std::uintptr_t         iter = 0;
    std::array<char, 1024> name;
    if (!directory.valid() || kal_fs_list_begin(directory_of(directory), &iter) != kal_ok) return out;
    while (iter != 0) {
        std::uintptr_t length = 0;
        int            kind   = 0;
        const int      e      = kal_fs_list_next(directory_of(directory), &iter, name.data(), name.size(), &length, &kind);
        if (e == kal_err_not_found) continue;    // it went meanwhile
        if (e != kal_ok) break;
        const std::string_view one {name.data(), std::min<std::size_t>(length, name.size())};
        if (!one.empty() && one != "." && one != ".." && length <= name.size()) out.emplace_back(one, kind == kal_node_directory);
    }
    return out;
}

void replace_line(const std::string& file, std::string_view key, const std::string& value) {
    const auto text = read_file(file);
    if (!text || !*text) return;
    std::string out;
    for (const auto part : **text | std::views::split('\n')) {
        const std::string_view line {part};
        const auto from = line.find_first_not_of(" \t");
        if (from != line.npos && line.substr(from).starts_with(key)) out += std::format("{}{}{}", line.substr(0, from), key, value);
        else out += line;
        out += '\n';
    }
    out.pop_back();
    if (out != **text) static_cast<void>(write_file(file, out));
}

// A repository that lies outside its working tree and the tree say where the other is. Of two directories that lie
// elsewhere than their names say, these words are put right, or a commit there would go to the original.
void meet_each_other(const Places& places, const std::vector<std::string>& elsewhere) {
    if (elsewhere.empty() || places.held.size() < 2) return;
    const auto& tree = places.held.front();
    if (tree.lies.empty()) return;
    const auto text  = read_file(tree.lies + "/.git");
    const auto named = text && *text ? named_in(**text, tree.at) : std::nullopt;
    if (!named) return;
    constexpr std::string_view kTrees = "/worktrees/";
    for (const auto& git : places.held | std::views::drop(1)) {
        if (git.lies.empty()) continue;
        const auto at  = named->rfind(kTrees);
        const auto own = at == named->npos ? git.lies : git.lies + named->substr(at);
        if (!fs::exists(own + "/HEAD")) continue;
        static_cast<void>(write_passing(tree.lies + "/.git", std::format("gitdir: {}\n", own)));
        if (at == named->npos) replace_line(own + "/config", "worktree = ", tree.lies);
        else static_cast<void>(write_passing(own + "/gitdir", tree.lies + "/.git\n"));
        return;
    }
}

std::string made(const fs::path& directory) {
    std::error_code ignored;
    fs::create_directories(directory, ignored);
    return directory.string();
}

// A directory of the run's own, or of the agent whose home it is: `own:tmp`, `own:agents/dev/home`.
fs::path own_place(const Home& home, const Record& record, const std::string& word) {
    return word.starts_with(kAgents) ? home.root / word : home.own(record.shares.value_or(record.id)) / word;
}
// It, made where it is not there. An agent that was in its home before may have left links there: none leads out of it.
Handle own_directory(const Home& home, const Record& record, const std::string& word) {
    return beneath(open_directory(made(word.starts_with(kAgents) ? home.root : home.own(record.shares.value_or(record.id)))), word, true);
}

// The host's directory as it is, with what is written there kept in one of the run's own.
Handle apart(const Home& home, const Record& record, const std::string& directory) {
    if (kal_fs_dir_apart == nullptr) return {};
    std::string name = directory;
    std::ranges::replace_if(name, [](char c) { return c == '/' || c == ':'; }, '-');
    const auto base = open_directory(directory), kept = open_directory(made(home.own(record.shares.value_or(record.id)) / "apart" / name));
    kal_dir out {};
    if (!base.valid() || !kept.valid() || kal_fs_dir_apart(directory_of(base), directory_of(kept), &out) != kal_ok) return {};
    return Handle(static_cast<std::intptr_t>(out.h), kal::kind::dir);
}

// What the manager gave, by its names.
std::expected<Places, Problems> given_by(const Answer& told, Handles& brought) {
    if (!told) return std::unexpected(told.error());
    Places out;
    for (std::size_t i = 0; i < told->size() && i < brought.size(); ++i) {
        const auto& one = (*told)[i];
        out.held.push_back({one.value("at", std::string{}), std::move(brought[i]), one.value("path", std::string{}), one.value("only_read", false)});
        for (const auto& note : one.value("notes", Json::array()))
            out.notes.push_back({note.value("path", std::string{}), note.value("what", std::string{}), {}});
    }
    return out;
}

bool has(const Places& places, const std::string& at) {
    const auto it = std::ranges::find(places.held, at, &Places::Held::at);
    return it != places.held.end() && it->directory.valid();
}

// Whether a place lies further in than another.
bool within(const subos::Place& place, const subos::Place& other) {
    const auto rest = subos::below(place.at, other.at);
    return rest && !rest->empty();
}

// The innermost of the places another one lies in.
const subos::Place* around(const std::vector<subos::Place>& places, const subos::Place& place) {
    const subos::Place* found = nullptr;
    for (const auto& q : places)
        if (within(place, q) && (!found || q.at.size() > found->at.size())) found = &q;
    return found;
}

// The places a cover is among, and the directory those are made in that have places further in.
struct Covers {
    const std::vector<subos::Place>& places;
    fs::path                         room;
};
Covers covers_of(const Home& home, const Record& record) { return {record.environment.places, home.own(record.shares.value_or(record.id)) / "empty"}; }

// Where nothing is but what is given further in, there is room for that alone; otherwise all have the same empty one.
fs::path empty_place(const Home& home, const Covers& covers, const subos::Place& place) {
    if (std::ranges::none_of(covers.places, [&](const auto& p) { return within(p, place); })) return home.empty();
    // Its path as one name, another for each path, and one that every system has: a colon is no part of a name on Windows.
    std::string name;
    for (const char c : place.at) c == '/' ? name += '-' : std::string_view{"-:%"}.contains(c) ? name += std::format("%{:02x}", static_cast<unsigned>(c)) : name += c;
    return covers.room / name;
}

// The person's system a run is in, with the packages it had when the run was asked for: another generation of them may be in effect
// by now, and the program was found in that one.
std::optional<System> system_of(const Home& home, const Record& record) {
    const auto name = system_in(record.environment);
    if (name.empty()) return std::nullopt;
    auto system = System::named(Installed::of(home.person_home).directory(), record.generation ? std::format("{}@{}", name, record.generation) : name);
    return system ? std::optional{std::move(*system)} : std::nullopt;
}

// A directory of a system's. Its own files stay as they are left where the environment keeps what is changed; else what is
// written goes with the run.
Handle of_a_system(const Home& home, const Record& record, const System& system, const subos::Place& place) {
    const auto directory = system.here(place.at);
    return place.write && record.environment.changes != subos::Changes::keep ? apart(home, record, directory) : open_directory(directory);
}

// What its programs ask the names of hosts of is what the host asks. The name is given to a new file: whoever was there before may
// have had it, or that of the directory, lead anywhere.
void begin_system(const Record& record, const System& system) {
    constexpr std::size_t      kMost = 64 * 1024;
    constexpr std::string_view kNames = "resolv.conf", kNew = "resolv.conf.new";
    if (record.environment.network != subos::Network::all) return;
    const auto names = asks_names();
    if (!names) return;
    const auto there = end_of(system.here("/"), "etc/resolv.conf", kMost);
    if (there && there->whole && there->text == *names) return;
    const auto etc = beneath(open_directory(system.here("/")), "etc");
    kal_file   file {};
    if (!etc.valid()) return;
    const auto at = directory_of(etc);
    static_cast<void>(kal_fs_remove(at, kNew.data(), kNew.size()));
    if (xfs::names::open_file(at, kNew, kal::fs::open::write | kal::fs::open::create, &file) != kal_ok) return;
    const Handle held(static_cast<std::intptr_t>(file.h), kal::kind::file);
    if (write_all(kal_stream_of(kal_handle{kal::kind::file, file.h}), *names)) static_cast<void>(kal_fs_rename(at, kNew.data(), kNew.size(), at, kNames.data(), kNames.size()));
}

// One that was not brought.
Handle open_here(const Home& home, const Record& record, const Covers& covers, const subos::Place& place, Problems& notes) {
    if (source(place, kEmpty)) {
        static_cast<void>(made(home.versions()));
        return open_directory(made(empty_place(home, covers, place)));
    }
    if (const auto way = source(place, kLubans)) return open_directory(made(*way == "door" ? home.door(record.id) : home.run(record.id) / *way));
    if (const auto word = source(place, kOwn)) return own_directory(home, record, *word);
    if (const auto directory = source(place, kHost)) return open_directory(place.write ? made(*directory) : *directory);
    if (const auto directory = source(place, kApart)) {
        if (auto kept = apart(home, record, *directory); kept.valid()) return kept;
        notes.push_back({place.at, "cannot have what is written there kept apart, and can only be read", {}});
        kal_dir_rights only_read {.self_size = sizeof(kal_dir_rights), .flags = kal::fs::dir_read_only.bits};
        const auto base = open_directory(*directory);
        kal_dir    held {};
        if (base.valid() && kal_fs_dir_attenuate(directory_of(base), &only_read, &held) == kal_ok) return Handle(static_cast<std::intptr_t>(held.h), kal::kind::dir);
    }
    return {};
}

// A home of a run's own begins with files of the person's: once, before anybody was in it.
void begin_home(const Home& home, const Record& record) {
    if (record.shares) return;
    for (const auto& p : record.environment.places) {
        const auto word = source(p, kOwn);
        if (!word || p.at != home.person_home) continue;
        const auto to = own_place(home, record, *word);
        std::error_code ignored;
        if (fs::exists(to, ignored)) continue;
        fs::create_directories(to, ignored);
        for (const auto& file : record.copies) {
            const auto name = file.starts_with("~/") ? file.substr(2) : file;
            const auto from = fs::path{home.person_home} / name;
            if (!fs::is_regular_file(from, ignored)) continue;
            fs::create_directories((to / name).parent_path(), ignored);
            // As private as it is there; one that others may read is refused here where this program gives fewer rights to a new file.
            if (std::error_code why; !fs::copy_file(from, to / name, fs::copy_options::skip_existing, why) && why) static_cast<void>(mcpplibs::os::fs::copy_file(from, to / name));
        }
    }
}

// The root made of its tools, once.
void begin_tools(const Home& home, const Record& record) {
    if (record.shares || record.tools.empty()) return;
    const auto to = own_place(home, record, std::string{kOfTools.substr(kOwn.size())});
    std::error_code ignored;
    if (fs::exists(to, ignored)) return;
    const auto installed = Installed::of(home.person_home);
    std::vector<Package> packages;
    for (const auto& t : record.environment.tools)
        if (auto found = installed.package(t)) packages.push_back(std::move(*found));
    const bool stands_in = std::ranges::any_of(record.environment.places, [](const auto& p) { return p.at == "/usr" && p.from == kOfTools; });
    const bool here = record.environment.kernel != subos::Kernel::own_linux || system_here() == "Linux";
    make_tools(packages, to, here ? command_of(Part::luban).front() : loader_there(), stands_in ? "/" : here ? plain(to.string()) : in_a_machine(plain(to.string())), here ? NameThere{} : in_a_machine);
}

subos::Problem stands_in_the_way(const std::string& at, const fs::path& directory) {
    return {at, std::format("cannot be given to the run: {}, or what it is in, is a link or no directory", plain(directory.string())), "look at what was left there, and remove it"};
}

// What a link says, in the words of this system; nothing where the name is no link's.
std::optional<std::string> link_at(const Handle& in, std::string_view name) {
    std::string text(4096, '\0');
    const auto  n = kal_fs_link_read(directory_of(in), name.data(), name.size(), text.data(), text.size());
    if (n < 0 || static_cast<std::size_t>(n) > text.size()) return std::nullopt;
    text.resize(static_cast<std::size_t>(n));
    return plain(text);
}

// Of a home that stays, a link of an earlier run (lead_there) on the way to `in`, where a directory is to be now, since this one has another
// place further in: it is removed. It says the very name it stands at, or leads into luban's home. Any other is somebody's, and stays.
void clear_way(const Home& home, const Handle& own, const std::string& at, const std::string& in) {
    auto here = beneath(own, ".");
    for (std::size_t from = 0; here.valid() && from < in.size();) {
        const auto to   = std::min(in.find('/', from), in.size());
        const auto name = in.substr(from, to - from);
        if (const auto said = link_at(here, name)) {
            if (*said == std::format("{}/{}", at, in.substr(0, to)) || subos::below(*said, plain(home.root.string()))) static_cast<void>(kal_fs_remove(directory_of(here), name.data(), name.size()));
            return;
        }
        here = beneath(here, name);
        from = to + 1;
    }
}

// A place within another is at a directory of that one: made where the other is the run's own, or one of the person's that
// a directory of the run's own covers in part. Whoever was in there before may have left links: none leads out of it.
// Where a program is told names and is shown nothing, one of the person's is left as it is.
Problems make_room(const Home& home, const Record& record) {
    const bool shown = subos::abilities().names;
    Problems   wrong;
    for (const auto& p : record.environment.places) {
        const auto* above = around(record.environment.places, p);
        const auto  word  = above ? source(*above, kOwn) : std::nullopt;
        const auto  room  = word ? own_place(home, record, *word) : above && source(*above, kEmpty) ? empty_place(home, covers_of(home, record), *above)
                          : shown && above && above->write && source(p, kOwn) ? fs::path{source(*above, kHost).value_or("")} : fs::path{};
        if (room.empty()) continue;
        std::string in {*subos::below(p.at, above->at)};
        // Its own name there is a link's (lead_there).
        if (!shown && word) in = in.contains('/') ? in.substr(0, in.rfind('/')) : ".";
        const auto within = word ? own_directory(home, record, *word) : open_directory(made(room));
        if (word && in != ".") clear_way(home, within, above->at, in);
        if (!beneath(within, in, true).valid()) wrong.push_back(stands_in_the_way(p.at, room / in));
    }
    return wrong;
}

// WHERE A DIRECTORY IS SHOWN AT NO NAME BUT ITS OWN -- macOS, Windows, a Linux that gives no namespace -- the home of a run lies elsewhere,
// and a program that looks for its login beneath `HOME` looks there. So what the run is given within a directory of its own is found in that
// by a link to where it lies. A directory with another place further in, as that of an agent program's sessions is, is one of links there,
// and that place among them: what is written new in it stays in the run's home. Nothing is allowed by a link: whether a program comes to
// where it leads is the boundary's to say, and that is told of the directories of links, which lie where a place covers its name.
void lead_there(const Home& home, const Record& record, Places& places) {
    if (subos::abilities().names) return;
    const auto& all   = record.environment.places;
    const auto  leads = [](const subos::Place& p) { return !p.from.starts_with(kLubans) && !p.from.starts_with(kEmpty); };
    const auto  holds = [&](const std::string& at) { return std::ranges::any_of(all, [&](const auto& q) { const auto rest = subos::below(q.at, at); return leads(q) && rest && !rest->empty(); }); };
    // What stands at the name already is a link of before, or nothing in a directory. All else is somebody's, and stays.
    const auto free = [](const Handle& in, const std::string& name, const std::string& to) {
        auto info = kal::fs::info_for_caller();
        if (kal_fs_info(directory_of(in), name.data(), name.size(), kal::fs::no_resolve, kal::fs::field::kind, &info) != kal_ok || info.kind == kal_node_absent) return true;
        if (info.kind == kal_node_link && !to.empty()) {
            std::string said(to.size() + 1, '\0');
            if (kal_fs_link_read(directory_of(in), name.data(), name.size(), said.data(), said.size()) == static_cast<kal_intptr>(to.size()) && said.starts_with(to)) return false;
        }
        return (info.kind == kal_node_link || info.kind == kal_node_directory) && kal_fs_remove(directory_of(in), name.data(), name.size()) == kal_ok;
    };
    // What the run is given at a name, by directories alone. A program that writes there may have left a link, and may put one there now:
    // the names of what it leads to are not the run's to know.
    const auto within = [&](const std::string& at) -> Handle {
        const Places::Held* deepest = nullptr;
        for (const auto& h : places.held)
            if (subos::below(at, h.at) && (!deepest || h.at.size() > deepest->at.size())) deepest = &h;
        if (!deepest) return {};
        const auto rest = *subos::below(at, deepest->at);
        return beneath(deepest->directory, rest.empty() ? std::string_view{"."} : std::string_view{rest});
    };
    // `here`: where `in` lies. What an agent has in the home it keeps, as its sessions, may lie at its own name there already.
    const auto lay = [&](this auto&& self, const Handle& in, const fs::path& here, const std::string& name, const std::string& at, bool directory) -> void {
        const auto to = places.where(at);
        if (to == plain((here / name).string())) return;
        // A directory with something in it that stands there already, of an earlier run which had a place further in, gets its links within.
        const bool deeper = holds(at);
        if (!deeper && (free(in, name, to) || !directory || !beneath(in, name).valid())) {
            std::error_code unknown;
            const bool      leads_to_one = directory || fs::is_directory(to, unknown);    // a link to one is another kind of link on Windows
            static_cast<void>(kal_fs_link_create(directory_of(in), name.data(), name.size(), to.data(), to.size(), leads_to_one ? kal::fs::link_directory : 0));
            return;
        }
        auto its = beneath(in, name, true);
        if (!its.valid() && free(in, name, {})) its = beneath(in, name, true);
        if (!its.valid()) return;
        std::set<std::string> names;
        for (const auto& [one, is_directory] : names_in(within(at))) {
            names.insert(one);
            self(its, here / name, one, std::format("{}/{}", at, one), is_directory);
        }
        for (const auto& q : all)
            if (const auto rest = subos::below(q.at, at); leads(q) && rest && !rest->empty())
                if (const std::string one {rest->substr(0, rest->find('/'))}; names.insert(one).second) self(its, here / name, one, std::format("{}/{}", at, one), true);
    };
    for (const auto& p : all) {
        const auto* above = around(all, p);
        const auto  word  = above ? source(*above, kOwn) : std::nullopt;
        if (!word || !leads(p)) continue;
        const std::string rest {*subos::below(p.at, above->at)};
        const auto        cut = rest.rfind('/');
        const std::string to   = cut == rest.npos ? "." : rest.substr(0, cut), name = cut == rest.npos ? rest : rest.substr(cut + 1);
        const auto        in   = beneath(own_directory(home, record, *word), to, true);
        const auto        here = (own_place(home, record, *word) / to).lexically_normal();
        if (!in.valid()) continue;
        lay(in, here, name, p.at, true);
        if (auto its = beneath(in, name); its.valid() && places.where(p.at) != plain((here / name).string())) places.leads.push_back({plain((here / name).string()), std::move(its), {}});
    }
}

}  // namespace

std::vector<subos::Given> Places::given() const {
    return held | std::views::transform([](const Held& h) { return subos::Given{h.at, directory_of(h.directory)}; }) | std::ranges::to<std::vector>();
}

Answer Places::given_away(Handles& out) const {
    Json names = Json::array();
    for (const auto& h : held) {
        kal_dir again {};
        if (kal_fs_open_dir(directory_of(h.directory), ".", 1, &again) != kal_ok) continue;
        out.emplace_back(static_cast<std::intptr_t>(again.h), kal::kind::dir);
        Json one {{"at", h.at}};
        if (!h.lies.empty()) one["path"] = h.lies;
        if (h.only_read) one["only_read"] = true;
        names.push_back(std::move(one));
    }
    return names;
}

bool Places::written(const subos::Place& place) const {
    const auto it = std::ranges::find(held, place.at, &Held::at);
    return place.write && (it == held.end() || !it->only_read);
}

std::string Places::where(std::string_view name) const {
    // One that is at its own name is there, whatever place it is within.
    const Held* deepest = nullptr;
    for (const auto& h : held)
        if (subos::below(name, h.at) && (!deepest || h.at.size() > deepest->at.size())) deepest = &h;
    if (!deepest || deepest->lies.empty()) return std::string{name};
    const auto rest = *subos::below(name, deepest->at);
    return rest.empty() ? deepest->lies : std::format("{}/{}", deepest->lies, rest);
}

std::expected<Places, Problems> places_of(const Home& home, Outside& manager, const Record& record) {
    begin_tools(home, record);
    if (record.environment.places.empty()) return Places{};
    begin_home(home, record);
    const auto in     = system_in(record.environment);
    const auto system = system_of(home, record);
    if (!in.empty() && !system) return refused(std::format("the system {}", in), "is not there any more");
    if (system) begin_system(record, *system);
    if (auto wrong = make_room(home, record); !wrong.empty()) return std::unexpected(std::move(wrong));
    Handles brought;
    auto places = given_by(manager.ask("files", {{"run", record.id}}, {}, &brought, kLong), brought);
    if (!places) return places;
    // Of another's, what this run has as well. Its way to luban is never the other's, also where it is at the same name: the
    // door says who asks.
    std::erase_if(places->held, [&](const Places::Held& h) {
        return std::ranges::none_of(record.environment.places, [&](const subos::Place& p) { return p.at == h.at && !p.from.starts_with(kLubans); });
    });
    Problems wrong;
    for (const auto& p : record.environment.places) {
        if (has(*places, p.at)) continue;
        auto directory = p.from.starts_with(kOfSystem) ? system ? of_a_system(home, record, *system, p) : Handle{} : open_here(home, record, covers_of(home, record), p, places->notes);
        const auto word = source(p, kOwn);
        const bool only_read = std::ranges::contains(places->notes, p.at, &subos::Problem::where) && source(p, kApart);
        if (directory.valid()) places->held.push_back({p.at, std::move(directory), word ? plain(own_place(home, record, *word).string()) : std::string{}, only_read});
        else if (word) wrong.push_back(stands_in_the_way(p.at, own_place(home, record, *word)));
        else if (system && p.from.starts_with(kOfSystem) && p.write && record.environment.changes != subos::Changes::keep)
            wrong.push_back({p.at, std::format("is the system {}'s, and what is written there cannot be kept apart here, to go with the run", system->name()), "work in the system itself: luban run " + system->name()});
        else wrong.push_back({p.at, "cannot be given to the run: its directory cannot be opened", {}});
    }
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    // In what is a system's own, a directory that has a place over it is made by the name the run has for it. One that lies in what a
    // machine makes is made there.
    const bool machine = record.environment.kernel != subos::Kernel::outer;
    for (const auto& p : record.environment.places) {
        if (machine && std::ranges::any_of(kOwnInMachine, [&](auto own) { return subos::below(p.at, own).has_value(); })) continue;
        const auto* above = around(record.environment.places, p);
        if (!above || !above->from.starts_with(kOfSystem) || !above->write) continue;
        const auto it = std::ranges::find(places->held, above->at, &Places::Held::at);
        if (!beneath(it->directory, *subos::below(p.at, above->at), true).valid()) wrong.push_back(stands_in_the_way(p.at, system->here(p.at)));
    }
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    if (!machine) lead_there(home, record, *places);
    return places;
}

subos::Environment to_read(const Record& record) {
    constexpr std::chrono::seconds kMost = std::chrono::minutes{10};
    auto e = record.environment;
    e.name        = "git";
    e.limits.time = std::min(e.limits.time.value_or(kMost), kMost);
    // What a machine left is looked at here, without one, and without what only a machine holds to.
    if (e.kernel != subos::Kernel::outer) {
        e.kernel    = subos::Kernel::outer;
        e.finds     = subos::Finds::given;
        e.isolation = subos::Isolation::kernel;
        e.limits.processors.reset();
        if (subos::abilities().memory == subos::Held::no) e.limits.memory_bytes.reset();
    }
    const bool only_named = e.finds == subos::Finds::given;
    // Its branches, and of an environment that gives only what it names, what programs of the system need.
    const auto stays = [&](const subos::Place& p) { return p.from.starts_with(kBranched) || (only_named && p.from.starts_with(kHost) && !p.write); };
    std::vector<subos::Place> places;
    // A system's programs are not asked: git is this one's, and has what it needs of the host.
    const bool in_a_system = !system_in(record.environment).empty();
    if (in_a_system)
        for (const auto& at : known().system)
            if (std::error_code none; fs::is_directory(at, none)) places.push_back({.at = at, .from = std::string{kHost} + at});
    for (auto p : record.environment.places) {
        if (in_a_system && !p.from.starts_with(kBranched)) continue;
        const bool inside = std::ranges::any_of(record.environment.places, [&](const auto& q) { return stays(q) && within(p, q); });
        // Where there is more than what is named, every cover covers something. Elsewhere what lies within a place
        // that stays is what a program of the run finds there, instead of what that place holds: a directory of the
        // host as the host has it, and of the run's own, which is gone with it, nothing.
        if (!stays(p) && !(only_named ? inside : p.from.starts_with(kEmpty))) continue;
        if (const auto directory = source(p, kApart)) p.from = std::string{kHost} + *directory;
        else if (p.from.starts_with(kOwn) || p.from.starts_with(kLubans)) p.from = std::string{kEmpty} + p.at;
        p.write = false;
        places.push_back(std::move(p));
    }
    // Git may be one a person put beside the system, and it is luban that starts it here.
    if (only_named && !in_a_system)
        for (const auto& at : persons_here())
            if (std::error_code none; fs::is_directory(at, none) && !std::ranges::contains(places, at, &subos::Place::at)) places.push_back({.at = at, .from = std::string{kHost} + at});
    e.places = std::move(places);
    // Where everything is there, the network is cut where it can be.
    if (const auto can = subos::abilities(); only_named || can.own_network || can.no_network) e.network = subos::Network::none, e.hosts.clear();
    return e;
}

std::expected<Places, Problems> places_to_read(const Home& home, Outside& manager, const Record& record, bool began, const fs::path& room) {
    Handles brought;
    auto places = given_by(manager.ask("open", {{"run", record.id}, {"began", began}}, {}, &brought, kLong), brought);
    if (!places) return places;
    const auto reading = to_read(record);
    const Covers covers {reading.places, room};
    for (const auto& p : reading.places) {
        if (has(*places, p.at)) continue;
        auto directory = open_here(home, record, covers, p, places->notes);
        if (!directory.valid()) return refused(p.at, "cannot be looked at: its directory cannot be opened");
        places->held.push_back({p.at, std::move(directory), {}});
    }
    // A place within a cover is at a directory of that one.
    for (const auto& p : reading.places)
        if (const auto* above = around(reading.places, p); above && source(*above, kEmpty))
            static_cast<void>(beneath(open_directory(made(empty_place(home, covers, *above))), *subos::below(p.at, above->at), true));
    return places;
}

void only_what_is_held(subos::Environment& environment, const Places& places) {
    for (auto& p : environment.places) {
        const auto held = std::ranges::find(places.held, p.at, &Places::Held::at);
        if (p.from.starts_with(kBranched) && held != places.held.end())
            std::erase_if(p.read_only, [&](const std::string& name) { return !beneath(held->directory, name).valid(); });
    }
}

void as_it_is_now(subos::Environment& environment, const Places& places) {
    for (auto& p : environment.places) {
        // What is kept from a branch was never laid out there.
        const auto held = std::ranges::find(places.held, p.at, &Places::Held::at);
        if (!p.from.starts_with(kBranched) || held == places.held.end()) continue;
        std::erase_if(p.hidden, [&](const std::string& name) {
            const auto node = node_at(directory_of(held->directory), name);
            return node && node->kind != kal_node_absent;
        });
    }
    const auto all = environment.places;
    std::erase_if(environment.places, [&](const subos::Place& p) {
        const auto* above = p.from.starts_with(kEmpty) ? around(all, p) : nullptr;
        const auto  host  = above ? source(*above, kHost) : std::nullopt;
        std::error_code ignored;
        return host && !fs::is_directory(std::format("{}/{}", *host, *subos::below(p.at, above->at)), ignored);
    });
}

Handle open_directory(const std::string& name) {
    const auto at = kal::fs::locate(name.data(), name.size());
    // One that this program was given is there itself, with nothing beneath it named.
    const auto path = at.rest < name.size() ? std::string_view{name}.substr(at.rest) : std::string_view{"."};
    kal_dir directory {};
    if (name.empty() || at.base.h == 0 || kal_fs_open_dir(at.base, path.data(), path.size(), &directory) != kal_ok) return {};
    return Handle(static_cast<std::intptr_t>(directory.h), kal::kind::dir);
}

Handle beneath(const Handle& directory, std::string_view path, bool make) {
    if (!directory.valid()) return {};
    kal_dir at {};
    if (xfs::names::open_beneath(directory_of(directory), "", &at) != kal_ok) return {};
    Handle here(static_cast<std::intptr_t>(at.h), kal::kind::dir);
    if (path == ".") return here;
    for (const auto part : path | std::views::split('/')) {
        const std::string_view name {part};
        kal_dir next {};
        int     e = xfs::names::open_directory(directory_of(here), name, &next);
        if (e == kal_err_not_found && make) {
            static_cast<void>(kal_fs_mkdir(directory_of(here), name.data(), name.size()));
            e = xfs::names::open_directory(directory_of(here), name, &next);
        }
        if (e != kal_ok) return {};
        here = Handle(static_cast<std::intptr_t>(next.h), kal::kind::dir);
    }
    return here;
}

std::optional<End> end_of(const std::string& directory, std::string_view path, std::size_t most) {
    const auto slash = path.rfind('/');
    const auto in    = beneath(open_directory(directory), slash == path.npos ? "." : path.substr(0, slash));
    kal_file   file {};
    if (!in.valid() || xfs::names::open_file(directory_of(in), slash == path.npos ? path : path.substr(slash + 1), kal::fs::open::read, &file) != kal_ok) return std::nullopt;
    const Handle  held(static_cast<std::intptr_t>(file.h), kal::kind::file);
    std::uint64_t size = 0;
    if (kal_fs_seek(file, 0, kal::fs::seek_end, &size) != kal_ok) return std::nullopt;
    End out {std::string(static_cast<std::size_t>(std::min<std::uint64_t>(size, most)), '\0'), size <= most};
    std::size_t got = 0;
    while (got < out.text.size()) {
        const auto n = kal_fs_read_at(file, out.text.data() + got, out.text.size() - got, size - out.text.size() + got);
        if (n <= 0) break;
        got += static_cast<std::size_t>(n);
    }
    out.text.resize(got);
    return out;
}

std::expected<void, std::string> forget_own(const Home& home, RunId run) {
    const auto above = open_directory(home.run(run).string());
    if (!above.valid()) return {};
    return xfs::remove_all(directory_of(above), "own").transform_error([](const xfs::Error& e) { return e.what; });
}

std::expected<void, std::string> forget_all(const Home& home) {
    const auto at = open_directory(plain(home.root.string()));
    if (!at.valid()) return std::unexpected("it cannot be opened");
    for (const auto name : kInHome)
        if (const auto gone = xfs::remove_all(directory_of(at), name); !gone) return std::unexpected(gone.error().what);
    std::error_code none;
    std::string     left;
    for (std::filesystem::directory_iterator it {home.root, none}, end; !none && it != end; it.increment(none)) left += (left.empty() ? "" : ", ") + plain(it->path().filename().string());
    if (!left.empty()) return std::unexpected(std::format("it holds what is not luban's: {}", left));
    std::filesystem::remove(home.root, none);
    return none ? std::expected<void, std::string>{std::unexpected(none.message())} : std::expected<void, std::string>{};
}

std::expected<subos::Plan, Problems> planned(const subos::Environment& environment) {
    auto plan = subos::plan(environment, subos::abilities());
    if (plan) return std::move(*plan);
    constexpr std::pair<std::string_view, std::string_view> kHelp[] = {
        {"isolation", "luban setup"}, {"network", "connect = \"all\""}, {"limits.memory", "no `memory`"}, {"limits.processors", "no `processors`"}};
    auto& missing = plan.error();
    for (auto p = missing.begin(); p != missing.end(); ++p) {
        const auto help = std::ranges::find(kHelp, p->where, &std::pair<std::string_view, std::string_view>::first);
        if (help == std::end(kHelp)) continue;
        // Said once, where there are several of a kind.
        const bool last = std::next(p) == missing.end() || std::next(p)->where != p->where;
        p->help = last ? std::format("{}; or a Linux of its own: kernel = \"linux\"", help->second) : std::string{};
    }
    return std::unexpected(std::move(missing));
}

Problems notes_of(const subos::Plan& plan) {
    return plan.notes | std::views::filter([](const auto& n) { return n.where != "hosts" && n.where != "places" && !n.where.starts_with("tools[") && !n.where.starts_with("devices["); }) | std::ranges::to<Problems>();
}

std::expected<Opened, Problems> open_in(const subos::Environment& stated, const Places& places, Problems& notes) {
    auto environment = stated;
    for (auto& p : environment.places) p.write = places.written(p);
    auto plan = planned(environment);
    if (!plan) return std::unexpected(std::move(plan.error()));
    // What cannot be shown at its name is worked on where it lies. A program that is told that path, by a variable or by another one,
    // finds it: one of this system does, and an image where it is given at that name as well.
    auto given = places.given();
    if (!plan->view && plan->confine) {
        auto both = environment;
        for (const auto& p : environment.places)
            if (const auto lies = places.where(p.at); lies != p.at && !std::ranges::contains(both.places, lies, &subos::Place::at)) {
                both.places.push_back(p);
                both.places.back().at = lies;
                given.push_back({lies, directory_of(std::ranges::find(places.held, p.at, &Places::Held::at)->directory)});
            }
        for (const auto& l : places.leads) both.places.push_back({.at = l.at, .from = std::string{kOwn} + "leads", .write = true}), given.push_back({l.at, directory_of(l.directory)});
        plan = planned(both);
        if (!plan) return std::unexpected(std::move(plan.error()));
    }
    plan->elsewhere_accepted = true;
    notes.append_range(notes_of(*plan));
    auto running = subos::Running::open(std::move(*plan), std::move(given));
    if (!running) return std::unexpected(std::move(running.error()));
    auto elsewhere = running->elsewhere();
    std::erase_if(elsewhere, [&](const std::string& at) { return places.where(at) == at; });
    meet_each_other(places, elsewhere);
    return Opened{std::move(*running), std::move(elsewhere)};
}

Summary summary_of(const Json& changes) {
    Summary out;
    for (const auto& place : changes.value("places", Json::array()))
        for (const auto& c : place.value("changes", Json::array()))
            if (!c.value("directory", false) && !of_a_repository(c.value("path", std::string{}))) ++out.files;
    for (const auto& place : changes.value("places", Json::array()))
        for (const auto& l : place.value("left", Json::array()))
            if (l.value("why", std::string{}) == "carried") out.kept.push_back(l.value("path", std::string{}));
    for (const auto& r : changes.value("repositories", Json::array())) out.commits = out.commits || r.value("moved", false);
    out.text = out.files == 0 ? "" : std::format("{} file{}", out.files, out.files == 1 ? "" : "s");
    if (out.commits) out.text += out.text.empty() ? "what is committed" : " and what is committed";
    return out;
}

}  // namespace luban
