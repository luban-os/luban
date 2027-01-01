// luban.cli.changes: the commands `diff`, `take` and `drop`: what a run changed (luban.changes.diff, luban.changes.take), told to a
// person or to a program, and the person's word on it.
export module luban.cli.changes;

import std;
export import luban.changes.undo;

export namespace luban {

struct Told {
    bool yes { false };     // without asking
    bool json { false };
    bool of_several { false };    // how it is taken back is told once, for all of them
};

// The statuses of the commands.
int tell_diff(Outside& outside, RunId run, bool names, bool json);
int do_take(Outside& outside, RunId run, const Taking& how, const Told& told);
int do_undo(Outside& outside, RunId run, const Taking& how, const Told& told);
int do_drop(Outside& outside, RunId run, const Told& told);

// Of several runs: what would become of each is told, and a person is asked once about all of it. What cannot be done is no part of
// that, and is told with why when the others are done.
enum class Becomes : std::uint8_t { taken, undone, dropped };
std::expected<bool, Problems> agreed_to_all(Outside& outside, std::span<const RunId> runs, Becomes what, const Taking& how);

}  // namespace luban

module :private;

import luban.changes.diff;
import luban.ipc.streams;
import luban.cli.output;
import mcpplibs.os.env;
import mcpplibs.os.terminal;

namespace luban {

namespace {

namespace os = mcpplibs::os;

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
        put("{}", first == '+' ? paint("32", line) : first == '-' ? paint("31", line) : first == '@' ? paint("36", line) : line);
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
                                  : why == "unreadable" ? "it cannot be read on the run's branch, and what is here of it stays"
                                                    : "this system cannot hold it beside another name"));
    }
    return out;
}

// The first of the files, for whoever is asked about all of them.
void list_some(const std::vector<Changed>& changes, std::size_t files, std::string_view more) {
    constexpr std::size_t kShown = 20;
    for (const auto& c : changes | std::views::filter([](const auto& c) { return !c.directory; }) | std::views::take(kShown))
        tell(Stream::Err, "{} {}", mark_of(c.what), legible(c.named()));
    if (files > kShown) tell(Stream::Err, "... and {} more{}", files - kShown, more);
}

// What goes with an offer: what is told of it, and what stays behind.
void tell_of(Stream to, const Offer& offer) {
    auto lines = offer.notes;
    lines.append_range(lines_of_left(offer.left));
    if (offer.without_commits) lines.push_back("not taken: what the run committed, as commits: its files are taken alone (--files)");
    if (!offer.behind.empty()) lines.push_back(std::format("not taken: {} git ignores, gone with the run: {} (--ignored takes them)", count(offer.behind.size(), "file"), some_of(offer.behind)));
    for (const auto& line : lines) tell(to, "{}", legible(line));
}
std::string size_of(const Offer& offer) {
    return offer.commits == 0 ? count(offer.files, "file") : std::format("{} and {}", count(offer.commits, "commit"), count(offer.files, "file"));
}

// In a run: what is not in this one's own hands on both sides luban does itself, outside. Its status; nothing: it is this one's to do.
std::optional<int> by_luban(Outside& outside, const Json& ask, std::string_view nothing) {
    // What it gives a program goes there from here, where it is a part of more.
    std::string written;
    Lent        streams {{.input = false, .gathers = is_a_part() ? &written : nullptr}};
    const auto  said = outside.ask("bring", ask, streams.handles(), nullptr, kLong);
    streams.over();
    if (!said) return refuse(nothing, said.error(), ask.value("json", false));
    if (auto given = read_json(written); is_a_part() && given.is_object()) give(std::move(given));
    return said->value("yourself", false) ? std::nullopt : std::optional{said->value("status", kNo)};
}

Json to_json(RunId run, const Diff& diff, bool names) {
    Json out {{"run", run}, {"at", diff.at}, {"files", Json::array()}, {"commits", Json::array()}, {"ignored", diff.ignored}, {"left", diff.left}};
    for (const auto& c : diff.files) {
        Json one {{"path", c.path}, {"what", c.what}};
        if (c.directory) one["directory"] = true;
        if (!c.link.empty()) one["link"] = c.link;
        if (c.text && c.text->added) one.update({{"added", *c.text->added}, {"removed", c.text->removed.value_or(0)}});
        if (!names && c.text && c.text->body) one["text"] = *c.text->body;
        out["files"].push_back(std::move(one));
    }
    for (const auto& r : diff.commits) {
        for (const auto& l : r.lines) out["commits"].push_back({{"at", r.at}, {"commit", l}});
        for (const auto& l : r.stashes) out["stashes"].push_back({{"at", r.at}, {"stash", l}});
    }
    if (!diff.notes.empty()) out["notes"] = diff.notes;
    return out;
}

}  // namespace

