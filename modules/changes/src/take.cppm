// luban.changes.take: what a run changed on its branch, taken or dropped by whoever asked for the run. A person takes it into
// their directory, and a program in a run into the branch that run works on: to it that is its directory, and the same
// words do it.
//
// What is committed git brings (luban.changes.git); the rest is merged by file with what the run began with. Everything
// that both sides changed and that does not join is said before anything is written.
export module luban.changes.take;

import std;
export import luban.changes.branches;

export namespace luban {

struct Taking {
    bool files { false };      // the files alone, without the commits
    bool ignored { false };    // also files git ignores
    bool mine { false };       // where both changed the same: as it is here
    bool theirs { false };     // ... as the run has it
    bool marks { false };      // also commits that hold marks in place of secrets
};

// What there is to take, once it is known to join.
struct Offer {
    std::string              at;                         // the project, as the run finds it
    std::vector<Changed>     changes;
    std::size_t              files { 0 }, commits { 0 };
    bool                     anything { false };         // else it is all there already
    bool                     without_commits { false };  // the run committed something, and its files are taken alone
    std::vector<std::string> notes;                      // what whoever takes is told
    std::vector<std::string> behind;                     // files git ignores: they stay behind, and go with the run
    Json                     left;                       // what the run keeps: `path`, `why`
};
// Whether whoever takes agrees; none: they have already.
template <class What>
using Agree = std::function<std::expected<bool, Problems>(const What&)>;

struct Taken {
    Offer       what;
    std::string before;             // the version that keeps what was here
    bool        undone { false };   // whether it can be: it went into a person's directory
};
// Nothing: they did not agree.
std::expected<std::optional<Taken>, Refused> take(Outside& outside, RunId run, const Taking& how, const Agree<Offer>& agree);

// What both changed and what does not join, as the manager answers it.
Problems clashes(const Json& conflicts, bool settled);

// What goes is told in words: `3 files and its commits`. The answer is the manager's; nothing: they did not agree.
std::expected<std::optional<Json>, Refused> drop(Outside& outside, RunId run, const Agree<std::string>& agree);

}  // namespace luban

module :private;

import luban.environment.project;
import luban.home;
import luban.provision.places;
import luban.run.record;
import luban.subos.core.path;
import mcpplibs.os.dirs;

