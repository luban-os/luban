// luban.run.take: what a run changed on its branch, looked at, taken or dropped by whoever asked for the run. A
// person takes it into their directory, and a program in a run into the branch that run works on: to it that is
// its directory, and the same words do it.
//
// What is committed git brings (luban.run.git); the rest is merged by file with what the run began with. Everything
// that both sides changed and that does not join is said before anything is written.
export module luban.run.take;

import std;
export import luban.run.asking;

export namespace luban::run {

struct Taking {
    bool yes { false };        // without asking
    bool json { false };
    bool files { false };      // the files alone, without the commits
    bool ignored { false };    // also files git ignores
    bool mine { false };       // where both changed the same: as it is here
    bool theirs { false };     // ... as the run has it
    bool marks { false };      // also commits that hold marks in place of secrets
};

// The statuses of the commands.
int diff(Outside& outside, RunId run, bool names, bool json);
int take(Outside& outside, RunId run, const Taking& how);
int drop(Outside& outside, RunId run, bool yes, bool json);

// `<run> <began|now> <directory> <git's words>`: git, started where a run worked, with this program's streams.
int git_of_a_run(const std::vector<std::string>& words);

// Of files that changed, by path, what is left out because git ignores it: files, and directories that came with
// nothing else in them.
std::vector<std::string> left_out(const std::vector<std::string>& files, const std::set<std::string>& ignored, const std::vector<std::string>& new_directories);

}  // namespace luban::run

module :private;

import luban.run.git;
import luban.run.programs;
import luban.run.home;
import luban.run.lent;
import luban.run.places;
import luban.run.project;
import luban.run.record;
import luban.run.telling;
import luban.run.variables;
import luban.subos.core;
import luban.subos.core.path;
import luban.xbus.node;
import openkal.types;
import mcpplibs.os.dirs;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;
import mcpplibs.os.terminal;

namespace luban::run {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

struct Changed {
    std::string path, what;
    bool        directory { false };
};

std::vector<Changed> read_changes(const Json& json) {
    std::vector<Changed> out;
    for (const auto& c : json) out.push_back({c.value("path", std::string{}), c.value("what", std::string{}), c.value("directory", false)});
    return out;
}

// One that has branches, and what is known of it.
struct Subject {
    Record                             record;
    std::string                        at;      // the project, as the run finds it
    std::map<std::string, std::string> here;    // the places whoever asks finds at another path than their own
    std::string where(const std::string& name) const {
        for (const auto& [place, path] : here)
            if (const auto rest = subos::below(name, place)) return rest->empty() ? path : std::format("{}/{}", path, *rest);
        return name;
    }
};

std::expected<Subject, Problems> subject(Outside& outside, RunId run) {
    const auto shown = outside.ask("show", {{"run", run}});
    if (!shown) return std::unexpected(shown.error());
    auto record = read_record(*shown);
    if (!record) return refused(std::format("run {}", run), record.error());
    Subject out {.record = std::move(*record), .at = {}, .here = shown->value("here", std::map<std::string, std::string>{})};
    if (!out.record.branches.empty()) out.at = out.record.branches.front().at;
    return out;
}

// git where the run worked, as a command of its own: this program finds the run's directories and starts it there.
Theirs theirs_of(RunId run) {
    return [run](When when, const std::string& directory, std::vector<std::string> words) {
        auto command = command_of(Part::luban, {"__git", std::to_string(run), when == When::began ? "began" : "now", directory});
        command.append_range(words);
        return command;
    };
}

struct Repositories {
    std::vector<Repository> all;
    std::vector<Repository> moved;    // those whose commits or branches are others now, and those the run made
    std::string             top;

