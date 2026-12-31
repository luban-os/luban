// luban.changes.branches: a run that has branches, as whoever asks for its changes finds it: its record, its repositories, what
// changed in it, and what of that git ignores. Looking (luban.changes.diff) and taking (luban.changes.take) begin here. Nothing in
// these modules speaks to a person: what is to be said is in what they answer.
export module luban.changes.branches;

import std;
export import luban.ipc.client;
export import luban.changes.git;
import luban.subos.core.path;

export namespace luban {

// What could not be done, and every reason.
struct Refused {
    std::string_view what;
    Problems         why;
};

struct Difference {    // of a file on the two sides
    std::optional<std::size_t> added, removed;    // lines; nothing: they were not counted
    std::optional<std::string> body;              // as `diff -u` has it; nothing: no text, or too large
};
struct Changed {
    std::string               path, what;    // `added`, `removed`, `changed`, `attributes`
    bool                      directory { false };
    std::string               link;          // where it leads, of what is a link now; else empty
    bool                      leads_out { false };    // ... which is out of the project
    std::optional<Difference> text;          // where it was asked for
    std::string               named() const { return link.empty() ? path : std::format("{} -> {}", path, link); }
};
std::vector<Changed> read_changes(const Json& json);

struct Subject {
    Record                             record;
    std::string                        at;      // the project, as the run finds it
    std::map<std::string, std::string> here;    // the places whoever asks finds at another path than their own
    std::string                        where(const std::string& name) const;
};
std::expected<Subject, Problems> subject(Outside& outside, RunId run);

// git where the run worked, as a command of its own (`luban __git`): it finds the run's directories and starts git there.
Theirs theirs_of(RunId run);

struct Repositories {
    std::vector<Repository> all;
    std::vector<Repository> moved;    // those whose commits or branches are others now, and those the run made
    std::string             top;

    // Without those the run made where git ignores what is there, unless that is asked for too: what a build fetched.
    static std::expected<Repositories, Problems> of_a_run(const Json& json, const Subject& of, const std::optional<Git>& git, const Theirs& theirs, bool also_ignored);
    // The innermost one a directory lies in, which may be one itself.
    const Repository* around_it(std::string_view name) const;
    // The innermost one a path of the project is in.
    const Repository* of(std::string_view path) const { return around_it(std::format("{}/{}", top, path)); }
    // A name from the repository's top, from the project's.
    std::string from_top(const Repository& r, std::string_view path) const;
};

// What git ignores of what changed, asked of the repository each path is in.
std::expected<std::vector<std::string>, Problems> ignored_of(const std::optional<Git>& git, const Repositories& repositories, const Theirs& theirs, const std::vector<Changed>& changes);
// Of files that changed, by path, what is left out because git ignores it: files, and directories that came with
// nothing else in them.
std::vector<std::string> left_out(const std::vector<std::string>& files, const std::set<std::string>& ignored, const std::vector<std::string>& new_directories);
// Of links that lead out of the project, that they do: a line for each.
std::vector<std::string> told_of_links(const std::vector<Changed>& changes, const std::vector<std::string>& without = {});
// Of what a look found and does not hold (`path`, `what`): a line for each, a path longer than a person reads by its beginning.
std::vector<std::string> told_of(const Json& notes, const std::vector<std::string>& without = {});
// Whether a path is one of these or below one.
bool among(std::string_view path, const std::vector<std::string>& names);
// The first few of many, and how many more there are.
std::string some_of(const std::vector<std::string>& all);

// A directory of this program's own beneath `above`, gone with it.
class Room {
public:
    explicit Room(const std::filesystem::path& above);
    ~Room();
    Room(const Room&)            = delete;
    Room& operator=(const Room&) = delete;
    const std::string& at() const { return at_; }

private:
    std::string at_;
};

}  // namespace luban

module :private;

import luban.provision.places;
import luban.home.programs;
import luban.environment.project;
import luban.run.record;

