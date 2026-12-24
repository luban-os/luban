// luban.run.admission: which run a question is about, whose word it is, and what a run may be given. A program in a run
// is that run, by the door it came through; it reaches its own run and those it asked for, and what it was let; and a
// run never has more than the one that asked for it.
export module luban.run.admission;

import std;
export import luban.run.authority;
export import luban.run.board;
export import luban.run.choice;
import openas;

export namespace luban::run {

// Who asks: the run's actor, or the person whose home this is.
openas::Actor asker(const Board& board, From from);
// Whether a run is the asker's own: itself, one beneath it, or one it asked for beside itself; for a person, all that
// act for them.
bool is_own(const Board& board, RunId id, From from);
// What the runs that are active were passed on by whoever started them.
std::vector<Given> passed(const Board& board);

// The run a question is about, and whether it is the asker's own.
struct Meant {
    RunId id { 0 };
    bool  own { false };
};
std::expected<Meant, Problems> meant(const Board& board, const Json& with, From from);

// What a request comes to for whoever asks, with nothing written down and nobody asked, or every reason against it.
std::expected<Choice, Problems> chosen(const Board& board, const Request& request, From from);

struct Admitted {
    Record record;
    bool   again { false };    // it was asked before, and the answer did not arrive: it is this one
};
// The record of what is asked for, written down, or every reason against it. `by_luban`: it is luban that starts it, for
// an agent that is always there, and nobody's word is needed.
std::expected<Admitted, Problems> admitted(Board& board, Authority& authority, const Request& request, From from, bool by_luban = false);

// A run in a line, for whoever is to answer a question about it.
std::string line_of(const Record& record);

}  // namespace luban::run

module :private;

import luban.sha.sha256;
import mcpplibs.os.env;

