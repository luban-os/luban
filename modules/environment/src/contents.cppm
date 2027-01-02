// luban.environment.contents: what a run finds in an environment that gives nothing but what it names: the project, what
// the definition names, what the program needs, the directories programs of this system cannot do without and the
// person's tools, both only read, or in their place a system of the person's, directories of the run's own, and the way to
// luban. A function of its arguments: which directories there are is asked of whoever calls.
export module luban.environment.contents;

import std;
export import luban.environment.definition;
export import luban.environment.packages;
export import luban.environment.systems;

export namespace luban {

// Sources of places, in luban's words: a branch of a directory; the host's directory; the same with what is written
// kept apart; a directory of the run's own; one with nothing in it; what is luban's.
inline constexpr std::string_view kBranched = "xfs:", kHost = "host:", kOwn = "own:", kEmpty = "empty:", kLubans = "luban:";
// Among them an agent's, by its name, which goes from run to run.
inline constexpr std::string_view kAgents = "agents/";
// Of the run's own directories, the one that is made of its tools (`make_root`).
inline constexpr std::string_view kOfTools = "own:tools";
// Whether a place gives nothing that was there before the run.
bool made_for_the_run(const subos::Place& place);

// The rest of a place's source after its kind, where it is of that kind.
std::optional<std::string> source(const subos::Place& place, std::string_view kind);

struct Around {
    std::string              home;       // the person's directory; empty where none is known
    std::string              xlings {};  // where they have xlings; empty: at its usual place there
    std::string              typed;      // the run's program as it was asked for, and the file that is outside; may be empty
    std::string              program;
    std::vector<std::string> finds;      // the directories programs are found in by their names
    std::vector<std::string> through;    // the files that start it, where the system does not
    std::vector<std::string> luban;      // the files this program is started from
    std::vector<std::string> persons {}; // of the system's directories, those that are given only where they are named
    std::string              cache;      // what the loader of images keeps of them, to start them sooner; may be empty
    std::string              door;       // the directory of the run's name
    std::string              own_home { "home" };    // which of luban's directories its own home is
    std::function<bool(const std::string&)>        there;    // whether a directory is
    std::function<std::vector<std::string>(const std::string&)> in;    // the names of the directories in one
    std::function<std::string(const std::string&)> real;     // the file a name leads to, through every link
    // Whether whoever asks has these places, what stands over parts of them among them, and reaches this host. What nobody
    // stated is given as far as they do.
    std::function<bool(const std::vector<subos::Place>&)> given;
    std::function<bool(const std::string&)>        reached;
    std::function<std::expected<Package, subos::Problem>(const std::string&)> package;
    std::function<std::optional<subos::Problem>(const std::string&)> no_device {};    // why a device cannot be given
    std::string              tools;      // the directory of the run's own that its tools are in, as the host has it
    std::string              ending {};  // of the names its tools are there by, beyond those of the programs (`ending_of`)
    const System*            system { nullptr };    // the one the environment is laid over
    bool                     of_a_linux { true };   // or the kernel is a Linux of its own and this system none: its directories are of no use there
    bool                     unix_names { true };   // a program can be given `/usr/bin`: on Windows no name begins so
};

struct Outfit {
    std::string program;    // the file that is the run's program
    std::string tools;      // where its tools are started by their names; empty where the environment names none
    bool        systems { false };    // the program is the system's: nothing of the host's starts it
};

// A name with `~` as the home directory.
std::string at_home(std::string_view name, std::string_view home);

// Adds to `environment`, which has the places of the project, all the definition says; and to one that gives
// nothing else, what the program needs and what is around it. What cannot be given is said. A program that is asked
// for by its name alone is the one of the environment's tools, where they have it.
Outfit complete(subos::Environment& environment, const Definition& definition, const Wants& needs, const Around& around, Problems& wrong);

// The name a program of the environment finds a file or directory of the host's by, as far as one of its places is from there.
std::string name_in(const subos::Environment& environment, const std::string& path);
// Where the environment has the way to luban outside; empty where it has none of its own.
std::string door_of(const subos::Environment& environment);
// Luban's own of a run: the way to it, and where programs of the run leave word of how they ended (luban.run.reports), beside that.
std::vector<subos::Place> lubans_own(const std::string& door);
std::string reports_of(const subos::Environment& environment);    // empty where it has no such place

}  // namespace luban

