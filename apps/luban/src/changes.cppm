// luban.run.changes: the commands `diff`, `take` and `drop`: what a run changed (luban.run.diff, luban.run.take), told to a
// person or to a program, and the person's word on it.
export module luban.run.changes;

import std;
export import luban.run.take;

export namespace luban::run {

struct Told {
    bool yes { false };     // without asking
    bool json { false };
};

// The statuses of the commands.
int tell_diff(Outside& outside, RunId run, bool names, bool json);
int do_take(Outside& outside, RunId run, const Taking& how, const Told& told);
int do_drop(Outside& outside, RunId run, const Told& told);

}  // namespace luban::run

module :private;

import luban.run.diff;
import luban.run.lent;
import luban.run.telling;
import mcpplibs.os.env;
import mcpplibs.os.terminal;

namespace luban::run {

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

// What goes with an offer: what is told of it, and what stays behind.
void tell_of(std::ostream& to, const Offer& offer) {
    auto lines = offer.notes;
    lines.append_range(lines_of_left(offer.left));
    if (offer.without_commits) lines.push_back("not taken: what the run committed, as commits: its files are taken alone (--files)");
    if (!offer.behind.empty()) lines.push_back(std::format("not taken: {} git ignores, gone with the run: {} (--ignored takes them)", count(offer.behind.size(), "file"), some_of(offer.behind)));
    for (const auto& line : lines) std::println(to, "{}", legible(line));
}
std::string size_of(const Offer& offer) {
    return offer.commits == 0 ? count(offer.files, "file") : std::format("{} and {}", count(offer.commits, "commit"), count(offer.files, "file"));
}

Json to_json(RunId run, const Diff& diff, bool names) {
    Json out {{"run", run}, {"at", diff.at}, {"files", Json::array()}, {"commits", Json::array()}, {"ignored", diff.ignored}, {"left", diff.left}};
    for (const auto& c : diff.files) {
        Json one {{"path", c.path}, {"what", c.what}};
        if (c.directory) one["directory"] = true;
        if (c.text && c.text->added) one.update({{"added", *c.text->added}, {"removed", c.text->removed.value_or(0)}});
        if (!names && c.text && c.text->body) one["text"] = *c.text->body;
        out["files"].push_back(std::move(one));
    }
    for (const auto& r : diff.commits)
        for (const auto& l : r.lines) out["commits"].push_back({{"at", r.at}, {"commit", l}});
    return out;
}

}  // namespace

int tell_diff(Outside& outside, RunId run, bool names, bool json) {
    const auto found = diff(outside, run);
    if (!found) return refuse(found.error().what, found.error().why, json);
    if (json) return give(to_json(run, *found, names));

    const auto color = paint();
    for (const auto& [at, anew, lines] : found->commits) {
        std::println("{}{}", count(lines.size(), "commit"), anew ? std::format(" in {}, a repository the run made", at) : found->repositories > 1 ? std::format(" in {}", at) : "");
        for (const auto& l : lines) std::println("  {}", legible(l));
    }
    for (const auto& u : found->unknown) std::println("{}", legible(u));
    const auto& files = found->files;
    std::println("{} changed in {}", count(files.size(), "file"), found->at);
    std::size_t width = 0;
    for (const auto& c : files) width = std::max(width, std::min(c.path.size(), 60uz));
    for (const auto& c : files) {
        std::string lines;
        if (c.text && c.text->added.value_or(0) != 0) lines += "  " + color("32", std::format("+{}", *c.text->added));
        if (c.text && c.text->removed.value_or(0) != 0) lines += "  " + color("31", std::format("-{}", *c.text->removed));
        std::println("  {} {:<{}}{}", mark_of(c.what), legible(c.path), lines.empty() ? 0 : width, lines);
    }
    for (const auto& line : lines_of_left(found->left)) std::println("{}", legible(line));
    if (found->ignored != 0) std::println("not shown: {} git ignores, which taking leaves (luban take --ignored {})", count(found->ignored, "file"), run);
    if (names) return 0;
    for (const auto& c : files) {
        if (!c.text) continue;
        std::println("");
        std::println("{}", color("1", std::format("--- {}", c.what == "added" ? "/dev/null" : "a/" + legible(c.path))));
        std::println("{}", color("1", std::format("+++ {}", c.what == "removed" ? "/dev/null" : "b/" + legible(c.path))));
        if (c.text->body) print_text(*c.text->body, color);
        else std::println("{}", c.what == "attributes" ? "the same contents: its time or its right to be executed differs" : "no text, or too large to be shown");
    }
    return 0;
}

int do_take(Outside& outside, RunId run, const Taking& how, const Told& told) {
    const auto [yes, json] = told;
    if (outside.in_a_run()) {
        // What is not in this one's own hands on both sides luban takes itself, outside.
        const Json  ask {{"run", run}, {"json", json}, {"files", how.files}, {"ignored", how.ignored}, {"mine", how.mine}, {"theirs", how.theirs}, {"marks", how.marks}};
        const auto  said = outside.ask("bring", ask, Lent{{.input = false}}.handles(), nullptr, kLong);
        if (!said) return refuse("nothing was taken", said.error(), json);
        if (!said->value("yourself", false)) return said->value("status", kNo);
    }
    const auto agree = [run](const Offer& offer) {
        constexpr std::size_t kShown = 20;
        std::println(std::cerr, "run {}: {} for {}", run, size_of(offer), offer.at);
        for (const auto& c : offer.changes | std::views::filter([](const auto& c) { return !c.directory; }) | std::views::take(kShown))
            std::println(std::cerr, "  {} {}", mark_of(c.what), legible(c.path));
        if (offer.files > kShown) std::println(std::cerr, "  ... and {} more: luban diff {}", offer.files - kShown, run);
        tell_of(std::cerr, offer);
        return agreed("take them?");
    };
    const auto taken = take(outside, run, how, yes ? Agree<Offer>{} : agree);
    if (!taken) return refuse(taken.error().what, taken.error().why, json);
    if (!*taken) return kNo;
    const auto& [offer, before] = **taken;
    if (json)
        return give({{"run", run}, {"files", offer.files}, {"commits", offer.commits}, {"before", before}, {"notes", offer.notes}, {"ignored", offer.behind.size()}, {"left", offer.left}});
    std::println("{}", offer.anything ? std::format("taken: {}", size_of(offer)) : "it is all there already");
    tell_of(std::cout, offer);
    return 0;
}

int do_drop(Outside& outside, RunId run, const Told& told) {
    const auto agree = [run](const std::string& changed) { return agreed(std::format("drop what run {} changed: {}? Nothing of it can be had again.", run, changed)); };
    const auto done = drop(outside, run, told.yes ? Agree<std::string>{} : agree);
    if (!done) return refuse(done.error().what, done.error().why, told.json);
    if (!*done) return kNo;
    return told.json ? give(**done) : 0;
}

}  // namespace luban::run
