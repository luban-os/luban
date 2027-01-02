// luban.cli.debugging: what is known of the crashes of programs (luban.run.reports): all there were as problems, one of them, and those of one run;
// with what leads to the cause, and what somebody learnt of it. What ended one run in a line `luban show` says as well, in the same words.
export module luban.cli.debugging;

import std;
import luban.cli.command_tree;
import luban.cli.output;
import luban.home.terms;
import luban.ipc.client;
import luban.run.reports;

export namespace luban {

int debug(const Typed& t);

// What leads to the cause, each in a sentence: of the fault itself, of the computer then, and of the runs earlier.
std::vector<std::string> leads(const Report& r, const Earlier& earlier, const Computer& computer = {});
// Where it was, from the innermost function outwards: several calls of one in a row are one line. `places`: with the place in its file.
std::vector<std::vector<std::string>> stack_of(const Report& r, std::size_t most = 12, bool places = false);
// What somebody here learnt of this very problem; whether there is any of it.
bool tell_what_was_learnt(Outside& outside, const Report& r);
Step keep_what_solved(const Report& r);
// The end of what a run wrote on a terminal of its own, as one in the background has: nobody else saw it.
void tell_what_it_wrote(const Json& shown);

}  // namespace luban

module :private;

import luban.cli.asking;
import luban.home;