module :private;

import luban.environment.catalog;
import luban.home.devices;
import luban.subos.core.path;

namespace luban {

bool made_for_the_run(const subos::Place& p) { return p.from.starts_with(kOwn) || p.from.starts_with(kEmpty) || p.from.starts_with(kLubans); }

std::optional<std::string> source(const subos::Place& place, std::string_view kind) {
    if (!place.from.starts_with(kind)) return std::nullopt;
    return place.from.substr(kind.size());
}

std::string at_home(std::string_view name, std::string_view home) {
    if (name == "~") return std::string{home};
    if (name.starts_with("~/")) return std::format("{}{}", home, name.substr(1));
    return std::string{name};
}

namespace {

using subos::Place;

std::string directory_of(const std::string& file) {
    const auto slash = file.rfind('/');
    return slash == file.npos ? std::string{} : file.substr(0, std::max(slash, subos::root_of(file)));
}

class Completing {
public:
    Completing(subos::Environment& e, const Around& around, Problems& wrong) : e_(e), around_(around), wrong_(wrong) {}

    // A place as a person or luban's data writes it.
    void place(Place p, std::string_view of) {
        if (p.at == kProject) return part_of_the_project(p);
        const auto as_written = p.at;
        p.at = at_home(p.at, around_.home);
        const auto colon = p.from.find(':');
        if (p.from.empty()) p.from = std::string{kHost} + p.at;
        else if (colon != p.from.npos) p.from = p.from.substr(0, colon + 1) + at_home(p.from.substr(colon + 1), around_.home);
        if (p.at.starts_with('~') || p.from.contains(":~")) return say(as_written, of, "is beneath the person's home, and none is known");
        if (subos::is_root(p.at)) return say(as_written, of, "is a root of its own, which is a system's", "base = \"<the name of one>\": luban ls");
        // A branch is the project's, and is made of the directory at its own name: none is had by stating one.
        const auto kinds = {kHost, kOwn, kApart};
        if (std::ranges::none_of(kinds, [&](auto kind) { return p.from.starts_with(kind); }))
            return say(as_written, of, std::format("is from `{}`, which is no source here", p.from), "host:<directory>, own:<name>");
        if (!p.hidden.empty())
            return say(as_written, of, std::format("hides `{}`, and is no branch: what is in a directory cannot be kept from a program", p.hidden.front()),
                       std::format("cover a directory in it: {{ at = \"{}/{}\", from = \"own:nothing\" }}", as_written, p.hidden.front()));
        // An agent's home is had by being that agent, and by no other name.
        if (const auto own = source(p, kOwn); own && (!subos::plain_path(*own) || own->starts_with(kAgents)))
            return say(as_written, of, std::format("is from `{}`, which names no directory of the run's own", p.from), "own:<name>");
        const auto directory = source(p, kHost).or_else([&] { return source(p, kApart); });
        // What a program keeps for itself is made where it was not there yet.
        if (directory && !around_.there(*directory) && !(p.write && of == kOfTheProgram)) {
            if (of != kOfTheProgram) say(as_written, of, std::format("has no directory to give: {}", *directory));
            return;
        }
        if (of == kOfTheProgram && !around_.given({p})) return;
        add(std::move(p));
    }

