// luban.run.telling: how the commands answer. A person reads lines, a program reads JSON of the same content; both are
// told what can be done next, as commands that can be given as they are; and a refusal says what is refused, why, and
// what would let it be done.
export module luban.run.telling;

import std;
export import luban.run.asking;
export import luban.run.record;

export namespace luban::run {

// The statuses of a command that is not `run`: it failed; it waits for somebody's word (openas 6.2).
inline constexpr int kNo = 1, kAsked = 2;

// What can be done next: why, and the words of the command.
struct Step {
    std::string              why;
    std::vector<std::string> words;
};
using Steps = std::vector<Step>;
std::string line_of(const Step& step);
std::string line_of(const subos::Problem& problem);
// `next` of an answer, as openas has it (6.6).
Json to_json(const Steps& steps);
Steps next_of(const Record& record);

// A command line that does not read, said with the help that is meant.
int misunderstood(std::string_view what, std::string_view command = {});
// Why something was not done; the status that says whether it waits for a word.
int refuse(std::string_view what, const Problems& why, bool json);
// An answer as a program reads it.
int give(Json answer, const Steps& next = {});

// ── words for a person ───────────────────────────────────────────────

// Rows with their columns beneath each other, each cell as it can be read.
void        table(std::vector<std::vector<std::string>> rows);
std::string bytes(std::uint64_t n);
std::string since(std::int64_t from, std::int64_t to);
std::string how(const Ending& ending);
// Who does it, without for whom: `agent dev`.
std::string who_of(std::string_view actor);
// In at most so many bytes, on one line.
std::string in_short(std::string_view text, std::size_t most);
// What a program is started through: its own runner first.
std::string by_names(std::span<const Through> through);
// What would run, as it was told (luban.run.explained), and by what each part was decided; the status says whether it can.
int show_explained(const Record& record, const Json& told);
// One answer from whoever is at the terminal; nothing where nobody is.
std::optional<std::string> asked_here(std::string_view question);

}  // namespace luban::run

module :private;

import luban.run.verbs;
import mcpplibs.os.terminal;
import openas;