namespace luban {

namespace fs = std::filesystem;

std::vector<Changed> read_changes(const Json& json) {
    std::vector<Changed> out;
    for (const auto& c : json) out.push_back({c.value("path", std::string{}), c.value("what", std::string{}), c.value("directory", false), c.value("link", std::string{}), c.value("leads_out", false), {}});
    return out;
}

std::string Subject::where(const std::string& name) const {
    for (const auto& [place, path] : here)
        if (const auto rest = subos::below(name, place)) return rest->empty() ? path : std::format("{}/{}", path, *rest);
    return name;
}

std::expected<Subject, Problems> subject(Outside& outside, RunId run) {
    const auto shown = outside.ask("show", {{"run", run}});
    if (!shown) return std::unexpected(shown.error());
    auto record = read_record(*shown);
    if (!record) return refused(std::format("run {}", run), record.error());
    Subject out {.record = std::move(*record), .at = {}, .here = shown->value("here", std::map<std::string, std::string>{})};
    if (!out.record.branches.empty()) out.at = out.record.branches.front().at;
    return out;
}

Theirs theirs_of(RunId run) {
    return [run](When when, const std::string& directory, std::vector<std::string> words) {
        auto command = command_of(Part::luban, {"__git", std::to_string(run), when == When::began ? "began" : "now", directory});
        command.append_range(words);
        return command;
    };
}

namespace {

Problems not_known(const Repository& r, const std::string& why) { return {{r.at, std::format("what git ignores in it is not known: {}", why), {}}}; }

}  // namespace

std::expected<Repositories, Problems> Repositories::of_a_run(const Json& json, const Subject& of, const std::optional<Git>& git, const Theirs& theirs, bool also_ignored) {
    Repositories out;
    out.top = of.at;
    for (const auto& r : json) {
        const auto at = r.value("at", std::string{});
        out.all.push_back({at, r.value("git", std::string{}), of.where(at), r.value("new", false), r.value("on", std::string{})});
        if (const auto* around = git && out.all.back().anew && !also_ignored ? out.around_it(at) : nullptr) {
            const auto ignored = ignored_by(*git, *around, theirs, {std::string{*subos::below(at, around->at)}});
            if (!ignored) return std::unexpected(not_known(*around, ignored.error()));
            if (!ignored->empty()) {
                out.all.pop_back();
                continue;
            }
        }
        if (r.value("moved", false)) out.moved.push_back(out.all.back());
    }
    return out;
}

const Repository* Repositories::around_it(std::string_view name) const {
    const Repository* found = nullptr;
    for (const auto& r : all)
        if (r.at != name && subos::below(name, r.at) && (!found || r.at.size() > found->at.size())) found = &r;
    return found;
}

std::string Repositories::from_top(const Repository& r, std::string_view path) const {
    const auto within = *subos::below(r.at, top);
    return within.empty() ? std::string{path} : std::format("{}/{}", within, path);
}

std::expected<std::vector<std::string>, Problems> ignored_of(const std::optional<Git>& git, const Repositories& repositories, const Theirs& theirs, const std::vector<Changed>& changes) {
    if (!git || repositories.all.empty()) return std::vector<std::string>{};
    std::map<const Repository*, std::vector<std::string>> by_repository;
    std::vector<std::string> files, made;
    for (const auto& c : changes) {
        if (of_a_repository(c.path)) continue;
        if (c.directory) {
            if (c.what == "added") made.push_back(c.path);
            continue;
        }
        files.push_back(c.path);
        if (const auto* r = repositories.of(c.path))
            by_repository[r].push_back(std::string{*subos::below(std::format("{}/{}", repositories.top, c.path), r->at)});
    }
    std::set<std::string> ignored;
    for (const auto& [r, paths] : by_repository) {
        const auto some = ignored_by(*git, *r, theirs, paths);
        if (!some) return std::unexpected(not_known(*r, some.error()));
        for (const auto& path : *some) ignored.insert(repositories.from_top(*r, path));
    }
    return left_out(files, ignored, made);
}

std::vector<std::string> left_out(const std::vector<std::string>& files, const std::set<std::string>& ignored, const std::vector<std::string>& new_directories) {
    if (ignored.empty()) return {};
    // Of each directory above a file: whether it holds one that is taken, and one that is not.
    std::map<std::string_view, std::pair<bool, bool>> holds;
    for (const auto& f : files)
        for (auto slash = f.rfind('/'); slash != f.npos && slash != 0; slash = f.rfind('/', slash - 1)) {
            auto& [taken, out] = holds[std::string_view{f}.substr(0, slash)];
            (ignored.contains(f) ? out : taken) = true;
        }
    std::vector<std::string> out;
    for (const auto& d : new_directories)
        if (const auto it = holds.find(d); it != holds.end() && !it->second.first && !among(d, out)) out.push_back(d);
    for (const auto& f : ignored)
        if (!among(f, out)) out.push_back(f);
    std::ranges::sort(out);
    return out;
}

std::vector<std::string> told_of_links(const std::vector<Changed>& changes, const std::vector<std::string>& without) {
    return changes | std::views::filter([&](const Changed& c) { return c.leads_out && !among(c.path, without); })
         | std::views::transform([](const Changed& c) { return std::format("{}: is a link that leads out of the project, to {}", c.path, c.link); }) | std::ranges::to<std::vector>();
}

std::vector<std::string> told_of(const Json& notes, const std::vector<std::string>& without) {
    constexpr std::size_t    kRead = 160;
    std::vector<std::string> out;
    for (const auto& n : notes)
        if (const auto path = n.value("path", std::string{}); !among(path, without)) {
            const auto cut = path.size() > kRead ? path.rfind('/', kRead) : path.npos;
            out.push_back(std::format("{}{} {}", path.substr(0, cut), cut == path.npos ? "" : "/...", n.value("what", std::string{})));
        }
    return out;
}

bool among(std::string_view path, const std::vector<std::string>& names) {
    return std::ranges::any_of(names, [&](const auto& n) { return subos::below(path, n).has_value(); });
}

std::string some_of(const std::vector<std::string>& all) {
    constexpr std::size_t kSome = 5;
    auto out = all | std::views::take(kSome) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>();
    if (all.size() > kSome) out += std::format(" and {} more", all.size() - kSome);
    return out;
}

Room::Room(const fs::path& above) : at_(plain((above / std::format("{:x}{:x}", std::random_device{}(), std::random_device{}())).string())) {
    std::error_code ignored;
    fs::create_directories(at_, ignored);
}

Room::~Room() {
    std::error_code ignored;
    fs::remove_all(at_, ignored);
    fs::remove(fs::path(at_).parent_path(), ignored);    // the last one out
}

}  // namespace luban
