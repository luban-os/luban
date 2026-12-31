// luban.changes.diff: what a run changed on its branches: the files, how each differs, and what was committed. What git ignores
// is counted and not told, as taking leaves it.
export module luban.changes.diff;

import std;
export import luban.changes.branches;

export namespace luban {

struct Diff {
    struct Commits {
        std::string              at;    // the repository, as the run finds it
        bool                     anew { false };    // the run made it
        std::vector<std::string> lines;
        std::vector<std::string> stashes;            // what was put away
    };
    std::string              at;                    // the project, as the run finds it
    std::vector<Changed>     files;
    std::vector<Commits>     commits;
    std::vector<std::string> notes;
    std::vector<std::string> unknown;               // of which repositories the commits are not known, and why
    std::size_t              repositories { 0 };    // all there are
    std::size_t              ignored { 0 };         // files git ignores
    Json                     left;                  // what the run keeps from whoever takes: `path`, `why`
};
std::expected<Diff, Refused> diff(Outside& outside, RunId run);

}  // namespace luban

module :private;

import luban.environment.project;
import luban.subos.core.path;

namespace luban {

std::expected<Diff, Refused> diff(Outside& outside, RunId run) {
    constexpr std::string_view kNotKnown = "there is nothing to be shown", kNoTexts = "how the files differ is not known";
    const auto of = subject(outside, run);
    if (!of) return std::unexpected(Refused{kNotKnown, of.error()});
    const auto told = outside.ask("changes", {{"run", run}}, {}, nullptr, kLong);
    if (!told) return std::unexpected(Refused{kNotKnown, told.error()});
    const auto git = Git::found();
    const auto& place = told->at("places").at(0);
    const auto theirs = theirs_of(run);
    const auto found   = Repositories::of_a_run(told->value("repositories", Json::array()), *of, git, theirs, false);
    if (!found) return std::unexpected(Refused{kNotKnown, found.error()});
    const auto& repositories = *found;
    const auto changes = read_changes(place.value("changes", Json::array()));
    const auto known   = ignored_of(git, repositories, theirs, changes);
    if (!known) return std::unexpected(Refused{kNotKnown, known.error()});
    const auto& ignored = *known;

    Diff out {.at = of->at, .repositories = repositories.all.size(), .left = place.value("left", Json::array())};
    auto& shown = out.files;
    for (const auto& c : changes) {
        if (of_a_repository(c.path)) continue;
        if (!among(c.path, ignored)) shown.push_back(c);
        else if (!c.directory) ++out.ignored;
    }
    // A directory is told where nothing in it is.
    const auto paths = shown | std::views::transform(&Changed::path) | std::ranges::to<std::set>();
    std::erase_if(shown, [&](const Changed& c) {
        const auto first = paths.lower_bound(c.path + "/");
        return c.directory && first != paths.end() && first->starts_with(c.path + "/");
    });

    out.notes = told_of_links(shown);
    out.notes.append_range(told_of(place.value("notes", Json::array()), ignored));

    constexpr std::size_t kAsked = 64;    // at once
    std::map<std::string, Changed*, std::less<>> files;
    std::vector<std::string> todo;
    const auto ask = [&]() -> std::expected<void, Problems> {
        if (todo.empty()) return {};
        const auto said = outside.ask("texts", {{"run", run}, {"paths", std::exchange(todo, {})}}, {}, nullptr, kLong);
        if (!said) return std::unexpected(said.error());
        for (const auto& t : *said) {
            const auto file = files.find(t.value("path", std::string{}));
            if (file == files.end()) continue;
            auto& text = file->second->text.emplace();
            if (t.contains("added")) text.added = t.value("added", std::size_t{0}), text.removed = t.value("removed", std::size_t{0});
            if (t.contains("text")) text.body = t["text"].get<std::string>();
        }
        return {};
    };
    for (auto& c : shown) {
        if (c.directory || !c.link.empty()) continue;
        files.emplace(c.path, &c);
        todo.push_back(c.path);
        if (todo.size() < kAsked) continue;
        if (const auto done = ask(); !done) return std::unexpected(Refused{kNoTexts, done.error()});
    }
    if (const auto done = ask(); !done) return std::unexpected(Refused{kNoTexts, done.error()});

    for (const auto& r : repositories.moved) {
        auto said = git ? commits_of(r, theirs, *git) : std::expected<Committed, std::string>{std::unexpected("git is not on the path")};
        if (said && said->gone != 0) out.notes.push_back(std::format("the run gave the branch another history in {}: {} not in that any more", r.at, said->gone == 1 ? "1 commit it had is" : std::format("{} commits it had are", said->gone)));
        if (said) out.commits.push_back({r.at, r.anew, std::move(said->commits), std::move(said->stashes)});
        else out.unknown.push_back(std::format("the commits in {} are not known: {}", r.at, said.error()));
    }
    return out;
}

}  // namespace luban