int tell_diff(Outside& outside, RunId run, bool names, bool json) {
    const auto found = diff(outside, run);
    if (!found) return refuse(found.error().what, found.error().why, json);
    if (json) return give(to_json(run, *found, names));

    const auto color = paint();
    for (const auto& [at, anew, lines, stashes] : found->commits) {
        for (const auto& l : stashes) put("put away with git stash: {}", legible(l));
        if (lines.empty() && !stashes.empty()) continue;
        put("{}{}", count(lines.size(), "commit"), anew ? std::format(" in {}, a repository the run made", at) : found->repositories > 1 ? std::format(" in {}", at) : "");
        for (const auto& l : lines) put("  {}", legible(l));
    }
    for (const auto& u : found->unknown) put("{}", legible(u));
    const auto& files = found->files;
    std::size_t added = 0, removed = 0;
    for (const auto& c : files)
        if (c.text) added += c.text->added.value_or(0), removed += c.text->removed.value_or(0);
    tell("{} changed{} in {}", count(files.size(), "file"), added + removed == 0 ? "" : std::format(" (+{} -{})", added, removed), found->at);
    std::vector<std::vector<Cell>> rows;
    const auto lines = [](char sign, std::size_t n) { return n == 0 ? std::string{} : std::format("{}{}", sign, n); };
    for (const auto& c : files)
        rows.push_back({std::string{mark_of(c.what)}, {lines('+', c.text ? c.text->added.value_or(0) : 0), Tone::good}, {lines('-', c.text ? c.text->removed.value_or(0) : 0), Tone::bad}, c.named()});
    list({{""}, {"", 0, Holds::number}, {"", 0, Holds::number}, {"", 0, Holds::text}}, rows);
    for (const auto& line : found->notes) put("{}", legible(line));
    for (const auto& line : lines_of_left(found->left)) put("{}", legible(line));
    if (found->ignored != 0) put("not shown: {} git ignores, which taking leaves (luban take --ignored {})", count(found->ignored, "file"), run);
    for (bool first = true; const auto& c : files) {
        if (names || !c.text) continue;
        if (!std::exchange(first, false)) put("");
        put("{}", color("1", std::format("--- {}", c.what == "added" ? "/dev/null" : "a/" + legible(c.path))));
        put("{}", color("1", std::format("+++ {}", c.what == "removed" ? "/dev/null" : "b/" + legible(c.path))));
        if (c.text->body) print_text(*c.text->body, color);
        else put("{}", c.what == "attributes" ? "the same contents: its time or its right to be executed differs" : "no text, or too large to be shown");
    }
    // What is written to a file is the changes alone.
    if (const auto id = std::to_string(run); a_person_looks_on()) go_on({{"take that into the project", {"luban", "take", id}}, {"forget it", {"luban", "drop", id}}});
    return 0;
}

namespace {

void tell_what_there_is(RunId run, const Offer& offer) {
    tell(Stream::Err, "run {}: {} for {}", run, size_of(offer), offer.at);
    list_some(offer.changes, offer.files, std::format(": luban diff {}", run));
    tell_of(Stream::Err, offer);
}

void tell_git_names(Stream to, const Undoing& u) {
    for (const auto& n : u.names)
        if (n.from != n.to && n.name != "index") tell(to, "{}", legible(std::format("{} {}", n.name == "refs/stash" ? "a stash" : n.name.substr(n.name.starts_with("refs/") ? n.name.find('/', 5) + 1 : 0), n.from.empty() ? "goes" : std::format("is at {} again", n.from.starts_with("refs/heads/") ? n.from.substr(11) : n.from.substr(0, 12)))));
    for (const auto& line : u.notes) tell(to, "{}", legible(line));
}

void tell_what_goes_back(RunId run, const Undoing& u) {
    tell(Stream::Err, "run {} is taken back: {} in {}", run, count(u.files, "file"), u.at);
    list_some(u.changes, u.files, "");
    tell_git_names(Stream::Err, u);
}

}  // namespace