    // Where nothing else says what is at a name.
    void known_places(const std::vector<std::string>& names, std::string_view kind, bool write) {
        for (const auto& name : names) {
            const auto at = at_its_place(name);
            if (at.starts_with('~') || at.empty() || !around_.there(at) || std::ranges::contains(e_.places, at, &Place::at)) continue;
            auto all = as_meant({.at = at, .from = std::string{kind} + at, .write = write});
            if (!around_.given(all)) continue;
            for (auto& p : all) add(std::move(p));
        }
    }
    // The same of what was given by somebody's word: what it holds beside what is meant is covered there as well.
    void only_as_meant() {
        for (const auto& p : std::vector{e_.places})
            for (auto& one : as_meant(p)) add(std::move(one));
    }
    void own_places(const std::vector<std::string>& names) {
        for (const auto& name : names) {
            const auto at = at_home(name, around_.home);
            if (at.starts_with('~') || at.empty()) continue;
            const auto word = name == "~" ? around_.own_home : at.substr(1) | std::views::transform([](char c) { return c == '/' ? '-' : c; }) | std::ranges::to<std::string>();
            add({.at = at, .from = std::string{kOwn} + word, .write = true});
        }
    }

    // In a system the host's directories have no name: what luban brings has one of its own there.
    void file_in_a_system(const std::string& name) {
        for (const auto& path : std::set<std::string>{name, around_.real(name)}) {
            const auto directory = directory_of(path);
            if (directory.empty() || name_in(e_, path) != path) continue;
            add({.at = std::string{kLubansFiles} + directory, .from = std::string{kHost} + directory});
        }
    }

    // A file the run starts from is found by its name, and by what the name leads to. A program of a person's own directory
    // needs more of it than the part it lies in: the whole is named, or it is not started.
    void file(const std::string& name, std::string_view what, bool of_a_person = true) {
        std::set<std::string> paths {name, around_.real(name)};
        for (const auto& path : paths) {
            if (path.empty() || std::ranges::any_of(e_.places, [&](const Place& p) { return gives(p, path); })) continue;
            const auto directory = directory_of(path);
            if (const auto it = std::ranges::find_if(around_.persons, [&](const auto& d) { return subos::below(path, d).has_value(); }); of_a_person && it != around_.persons.end()) {
                const auto rest = *subos::below(path, *it);
                wrong_.push_back({path, std::format("is {}, and {} is given here only where it is named", what, *it),
                                  std::format("a package of xlings, or in the environment: files = [{{ at = \"{}/{}\" }}]", *it, rest.substr(0, rest.find('/')))});
                return;
            }
            Place p {.at = directory, .from = std::string{kHost} + directory};
            if (too_wide(directory) || !around_.given({p})) {
                wrong_.push_back({path, std::format("is {}, and its directory is not one to give: {}", what, directory), "state one that holds it, in the environment's `files`"});
                continue;
            }
            add(std::move(p));
        }
    }

    // `stated`: by a person, to be refused where whoever asks does not reach it.
    void hosts(const Wants& w, bool stated) {
        if (w.every_host) e_.network = subos::Network::all;
        for (const auto& h : w.hosts) {
            const auto group = known().hosts.find(h);
            const auto more  = group == known().hosts.end() ? std::vector{h} : group->second;
            for (const auto& one : more)
                if (!std::ranges::contains(e_.hosts, one) && (stated || around_.reached(one))) e_.hosts.push_back(one);
        }
        // By a proxy every host is named: there is no other way out than the one that answers for each.
        if (!w.proxy.empty() && (e_.network == subos::Network::all || e_.hosts.empty())) e_.network = subos::Network::named, e_.hosts = {"*"};
        if (e_.network == subos::Network::all) e_.hosts.clear();
        else if (!e_.hosts.empty()) e_.network = subos::Network::named;
    }

    void add(Place p) {
        if (!std::ranges::contains(e_.places, p.at, &Place::at)) e_.places.push_back(std::move(p));
    }

    static constexpr std::string_view kOfTheProgram = "the program", kOfTheDefinition = "the environment";

private:
    // A name as luban's data has it: `~/.xlings` is wherever the person has xlings.
    std::string at_its_place(std::string_view name) const {
        const auto of_xlings = subos::below(name, "~/.xlings");
        if (!of_xlings || around_.xlings.empty() || too_wide(around_.xlings)) return at_home(name, around_.home);
        return of_xlings->empty() ? around_.xlings : std::format("{}/{}", around_.xlings, *of_xlings);
    }
    // Whether it holds the person's home, or all there is: none that is given for what lies in it.
    bool too_wide(const std::string& directory) const { return subos::is_root(directory) || subos::below(around_.home, directory); }