namespace luban {

namespace {

namespace os = mcpplibs::os;

// Whether there is a link on the way from a directory to one beneath it.
bool by_a_link(const std::string& top, const std::string& at) {
    std::error_code       none;
    std::filesystem::path name {top};
    for (const auto part : subos::below(at, top).value_or("") | std::views::split('/')) {
        name /= std::string_view{part};
        if (std::filesystem::is_symlink(std::filesystem::symlink_status(name, none))) return true;
    }
    return false;
}

// Where git joins the project's, in a room.
std::string joined_in(const Room& room) { return room.at() + "/joined"; }
Handles handle_of(const Room& room) {
    Handles out;
    if (auto directory = open_directory(joined_in(room)); directory.valid()) out.push_back(std::move(directory));
    return out;
}

}  // namespace

Problems clashes(const Json& conflicts, bool settled) {
    Problems why;
    bool     either = true;
    for (const auto& c : conflicts) {
        const auto clash = c.value("clash", std::string{});
        const auto holds = c.value("holds", std::string{});
        either = either && holds.empty();
        const auto path = c.value("path", std::string{});
        why.push_back({path, holds == path         ? "is a directory in the run, and a file with secrets here, which stays: the run did not see them"
                             : !holds.empty()      ? std::format("is no directory any more in the run, and holds {} here, which stays: the run did not see its secrets", holds)
                             : settled             ? "is a directory on one side, and holds what the other never saw"
                             : clash == "contents" ? "was changed on both sides, in the same lines"
                             : clash == "kinds"    ? "is another kind of thing on each side"
                                                   : "was changed on one side and removed on the other", {}});
    }
    if (why.empty()) return why;
    why.back().help = !either ? "--mine keeps these as they are here, and takes the rest; or move what holds the secrets away first"
                      : settled ? "move it away first"
                                : "--mine has these as they are here, --theirs as the run has them, and only where both changed the same; the rest is taken from both";
    return why;
}

std::expected<std::optional<Taken>, Refused> take(Outside& outside, RunId run, const Taking& how, const Agree<Offer>& agree) {
    constexpr std::string_view kNothing = "nothing was taken", kNotAll = "not everything was taken";
    const auto of = subject(outside, run);
    if (!of) return std::unexpected(Refused{kNothing, of.error()});
    const auto no = [&](std::string_view what, Problems reasons) {
        // Whatever could not be found out: where somebody else has decided about it meanwhile the branch is gone, and that is why.
        if (const auto now = what == kNothing ? subject(outside, run) : of; now && now->record.outcome != Outcome::undecided)
            reasons = {{std::format("run {}", run), std::format("had changes, which were {}", name_of(now->record.outcome)), {}}};
        return std::unexpected(Refused{what, std::move(reasons)});
    };
    const auto met = outside.ask("meet", {{"run", run}}, {}, nullptr, kLong);
    if (!met) return no(kNothing, met.error());
    const auto git    = Git::found();
    const auto theirs = theirs_of(run);
    const auto come   = read_changes(met->value("come", Json::array()));
    const auto found  = Repositories::of_a_run(met->value("repositories", Json::array()), *of, git, theirs, how.ignored);
    if (!found) return no(kNothing, found.error());
    const auto& repositories = *found;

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
        return no(kNothing, {{std::format("run {}", run), "committed something, and git, which brings that, is not on the path", {}}});
    for (const auto& r : moved) {
        // Made where a link is at its name, it would lie wherever that leads.
        if (r.anew && by_a_link(of->where(of->at), r.here)) {
            why.push_back({r.here, "is a link here, or lies beneath one, and the run made a repository there", std::format("its files without the commits: luban take --files {}", run)});
            continue;
        }
        const auto within = r.anew ? std::format("{}/new-{}", room.at(), joinings.size()) : r.at == of->at ? joined_in(room) : std::format("{}/{}", joined_in(room), *subos::below(r.at, of->at));
        auto joined = join(*git, r, run, theirs, within);
        if (joined) joinings.push_back(std::move(*joined));
        else std::ranges::move(joined.error(), std::back_inserter(why));
    }
    if (!why.empty()) return clear(), no(kNothing, why);
    // A commit is taken as it is: what was hidden from the run would be in the project's history as marks.
    if (const auto marks = met->value("marks", std::vector<std::string>{}); !how.marks && !marks.empty())
        for (const auto& j : joinings) {
            const auto [files, messages] = committed_with(*git, j, marks);
            for (const auto& file : files) why.push_back({repositories.from_top(j.repository, file), "was committed with marks in place of secrets the run did not see", {}});
            for (const auto& one : messages) why.push_back({one, "has marks in what it says, in place of secrets the run did not see", {}});
        }
    if (!why.empty()) {
        why.back().help = std::format("take the commits as they are: luban take --marks {}", run);
        return clear(), no(kNothing, why);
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
        return clear(), no(kNothing, why);
    }

    // The rest is merged by file, but for what is settled: a repository is its own -- no `.git` is ever copied, whoever made
    // it: git runs what its settings and hooks say --, what git ignores stays where it was built, and git has the last word
    // on what it brought.
    std::vector<std::string> ours, made, elsewhere;
    for (const auto& r : repositories.all)
        if (!r.anew) ours.push_back(repositories.from_top(r, ".git"));
    // What cannot be read on the branch may be what was written there, and goes with it.
    std::vector<std::string> shut;
    auto                     asked = come;
    for (const auto& l : met->value("left", Json::array()))
        if (l.value("why", std::string{}) == "unreadable") asked.push_back({.path = shut.emplace_back(l.value("path", std::string{})), .what = "changed", .link = {}, .text = {}});
    const auto known = how.ignored ? std::expected<std::vector<std::string>, Problems>{std::vector<std::string>{}} : ignored_of(git, repositories, theirs, asked);
    if (!known) return clear(), no(kNothing, known.error());
    const auto& ignored = *known;
    for (const auto& path : shut)
        if (!how.mine && !among(path, ignored)) why.push_back({path, "cannot be read on the run's branch: the run closed it, or another program has it open", {}});
    if (!why.empty()) {
        why.back().help = "--mine keeps these as they are here, and takes the rest; or take it again once they can be read";
        return clear(), no(kNothing, why);
    }
    for (const auto& c : come) {
        if (c.path != ".git" && !c.path.ends_with("/.git")) continue;
        ours.push_back(c.path);
        if (!c.directory && c.what == "added" && !among(c.path, ignored)) elsewhere.push_back(c.path.substr(0, c.path.size() - 5));
    }
    // Another system may take it for one.
    std::set<std::string> spelled;
    for (const auto& c : come)
        if (const auto name = spelled_as_a_repository(c.path); !name.empty() && c.what != "removed") spelled.emplace(name);
    ours.append_range(spelled);
    ours.append_range(ignored);
    for (const auto& j : joinings) {
        for (const auto& f : j.ours) ours.push_back(repositories.from_top(j.repository, f));
        for (const auto& f : j.made) made.push_back(repositories.from_top(j.repository, f));
    }
    Json settled {{"ours", ours}, {"made", made}};
    if (how.mine || how.theirs) settled["prefer"] = how.mine ? "ours" : "theirs";
    const auto merged = outside.ask("merge", {{"run", run}, {"ours", met->at("ours")}, {"theirs", met->at("theirs")}, {"settled", settled}}, handle_of(room), nullptr, kLong);
    if (!merged) return clear(), no(kNothing, merged.error());
    if (why = clashes(merged->at("conflicts"), how.mine || how.theirs); !why.empty()) return clear(), no(kNothing, why);

    Taken       out;
    auto&       offer = out.what;
    offer.at       = of->at;
    offer.changes  = read_changes(merged->value("changes", Json::array()));
    offer.files    = static_cast<std::size_t>(std::ranges::count_if(offer.changes, [](const auto& c) { return !c.directory; }));
    for (const auto& j : joinings) offer.commits += j.commits;
    offer.anything = !offer.changes.empty() || std::ranges::any_of(joinings, &Joining::changes_anything);

    offer.without_commits = how.files && !repositories.moved.empty();
    offer.left            = met->value("left", Json::array());
    // The branch goes once its changes are taken, and what is left of it with that: this is said before.
    offer.behind = come | std::views::filter([&](const auto& c) { return !c.directory && c.what != "removed" && among(c.path, ignored); }) | std::views::transform(&Changed::path) | std::ranges::to<std::vector>();
    if (!offer.anything && !offer.behind.empty())
        return clear(), no(kNothing, {{std::format("run {}", run), std::format("changed only what git ignores: {}", some_of(offer.behind)), std::format("luban take --ignored {0}, or luban drop {0}", run)}});
    // Of what is taken: what git ignores stays as it is here.
    for (const auto& n : met->value("notes", Json::array()))
        if (const auto path = n.value("path", std::string{}); !among(path, ignored)) offer.notes.push_back(std::format("{} {}", path, n.value("what", std::string{})));
    offer.notes.append_range(told_of_links(come, ignored));
    for (const auto& name : spelled) offer.notes.push_back(std::format("{} is a repository's directory on some systems, and does not come", name));
    // By repository: whether another branch is checked out in it than the run began on, and what was in no commit here.
    std::map<const Repository*, std::map<std::string, bool>> by_repository;
    for (const auto& c : offer.changes)
        if (const auto* r = c.directory || of_a_repository(c.path) ? nullptr : repositories.of(c.path))
            by_repository[r].emplace(std::string{*subos::below(std::format("{}/{}", repositories.top, c.path), r->at)}, c.what == "removed");
    for (const auto& r : repositories.all) {
        const auto joining = std::ranges::find(joinings, r.at, [](const Joining& j) { return j.repository.at; });
        const auto files   = by_repository.find(&r);
        if (!git || r.anew || (joining == joinings.end() && files == by_repository.end())) continue;
        const auto here = checked_out(*git, r.here);
        if (!r.began_on.empty() && here != r.began_on && (joining == joinings.end() || !joining->began_on.empty())) {
            const auto is = here.empty() ? std::string{"no branch"} : here;
            if (files != by_repository.end() && joining != joinings.end() && joining->changes_anything())
                return clear(), no(kNothing, {{r.here, std::format("is on {} now, and the run began on {}: its commits would go there, and its other files here", is, r.began_on),
                                               std::format("git switch {}, and take it then; or its files without the commits: luban take --files {}", r.began_on, run)}});
            offer.notes.push_back(std::format("the run began on {}, and {} is checked out here{}", r.began_on, is, joining != joinings.end() && !joining->moves.empty() ? std::format(": its commits come to {}", r.began_on) : ""));
        }
        const auto told = [&](std::vector<std::string> names, std::string_view what) {
            for (auto& n : names) n = repositories.from_top(r, n);
            if (!names.empty()) offer.notes.push_back(std::format("{}: {}", some_of(names), what));
        };
        const auto open = uncommitted(*git, r, theirs, joining == joinings.end() ? nullptr : &*joining, files == by_repository.end() ? std::map<std::string, bool>{} : files->second);
        if (!open) return clear(), no(kNothing, {{r.at, std::format("what is in no commit is not known: {}", open.error()), {}}});
        const auto& [committed, taken_back, removed] = *open;
        told(committed, "what was not committed here is in the run's commits");
        told(taken_back, "what was not committed here was taken back by the run");
        told(removed, removed.size() == 1 ? "is in no commit, and the run removed it" : "are in no commit, and the run removed them");
    }
    for (const auto& at : elsewhere) offer.notes.push_back(std::format("{} is a submodule or another working tree, whose repository lies elsewhere: git submodule update --init", at));
    std::map<const Joining*, std::size_t> said;    // what git says once it has moved the names comes after these
    for (const auto& j : joinings) offer.notes.append_range(j.notes), said.emplace(&j, j.notes.size());
    if (offer.anything && agree) {
        const auto word = agree(offer);
        if (!word) return clear(), no(kNothing, word.error());
        if (!*word) return clear(), std::nullopt;
    }

    // Where git's names are goes down first, then the files are written, then the names move: ended between two of these, taking again
    // does the rest, and all of it goes back.
    writes = true;
    std::vector<Undo::Name> names;
    for (const auto& j : joinings) names.append_range(moved_by(*git, j));
    const auto done = outside.ask("write", {{"run", run}, {"ours", met->at("ours")}, {"merged", merged->at("merged")}, {"names", to_json(names)}}, {}, nullptr, kLong);
    if (!done) return clear(), no(kNotAll, done.error());
    out.before = done->value("before", std::string{});
    out.undone = done->value("undone", false);
    for (auto& j : joinings)
        for (auto& p : settle(*git, j, run)) why.push_back(std::move(p));
    clear();
    if (!why.empty()) return no(kNotAll, why);
    if (const auto word = outside.ask("decide", {{"run", run}, {"outcome", name_of(Outcome::taken)}}, {}, nullptr, kLong); !word)
        return no("everything was taken, and that could not be written down", word.error());
    for (const auto& j : joinings) offer.notes.append_range(j.notes | std::views::drop(said.at(&j)));
    return out;
}

std::expected<std::optional<Json>, Refused> drop(Outside& outside, RunId run, const Agree<std::string>& agree) {
    constexpr std::string_view kNothing = "nothing was dropped";
    const auto of = subject(outside, run);
    if (!of) return std::unexpected(Refused{kNothing, of.error()});
    if (agree) {
        const auto told = outside.ask("changes", {{"run", run}}, {}, nullptr, kLong);
        if (!told) return std::unexpected(Refused{kNothing, told.error()});
        const auto word = agree(summary_of(*told).text);
        if (!word) return std::unexpected(Refused{kNothing, word.error()});
        if (!*word) return std::nullopt;
    }
    auto done = outside.ask("decide", {{"run", run}, {"outcome", name_of(Outcome::dropped)}}, {}, nullptr, kLong);
    if (!done) return std::unexpected(Refused{kNothing, done.error()});
    // What taking left for the person to join goes with it.
    if (const auto git = Git::found(); git && !of->at.empty()) clear_away(*git, {.repository = {of->at, {}, of->where(of->at)}}, run);
    return std::move(*done);
}

}  // namespace luban