    // Without those the run made where git ignores what is there, unless that is asked for too: what a build fetched.
    Repositories(const Json& json, const Subject& of, const std::optional<Git>& git, const Theirs& theirs, bool also_ignored) : top(of.at) {
        for (const auto& r : json) {
            const auto at = r.value("at", std::string{});
            all.push_back({at, r.value("git", std::string{}), of.where(at), r.value("new", false)});
            const auto* around = git && all.back().anew && !also_ignored ? around_it(at) : nullptr;
            if (around && !ignored_by(*git, *around, theirs, {std::string{*subos::below(at, around->at)}}).empty()) all.pop_back();
            else if (r.value("moved", false)) moved.push_back(all.back());
        }
    }
    // The innermost one a directory lies in, which may be one itself.
    const Repository* around_it(std::string_view name) const {
        const Repository* found = nullptr;
        for (const auto& r : all)
            if (r.at != name && subos::below(name, r.at) && (!found || r.at.size() > found->at.size())) found = &r;
        return found;
    }
    // The innermost one a path of the project is in.
    const Repository* of(std::string_view path) const { return around_it(std::format("{}/{}", top, path)); }
    // A name from the repository's top, from the project's.
    std::string from_top(const Repository& r, std::string_view path) const {
        const auto within = *subos::below(r.at, top);
        return within.empty() ? std::string{path} : std::format("{}/{}", within, path);
    }
};

// What git ignores of what changed, asked of the repository each path is in.
std::vector<std::string> ignored_of(const std::optional<Git>& git, const Repositories& repositories, const Theirs& theirs, const std::vector<Changed>& changes) {
    if (!git || repositories.all.empty()) return {};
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
    for (const auto& [r, paths] : by_repository)
        for (const auto& path : ignored_by(*git, *r, theirs, paths)) ignored.insert(repositories.from_top(*r, path));
    return left_out(files, ignored, made);
}

bool among(std::string_view path, const std::vector<std::string>& names) {
    return std::ranges::any_of(names, [&](const auto& n) { return subos::below(path, n).has_value(); });
}

// ── what a person reads ──────────────────────────────────────────────

struct Paint {
    bool on;
    std::string operator()(std::string_view code, std::string_view text) const { return on ? std::format("\x1b[{}m{}\x1b[0m", code, text) : std::string{text}; }
};
Paint paint() {
    const auto no = os::env::get("NO_COLOR");
    return {os::terminal::interactive(os::terminal::stream::out) && !(no && !no->empty())};
}

char mark_of(std::string_view what) { return what == "added" ? 'A' : what == "removed" ? 'D' : what == "attributes" ? 'T' : 'M'; }

// As it is where a program reads it.
void print_text(std::string_view text, const Paint& paint) {
    const bool read_here = os::terminal::interactive(os::terminal::stream::out);
    for (const auto part : text | std::views::split('\n')) {
        const auto line = read_here ? legible(std::string_view{part}) : std::string{std::string_view{part}};
        if (line.empty() && part.end() == text.end()) break;
        const char first = line.empty() ? ' ' : line.front();
        std::println("{}", first == '+' ? paint("32", line) : first == '-' ? paint("31", line) : first == '@' ? paint("36", line) : line);
    }
}

// A person is asked; where there is none, somebody has to have said it before.
std::expected<bool, Problems> agreed(std::string_view question) {
    if (const auto said = agreed_here(question)) return *said;
    return refused("this", "is for a person to agree to, and there is none at this terminal", "--yes");
}

// What a run keeps from whoever takes, and why, in a line for each.
std::vector<std::string> lines_of_left(const Json& left) {
    std::vector<std::string> out;
    for (const auto& l : left) {
        const auto why = l.value("why", std::string{});
        out.push_back(std::format("not taken: {}: {}", l.value("path", std::string{}),
                                  why == "carried" ? "it holds what is a person's, and stays as it is here"
                                  : why == "read-only" ? "it was only to be read"
                                  : why == "hidden" ? "a file of that name was kept from the run"
                                                    : "this system cannot hold it beside another name"));
    }
    return out;
}

// The first few of many, and how many more there are.
std::string some_of(const std::vector<std::string>& all) {
    constexpr std::size_t kSome = 5;
    auto out = all | std::views::take(kSome) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>();
    if (all.size() > kSome) out += std::format(" and {} more", all.size() - kSome);
    return out;
}

}  // namespace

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

