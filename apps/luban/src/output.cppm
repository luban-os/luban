// luban.cli.output: how the commands answer. A person reads lines, a program reads JSON of the same content; both are
// told what can be done next, as commands that can be given as they are; and a refusal says what is refused, why, and
// what would let it be done.
//
// What is said to a person is drawn by mcpplibs.cliui: with signs, colour and rows broken to the window at their terminal, and as plain
// lines of the same words anywhere else. What is given to be used further (a number, a key, a file's text) is given as it is (`put`).
// Where a program reads (`--json`), standard output has the answer or why there is none (docs/94-for-programs.md), and what a person
// would be told goes to standard error.
export module luban.cli.output;

import std;
import mcpplibs.cliui.screen;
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
// Whoever reads is at another node, where this one is called so (`luban at study ps`): what they do next is typed there.
void asked_from_elsewhere(std::string called);
std::string line_of(const Step& step);
std::string line_of(const subos::Problem& problem);
// `next` of an answer, as openas has it (6.6).
Json to_json(const Steps& steps);
Steps next_of(const Record& record);

// A command line that does not read, said with the help that is meant, and with the commands that may have been.
int misunderstood(std::string_view what, std::string_view command = {}, const std::vector<std::string>& near = {});
// Why something was not done; the status that says whether it waits for a word.
int refuse(std::string_view what, const Problems& why, bool json);
// Somebody was asked, and said no: that is the status, and a program is told it as why.
int not_agreed();
// Where systems are in a Linux of their own, a command about them is done by the luban there, for the person here. It is told the
// name of that environment by this variable (luban.cli.shared_linux).
inline constexpr std::string_view kThere = "LUBAN_THERE";
std::optional<std::string>        for_a_person_outside();
// An answer as a program reads it; and one that is there before the command ends, of that kind.
int  give(Json answer, const Steps& next = {});
void give_at_once(const Json& answer, std::string_view kind);

// ── what is said ─────────────────────────────────────────────────────

using Stream = mcpplibs::cliui::screen::Stream;

// Who reads what is said: a person; a program that wants the answer (`--json`), or each step before it as well (`--steps`), a line of
// JSON for each as openas has them (6.1).
enum class Reader : std::uint8_t { person, program, each_step };
// Before anything is said, and once all is done: the last line of `--steps` is the answer, with the status, which this returns.
void begin_to_speak(Reader reader);
int  end_with(int status);
bool a_program_reads();
// Whether a person reads Chinese here: for a text somebody brings in both (luban.tradeoff).
bool in_chinese_here();
bool each_step_is_read();
// Before another program writes here, and at the end: whether all that was said reached whoever reads it.
bool hand_over();
bool a_person_looks_on();
// What is said from here on is read at a terminal that whoever asked holds raw, where a line feed alone does not return.
void lines_return();

// In the language of the person who reads it (luban.cli.language): all below but `put` and what a program reads says it so by itself, and is
// given English.
std::string theirs(std::string_view text);
// What a question says, from what a service tells of it: `what`, and its sentences.
std::string asked_in(const Json& question);
// As it is, with nothing before or behind it.
void put_text(Stream to, std::string_view text);
// What somebody else wrote, whatever it says.
void quote(std::string_view text);
// It was done; it is so; something to know about it; what follows is about this.
void did_text(std::string_view text);
void tell_text(Stream to, std::string_view text);
void warned_text(Stream to, std::string_view text);
void heading_text(std::string_view text);
// Said beside the output of another program, on standard error: a line that says who says it, or, at a terminal, with the commands that
// follow beneath it.
void aside_text(std::string_view text, const Steps& next = {});
void noted(std::string_view text, bool with_the_answer = false);
// Whether something is so: that it is not is no failure of the command.
void answered(bool yes, std::string_view text);

