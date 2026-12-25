// luban.changes.undo: what was taken into a person's directory goes back, and the run's changes wait for a word again. It is the
// taking the other way round: what the directory held before is brought to what it holds now, against what it held after, so that
// what somebody changed there since stays. Git's names go back where nothing goes on from where the taking put them.
export module luban.changes.undo;

import std;
export import luban.changes.take;

export namespace luban {

struct Undoing {
    std::string              at;         // the project
    std::vector<Changed>     changes;    // of the files, as they are once it is done
    std::size_t              files { 0 };
    std::vector<Undo::Name>  names;      // of git's, that go back
    std::vector<std::string> notes;
};
// Of `how` counts what is said of files, and of what both changed. Nothing: they did not agree.
std::expected<std::optional<Undoing>, Refused> undo(Outside& outside, RunId run, const Taking& how, const Agree<Undoing>& agree);

}  // namespace luban

module :private;

namespace luban {

std::expected<std::optional<Undoing>, Refused> undo(Outside& outside, RunId run, const Taking& how, const Agree<Undoing>& agree) {
    constexpr std::string_view kNothing = "nothing was taken back", kNotAll = "not everything was taken back";
    const auto no = [](std::string_view what, Problems reasons) { return std::unexpected(Refused{what, std::move(reasons)}); };
    const auto of = subject(outside, run);
    if (!of) return no(kNothing, of.error());
    const auto met = outside.ask("meet", {{"run", run}, {"back", true}}, {}, nullptr, kLong);
    if (!met) return no(kNothing, met.error());

    Undoing    out {.at = of->at, .changes = {}, .names = {}, .notes = {}};
    const auto git = Git::found();
    for (const auto& n : of->record.undo ? of->record.undo->names : std::vector<Undo::Name>{}) {
        if (n.name == ".git") out.notes.push_back(std::format("{}: the repository the run made stays, with its commits", n.at));
        else if (!how.files) out.names.push_back(n);
        else if (out.notes.empty()) out.notes.push_back("what came as commits stays (--files): what of it goes back in the files is not committed");
    }
    if (!out.names.empty() && !git) return no(kNothing, {{std::format("run {}", run), "had commits, and git, which takes them back, is not on the path", {}}});
    if (auto why = out.names.empty() ? Problems{} : cannot_go_back(*git, out.names); !why.empty()) {
        why.back().help = std::format("the files alone, and the commits stay: luban take --undo --files {}", run);
        return no(kNothing, why);
    }

    Json settled = Json::object();
    if (how.mine || how.theirs) settled["prefer"] = how.mine ? "ours" : "theirs";
    const auto merged = outside.ask("merge", {{"run", run}, {"ours", met->at("ours")}, {"theirs", met->at("theirs")}, {"settled", settled}, {"back", true}}, {}, nullptr, kLong);
    if (!merged) return no(kNothing, merged.error());
    if (auto why = clashes(merged->at("conflicts"), how.mine || how.theirs); !why.empty()) {
        for (auto& p : why)
            if (p.what == "was changed on both sides, in the same lines") p.what = "was changed since, in the same lines";
        if (why.back().help.starts_with("--mine has")) why.back().help = "--mine has these as they are here, --theirs as they were before; the rest goes back";
        return no(kNothing, why);
    }
    out.changes = read_changes(merged->value("changes", Json::array()));
    out.files   = static_cast<std::size_t>(std::ranges::count_if(out.changes, [](const auto& c) { return !c.directory; }));
    if (agree) {
        const auto word = agree(out);
        if (!word) return no(kNothing, word.error());
        if (!*word) return std::nullopt;
    }
    if (const auto done = outside.ask("write", {{"run", run}, {"ours", met->at("ours")}, {"merged", merged->at("merged")}, {"back", true}}, {}, nullptr, kLong); !done)
        return no(kNotAll, done.error());
    if (!out.names.empty())
        if (const auto why = go_back(*git, out.names, run); !why.empty()) return no(kNotAll, why);
    if (const auto word = outside.ask("decide", {{"run", run}, {"outcome", name_of(Outcome::undecided)}}, {}, nullptr, kLong); !word)
        return no("everything was taken back, and that could not be written down", word.error());
    return out;
}

}  // namespace luban