std::expected<bool, Problems> agreed_to_all(Outside& outside, std::span<const RunId> runs, Becomes what, const Taking& how) {
    std::size_t those = 0;
    const auto  seen  = [&](const auto& tells) {
        return [&those, tells](const auto& it) -> std::expected<bool, Problems> { return those += tells(it) ? 1 : 0, false; };
    };
    auto looked = how;
    looked.only_looked_at = true;
    for (const auto run : runs) {
        if (what == Becomes::taken) static_cast<void>(take(outside, run, looked, seen([run](const Offer& offer) { return offer.anything && (tell_what_there_is(run, offer), true); })));
        else if (what == Becomes::undone) static_cast<void>(undo(outside, run, looked, seen([run](const Undoing& u) { return tell_what_goes_back(run, u), true; })));
        else static_cast<void>(drop(outside, run, seen([run](const std::string& changed) { return tell(Stream::Err, "run {} changed {}", run, changed), true; })));
    }
    if (those == 0) return true;    // why is told of each
    return agreed(what == Becomes::taken ? "take all of them?" : what == Becomes::undone ? "take all of them back?" : "drop all of them? Nothing of it can be had again.");
}

int do_take(Outside& outside, RunId run, const Taking& how, const Told& told) {
    const auto [yes, json, of_several] = told;
    if (outside.in_a_run()) {
        const Json ask {{"run", run}, {"json", json}, {"steps", each_step_is_read()}, {"files", how.files}, {"ignored", how.ignored}, {"mine", how.mine}, {"theirs", how.theirs}, {"marks", how.marks}};
        if (const auto status = by_luban(outside, ask, "nothing was taken")) return *status;
    }
    const auto agree = [run](const Offer& offer) {
        tell_what_there_is(run, offer);
        return agreed("take them?");
    };
    const auto taken = take(outside, run, how, yes ? Agree<Offer>{} : agree);
    if (!taken) return refuse(taken.error().what, taken.error().why, json);
    if (!*taken) return not_agreed();
    const auto& [offer, before, undone] = **taken;
    if (json)
        return give({{"run", run}, {"files", offer.files}, {"commits", offer.commits}, {"before", before}, {"undone", undone && offer.anything}, {"notes", offer.notes}, {"ignored", offer.behind.size()}, {"left", offer.left}});
    did("{}", offer.anything ? std::format("taken: {}", size_of(offer)) : "it is all there already");
    tell_of(Stream::Out, offer);
    if (undone && offer.anything && !of_several) go_on({{"put it back", {"luban", "take", "--undo", std::to_string(run)}}});
    return 0;
}

int do_undo(Outside& outside, RunId run, const Taking& how, const Told& told) {
    if (outside.in_a_run())
        if (const auto status = by_luban(outside, {{"run", run}, {"json", told.json}, {"steps", each_step_is_read()}, {"undo", true}, {"files", how.files}, {"mine", how.mine}, {"theirs", how.theirs}}, "nothing was taken back")) return *status;
    const auto agree = [&](const Undoing& u) {
        tell_what_goes_back(run, u);
        return agreed("take it back?");
    };
    const auto done = undo(outside, run, how, told.yes ? Agree<Undoing>{} : agree);
    if (!done) return refuse(done.error().what, done.error().why, told.json);
    if (!*done) return not_agreed();
    if (told.json) return give({{"run", run}, {"files", (*done)->files}, {"notes", (*done)->notes}});
    did("taken back: {}; what run {} changed waits for a word again", count((*done)->files, "file"), run);
    tell_git_names(Stream::Out, **done);
    return 0;
}

int do_drop(Outside& outside, RunId run, const Told& told) {
    const auto agree = [run](const std::string& changed) { return agreed(std::format("drop what run {} changed: {}? Nothing of it can be had again.", run, changed)); };
    const auto done = drop(outside, run, told.yes ? Agree<std::string>{} : agree);
    if (!done) return refuse(done.error().what, done.error().why, told.json);
    if (!*done) return not_agreed();
    if (told.json) return give(**done);
    if (told.of_several) did("what it changed is dropped");
    return 0;
}

}  // namespace luban