namespace luban::run {

namespace {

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

openas::Actor asker(const Board& board, From from) {
    if (from) {
        const std::scoped_lock held{board.lock};
        if (const auto* r = board.table.find(*from))
            if (auto who = openas::parse(r->actor)) return std::move(*who);
        return {};
    }
    for (const auto name : {"USER", "LOGNAME", "USERNAME"})
        if (const auto value = mcpplibs::os::env::get(name); value && !value->empty()) return {openas::Kind::person, as_actors_name(*value), {}};
    return {openas::Kind::person, {}, {}};
}

bool is_own(const Board& board, RunId id, From from) {
    const std::scoped_lock held{board.lock};
    if (!from) {
        const auto* r   = board.table.find(id);
        const auto  who = r ? openas::parse(r->actor) : std::nullopt;
        return who && !who->via.empty() && openas::parse(who->via.front())->kind == openas::Kind::person;
    }
    for (const auto* r = board.table.find(id); r;) {
        if (r->id == *from) return true;
        const auto above = r->parent ? r->parent : r->beside;
        r = above ? board.table.find(*above) : nullptr;
    }
    return false;
}

std::vector<Given> passed(const Board& board) {
    std::vector<Given> out;
    const std::scoped_lock held{board.lock};
    for (const auto& r : board.table.all() | std::views::values)
        if (r.active())
            for (const auto& text : r.may)
                if (const auto who = openas::parse(r.actor); who)
                    if (auto grant = openas::parse_grant("agent:it=" + text)) {
                        grant->actor = *who;
                        out.push_back({std::move(*grant), Given::By::passed, 0});
                    }
    return out;
}

std::expected<Meant, Problems> meant(const Board& board, const Json& with, From from) {
    const auto it = with.find("run");
    if (it == with.end() || !it->is_number_unsigned()) return refused("the question", "names no run");
    const auto id = it->get<RunId>();
    {
        const std::scoped_lock held{board.lock};
        if (!board.table.find(id)) return refused(std::format("run {}", id), from ? std::string{kNotThere} : "is not there");
    }
    return Meant{id, is_own(board, id, from)};
}

std::string line_of(const Record& r) {
    std::string out = called(r.arguments.empty() ? r.path : r.arguments.front());
    for (const auto& a : r.arguments | std::views::drop(1)) out += " " + (a.contains('\n') || a.size() > 80 ? a.substr(0, std::min<std::size_t>(a.find('\n'), 60)) + "..." : a);
    if (out.size() > 160) out = out.substr(0, 157) + "...";
    return out;
}

std::expected<Choice, Problems> chosen(const Board& board, const Request& request, From from) {
    // Beside the one that asks, or for a person: in no other's environment.
    const bool beside = !from || request.beside;
    const std::scoped_lock held{board.lock};
    const Record* asks = from ? board.table.find(*from) : nullptr;
    if (!beside && !asks) return refused(std::format("run {}", *from), "is ending, and starts nothing new");
    const auto    mine = from ? board.table.family(*from) : std::vector<RunId>{};
    auto choice = choose(board.home, request, {.id = board.table.next(), .parent = beside ? nullptr : asks, .asker = beside ? asks : nullptr, .run = [&](RunId id) {
        return !from || std::ranges::contains(mine, id) ? board.table.find(id) : nullptr;
    }});
    if (choice && !beside)
        if (auto more = within_its_parents(board, *asks, *choice); !more.empty()) return std::unexpected(std::move(more));
    return choice;
}

std::expected<Admitted, Problems> admitted(Board& board, Authority& authority, const Request& request, From from, bool by_luban) {
    const auto who    = asker(board, from);
    const auto passes = passed(board);
    const bool beside = !from || request.beside;
    {
        const std::scoped_lock held{board.lock};
        if (!request.once.empty())
            for (const auto& r : board.table.all() | std::views::values)
                if (r.once == request.once && (r.parent == from || r.beside == from)) return Admitted{r, true};
        const Record* asks = from ? board.table.find(*from) : nullptr;
        if (from && (!asks || asks->state == State::stopping || !asks->active())) return refused(std::format("run {}", *from), "is ending, and starts nothing new");
    }
    for (const auto& text : request.may)
        if (!openas::parse_grant("agent:it=" + text)) return refused("may", std::format("`{}` does not read", text), "<effect>[@<verb>,...][#<place>,...], as in reversible@run.*#runs");

    auto choice = chosen(board, request, from);
    if (!choice) return std::unexpected(std::move(choice.error()));

    // One beside has what the owner could give it, so it is a thing of its own to ask: about this one, whose print is in
    // the place.
    const bool outside = from && request.beside;
    Act act {.verb = verb(outside ? "run.beside" : "run.start"), .place = {}, .own = !outside, .known = true};
    std::string what = std::format("start `{}` in {}, in {}", line_of(choice->record), choice->record.environment.name, choice->record.work);
    if (choice->agent) what += std::format(", as {}", *choice->agent);
    if (!act.own) {
        auto same = to_json(request);
        same.erase("once");
        luban::sha256::Hasher hash;
        const auto text = same.dump(-1, ' ', false, Json::error_handler_t::replace);
        hash.update(text.data(), text.size());
        act.place = std::format("{}/new/{}", at::runs, hash.hex_digest().substr(0, 32));
        what += ", beside and not within what asks for it";
    }
    if (auto may = by_luban ? std::expected<void, Problems>{} : authority.judge(act, who, passes, std::move(what), from); !may) return std::unexpected(std::move(may.error()));

    const std::scoped_lock held{board.lock};
    const Record* asks = from ? board.table.find(*from) : nullptr;
    if (choice->agent) {
        // One that has a name does one thing at a time.
        for (const auto& r : board.table.all() | std::views::values) {
            const auto one = openas::parse(r.actor);
            if (r.active() && one && one->kind == openas::Kind::agent && one->name == *choice->agent)
                return refused(std::format("agent {}", *choice->agent), std::format("is at work already, in run {}", r.id));
        }
    }
    if (!beside)
        if (auto more = within_its_parents(board, *asks, *choice); !more.empty()) return std::unexpected(std::move(more));
    // Whose system it is acts for nobody.
    const auto owner = read_may(board.home).transform([](const May& m) { return m.owner; }).value_or(openas::Actor{openas::Kind::person, {}, {}});
    const bool itself = !from && choice->agent && owner.kind == openas::Kind::agent && owner.name == *choice->agent;
    choice->record.id     = board.table.next();
    choice->record.actor  = itself ? openas::format(owner) : actor_of(*choice, request, asks);
    choice->record.asked  = now();
    choice->record.once   = request.once;
    choice->record.beside = request.beside ? from : std::nullopt;
    const auto added = board.table.add(std::move(choice->record));
    if (!added) return refused("the table of runs", added.error());
    board.held[*added];
    const auto record = *board.table.find(*added);
    board.note(luban::journal::Kind::Lifecycle, "asked", record, {{"program", record.arguments}, {"in", record.environment.name}});
    return Admitted{record};
}

}  // namespace luban::run