    // A directory of the host's with what stands over the parts of it that are not meant to be shown (luban.secrets.rules). Of the
    // directories a `*` stands for those alone are there that hold a program the run starts or finds, and that whoever asks
    // has: one cover for all the others. Where it is these directories itself that were named, they are all there.
    std::vector<Place> as_meant(const Place& p) const {
        std::vector<Place> out {p};
        if (p.from != std::string{kHost} + p.at) return out;
        for (const auto& [name, shown] : known().only) {
            const auto star = name.ends_with("/*");
            const auto top  = at_its_place(star ? std::string_view{name}.substr(0, name.size() - 2) : std::string_view{name});
            if (top.starts_with('~') || !subos::below(top, p.at) || !around_.there(top)) continue;
            if (top != p.at && std::ranges::contains(e_.places, top, &Place::at)) continue;    // that one is not this directory's part
            if (!star) out.append_range(covers(top, shown));
            else if (top == p.at)
                for (const auto& one : around_.in(top)) out.append_range(covers(top + "/" + one, shown));
            else {
                out.push_back({.at = top, .from = std::string{kEmpty} + top});
                for (const auto& one : in_use(top)) {
                    auto part = covers(one, shown);
                    part.insert(part.begin(), {.at = one, .from = std::string{kHost} + one});
                    if (around_.given(part)) out.append_range(std::move(part));
                }
            }
        }
        return out;
    }
    std::vector<Place> covers(const std::string& directory, const std::vector<std::string>& shown) const {
        std::vector<Place> out;
        for (const auto& one : around_.in(directory))
            if (const auto at = directory + "/" + one; !std::ranges::contains(shown, one)) out.push_back({.at = at, .from = std::string{kEmpty} + at});
        return out;
    }
    std::set<std::string> in_use(const std::string& top) const {
        std::set<std::string> out;
        const auto holds = [&](const std::string& path) {
            const auto rest = subos::below(path, top);
            if (!rest || rest->empty()) return;
            if (auto one = std::format("{}/{}", top, rest->substr(0, rest->find('/'))); around_.there(one)) out.insert(std::move(one));
        };
        for (const auto& p : e_.places) holds(p.at);    // what was named there already
        for (const auto* files : {&around_.finds, &around_.through, &around_.luban})
            for (const auto& f : *files) holds(f), holds(around_.real(f));
        holds(around_.program), holds(around_.real(around_.program));
        return out;
    }
public:
    // Whether the program finds the file at `path` in this place, where it does not lie in one further in.
    bool gives(const Place& p, const std::string& path) const {
        if (!subos::below(path, p.at) || p.from.starts_with(kOwn)) return false;
        return std::ranges::none_of(e_.places, [&](const Place& q) { return q.at.size() > p.at.size() && subos::below(path, q.at) && made_for_the_run(q); });
    }

private:
    void part_of_the_project(const Place& p) {
        bool any = false;
        for (auto& to : e_.places) {
            if (!to.from.starts_with(kBranched) && !to.write) continue;
            any = true;
            if (!p.hidden.empty() && !to.from.starts_with(kBranched))
                say(kProject, kOfTheDefinition, std::format("hides `{}`, and the run works on the files themselves: what is in a directory cannot be kept from a program", p.hidden.front()),
                    "changes = \"branch\" in [keeps]");
            to.hidden.append_range(p.hidden);
            to.read_only.append_range(p.read_only);
            break;    // the first is the project's top
        }
        if (!any) say(kProject, kOfTheDefinition, "is stated, and the run has none");
    }
    void say(std::string_view where, std::string_view of, std::string what, std::string help = {}) {
        wrong_.push_back({std::format("files[{}] of {}", where, of), std::move(what), std::move(help)});
    }