template <class... A> void put(std::format_string<A...> f, A&&... a) { put_text(Stream::Out, std::format(f, std::forward<A>(a)...) + "\n"); }
inline void                put(Stream to, std::string_view text) { put_text(to, text); }
template <class... A> void did(std::format_string<A...> f, A&&... a) { did_text(std::format(f, std::forward<A>(a)...)); }
template <class... A> void tell(std::format_string<A...> f, A&&... a) { tell_text(Stream::Out, std::format(f, std::forward<A>(a)...)); }
template <class... A> void tell(Stream to, std::format_string<A...> f, A&&... a) { tell_text(to, std::format(f, std::forward<A>(a)...)); }
template <class... A> void warned(std::format_string<A...> f, A&&... a) { warned_text(Stream::Out, std::format(f, std::forward<A>(a)...)); }
template <class... A> void warned(Stream to, std::format_string<A...> f, A&&... a) { warned_text(to, std::format(f, std::forward<A>(a)...)); }
template <class... A> void heading(std::format_string<A...> f, A&&... a) { heading_text(std::format(f, std::forward<A>(a)...)); }
template <class... A> void aside(std::format_string<A...> f, A&&... a) { aside_text(std::format(f, std::forward<A>(a)...)); }

// What a command about one of several gives a program, as a part of the one answer there is for all of them, with its status.
std::pair<int, Json> told_by(const std::function<int()>& one);
bool                 is_a_part();    // whether what is given now is such a part

// What was not done, and why: each problem with what would let it be done.
void tell_why(std::string_view what, const Problems& problems);
// The commands that follow from it, the first of them where there are many.
void go_on(const Steps& next, std::size_t most = std::string_view::npos);
// While something is done: a step of it, and what is waited for now, until `waited`, with how much of it is done, 0 to 1, where that is
// known; `counted`: a person finds that in the text.
void step(std::string_view text);
void waits(std::string_view text, double part = -1, bool counted = false);
void waited();

// How a cell stands out: what it says is well; it failed; it waits for somebody; it matters least.
enum class Tone : std::uint8_t { plain, good, bad, waits, quiet };
struct Cell {
    std::string text;
    Tone        tone { Tone::plain };
    Cell(std::string is = {}, Tone stands = Tone::plain) : text(std::move(is)), tone(stands) {}
    Cell(const char* is) : text(is) {}
};
// What a column holds. `words` go on, and are cut where the row ends: they are whole where the one thing is shown. `text` is whole here
// alone, and goes on beneath itself.
enum class Holds : std::uint8_t { word, number, words, text };
// Where the window has no room for all, the columns that are looked for the least are not there: the greatest `seldom` goes first, and
// 0 never does.
struct Column {
    std::string name;
    int         seldom { 0 };
    Holds       holds { Holds::word };
};
// Things of one kind, a row for each at every width. Where no column has a name, there is no row of names.
void        list(const std::vector<Column>& columns, const std::vector<std::vector<Cell>>& rows);
// What is known of one thing: a word for each, and what it is. A row without a word goes on with the one before.
void        facts(const std::vector<std::vector<std::string>>& rows);
// A question, answered on the row it ends on.
void        ask(std::string_view question);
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
import luban.i18n;
import luban.cli.chinese_answers;
import luban.cli.command_tree;
import mcpplibs.cliui.block;
import mcpplibs.os.env;
import mcpplibs.os.terminal;
import openas;

