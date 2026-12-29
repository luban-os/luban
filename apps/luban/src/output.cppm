// luban.cli.output: how the commands answer. A person reads lines, a program reads JSON of the same content; both are
// told what can be done next, as commands that can be given as they are; and a refusal says what is refused, why, and
// what would let it be done.
export module luban.cli.output;

import std;
export import luban.ipc.client;
export import luban.run.record;
export import luban.run.shown;

export namespace luban {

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
// Where systems are in a Linux of their own, a command about them is done by the luban there, for the person here. It is told the
// name of that environment by this variable (luban.cli.shared_linux).
inline constexpr std::string_view kThere = "LUBAN_THERE";
std::optional<std::string>        for_a_person_outside();
// An answer as a program reads it.
int give(Json answer, const Steps& next = {});

// ── words for a person ───────────────────────────────────────────────

// Rows with their columns beneath each other, each cell as it can be read.
void        table(std::vector<std::vector<std::string>> rows);
std::string since(std::int64_t from, std::int64_t to);
std::string count(std::size_t n, std::string_view one);    // `1 file`, `2 files`
std::string how(const Ending& ending);
// Who does it, without for whom: `agent dev`. A program is whoever's it is that started it.
std::string who_of(std::string_view actor);
std::string who_for_whom(std::string_view actor);    // `program make, for agent dev, for person me`
// What would run, as it was told (luban.provision.explained), and by what each part was decided; the status says whether it can.
int show_explained(const Record& record, const Json& told);
// Whether somebody is at the terminal who can be asked.
bool can_be_asked();
// One answer from whoever is at the terminal; nothing where nobody is.
std::optional<std::string> asked_here(std::string_view question);
// Whether they agree to it.
std::optional<bool> agreed_here(std::string_view question);

}  // namespace luban

module :private;

import luban.authority.verbs;
import mcpplibs.os.env;
import mcpplibs.os.terminal;
import openas;

namespace luban {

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
    if (r.state == State::asleep) out.push_back({"let it go on where it was", {"luban", "wake", id}});
    if (r.state == State::lost) out.push_back({"mark it as ended, once its programs are gone", {"luban", "stop", "--now", id}});
    else if (r.active()) out.push_back({"end it", {"luban", "stop", id}});
    if (r.waits()) {
        out.push_back({"see what it changed", {"luban", "diff", id}});
        out.push_back({"take that into the project", {"luban", "take", id}});
        out.push_back({"forget it", {"luban", "drop", id}});
    }
    if (r.can_be_undone(now())) out.push_back({"take back what was taken", {"luban", "take", "--undo", id}});
    return out;
}

int misunderstood(std::string_view what, std::string_view command) {
    std::println(std::cerr, "luban: {}", legible(what));
    std::println(std::cerr, "  luban {}", command.empty() ? std::string{"help"} : std::format("{} --help", command));
    return kNo;
}

std::optional<std::string> for_a_person_outside() {
    auto name = mcpplibs::os::env::get(kThere);
    return name && !name->empty() ? std::move(name) : std::nullopt;
}

int refuse(std::string_view what, const Problems& those, bool json) {
    auto why = those;
    // What is installed for it is installed there.
    if (const auto there = for_a_person_outside())
        for (auto& p : why)
            if (p.help.starts_with("xlings ")) p.help = std::format("luban run --in {} -- {}", *there, p.help);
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
    if (actor->kind == openas::Kind::program && !actor->via.empty()) return who_of(actor->via.back());
    const auto kind = std::string{openas::name(actor->kind)};
    return actor->name.empty() ? kind : std::format("{} {}", kind, actor->name);
}

std::string who_for_whom(std::string_view text) {
    const auto actor = openas::parse(text);
    if (!actor) return std::string{text};
    std::string out = std::format("{} {}", openas::name(actor->kind), actor->name);
    for (const auto& one : actor->via | std::views::reverse) out += ", for " + who_of(one);
    return out;
}

int show_explained(const Record& record, const Json& told) {
    table(shown_rows(record, told));
    for (const auto& n : record.notes) std::println("note: {}", line_of(n));
    if (told.contains("missing")) return refuse("this would not run", read_problems(told["missing"]), false);
    return 0;
}

std::string count(std::size_t n, std::string_view one) { return std::format("{} {}{}", n, one, n == 1 ? "" : "s"); }

bool can_be_asked() {
    using namespace mcpplibs::os;
    return terminal::interactive(terminal::stream::in) && terminal::interactive(terminal::stream::err);
}

std::optional<std::string> asked_here(std::string_view question) {
    if (!can_be_asked()) return std::nullopt;
    std::print(std::cerr, "{} ", question);
    std::cerr.flush();
    std::string word;
    if (!std::getline(std::cin, word)) return std::nullopt;
    if (word.ends_with('\r')) word.pop_back();    // a console may end a line with both, as Windows' does
    return word;
}

std::optional<bool> agreed_here(std::string_view question) {
    const auto word = asked_here(std::format("{} [y/N]", question));
    if (!word) return std::nullopt;
    return *word == "y" || *word == "Y" || *word == "yes";
}

}  // namespace luban