    subos::Environment& e_;
    const Around&       around_;
    Problems&           wrong_;
};

// An environment that is a system of the person's: that one's directories, and of the host's what is named and what luban
// itself starts from.
Outfit in_a_system(Completing& now, subos::Environment& e, const Definition& definition, const Wants& needs, const Around& around, Problems& wrong) {
    const auto& system = *around.system;
    const auto  help   = std::format("luban run {} -- xlings install <package>", system.name());
    if (!e.tools.empty()) wrong.push_back({"tools", std::format("are the system's own where the base is one: {} has those that were installed in it", system.name()), help});
    if (!definition.wants.copies.empty()) wrong.push_back({"copies", std::format("are for a home of the run's own, and {} has one", system.name()), {}});
    if (e.network != subos::Network::all) now.hosts(needs, false);
    if (!around.given(system.places())) {
        wrong.push_back({"base", std::format("is the system {}, which is not in the environment outside", system.name()), {}});
        return {};
    }
    for (auto& p : system.places()) now.add(std::move(p));
    // A machine has some of its own already, and luban in it.
    const bool machine = e.kernel != subos::Kernel::outer;
    now.own_places(kOwnInSystem | std::views::filter([&](auto at) { return !machine || !std::ranges::contains(kOwnInMachine, at); }) | std::ranges::to<std::vector<std::string>>());
    if (!machine)
        for (auto& one : lubans_own(std::string{kLubansDoor})) now.add(std::move(one));
    if (!around.cache.empty() && around.there(around.cache)) now.add({.at = std::string{kLoadersFiles}, .from = std::string{kHost} + around.cache});

    // A program that is named by its place is one of the project, or of another directory that was named, before it is the
    // system's; one by its name alone is the system's.
    const auto is_named = around.typed.contains('/') && std::ranges::any_of(e.places, [&](const Place& p) { return !p.from.starts_with(kOfSystem) && now.gives(p, around.program); });
    Outfit out {.program = is_named ? around.program : around.typed.empty() ? system.shell() : system.program(around.typed).value_or(""), .tools = {}, .systems = !is_named};
    if (out.program.empty()) wrong.push_back({around.typed, std::format("is not in the system {}", system.name()), help});
    for (const auto& f : around.luban) now.file_in_a_system(f);
    if (is_named)
        for (const auto& f : around.through) now.file_in_a_system(f);
    return out;
}

}  // namespace

std::string name_in(const subos::Environment& environment, const std::string& path) {
    const Place* innermost = nullptr;
    std::string  beneath;
    for (const auto& p : environment.places)
        for (const auto kind : {kHost, kApart})
            if (const auto from = source(p, kind))
                if (const auto rest = subos::below(path, *from); rest && (!innermost || rest->size() < beneath.size())) innermost = &p, beneath = *rest;
    if (!innermost) return path;
    return beneath.empty() ? innermost->at : std::format("{}/{}", innermost->at, beneath);
}

namespace {

std::string at_of(const subos::Environment& environment, std::string_view what) {
    const auto it = std::ranges::find_if(environment.places, [&](const Place& p) { return source(p, kLubans) == what; });
    return it == environment.places.end() ? std::string{} : it->at;
}

}  // namespace

std::string door_of(const subos::Environment& environment) { return at_of(environment, "door"); }
std::string reports_of(const subos::Environment& environment) { return at_of(environment, "reports"); }

std::vector<Place> lubans_own(const std::string& door) {
    return {{.at = door, .from = std::string{kLubans} + "door"},
            {.at = door.substr(0, door.find_last_of("/\\") + 1) + "reports", .from = std::string{kLubans} + "reports", .write = true}};
}

Outfit complete(subos::Environment& environment, const Definition& definition, const Wants& needs, const Around& around, Problems& wrong) {
    const auto of_one_computer = [&] {
        if (const auto of = of_several(environment.devices)) wrong.push_back({"devices", std::format("are to be of several computers, and {} gives all of its own from one", *of), "the same node behind each of them: devices = [\"display@study\", \"input@study\"]"});
    };
    Completing now {environment, around, wrong};
    const bool only_named = environment.finds == subos::Finds::given;
    for (const auto& p : definition.wants.places) now.place(p, Completing::kOfTheDefinition);
    environment.tools.append_range(definition.wants.tools);
    const auto devices = [&](const std::vector<std::string>& named) {
        for (const auto& one : named)
            if (!std::ranges::contains(environment.devices, one)) environment.devices.push_back(one);
    };
    devices(definition.wants.devices);
    now.hosts(definition.wants, true);
    if (around.system) {
        for (const auto& one : environment.devices)
            if (auto why = around.no_device ? around.no_device(one) : std::nullopt) wrong.push_back(std::move(*why));
        of_one_computer();
        return in_a_system(now, environment, definition, needs, around, wrong);
    }
    if (only_named)
        for (const auto& t : needs.tools)
            if (!std::ranges::contains(environment.tools, t)) environment.tools.push_back(t);

    Outfit out {.program = around.program, .tools = {}};
    // They are started by their names in a directory the run has for it. Without the system's directories that is where
    // those are, and all a root has for its programs with it: they look for headers, libraries and each other there.
    const bool stand_in = only_named && definition.base == kBaseNone && around.unix_names;
    if (!environment.tools.empty()) out.tools = stand_in ? "/usr/bin" : around.tools + "/bin";
    bool one_of_them = false;
    for (const auto& t : environment.tools) {
        const auto found = around.package(t);
        if (!found) {
            wrong.push_back(found.error());
            continue;
        }
        if (!std::exchange(one_of_them, one_of_them || std::ranges::contains(found->programs, around.typed, &Program::name)) && one_of_them)
            out.program = std::format("{}/{}{}", out.tools, around.typed, around.ending);
        if (only_named)
            for (const auto& d : found->directories) now.add({.at = d, .from = std::string{kHost} + d});
    }
    if (out.program.empty()) wrong.push_back({around.typed, "is not on the path", {}});
    if (!only_named || out.program.empty()) return out;    // it has the rest as the host has it

    for (const auto& p : needs.places) now.place(p, Completing::kOfTheProgram);
    if (environment.network != subos::Network::all) now.hosts(needs, false);
    devices(needs.devices);
    for (const auto& one : environment.devices)
        if (auto why = around.no_device ? around.no_device(one) : std::nullopt) wrong.push_back(std::move(*why));
    of_one_computer();
    if (definition.base == kBaseHost) {
        if (around.of_a_linux)
            now.known_places(known().system | std::views::filter([&](const auto& at) { return !std::ranges::contains(around.persons, at); }) | std::ranges::to<std::vector<std::string>>(), kHost, false);
        now.known_places(known().tools, kHost, false);
        now.known_places(known().apart, kApart, true);
        now.only_as_meant();
    } else if (stand_in && !out.tools.empty()) {
        for (const auto& [at, part] : {std::pair{"/usr", ""}, {"/bin", "/bin"}, {"/sbin", "/sbin"}, {"/lib", "/lib"}, {"/lib64", "/lib64"}})
            now.add({.at = at, .from = std::string{kOfTools} + part});
    }
    if (!stand_in && !out.tools.empty()) now.add({.at = around.tools, .from = std::string{kOfTools}});
    now.own_places(known().own);
    const bool of_that_linux = !around.of_a_linux && (!out.program.contains('/') || std::ranges::any_of(known().system, [&](const auto& at) { return subos::below(out.program, at).has_value(); }));
    if (!one_of_them && !of_that_linux) now.file(out.program, "the program of the run");
    for (const auto& f : around.through) now.file(f, "what starts the program of the run");
    for (const auto& f : around.luban) now.file(f, "a file of luban's", false);
    if (!around.cache.empty()) now.known_places({around.cache}, kHost, false);
    if (environment.kernel != subos::Kernel::outer) now.add({.at = around.door, .from = std::string{kLubans} + "door"});    // a machine has its own way to the rest
    else
        for (auto& one : lubans_own(around.door)) now.add(std::move(one));
    return out;
}

}  // namespace luban