namespace luban {

namespace ui = mcpplibs::cliui;
using ui::Mark;
using Kind = ui::screen::Kind;
using ui::prose::Role;

namespace {

Reader reads = Reader::person;

// Of `--steps`: how many there were, whether the last is still at work, and the answer, which is said at the end.
struct {
    std::size_t         count { 0 };
    bool                goes_on { false };
    std::optional<Json> answer;
} steps;

void say_line(const Json& line) {
    put("{}", line.dump(-1, ' ', false, Json::error_handler_t::replace));
}
void step_ends(bool well) {
    if (std::exchange(steps.goes_on, false)) say_line({{"kind", "phase"}, {"phase", std::to_string(steps.count)}, {"state", well ? "done" : "failed"}});
}

// Where a person is told something.
Stream to_a_person() { return a_program_reads() ? Stream::Err : Stream::Out; }

std::string named(std::string_view text) { return in_chinese_here() ? name_in_chinese(text) : std::string{text}; }

// Lines behind one mark. What is not luban's own words is made legible with them: a name can be anything.
void said(Stream to, Kind kind, Mark mark, std::string_view text, bool lines = false, Role role = Role::Plain) {
    if (to == Stream::Out) to = to_a_person();
    ui::screen::write(to, kind, ui::draw_lines(mark, legible(theirs(text), lines), ui::screen::room(to), role));
}

std::string called_there;    // luban.cli.output's `asked_from_elsewhere`; empty: whoever reads is here

// A step as whoever reads types it.
std::vector<std::string> typed(const Step& s) {
    auto words = s.words;
    if (!called_there.empty() && words.size() > 1 && words.front() == "luban" && words[1] != "at") words.insert_range(words.begin() + 1, std::array<std::string, 2>{"at", called_there});
    return words;
}

std::string drawn(const Steps& next, const ui::screen::Room& room) {
    const auto those = next | std::views::transform([](const Step& s) { return ui::Command{legible(line_of(s)), theirs(s.why)}; }) | std::ranges::to<std::vector>();
    return ui::draw(std::span<const ui::Command>(those), room);
}

// openas's word for why (6.3), so far as it can be told from the reasons.
std::string_view code_of(const Problems& why) {
    if (question_in(why) || std::ranges::any_of(why, [](const auto& p) { return p.what.starts_with("needs the owner's word, and nobody was asked"); })) return "needs-answer";
    if (std::ranges::any_of(why, [](const auto& p) { return p.what == kNotThere || p.what == "is not there"; })) return "not-found";
    if (why.size() == 1 && is_verb(why.front().where)) return "refused";
    return "failed";
}

// The help of a problem that is commands, `luban diff 1, luban drop 1`: each of them. None where it is a sentence.
Steps steps_in(const subos::Problem& problem) {
    Steps out;
    for (const auto part : problem.help | std::views::split(std::string_view{", "})) {
        const std::string_view one {part};
        if (!one.starts_with("luban ") || one.find_first_of("<\"',;") != one.npos) return {};
        out.push_back({problem.where, one | std::views::split(' ') | std::ranges::to<std::vector<std::string>>()});
    }
    return out;
}

}  // namespace

std::string theirs(std::string_view text) { return in_chinese_here() ? in_chinese(text) : std::string{text}; }

std::string asked_in(const Json& question) {
    if (in_chinese_here() && question.contains("in_sentences"))
        if (auto said = question_in_chinese(read_wording(question["in_sentences"])); said && !said->empty()) return *std::move(said);
    return question.value("what", std::string{});
}

void asked_from_elsewhere(std::string called) { called_there = std::move(called); }

std::string line_of(const Step& step) { return typed(step) | std::views::join_with(' ') | std::ranges::to<std::string>(); }

std::string line_of(const subos::Problem& p) {
    if (in_chinese_here()) return legible(std::format("{}{}{}", in_chinese(p.where, p.what), p.help.empty() ? "" : "：", steps_in(p).empty() ? in_chinese(p.help) : p.help));
    return legible(std::format("{} {}{}{}", p.where, p.what, p.help.empty() ? "" : ": ", p.help)); }

Json to_json(const Steps& steps) {
    Json out = Json::array();
    for (const auto& s : steps) out.push_back({{"why", s.why}, {"request", typed(s)}});
    return out;
}

Steps next_of(const Record& r) {
    const auto id = std::to_string(r.id);
    Steps out;
    if (r.active() && r.terminal && r.state == State::running) out.push_back({"see it at its terminal", {"luban", "attach", id}});
    if (r.state == State::paused) out.push_back({"let it go on", {"luban", "resume", id}});
    if (r.is_away()) out.push_back({"have it back", {"luban", "move", std::format("{}:{}", r.away->called, r.away->run)}});
    else if (r.state == State::asleep) out.push_back({"let it go on where it was", {"luban", "wake", id}});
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

int misunderstood(std::string_view what, std::string_view command, const std::vector<std::string>& near) {
    if (a_program_reads()) {
        Steps next;
        for (const auto& one : near) next.push_back({"it may have been meant", std::format("luban {}", one) | std::views::split(' ') | std::ranges::to<std::vector<std::string>>()});
        next.push_back({"every command, and what each does to the world", {"luban", "help", "--json"}});
        return give({{"why", to_json(Problems{{command.empty() ? "luban" : std::format("luban {}", command), std::string{what}, {}}})}, {"code", "invalid-argument"}}, next), kNo;
    }
    ui::Message said {.mark = Mark::Failed, .summary = legible(theirs(what))};
    for (const auto& one : near) {
        const auto* is = found(one.substr(0, one.find(" --")));
        said.next.push_back({std::format("luban {}", one), is ? std::string{i18n::tr(is->description)} : std::string{}});
    }
    said.next.push_back({std::format("luban {}", command.empty() ? std::string{"help"} : std::format("{} --help", command)), {}});
    ui::show(said, Kind::Message, Stream::Err);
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
    if (json || a_program_reads()) {
        Json  out {{"why", to_json(why)}, {"code", code_of(why)}};
        Steps next;
        for (const auto& p : why) next.append_range(steps_in(p));
        if (question) out["question"] = *question;
        if (!next.empty()) out["next"] = to_json(next);
        give(std::move(out));
    } else {
        tell_why(question ? "this needs a word first" : what, why);
    }
    return question ? kAsked : kNo;
}

int not_agreed() {
    if (a_program_reads()) give({{"why", to_json(Problems{{"this", "was asked of the person at the terminal, who said no", {}}})}, {"code", "refused"}});
    return kNo;
}

namespace {
Json* part = nullptr;
}

bool is_a_part() { return part != nullptr; }

std::pair<int, Json> told_by(const std::function<int()>& one) {
    Json       said;
    const auto before = std::exchange(part, &said);
    const auto status = one();
    part = before;
    return {status, std::move(said)};
}

int give(Json answer, const Steps& next) {
    if (!next.empty() && answer.is_object()) answer["next"] = to_json(next);
    if (part) return *part = std::move(answer), 0;
    if (each_step_is_read()) steps.answer = std::move(answer);
    else put("{}", answer.dump(-1, ' ', false, Json::error_handler_t::replace));
    return 0;
}

void give_at_once(const Json& answer, std::string_view kind) {
    if (each_step_is_read()) say_line({{"kind", "data"}, {"data_kind", kind}, {"data", answer}});
    else give(answer);
}

// ── what is said ─────────────────────────────────────────────────────

namespace {

void set_up_screen(std::function<void(Stream, std::string_view)> write) {
    auto setup = ui::screen::detect({.program = a_program_reads()});
    // The last column stays free: a row that reaches it is, for a Windows console, one that goes on in the next (mcpplibs/cliui#4).
    setup.size = [of = std::move(setup.size)] { auto size = of(); return --size.first, size; };
    setup.write = std::move(write);
    ui::screen::set_up(std::move(setup));
}

}  // namespace

void begin_to_speak(Reader reader) {
    reads = reader;
    set_up_screen({});
}
void lines_return() {
    set_up_screen([](Stream to, std::string_view text) {
        auto& out = to == Stream::Out ? std::cout : std::cerr;
        for (const char c : text) {
            if (c == '\n') out.put('\r');
            out.put(c);
        }
        out.flush();
    });
}
bool in_chinese_here() { return !a_program_reads() && i18n::language().starts_with("zh"); }
bool a_program_reads() { return reads != Reader::person; }
bool each_step_is_read() { return reads == Reader::each_step; }

// Without an answer another program had this one's output, and what is to be said was said there.
int end_with(int status) {
    if (!steps.answer) return status;
    step_ends(status == 0);
    say_line({{"kind", "result"}, {"exitCode", status}, {"answer", *std::exchange(steps.answer, std::nullopt)}});
    return status;
}

bool hand_over() {
    ui::screen::release();
    std::cout.flush();
    std::fflush(nullptr);
    return std::cout.good();
}

bool a_person_looks_on() { return ui::screen::room(Stream::Out).terminal; }

void put_text(Stream to, std::string_view text) { ui::screen::write(to, Kind::Text, text); }
void quote(std::string_view text) { ui::screen::write(to_a_person(), Kind::Step, ui::draw_lines(Mark::None, legible(text, true), ui::screen::room(to_a_person()))); }
void did_text(std::string_view text) { said(Stream::Out, Kind::Result, Mark::Done, text, true); }
void tell_text(Stream to, std::string_view text) { said(to, Kind::Step, Mark::None, text, true); }
void warned_text(Stream to, std::string_view text) { said(to, Kind::Result, Mark::Warn, text, true); }
void aside_text(std::string_view text, const Steps& next) {
    const auto room = ui::screen::room(Stream::Err);
    if (room.terminal && !next.empty()) return ui::screen::write(Stream::Err, Kind::Message, ui::draw_lines(Mark::Done, legible(theirs(text)), room) + drawn(next, room));
    const auto commands = next | std::views::transform([](const Step& s) { return line_of(s); }) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>();
    ui::screen::write(Stream::Err, Kind::Step, std::format("luban: {}{}{}\n", legible(theirs(text)), next.empty() ? "" : ": ", legible(commands)));
}
void noted(std::string_view text, bool with_the_answer) {
    if (each_step_is_read()) return say_line({{"kind", "notice"}, {"text", text}});
    warned_text(with_the_answer ? Stream::Out : Stream::Err, text);
}
void answered(bool yes, std::string_view text) { said(Stream::Out, Kind::Step, yes ? Mark::Done : Mark::Warn, text); }
void step(std::string_view text) {
    if (!each_step_is_read()) return said(Stream::Err, Kind::Step, Mark::None, text);
    step_ends(true);
    ++steps.count, steps.goes_on = true;
    say_line({{"kind", "phase"}, {"phase", std::to_string(steps.count)}, {"state", "begin"}, {"text", text}});
}
void waits(std::string_view text, double part, bool counted) {
    if (!each_step_is_read()) return ui::screen::status(std::format("{}{}", part >= 0 && !counted ? std::format("{:3.0f}%  ", part * 100) : std::string{}, legible(theirs(text))));
    Json line {{"kind", "progress"}, {"phase", std::to_string(steps.count)}, {"text", text}};
    if (part >= 0) line["percent"] = std::min(part, 1.0);
    say_line(line);
}
void waited() {
    if (!each_step_is_read()) ui::screen::live_end();
}

void heading_text(std::string_view text) {
    const auto room = ui::screen::room(to_a_person());
    ui::screen::write(to_a_person(), Kind::Message, ui::line(ui::lead(Mark::None, room), {{legible(theirs(text)), Role::Plain, true}}, room));
}

void tell_why(std::string_view what, const Problems& problems) {
    if (a_program_reads()) return static_cast<void>(refuse(what, problems, true));
    const auto to   = Stream::Err;
    const auto room = ui::screen::room(to);
    std::string            out = ui::draw_lines(question_in(problems) ? Mark::Warn : Mark::Failed, legible(theirs(what)), room);
    std::vector<ui::Command> next;
    for (const auto& p : problems) {
        out += ui::draw_lines(Mark::None, legible(in_chinese_here() ? in_chinese(p.where, p.what) : std::format("{} {}", p.where, p.what), true), room);
        if (p.help.empty()) continue;
        const auto those = steps_in(p);
        if (those.empty()) out += ui::draw_lines(Mark::None, legible(theirs(p.help), true), room, Role::Muted);
        for (const auto& one : those)
            if (const auto command = line_of(one); !std::ranges::contains(next, command, &ui::Command::command)) next.push_back({command, {}});
    }
    ui::screen::write(to, Kind::Message, out + ui::draw(std::span<const ui::Command>(next), room));
}

void go_on(const Steps& next, std::size_t most) {
    if (!next.empty()) ui::screen::write(to_a_person(), Kind::Message, drawn(next | std::views::take(most) | std::ranges::to<Steps>(), ui::screen::room(to_a_person())));
}

void list(const std::vector<Column>& columns, const std::vector<std::vector<Cell>>& rows) {
    constexpr int kOfWords = 20;    // columns, fewer than which say nothing of words that go on
    constexpr auto role = [](Tone t) { return t == Tone::good ? Role::Success : t == Tone::bad ? Role::Error : t == Tone::waits ? Role::Warn : t == Tone::quiet ? Role::Muted : Role::Plain; };
    ui::Rows out;
    for (const auto& c : columns) {
        const bool goes_on = c.holds == Holds::words || c.holds == Holds::text;
        out.columns.push_back({.overflow = c.holds == Holds::words ? ui::Overflow::Cut : c.holds == Holds::text ? ui::Overflow::Wrap : ui::Overflow::Keep, .right = c.holds == Holds::number, .rank = c.seldom, .least = goes_on ? kOfWords : 0});
        // Two of the names say one thing of a word, and another of what goes on.
        out.header.push_back(goes_on && c.name == "FOR" ? (in_chinese_here() ? named("FOR WHAT") : c.name) : goes_on && c.name == "WHEN" && in_chinese_here() ? named("WHEN TO USE") : named(c.name));
    }
    // What stands in these is luban's word; in every other it is somebody's.
    constexpr std::string_view ours[] = {"STATE", "WHAT IT IS", "STANDS", "NOW", "OUTCOME", "WHEN", "FOR HOW LONG", "LAST", "LAST USED", "BY ITSELF", "WITHOUT ASKING", "MADE"};
    if (std::ranges::all_of(out.header, &std::string::empty)) out.header.clear();
    for (const auto& row : rows) {
        ui::Row one;
        for (const auto& [cell, column] : std::views::zip(row, columns))
            one.cells.push_back({{legible(std::ranges::contains(ours, column.name) || (column.name == "FOR" && column.holds == Holds::word) ? named(cell.text) : cell.text), role(cell.tone)}});
        out.rows.push_back(std::move(one));
    }
    ui::show(out, Kind::Rows, to_a_person());
}

void facts(const std::vector<std::vector<std::string>>& rows) {
    std::vector<ui::Field> group;
    // How something stands is a word of luban's, and what somebody chose is as they wrote it; of the rest a sentence is known by its form.
    constexpr std::string_view ours[]      = {"state", "held by", "asked for by", "on the files of", "changes", "output", "systems", "xlings", "makes systems", "programs", "running", "network", "stays", "service"};
    constexpr std::string_view somebodys[] = {"command", "directory", "program", "who", "system", "through", "with marks in", "name", "called", "note", "purpose", "matter", "what", "agent", "value"};
    for (const auto& row : rows) {
        const auto& [label, value] = std::pair{row.front(), row.back()};
        // What luban says beside a name stands behind it, and no system's name has a space.
        const bool chosen = std::ranges::contains(somebodys, label) && !value.ends_with(')') && !(label == "system" && value.contains(' '));
        group.push_back({.label = legible(named(label)), .value = {{legible(std::ranges::contains(ours, label) ? named(value) : chosen ? value : theirs(value))}}});
    }
    ui::show(ui::Fields{.groups = {std::move(group)}}, Kind::Fields, to_a_person());
}

void ask(std::string_view question) {
    const auto room = ui::screen::room(Stream::Err);
    auto       text = ui::draw_lines(Mark::Next, theirs(question), room);
    while (text.ends_with('\n')) text.pop_back();
    ui::screen::ask(Stream::Err, text + " ");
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
    facts(shown_rows(record, told));
    for (const auto& n : record.notes) noted(line_of(n), true);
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
    ask(question);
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