// ── luban diff ───────────────────────────────────────────────────────

int diff(Outside& outside, RunId run, bool names, bool json) {
    const auto of = subject(outside, run);
    if (!of) return refuse("what the run changed is not known", of.error(), json);
    const auto told = outside.ask("changes", {{"run", run}}, {}, nullptr, kLong);
    if (!told) return refuse("what the run changed is not known", told.error(), json);
    const auto git = Git::found();
    const auto& place = told->at("places").at(0);
    const auto theirs = theirs_of(run);
    const Repositories repositories {told->value("repositories", Json::array()), *of, git, theirs, false};
    const auto changes = read_changes(place.value("changes", Json::array()));
    const auto ignored = ignored_of(git, repositories, theirs, changes);

    std::vector<Changed> shown;
    std::size_t hidden = 0;
    for (const auto& c : changes) {
        if (of_a_repository(c.path)) continue;
        if (!among(c.path, ignored)) shown.push_back(c);
        else if (!c.directory) ++hidden;
    }
    // A directory is told where nothing in it is.
    std::erase_if(shown, [&](const Changed& c) {
        return c.directory && std::ranges::any_of(shown, [&](const Changed& o) { return !o.directory && subos::below(o.path, c.path); });
    });

    std::map<std::string, Json> texts;
    std::vector<std::string> todo;
    const auto ask = [&]() -> std::expected<void, Problems> {
        if (todo.empty()) return {};
        const auto said = outside.ask("texts", {{"run", run}, {"paths", std::exchange(todo, {})}}, {}, nullptr, kLong);
        if (!said) return std::unexpected(said.error());
        for (const auto& t : *said) texts.emplace(t.value("path", std::string{}), t);
        return {};
    };
    for (const auto& c : shown) {
        if (c.directory) continue;
        todo.push_back(c.path);
        if (todo.size() == 64)
            if (const auto done = ask(); !done) return refuse("how the files differ is not known", done.error(), json);
    }
    if (const auto done = ask(); !done) return refuse("how the files differ is not known", done.error(), json);

    std::vector<std::pair<std::string, std::vector<std::string>>> commits;
    std::vector<std::string> unknown;
    for (const auto& r : repositories.moved) {
        const auto said = git ? commits_of(r, theirs, *git) : std::expected<std::vector<std::string>, std::string>{std::unexpected("git is not on the path")};
        if (said) commits.emplace_back(r.at, *said);
        else unknown.push_back(std::format("the commits in {} are not known: {}", r.at, said.error()));
    }

    if (json) {
        Json out {{"run", run}, {"at", of->at}, {"files", Json::array()}, {"commits", Json::array()}, {"ignored", hidden}, {"left", place.value("left", Json::array())}};
        for (const auto& c : shown) {
            Json one {{"path", c.path}, {"what", c.what}};
            if (c.directory) one["directory"] = true;
            if (const auto it = texts.find(c.path); it != texts.end() && it->second.contains("added"))
                one.update({{"added", it->second["added"]}, {"removed", it->second["removed"]}});
            if (!names && texts.contains(c.path) && texts[c.path].contains("text")) one["text"] = texts[c.path]["text"];
            out["files"].push_back(std::move(one));
        }
        for (const auto& [at, lines] : commits)
            for (const auto& l : lines) out["commits"].push_back({{"at", at}, {"commit", l}});
        std::println("{}", out.dump(-1, ' ', false, Json::error_handler_t::replace));
        return 0;
    }

    const auto color = paint();
    for (const auto& [at, lines] : commits) {
        const bool anew = std::ranges::find(repositories.moved, at, &Repository::at)->anew;
        std::println("{}{}", count(lines.size(), "commit"), anew ? std::format(" in {}, a repository the run made", at) : repositories.all.size() > 1 ? std::format(" in {}", at) : "");
        for (const auto& l : lines) std::println("  {}", legible(l));
    }
    for (const auto& u : unknown) std::println("{}", legible(u));
    std::println("{} changed in {}", count(shown.size(), "file"), of->at);
    std::size_t width = 0;
    for (const auto& c : shown) width = std::max(width, std::min(c.path.size(), 60uz));
    for (const auto& c : shown) {
        std::string lines;
        if (const auto it = texts.find(c.path); it != texts.end()) {
            const auto added = it->second.value("added", 0), removed = it->second.value("removed", 0);
            if (added) lines += "  " + color("32", std::format("+{}", added));
            if (removed) lines += "  " + color("31", std::format("-{}", removed));
        }
        std::println("  {} {:<{}}{}", mark_of(c.what), legible(c.path), lines.empty() ? 0 : width, lines);
    }
    for (const auto& line : lines_of_left(place.value("left", Json::array()))) std::println("{}", legible(line));
    if (hidden != 0) std::println("not shown: {} git ignores, which taking leaves (luban take --ignored {})", count(hidden, "file"), run);
    if (names) return 0;
    for (const auto& c : shown) {
        const auto it = texts.find(c.path);
        if (it == texts.end()) continue;
        std::println("");
        std::println("{}", color("1", std::format("--- {}", c.what == "added" ? "/dev/null" : "a/" + legible(c.path))));
        std::println("{}", color("1", std::format("+++ {}", c.what == "removed" ? "/dev/null" : "b/" + legible(c.path))));
        if (it->second.contains("text")) print_text(it->second["text"].get<std::string>(), color);
        else std::println("{}", c.what == "attributes" ? "the same contents: its time or its right to be executed differs" : "no text, or too large to be shown");
    }
    return 0;
}