namespace luban::run {

namespace {

// openas's word for why (6.3), so far as it can be told from the reasons.
std::string_view code_of(const Problems& why) {
    if (question_in(why)) return "needs-answer";
    if (std::ranges::any_of(why, [](const auto& p) { return p.what == kNotThere; })) return "not-found";
    if (why.size() == 1 && is_verb(why.front().where)) return "refused";
    return "failed";
}

// The help of a problem that is a command.
std::optional<Step> step_in(const subos::Problem& problem) {
    if (!problem.help.starts_with("luban ")) return std::nullopt;
    if (problem.help.find_first_of("<\"',;") != problem.help.npos) return std::nullopt;
    return Step{problem.where, problem.help | std::views::split(' ') | std::ranges::to<std::vector<std::string>>()};
}

// Where a place comes from, for a person.
std::string from_where(const subos::Place& p) {
    const auto rest = p.from.substr(p.from.find(':') + 1);
    if (p.from.starts_with("xfs:")) return "a branch of it";
    if (p.from.starts_with("own:")) return "the run's own";
    if (p.from.starts_with("apart:")) return "what is written goes with the run";
    if (p.from.starts_with("empty:")) return "nothing is in it";
    if (p.from.starts_with("luban:")) return "the way to luban";
    return rest == p.at ? "" : rest;
}

}  // namespace

std::string line_of(const Step& step) { return step.words | std::views::join_with(' ') | std::ranges::to<std::string>(); }

std::string line_of(const subos::Problem& p) { return legible(std::format("{} {}{}{}", p.where, p.what, p.help.empty() ? "" : ": ", p.help)); }

Json to_json(const Steps& steps) {
    Json out = Json::array();
    for (const auto& s : steps) out.push_back({{"why", s.why}, {"request", s.words}});
    return out;
}

Steps next_of(const Record& r) {
    const auto id = std::to_string(r.id);
    Steps out;
    if (r.active() && r.terminal && r.state == State::running) out.push_back({"see it at its terminal", {"luban", "attach", id}});
    if (r.state == State::paused) out.push_back({"let it go on", {"luban", "resume", id}});
    if (r.state == State::lost) out.push_back({"mark it as ended, once its programs are gone", {"luban", "stop", "--now", id}});
    else if (r.active()) out.push_back({"end it", {"luban", "stop", id}});
    if (r.waits()) {
        out.push_back({"see what it changed", {"luban", "diff", id}});
        out.push_back({"take that into the project", {"luban", "take", id}});
        out.push_back({"forget it", {"luban", "drop", id}});
    }
    return out;
}

int misunderstood(std::string_view what, std::string_view command) {
    std::println(std::cerr, "luban: {}", legible(what));
    if (!command.empty()) std::println(std::cerr, "  luban {} --help", command);
    return kNo;
}

int refuse(std::string_view what, const Problems& why, bool json) {
    const auto question = question_in(why);
    if (json) {
        Json  out {{"why", to_json(why)}, {"code", code_of(why)}};
        Steps next;
        for (const auto& p : why)
            if (auto step = step_in(p)) next.push_back(std::move(*step));
        if (question) out["question"] = *question;
        if (!next.empty()) out["next"] = to_json(next);
        std::println("{}", out.dump(-1, ' ', false, Json::error_handler_t::replace));
    } else {
        say(question ? "this needs a word first" : what, why);
    }
    return question ? kAsked : kNo;
}

int give(Json answer, const Steps& next) {
    if (!next.empty() && answer.is_object()) answer["next"] = to_json(next);
    std::println("{}", answer.dump(-1, ' ', false, Json::error_handler_t::replace));
    return 0;
}

void table(std::vector<std::vector<std::string>> rows) {
    std::vector<std::size_t> width;
    for (auto& row : rows)
        for (std::size_t c = 0; c < row.size(); ++c) {
            if (c == width.size()) width.push_back(0);
            row[c]   = legible(row[c]);
            width[c] = std::max(width[c], row[c].size());
        }
    for (const auto& row : rows) {
        std::string line;
        for (std::size_t c = 0; c < row.size(); ++c) line += std::format("{:<{}}", row[c], c + 1 == row.size() ? 0 : width[c] + 2);
        while (line.ends_with(' ')) line.pop_back();
        std::println("{}", line);
    }
}

std::string bytes(std::uint64_t n) {
    constexpr std::string_view unit = "BKMGT";
    double value = static_cast<double>(n);
    std::size_t i = 0;
    for (; value >= 1000 && i + 1 < unit.size(); ++i) value /= 1024;
    return i == 0 ? std::format("{}B", n) : value < 10 ? std::format("{:.1f}{}", value, unit[i]) : std::format("{:.0f}{}", value, unit[i]);
}

std::string since(std::int64_t from, std::int64_t to) {
    const auto s = std::max<std::int64_t>(0, (to - from) / 1000);
    if (s < 60) return std::format("{}s", s);
    if (s < 3600) return std::format("{}m", s / 60);
    if (s < 48 * 3600) return std::format("{}h", s / 3600);
    return std::format("{}d", s / 86400);
}

std::string how(const Ending& e) {
    switch (e.how) {
        case How::returned: return std::format("returned {}", e.status);
        case How::refused: return "not started";
        case How::memory: return "ended: past its memory";
        case How::time: return "ended: past its time";
        case How::terminated: return "ended";
        case How::not_known: break;
    }
    return "ended, how is not known";
}

std::string who_of(std::string_view text) {
    const auto actor = openas::parse(text);
    if (!actor) return std::string{text};
    const auto kind = std::string{openas::name(actor->kind)};
    return actor->name.empty() || actor->kind == openas::Kind::program ? kind : std::format("{} {}", kind, actor->name);
}

std::string in_short(std::string_view text, std::size_t most) {
    std::string out {text.substr(0, text.find_first_of("\r\n"))};
    const bool  cut = out.size() < text.size() || out.size() > most;
    if (!cut) return out;
    auto end = std::min(out.size(), most > 3 ? most - 3 : 0);
    while (end > 0 && end < out.size() && (static_cast<unsigned char>(out[end]) & 0xc0) == 0x80) --end;
    return out.substr(0, end) + "...";
}

std::string by_names(std::span<const Through> through) {
    return through | std::views::transform([](const Through& t) { return std::format("{}  ({})", t.name, t.command | std::views::join_with(' ') | std::ranges::to<std::string>()); })
         | std::views::join_with(std::string_view{", then "}) | std::ranges::to<std::string>();
}

int show_explained(const Record& record, const Json& told) {
    const auto& e  = record.environment;
    const auto  by = [&](const char* word) { return told["by"].value(word, "the run it is asked for in"); };
    std::vector<std::vector<std::string>> rows {{"program", record.path}, {"in", std::format("{}  ({})", e.name, by("in"))}, {"files", std::format("{}  ({})", record.files, by("files"))}};
    for (std::string_view head = "marks for secrets in"; const auto& one : record.hide_secrets_in) rows.push_back({std::string{std::exchange(head, "")}, one});
    if (!record.through.empty()) rows.insert(rows.begin() + 1, {"through", by_names(record.through)});
    if (told["by"].contains("as")) rows.push_back({"as", std::format("{}  ({})", told.value("as", std::string{}), by("as"))});
    else rows.push_back({"agent", std::format("{}  ({})", record.agent ? "a new one" : "no", by("agent"))});
    if (e.limits.memory_bytes) rows.push_back({"memory", std::format("{}  ({})", bytes(*e.limits.memory_bytes), by("memory"))});
    if (e.limits.time) rows.push_back({"time", std::format("{} s  ({})", e.limits.time->count(), by("time"))});
    for (std::string_view head = "finds"; const auto& p : e.places) {
        const auto from = from_where(p);
        rows.push_back({std::string{std::exchange(head, "")}, std::format("{}  {}{}", p.at, p.write ? "read and written" : "read", from.empty() ? "" : ": " + from)});
    }
    if (e.isolation != subos::Isolation::agreed) rows.push_back({"", "nothing else"});
    rows.push_back({"network", e.network == subos::Network::all ? "all of it" : e.network == subos::Network::none ? "none"
                                                                              : e.hosts | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()});
    table(rows);
    for (const auto& n : record.notes) std::println("note: {}", line_of(n));
    if (told.contains("missing")) return refuse("this would not run", read_problems(told["missing"]), false);
    return 0;
}

std::optional<std::string> asked_here(std::string_view question) {
    using namespace mcpplibs::os;
    if (!terminal::interactive(terminal::stream::in) || !terminal::interactive(terminal::stream::err)) return std::nullopt;
    std::print(std::cerr, "{} ", question);
    std::cerr.flush();
    std::string word;
    if (!std::getline(std::cin, word)) return std::nullopt;
    return word;
}

}  // namespace luban::run
