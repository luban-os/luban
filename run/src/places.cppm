// luban.run.places: the directories a run works in, in the hands of whoever starts something there: its guard while
// the run goes on, and git when its changes are taken. They are given to a program at the names the run knows them
// by. Where a system shows a directory at no name but its own, they are where they are, and that is said.
export module luban.run.places;

import std;
export import luban.run.asking;
export import luban.run.home;
export import luban.run.record;
import luban.subos.core;

export namespace luban::run {

class Places {
public:
    // What a handle was given for: the name it has for the run, and where it lies when it has a name of its own.
    struct Held {
        std::string at;
        Handle      directory;
        std::string lies;
    };
    std::vector<Held> held;
    Problems          notes;

    std::vector<subos::Given> given() const;
    // For another program: the names, and a handle of each beside them.
    Answer given_away(Handles& out) const;
    // Where the run's program finds what the run calls `name`.
    std::string where(std::string_view name) const;
};

// Those of a run's environment. A branch is asked of the manager, and made when it is asked for first.
std::expected<Places, Problems> places_of(const Home& home, Outside& manager, const Record& record);
// The branches of a run that has ended, to be looked at; as they were when it began, where `began` says so.
std::expected<Places, Problems> places_to_read(const Home& home, Outside& manager, const Record& record, bool began);

// An environment with its places. `elsewhere`: the ones that are not found at their names.
struct Opened {
    subos::Running           running;
    std::vector<std::string> elsewhere;
};
std::expected<Opened, Problems> open_in(const subos::Environment& environment, const Places& places, Problems& notes);

// What a run changed, from what the manager says of it (`changes`).
struct Summary {
    std::uint64_t files { 0 };        // of the project, without what its repositories keep for themselves
    bool          commits { false };  // what they say of commits and branches
    std::string   text;               // for a person: `3 files and its commits`
};
Summary summary_of(const Json& changes);
// Whether a path is a repository's own.
bool of_a_repository(std::string_view path);

}  // namespace luban::run

module :private;

import luban.run.project;
import luban.subos.core.path;
import openkal.fs;
import openkal.types;

namespace luban::run {

namespace {

namespace fs = std::filesystem;

Handle opened(const std::string& path) {
    const auto name = kal::fs::locate(path.data(), path.size());
    kal_dir directory {};
    if (name.base.h == 0 || kal_fs_open_dir(name.base, path.data() + name.rest, path.size() - name.rest, &directory) != kal_ok) return {};
    return Handle(static_cast<std::intptr_t>(directory.h), kal::kind::dir);
}

kal_dir directory_of(const Handle& handle) { return kal_dir{static_cast<std::uintptr_t>(handle.value())}; }

// The rest of a place's source after `kind:`, where it is of that kind.
std::optional<std::string> source(const subos::Place& place, std::string_view kind) {
    if (!place.from.starts_with(kind)) return std::nullopt;
    return place.from.substr(kind.size());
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
        static_cast<void>(write_file(tree.lies + "/.git", std::format("gitdir: {}\n", own)));
        if (at == named->npos) replace_line(own + "/config", "worktree = ", tree.lies);
        else static_cast<void>(write_file(own + "/gitdir", tree.lies + "/.git\n"));
        return;
    }
}

std::expected<Places, Problems> placed(const Home& home, const subos::Environment& environment, const Answer& told, Handles& brought) {
    if (!told) return std::unexpected(told.error());
    Places out;
    for (std::size_t i = 0; i < told->size() && i < brought.size(); ++i) {
        const auto& one = (*told)[i];
        out.held.push_back({one.value("at", std::string{}), std::move(brought[i]), one.value("path", std::string{})});
        for (const auto& note : one.value("notes", Json::array()))
            out.notes.push_back({note.value("path", std::string{}), note.value("what", std::string{}), {}});
    }
    for (const auto& p : environment.places) {
        if (!source(p, "empty:")) continue;
        std::error_code ignored;
        fs::create_directories(home.empty(), ignored);
        fs::create_directories(home.versions(), ignored);
        out.held.push_back({p.at, opened(home.empty().string()), {}});
    }
    for (const auto& p : environment.places)
        if (const auto it = std::ranges::find(out.held, p.at, &Places::Held::at); it == out.held.end() || !it->directory.valid())
            return refused(p.at, "cannot be given to the run: its directory did not come");
    return out;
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
        names.push_back(h.at);
    }
    return names;
}

std::string Places::where(std::string_view name) const {
    const Held* deepest = nullptr;
    for (const auto& h : held)
        if (!h.lies.empty() && subos::below(name, h.at) && (!deepest || h.at.size() > deepest->at.size())) deepest = &h;
    if (!deepest) return std::string{name};
    const auto rest = *subos::below(name, deepest->at);
    return rest.empty() ? deepest->lies : std::format("{}/{}", deepest->lies, rest);
}

std::expected<Places, Problems> places_of(const Home& home, Outside& manager, const Record& record) {
    if (record.environment.places.empty()) return Places{};
    Handles brought;
    const auto told = manager.ask("files", {{"run", record.id}}, {}, &brought, kLong);
    return placed(home, record.environment, told, brought);
}

std::expected<Places, Problems> places_to_read(const Home& home, Outside& manager, const Record& record, bool began) {
    Handles brought;
    const auto told = manager.ask("open", {{"run", record.id}, {"began", began}}, {}, &brought, kLong);
    return placed(home, record.environment, told, brought);
}

std::expected<Opened, Problems> open_in(const subos::Environment& environment, const Places& places, Problems& notes) {
    auto plan = subos::plan(environment, subos::abilities());
    if (!plan) return std::unexpected(std::move(plan.error()));
    // What cannot be shown at its name is worked on where it lies.
    plan->elsewhere_accepted = true;
    std::ranges::copy(plan->notes, std::back_inserter(notes));
    auto running = subos::Running::open(std::move(*plan), places.given());
    if (!running) return std::unexpected(std::move(running.error()));
    auto elsewhere = running->elsewhere();
    std::erase_if(elsewhere, [&](const std::string& at) { return places.where(at) == at; });
    meet_each_other(places, elsewhere);
    return Opened{std::move(*running), std::move(elsewhere)};
}

bool of_a_repository(std::string_view path) {
    return path == ".git" || path.starts_with(".git/") || path.ends_with("/.git") || path.contains("/.git/");
}

Summary summary_of(const Json& changes) {
    Summary out;
    for (const auto& place : changes.value("places", Json::array()))
        for (const auto& c : place.value("changes", Json::array()))
            if (!c.value("directory", false) && !of_a_repository(c.value("path", std::string{}))) ++out.files;
    for (const auto& r : changes.value("repositories", Json::array())) out.commits = out.commits || r.value("moved", false);
    out.text = out.files == 0 ? "" : std::format("{} file{}", out.files, out.files == 1 ? "" : "s");
    if (out.commits) out.text += out.text.empty() ? "commits or branches" : " and what is committed";
    return out;
}

}  // namespace luban::run