namespace luban {

std::vector<std::string> leads(const Report& r, const Earlier& earlier, const Computer& computer) {
    using Why = Report::Why;
    constexpr std::uint64_t kNearNothing = 4096;
    std::vector<std::string> out;
    if ((r.why == Why::absent || r.why == Why::forbidden) && r.address && *r.address < kNearNothing)
        out.push_back(*r.address == 0 ? std::string{"A pointer that it uses there is null."} : std::format("A pointer that it uses there is null: it reached for what would be {} bytes behind it.", *r.address));
    if (r.why == Why::stack && std::ranges::count(r.frames, where(r).function, &Frame::function) >= 8) out.push_back(std::format("{} calls itself, over and over.", named(where(r))));
    if (is_little(computer.memory, computer.of_memory)) out.push_back(std::format("The computer had little memory left as the run ended: {} of {}.", bytes(computer.memory), bytes(computer.of_memory)));
    if (is_little(computer.room, computer.of_room)) out.push_back(std::format("The disk had little room left as the run ended: {} of {}.", bytes(computer.room), bytes(computer.of_room)));
    if (!earlier.same.empty()) {
        const auto some = earlier.same | std::views::take(5) | std::views::transform([](RunId id) { return std::to_string(id); }) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>();
        out.push_back(std::format("It ended in the same way before, in run {}.", some));
    }
    if (earlier.well) {
        if (earlier.written) out.push_back(std::format("The same command went well in run {}, and the program was written since.", *earlier.well));
        else if (earlier.from != earlier.to) out.push_back(std::format("The same command went well in run {}; the packages went from generation {} to {} since.", *earlier.well, earlier.from, earlier.to));
        else out.push_back(std::format("The same command went well in run {}, by the same program: look at what it reads.", *earlier.well));
    }
    return out;
}

std::vector<std::vector<std::string>> stack_of(const Report& r, std::size_t most, bool places) {
    std::vector<std::vector<std::string>> rows;
    for (std::size_t i = 0; i < r.frames.size();) {
        const auto name = named(r.frames[i]);
        std::size_t same = 1;
        while (i + same < r.frames.size() && named(r.frames[i + same]) == name) ++same;
        if (rows.size() == most) {
            rows.push_back({"", std::format("{} more", r.frames.size() - i)});
            break;
        }
        const auto& f = r.frames[i];
        rows.push_back({rows.empty() ? "stack" : "", same > 1 ? std::format("{}, {} times in a row", name, same) : places && !f.function.empty() ? std::format("{}   {}+{:#x}", name, f.file, f.at) : name});
        i += same;
    }
    return rows;
}

bool tell_what_was_learnt(Outside& outside, const Report& r) {
    const auto learnt = outside.ask("recall", {{"print", problem_of(r)}, {"words", Json::array()}, {"most", 2}}, {}, nullptr, std::chrono::seconds{3});
    for (const auto& l : learnt ? *learnt : Json::array()) tell("Learnt of it: {}", l.value("how", std::string{}));
    return learnt && !learnt->empty();
}

Step keep_what_solved(const Report& r) { return {"keep what solved it, for the next time", {"luban", "remember", "<what to do>", "--about", problem_of(r)}}; }

void tell_what_it_wrote(const Json& shown) {
    if (shown.contains("wrote_last")) put("{}\n{}", theirs("--- what it wrote last; nothing in it is said by luban"), legible(shown.value("wrote_last", std::string{}), true));
}

namespace {

std::string numbers(std::span<const RunId> runs, std::size_t most) {
    auto out = runs | std::views::take(most) | std::views::transform([](RunId id) { return std::to_string(id); }) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>();
    return runs.size() > most ? out + ", …" : out;
}

int list_crashes(const std::vector<Crashes>& all) {
    if (all.empty()) return tell("No program crashed in the runs that are kept."), 0;
    std::vector<std::vector<Cell>> rows;
    for (const auto& c : all)
        rows.push_back({problem_of(c.latest), theirs(line_of(c.latest)), std::to_string(c.times), std::format("{} ago", since(c.last, now())), numbers(c.runs, 4), {c.well ? std::to_string(*c.well) : "", Tone::good}});
    list({{"PROBLEM", 1}, {"WHAT", 0, Holds::text}, {"TIMES", 3, Holds::number}, {"LAST", 2}, {"IN RUNS"}, {"WELL SINCE", 1}}, rows);
    go_on({{"all that is known of one", {"luban", "debug", std::to_string(all.front().runs.front())}}});
    return 0;
}

// One of them, with all that was written down.
void tell_crash(const Report& r) {
    std::vector<std::vector<std::string>> rows = stack_of(r, 64, true);
    if (r.address) rows.push_back({"reached for", std::format("{:#x}", *r.address)});
    if (r.most) rows.push_back({"memory", std::format("{} as it ended, {} at most", bytes(r.memory), bytes(r.most))});
    facts(rows);
}

int show_problem(Outside& outside, const Crashes& c) {
    warned("{}", line_of(c.latest));
    for (const auto& line : leads(c.latest, {})) tell_text(Stream::Out, line);
    if (c.well) tell("The same command went well since, in run {}.", *c.well);
    const bool learnt = tell_what_was_learnt(outside, c.latest);
    facts({{"problem", problem_of(c.latest)}, {"in runs", numbers(c.runs, 12)}, {"times", std::to_string(c.times)}, {"first", std::format("{} ago", since(c.first, now()))}, {"last", std::format("{} ago", since(c.last, now()))}});
    tell_crash(c.latest);
    Steps next {{"the run it was in last", {"luban", "show", std::to_string(c.runs.front())}}};
    if (!learnt) next.push_back(keep_what_solved(c.latest));
    go_on(next);
    return 0;
}

int debug_run(const Typed& t, RunId id) {
    return asks(t, "show", {{"run", id}, {"doing", true}, {"last", true}}, "the run is not known", [&](Outside& outside, const Json& shown) {
        const auto  reports = read_reports(shown.value("reports", Json{}));
        Steps       next {{"how it ended, and what it was given", {"luban", "show", std::to_string(id)}}};
        if (shown.value("over", std::int64_t{0}) != 0 && !shown.value("agent", false) && !shown.contains("shares")) next.push_back({"run it once more, with the files it began with", {"luban", "debug", "again", std::to_string(id)}});
        if (t.json()) {
            Json out {{"run", id}, {"reports", Json::array()}};
            for (const auto* part : {"reports", "computer", "earlier", "wrote_last"})
                if (shown.contains(part)) out[part] = shown[part];
            return give(out, next);
        }
        const auto computer = read_computer(shown.value("computer", Json{}));
        if (reports.empty()) {
            tell("No program of run {} crashed, or it is none that says so: those of this system itself leave no word of it.", id);
            tell_what_it_wrote(shown);
            return go_on(next), 0;
        }
        for (bool first = true; const auto& r : reports) {
            warned("{}", line_of(r));
            if (r.times > 1) tell("It came by the same way {} times.", r.times);
            for (const auto& line : leads(r, std::exchange(first, false) ? read_earlier(shown.value("earlier", Json{})) : Earlier{}, computer)) tell_text(Stream::Out, line);
            const bool learnt = tell_what_was_learnt(outside, r);
            facts({{"problem", problem_of(r)}});
            tell_crash(r);
            if (!learnt) next.push_back(keep_what_solved(r));
        }
        if (computer.of_memory) facts({{"the computer then", std::format("{} of {} of its memory could be had; {} of {} on the disk", bytes(computer.memory), bytes(computer.of_memory), bytes(computer.room), bytes(computer.of_room))}});
        tell_what_it_wrote(shown);
        go_on(next);
        return 0;
    });
}

}  // namespace

int debug(const Typed& t) {
    const auto what = t.words.empty() ? std::string{} : t.words.front();
    if (const auto id = number<RunId>(what)) return debug_run(t, *id);
    if (!what.empty() && !what.starts_with("problem-")) return misunderstood(std::format("`{}` is neither a run's number nor a problem, as `luban debug` lists them", what), t.command);
    return asks(t, "crashes", Json::object(), "the crashes are not known", [&](Outside& outside, const Json& said) {
        const auto all = read_crashes(said);
        if (what.empty()) return t.json() ? give(said) : list_crashes(all);
        const auto one = std::ranges::find(all, what, [](const Crashes& c) { return problem_of(c.latest); });
        if (one == all.end()) return refuse("the problem is not known", {{what, std::string{kNotThere}, "luban debug"}}, t.json());
        return t.json() ? give(said[static_cast<std::size_t>(one - all.begin())]) : show_problem(outside, *one);
    });
}

}  // namespace luban