// ── luban take ───────────────────────────────────────────────────────

namespace {

// A directory of this program's own beneath `above`, gone with it; in it, the project's with what git has joined.
class Room {
public:
    explicit Room(const fs::path& above) : at_(plain((above / std::format("{:x}{:x}", std::random_device{}(), std::random_device{}())).string())) {
        std::error_code ignored;
        fs::create_directories(at_, ignored);
    }
    ~Room() {
        std::error_code ignored;
        fs::remove_all(at_, ignored);
        fs::remove(fs::path(at_).parent_path(), ignored);    // the last one out
    }
    Room(const Room&)            = delete;
    Room& operator=(const Room&) = delete;
    const std::string& at() const { return at_; }
    std::string joined() const { return at_ + "/joined"; }
    Handles handle() const {
        Handles out;
        if (auto directory = open_directory(joined()); directory.valid()) out.push_back(std::move(directory));
        return out;
    }

private:
    std::string at_;
};

}  // namespace

int take(Outside& outside, RunId run, const Taking& how) {
    constexpr std::string_view kNothing = "nothing was taken";
    if (outside.in_a_run()) {
        // What is not in this one's own hands on both sides luban takes itself, outside.
        const Json  ask {{"run", run}, {"json", how.json}, {"files", how.files}, {"ignored", how.ignored}, {"mine", how.mine}, {"theirs", how.theirs}, {"marks", how.marks}};
        const auto  said = outside.ask("bring", ask, Lent{{.input = false}}.handles(), nullptr, kLong);
        if (!said) return refuse(kNothing, said.error(), how.json);
        if (!said->value("yourself", false)) return said->value("status", kNo);
    }
    const auto of = subject(outside, run);
    if (!of) return refuse(kNothing, of.error(), how.json);
    const auto met = outside.ask("meet", {{"run", run}}, {}, nullptr, kLong);
    if (!met) return refuse(kNothing, met.error(), how.json);
    const auto git    = Git::found();
    const auto theirs = theirs_of(run);
    const auto come   = read_changes(met->value("come", Json::array()));
    const Repositories repositories {met->value("repositories", Json::array()), *of, git, theirs, how.ignored};

    // What git brings is found out first: it may not join.
    const Room room(outside.home() ? outside.home()->taking(run) : os::dirs::temp() / "luban-taking");
    std::vector<Joining> joinings;
    bool writes = false;    // where nothing was taken nothing is left for whoever would have taken it
    const auto clear = [&] {
        for (auto& j : joinings) {
            j.kept = j.kept && writes;
            clear_away(*git, j, run);
        }
    };
    Problems why;
    const auto moved = how.files ? std::vector<Repository>{} : repositories.moved;
    if (!moved.empty() && !git)
        return refuse(kNothing, {{std::format("run {}", run), "committed something, and git, which brings that, is not on the path", {}}}, how.json);
    for (const auto& r : moved) {
        const auto within = r.anew ? std::format("{}/new-{}", room.at(), joinings.size()) : r.at == of->at ? room.joined() : std::format("{}/{}", room.joined(), *subos::below(r.at, of->at));
        auto joined = join(*git, r, run, theirs, within);
        if (joined) joinings.push_back(std::move(*joined));
        else std::ranges::move(joined.error(), std::back_inserter(why));
    }
    if (!why.empty()) return clear(), refuse(kNothing, why, how.json);
    // A commit is taken as it is: what was hidden from the run would be in the project's history as marks.
    if (const auto marks = met->value("marks", std::vector<std::string>{}); !how.marks && !marks.empty())
        for (const auto& j : joinings) {
            const auto [files, messages] = committed_with(*git, j, marks);
            for (const auto& file : files) why.push_back({repositories.from_top(j.repository, file), "was committed with marks in place of secrets the run did not see", {}});
            for (const auto& one : messages) why.push_back({one, "has marks in what it says, in place of secrets the run did not see", {}});
        }
    if (!why.empty()) {
        why.back().help = std::format("take the commits as they are: luban take --marks {}", run);
        return clear(), refuse(kNothing, why, how.json);
    }

    // Nor is what was only to be read, or was kept from the run, brought by a commit that changes it.
    std::map<std::string, std::string, std::less<>> not_its;
    for (const auto& l : met->value("left", Json::array()))
        if (const auto reason = l.value("why", std::string{}); reason == "read-only" || reason == "hidden") not_its.emplace(l.value("path", std::string{}), reason);
    for (const auto& j : joinings)
        for (const auto& file : not_its.empty() ? std::vector<std::string>{} : changed_by_commits(*git, j))
            if (const auto it = not_its.find(repositories.from_top(j.repository, file)); it != not_its.end())
                why.push_back({it->first, it->second == "hidden" ? "was committed, and a file of that name was kept from the run" : "was committed as the run changed it, and was only to be read", {}});
    if (!why.empty()) {
        why.back().help = std::format("take the files without the commits, and without these: luban take --files {}", run);
        return clear(), refuse(kNothing, why, how.json);
    }

    // The rest is merged by file, but for what is settled: a repository is its own -- no `.git` is ever copied, whoever made
    // it: git runs what its settings and hooks say --, what git ignores stays where it was built, and git has the last word
    // on what it brought.
    std::vector<std::string> ours, made, elsewhere;
    for (const auto& r : repositories.all)
        if (!r.anew) ours.push_back(repositories.from_top(r, ".git"));
    const auto ignored = how.ignored ? std::vector<std::string>{} : ignored_of(git, repositories, theirs, come);
    for (const auto& c : come) {
        if (c.path != ".git" && !c.path.ends_with("/.git")) continue;
        ours.push_back(c.path);
        if (!c.directory && c.what == "added" && !among(c.path, ignored)) elsewhere.push_back(c.path.substr(0, c.path.size() - 5));
    }
    ours.append_range(ignored);
    for (const auto& j : joinings) {
        for (const auto& f : j.ours) ours.push_back(repositories.from_top(j.repository, f));
        for (const auto& f : j.made) made.push_back(repositories.from_top(j.repository, f));
    }
    Json ask {{"run", run}, {"ours", met->at("ours")}, {"theirs", met->at("theirs")}, {"settled", {{"ours", ours}, {"made", made}}}};
    auto merged = outside.ask("merge", ask, room.handle(), nullptr, kLong);
    if (merged && !merged->at("conflicts").empty() && (how.mine || how.theirs)) {
        auto& side = ask["settled"][how.mine ? "ours" : "theirs"];
        if (side.is_null()) side = Json::array();
        for (const auto& c : (*merged)["conflicts"]) side.push_back(c["path"]);
        merged = outside.ask("merge", ask, room.handle(), nullptr, kLong);
    }
    if (!merged) return clear(), refuse(kNothing, merged.error(), how.json);
    bool either = true;
    for (const auto& c : merged->at("conflicts")) {
        const auto clash = c.value("clash", std::string{});
        const auto holds = c.value("holds", std::string{});
        either = either && holds.empty();
        const auto path = c.value("path", std::string{});
        why.push_back({path, holds == path         ? "is a directory in the run, and a file with secrets here, which stays: the run did not see them"
                             : !holds.empty()      ? std::format("is no directory any more in the run, and holds {} here, which stays: the run did not see its secrets", holds)
                             : clash == "contents" ? "was changed on both sides, in the same lines"
                             : clash == "kinds"    ? "is another kind of thing on each side"
                                                   : "was changed on one side and removed on the other", {}});
    }
    if (!why.empty()) {
        why.back().help = either ? "--mine keeps these as they are here, --theirs takes them as the run has them; the rest is taken from both"
                                 : "--mine keeps these as they are here, and takes the rest; or move what holds the secrets away first";
        return clear(), refuse(kNothing, why, how.json);
    }

    const auto changes = read_changes(merged->value("changes", Json::array()));
    const auto files   = static_cast<std::size_t>(std::ranges::count_if(changes, [](const auto& c) { return !c.directory; }));
    std::size_t commits = 0;
    for (const auto& j : joinings) commits += j.commits;
    const bool anything = !changes.empty() || std::ranges::any_of(joinings, &Joining::changes_anything);
    const auto told     = commits == 0 ? count(files, "file") : std::format("{} and {}", count(commits, "commit"), count(files, "file"));

    // The branch goes once its changes are taken, and what is left of it with that: this is said before.
    const auto behind = come | std::views::filter([&](const auto& c) { return !c.directory && c.what != "removed" && among(c.path, ignored); }) | std::views::transform(&Changed::path) | std::ranges::to<std::vector>();
    if (!anything && !behind.empty())
        return clear(), refuse(kNothing, {{std::format("run {}", run), std::format("changed only what git ignores: {}", some_of(behind)), std::format("luban take --ignored {0}, or luban drop {0}", run)}}, how.json);
    std::vector<std::string> notes;
    // Of what is taken: what git ignores stays as it is here.
    for (const auto& n : met->value("notes", Json::array()))
        if (const auto path = n.value("path", std::string{}); !among(path, ignored)) notes.push_back(std::format("{} {}", path, n.value("what", std::string{})));
    for (const auto& at : elsewhere) notes.push_back(std::format("{} is a submodule or another working tree, whose repository lies elsewhere: git submodule update --init", at));
    auto left = lines_of_left(met->value("left", Json::array()));
    if (how.files && !repositories.moved.empty()) left.push_back("not taken: what the run committed, as commits: its files are taken alone (--files)");
    if (!behind.empty()) left.push_back(std::format("not taken: {} git ignores, gone with the run: {} (--ignored takes them)", count(behind.size(), "file"), some_of(behind)));
    const auto tells = [&](std::ostream& to) {
        for (const auto* lines : {&notes, &left})
            for (const auto& line : *lines) std::println(to, "{}", legible(line));
    };
    if (anything && !how.yes) {
        std::println(std::cerr, "run {}: {} for {}", run, told, of->at);
        for (const auto& c : changes | std::views::filter([](const auto& c) { return !c.directory; }) | std::views::take(20))
            std::println(std::cerr, "  {} {}", mark_of(c.what), c.path);
        if (files > 20) std::println(std::cerr, "  ... and {} more: luban diff {}", files - 20, run);
        tells(std::cerr);
        const auto word = agreed("take them?");
        if (!word) return clear(), refuse(kNothing, word.error(), how.json);
        if (!*word) return clear(), 1;
    }

    // The files, then the names git has: ended between the two, the files are there, and taking again does the rest.
    writes = true;
    Json written = Json::object();
    if (!changes.empty()) {
        const auto done = outside.ask("write", {{"run", run}, {"ours", met->at("ours")}, {"merged", merged->at("merged")}}, {}, nullptr, kLong);
        if (!done) return clear(), refuse("not everything was taken", done.error(), how.json);
        written = *done;
    }
    for (auto& j : joinings)
        for (auto& p : settle(*git, j, run)) why.push_back(std::move(p));
    clear();
    if (!why.empty()) return refuse("not everything was taken", why, how.json);
    if (const auto done = outside.ask("decide", {{"run", run}, {"outcome", name_of(Outcome::taken)}}, {}, nullptr, kLong); !done)
        return refuse("everything was taken, and that could not be written down", done.error(), how.json);

    for (const auto& j : joinings) notes.append_range(j.notes);
    if (how.json) {
        std::println("{}", Json{{"run", run}, {"files", files}, {"commits", commits}, {"before", written.value("before", std::string{})}, {"notes", notes},
                                {"ignored", behind.size()}, {"left", met->value("left", Json::array())}}.dump(-1, ' ', false, Json::error_handler_t::replace));
        return 0;
    }
    std::println("{}", anything ? std::format("taken: {}", told) : "it is all there already");
    tells(std::cout);
    return 0;
}

