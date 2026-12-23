// luban.run.admission: which run a question is about, and whether whoever asks may have it. A program in a run reaches
// its own run and those asked for beneath it, never has more than its run has, and does what a person's word lets it.
export module luban.run.admission;

import std;
export import luban.run.board;
import luban.run.choice;

export namespace luban::run {

using From = std::optional<RunId>;    // the run that asks; nothing: the person

// The run a question is about: one there is, and of a run that asks, itself or one beneath it.
std::expected<RunId, Problems> meant(const Board& board, const Json& with, From from);
struct Admitted {
    Record record;
    bool   again { false };    // it was asked before, and the answer did not arrive: it is this one
};
// The record of what is asked for, written down, or every reason against it.
std::expected<Admitted, Problems> admitted(Board& board, const Request& request, From from);
// Why a run may not have what it asks for, by the word of a person; most write none.
std::optional<subos::Problem> may_not(const Board& board, std::string_view asked, const Json& with, RunId from);

}  // namespace luban::run

module :private;

import luban.run.may;
import openas;

namespace luban::run {

namespace {

// What a program in a run asks for that does more than read, in openas's words.
struct Does {
    std::string_view asked, verb;
    openas::Effect   effect;
};
constexpr Does kDoes[] = {{"start", "run.start", openas::Effect::external},    {"stop", "run.stop", openas::Effect::irreversible},
                          {"pause", "run.pause", openas::Effect::reversible},  {"resume", "run.resume", openas::Effect::reversible},
                          {"merge", "run.take", openas::Effect::irreversible}, {"write", "run.take", openas::Effect::irreversible},
                          {"decide", "run.drop", openas::Effect::irreversible}, {"connect", "connect", openas::Effect::external}};

// What a run may use, those it asks for use of it. Under the lock.
Problems within_its_parents(const Board& board, const Record& parent, Choice& choice) {
    Problems wrong;
    auto& limits = choice.record.environment.limits;
    if (const auto all = parent.environment.limits.memory_bytes) {
        std::uint64_t given = 0;
        for (const auto& r : board.table.all() | std::views::values)
            if (r.active() && r.parent == parent.id) given += r.environment.limits.memory_bytes.value_or(0);
        const auto left = *all - std::min(*all, given);
        const bool said = limits.memory_bytes && choice.from.memory;
        if (!said) limits.memory_bytes = left / 2;
        if (*limits.memory_bytes == 0 || *limits.memory_bytes >= left)
            wrong.push_back({"limits.memory", std::format("is no less than what is left of run {}'s: {} bytes", parent.id, left), "state less, or wait for another of its runs to end"});
    }
    if (const auto all = parent.environment.limits.time) {
        const auto spent = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::milliseconds{parent.started ? now() - parent.started : 0});
        const auto left  = *all - std::min(*all, spent);
        const bool said  = limits.time && choice.from.time;
        if (!said) limits.time = left;
        if (left.count() <= 0 || *limits.time > left)
            wrong.push_back({"limits.time", std::format("is more than what is left of run {}'s: {} s", parent.id, left.count()), {}});
    }
    return wrong;
}

}  // namespace

std::expected<RunId, Problems> meant(const Board& board, const Json& with, From from) {
    const auto it = with.find("run");
    if (it == with.end() || !it->is_number_unsigned()) return refused("the question", "names no run");
    const auto id = it->get<RunId>();
    const std::scoped_lock held{board.lock};
    const bool there = board.table.find(id) && (!from || std::ranges::contains(board.table.family(*from), id));
    if (!there) return refused(std::format("run {}", id), from ? "is not one of this run's" : "is not there");
    return id;
}

std::expected<Admitted, Problems> admitted(Board& board, const Request& request, From from) {
    const std::scoped_lock held{board.lock};
    if (!request.once.empty())
        for (const auto& r : board.table.all() | std::views::values)
            if (r.once == request.once && r.parent == from) return Admitted{r, true};
    const Record* parent = from ? board.table.find(*from) : nullptr;
    if (from && (!parent || parent->state == State::stopping || !parent->active()))
        return refused(std::format("run {}", *from), "is ending, and starts nothing new");
    const auto mine = from ? board.table.family(*from) : std::vector<RunId>{};
    auto choice = choose(board.home, request, {.id = board.table.next(), .parent = parent, .run = [&](RunId id) {
        return !from || std::ranges::contains(mine, id) ? board.table.find(id) : nullptr;
    }});
    if (!choice) return std::unexpected(std::move(choice.error()));
    if (choice->agent) {
        // One that has a name does one thing at a time.
        for (const auto& r : board.table.all() | std::views::values) {
            const auto who = openas::parse(r.actor);
            if (r.active() && who && who->kind == openas::Kind::agent && who->name == *choice->agent)
                return refused(std::format("agent {}", *choice->agent), std::format("is at work already, in run {}", r.id));
        }
    }
    if (parent)
        if (auto more = within_its_parents(board, *parent, *choice); !more.empty()) return std::unexpected(std::move(more));
    choice->record.actor = actor_of(*choice, request, parent);
    choice->record.asked = now();
    choice->record.once  = request.once;
    const auto added = board.table.add(std::move(choice->record));
    if (!added) return refused("the table of runs", added.error());
    board.held[*added];
    const auto record = *board.table.find(*added);
    board.note(luban::journal::Kind::Lifecycle, "asked", record, {{"program", record.arguments}, {"in", record.environment.name}});
    return Admitted{record};
}

std::optional<subos::Problem> may_not(const Board& board, std::string_view asked, const Json& with, RunId from) {
    const auto does = std::ranges::find(kDoes, asked, &Does::asked);
    if (does == std::end(kDoes)) return std::nullopt;
    const auto may = read_may(board.home);
    if (!may) return may.error().front();
    if (!*may) return std::nullopt;
    const bool takes = asked == "decide" && with.value("outcome", std::string{}) == name_of(Outcome::taken);
    const std::scoped_lock held{board.lock};
    const auto& r = *board.table.find(from);
    auto no = refusal(**may, takes ? "run.take" : does->verb, does->effect, r.actor, with.value("host", std::string{}));
    if (no) board.note(luban::journal::Kind::Perm, "refused", r, {{"asked", does->verb}});
    return no;
}

}  // namespace luban::run
