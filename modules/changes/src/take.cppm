// luban.run.take: what a run changed on its branch, taken or dropped by whoever asked for the run. A person takes it into
// their directory, and a program in a run into the branch that run works on: to it that is its directory, and the same
// words do it.
//
// What is committed git brings (luban.run.git); the rest is merged by file with what the run began with. Everything
// that both sides changed and that does not join is said before anything is written.
export module luban.run.take;

import std;
export import luban.run.branches;

export namespace luban::run {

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
    std::string before;    // the version that keeps what was here
};
// Nothing: they did not agree.
std::expected<std::optional<Taken>, Refused> take(Outside& outside, RunId run, const Taking& how, const Agree<Offer>& agree);

// What goes is told in words: `3 files and its commits`. The answer is the manager's; nothing: they did not agree.
std::expected<std::optional<Json>, Refused> drop(Outside& outside, RunId run, const Agree<std::string>& agree);

}  // namespace luban::run

module :private;

import luban.run.home;
import luban.run.places;
import luban.run.record;
import luban.subos.core.path;
import mcpplibs.os.dirs;

namespace luban::run {

namespace {

namespace os = mcpplibs::os;

// Where git joins the project's, in a room.
std::string joined_in(const Room& room) { return room.at() + "/joined"; }
Handles handle_of(const Room& room) {
    Handles out;
    if (auto directory = open_directory(joined_in(room)); directory.valid()) out.push_back(std::move(directory));
    return out;
}

}  // namespace

std::expected<std::optional<Taken>, Refused> take(Outside& outside, RunId run, const Taking& how, const Agree<Offer>& agree) {
    constexpr std::string_view kNothing = "nothing was taken", kNotAll = "not everything was taken";
    const auto no = [](std::string_view what, Problems reasons) { return std::unexpected(Refused{what, std::move(reasons)}); };
    const auto of = subject(outside, run);
    if (!of) return no(kNothing, of.error());
    const auto met = outside.ask("meet", {{"run", run}}, {}, nullptr, kLong);
    if (!met) return no(kNothing, met.error());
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
        return no(kNothing, {{std::format("run {}", run), "committed something, and git, which brings that, is not on the path", {}}});
    for (const auto& r : moved) {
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
    auto merged = outside.ask("merge", ask, handle_of(room), nullptr, kLong);
    if (merged && !merged->at("conflicts").empty() && (how.mine || how.theirs)) {
        auto& side = ask["settled"][how.mine ? "ours" : "theirs"];
        if (side.is_null()) side = Json::array();
        for (const auto& c : (*merged)["conflicts"]) side.push_back(c["path"]);
        merged = outside.ask("merge", ask, handle_of(room), nullptr, kLong);
    }
    if (!merged) return clear(), no(kNothing, merged.error());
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
        return clear(), no(kNothing, why);
    }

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
    for (const auto& at : elsewhere) offer.notes.push_back(std::format("{} is a submodule or another working tree, whose repository lies elsewhere: git submodule update --init", at));
    if (offer.anything && agree) {
        const auto word = agree(offer);
        if (!word) return clear(), no(kNothing, word.error());
        if (!*word) return clear(), std::nullopt;
    }

    // The files, then the names git has: ended between the two, the files are there, and taking again does the rest.
    writes = true;
    if (!offer.changes.empty()) {
        const auto done = outside.ask("write", {{"run", run}, {"ours", met->at("ours")}, {"merged", merged->at("merged")}}, {}, nullptr, kLong);
        if (!done) return clear(), no(kNotAll, done.error());
        out.before = done->value("before", std::string{});
    }
    for (auto& j : joinings)
        for (auto& p : settle(*git, j, run)) why.push_back(std::move(p));
    clear();
    if (!why.empty()) return no(kNotAll, why);
    if (const auto done = outside.ask("decide", {{"run", run}, {"outcome", name_of(Outcome::taken)}}, {}, nullptr, kLong); !done)
        return no("everything was taken, and that could not be written down", done.error());
    for (const auto& j : joinings) offer.notes.append_range(j.notes);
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

}  // namespace luban::run