// ── luban drop ───────────────────────────────────────────────────────

int drop(Outside& outside, RunId run, bool yes, bool json) {
    constexpr std::string_view kNothing = "nothing was dropped";
    const auto of = subject(outside, run);
    if (!of) return refuse(kNothing, of.error(), json);
    if (!yes) {
        const auto told = outside.ask("changes", {{"run", run}}, {}, nullptr, kLong);
        if (!told) return refuse(kNothing, told.error(), json);
        const auto word = agreed(std::format("drop what run {} changed: {}? Nothing of it can be had again.", run, summary_of(*told).text));
        if (!word) return refuse(kNothing, word.error(), json);
        if (!*word) return 1;
    }
    const auto done = outside.ask("decide", {{"run", run}, {"outcome", name_of(Outcome::dropped)}}, {}, nullptr, kLong);
    if (!done) return refuse(kNothing, done.error(), json);
    // What taking left for the person to join goes with it.
    if (const auto git = Git::found(); git && !of->at.empty()) clear_away(*git, {.repository = {of->at, {}, of->where(of->at)}}, run);
    if (json) std::println("{}", body_of(done));
    return 0;
}

// ── git, where a run worked ──────────────────────────────────────────

int git_of_a_run(const std::vector<std::string>& words) {
    RunId run = 0;
    if (words.size() < 4 || std::from_chars(words[0].data(), words[0].data() + words[0].size(), run).ec != std::errc{}) return 2;
    const auto when = words[1] == "began" ? When::began : When::now;
    // A look is started by the manager of runs, which knows what else looks and what the run may use: it is asked for one,
    // from in a run or by a person, with their streams, and says to the one it starts what it has (kLook).
    const auto turn = os::env::get(kLook);
    if (auto marked = Outside::of_this_run(); marked || !turn) {
        const bool in_a_run = marked.has_value();
        auto       outside  = in_a_run ? std::move(*marked) : Outside::here();
        if (!outside) return say("git was not started", outside.error()), kFailed;
        std::vector<std::string> rest {words.begin() + 1, words.end()};
        Json ask {{"run", run}, {"words", rest}};
        if (!in_a_run) ask["variables"] = os::env::variables();
        if (const auto protocol = os::env::get("GIT_PROTOCOL")) ask["protocol"] = *protocol;
        const auto said = outside->ask("git", ask, Lent{}.handles(), nullptr, kLong);
        if (!said) return say("git was not started", said.error()), kFailed;
        return said->value("status", kFailed);
    }
    // Any program in a run may ask for this, with whatever words.
    if (!is_asked_there(when, std::span{words}.subspan(3))) return say("git was not started", {{"these words", "are none that are asked where a run worked", {}}}), kFailed;
    // Whoever asked for this may ask it to end, and does when they end (luban.run.manager).
    const auto asked = os::interrupt::token();
    const auto home = Home::of_this_person();
    if (!home) return kFailed;
    auto outside = Outside::manager(*home);
    if (!outside) return say("git was not started", outside.error()), kFailed;
    const auto of = subject(*outside, run);
    if (!of) return say("git was not started", of.error()), kFailed;
    const Room room(home->taking(run));
    const auto places = places_to_read(*home, *outside, of->record, when == When::began, room.at());
    if (!places) return say("git was not started", places.error()), kFailed;
    // In a directory of the run's own branches, itself and through no link: a link would lead to whatever its name says here.
    const auto is_its_own = std::ranges::any_of(of->record.branches, [&](const Branch& b) {
        const auto rest = subos::below(words[2], b.at);
        const auto held = std::ranges::find(places->held, b.at, &Places::Held::at);
        return rest && held != places->held.end() && beneath(held->directory, rest->empty() ? "." : *rest).valid();
    });
    if (!is_its_own) return say("git was not started", {{words[2], std::format("is no directory on a branch of run {}", run), {}}}), kFailed;

    Problems notes;
    auto environment = to_read(of->record);
    std::uint64_t share = 0;
    std::from_chars(turn->data(), turn->data() + turn->size(), share);
    if (share > 0 && environment.limits.memory_bytes) environment.limits.memory_bytes = share;
    as_it_is_now(environment, *places);
    auto opened = open_in(environment, *places, notes);
    if (!opened) return say("git was not started", opened.error()), kFailed;
    const auto program = os::env::find_executable("git");
    if (!program) return kNotFound;
    std::vector<std::string> arguments {"git"};
    arguments.append_range(kGit);
    arguments.append_range(words | std::views::drop(3));
    // Whoever asked for the other side names the repository last; it is the one this starts in.
    if (words[3] == "upload-pack") arguments.back() = ".";
    auto variables = os::env::variables();
    std::erase_if(variables, [](const std::string& v) { return v.starts_with(std::format("{}=", kLook)); });
    if (environment.isolation != subos::Isolation::agreed) variables = told(of->record, std::move(variables), notes);
    for (const auto& [name, value] : kGitAsked) variables.push_back(std::format("{}={}", name, value));
    if (asked.stop_requested()) return kFailed;
    auto unit = opened->running.start({.path = plain(program->string()), .arguments = arguments, .variables = std::move(variables), .work = words[2]});
    if (!unit) return say("git was not started", {{"git", unit.error().what, {}}}), kNotStarted;
    // Asked to end, it ends the unit git runs in, with all that git started there.
    const std::stop_callback end {asked, [&] { static_cast<void>(unit->stop()); }};
    // By this name the manager holds it still with its run.
    static_cast<void>(outside->node()->offer(std::format("look/{}", run), {}, [held = *unit](xbus::Call call) mutable {
        answer_call(call, answered(call.body(), [&](const Json& with) -> Answer {
            static_cast<void>(with.value("do", std::string{}) == "pause" ? held.pause() : held.resume());
            return nothing();
        }));
    }));
    // One that was paused before it could be told.
    if (const auto now = subject(*outside, run); now && now->record.state == State::paused) static_cast<void>(unit->pause());
    const auto ended = unit->wait();
    static_cast<void>(unit->stop());    // whatever it left
    return ended && ended->how == subos::Exit::How::returned ? ended->status : kFailed;
}

}  // namespace luban::run
