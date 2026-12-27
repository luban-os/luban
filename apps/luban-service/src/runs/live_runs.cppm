// luban.service.runs.live_runs: every run of a home as it is known now: its record, and what this program has of it beside that,
// first of all a hand on its programs. Two kinds of questions work on it, those of runs (luban.service.runs.manager) and those of
// their files (luban.service.runs.files); who may ask is luban.service.runs.admission's.
export module luban.service.runs.live_runs;

import std;
export import luban.ipc.client;
export import luban.service.runs.gate;
export import luban.home;
export import luban.provision.proxy;
export import luban.run.record;
export import luban.run.table;
export import luban.journal;
export import luban.subos.core;
export import luban.xbus.node;

export namespace luban {

constexpr auto kUnspoken = std::chrono::seconds{10};    // what a supervisor is given until it speaks, where it is not seen from here

// The taking of another run's changes that a run was let make by the parts. One yes is one taking: from `meet`, by what
// merges, until it is written; after that only that it was taken. Another `meet` begins another.
struct Taking {
    RunId of { 0 };
    bool  written { false };
    // A yes for this part of a taking of `id`: what is left of it.
    void let(std::string_view part, RunId id) { *this = part == "decide" ? Taking{} : Taking{id, part == "write"}; }
    // Whether this part goes on from the yes there is, which it then uses as far.
    bool goes_on(std::string_view part, RunId id) {
        if (part == "meet" || of != id || (written && part != "decide")) return false;
        let(part, id);
        return true;
    }
};

// What this program has of a run beside its record.
struct Held {
    std::optional<subos::Unit> unit;       // where a unit can be given to another program, its supervisor gave it
    bool                       supervised { false };
    bool                       running { false };    // the run's own program has started, and not luban's in front of it alone
    std::chrono::steady_clock::time_point since {};  // that its supervisor holds it
    // Its supervisor is this program's to start, or was started here and has not ended: it speaks when its turn comes, which
    // among many that begin at once is late. Nothing where whoever asked starts it.
    std::shared_ptr<std::atomic<bool>> begun;
    // Its place among those that are started, until it runs. One that takes long, as where a large directory is recorded for the
    // first time, gives it back before: it keeps nobody waiting.
    Gate::Place                           place;
    std::chrono::steady_clock::time_point place_until {};
    std::chrono::steady_clock::time_point patience { std::chrono::steady_clock::now() + kUnspoken };    // until its supervisor is missed
    std::vector<std::string>   variables;    // of one whose supervisor was started here, until its program has started
    Proxies                    proxies;      // the person's, for a run that reaches hosts by luban's
    std::vector<std::string>   desktop;      // what their desktop is found by (luban.home.devices), for one that has devices of it
    Problems                   refused;      // why the luban in its environment did not start its program
    std::set<std::string>      reached;      // the hosts it asked for that are written down, each once
    std::shared_ptr<std::atomic<std::size_t>> users { std::make_shared<std::atomic<std::size_t>>(0) };    // its programs that have a device now
    std::shared_ptr<std::atomic<std::size_t>> questions { std::make_shared<std::atomic<std::size_t>>(0) };    // its programs asked and are not answered yet
    std::uint64_t              looks { 0 };  // the bytes of its memory limit that a look at its files has
    std::vector<xbus::Call>    waiting;      // whoever wants to be told of its end
    std::vector<xbus::Call>    starting;     // and that it has started, or will not
    std::optional<bool>        nothing;      // whether its supervisor, which looked, found nothing changed on its branches
    Taking                     taking;
    // One that is about to carry the run in the place of the one there is: what is held of it, until it does.
    std::shared_ptr<Held>      next;
    std::string                reference, belonging;    // of that one alone, as those of a record
    std::int64_t               started { 0 };

    // Of one that comes, whatever there was of the one before.
    void anew() {
        unit.reset(), nothing.reset(), next.reset();
        supervised = running = false;
        begun      = std::make_shared<std::atomic<bool>>(true);
        patience   = std::chrono::steady_clock::now() + kUnspoken;
        looks      = 0;
        place.reset(), variables.clear(), refused.clear();
    }
    // Its supervisor is given a time until it speaks: it may never come.
    void not_seen() {
        begun.reset();
        patience = std::chrono::steady_clock::now() + kUnspoken;
    }
    // Of the term that is meant.
    Held& of(std::uint64_t term, const Record& record) { return term != record.term && next ? *next : *this; }
};

class Board {
public:
    Board(Home its_home, Table its_table) : home(std::move(its_home)), table(std::move(its_table)) {}

    Home                        home;
    std::shared_ptr<xbus::Node> node;
    mutable std::mutex          lock;     // of what follows; not held while a run is acted on
    Table                       table;
    std::map<RunId, Held>       held;

    // Under the lock. A record that could not be written stays as this program knows it, and is written with the next
    // change.
    void change(RunId id, const std::function<void(Record&)>& what);
    void note(luban::journal::Kind kind, std::string_view what, const Record& record, Json more = Json::object()) const;

    // Once there is a way to a run's programs: its supervisor, which may not have come back to a manager that has just
    // started and is waited for as long as it is given; or, where that will do, this program's own hand on the unit,
    // returned.
    std::optional<subos::Unit> reached(RunId id, bool by_a_hand);
    // By this program's hand on the unit where it has one, which needs no supervisor; else by the supervisor's. Asking a
    // program to end is the supervisor's alone: it started the program.
    std::expected<void, std::string> act(RunId id, std::string_view what);
    // The name of the supervisor a run has now.
    std::string                      supervisor(RunId id) const;
    Json                             use_of(RunId id);
    // The run at the top that a run comes of: the one that asked for it, beneath or beside, and so on up.
    RunId at_the_top(RunId id) const;
    // Whether something that comes of the run at that top is at work.
    bool at_work(RunId top) const;
    // Under the lock. What of a run's memory limit is others' for the time being: of the runs it asked for, and of a look
    // at its files.
    std::uint64_t given(RunId id) const;
    // Holds a run to what its own limit leaves beside that. The supervisor sets it, which set the first one: a system may
    // let no other program set a limit of the unit afterwards (Windows).
    std::expected<void, std::string> share_out(RunId id);
    Answer ask_service(std::string_view service, std::string_view verb, const Json& with, Handles handles = {}, Handles* brought = nullptr) const {
        return luban::ask_service(*node, home, service, verb, with, std::move(handles), brought);
    }
};

}  // namespace luban

module :private;

import luban.secrets.unsaid;
import luban.run.usage;
import openbus;

namespace luban {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

void Board::change(RunId id, const std::function<void(Record&)>& what) {
    if (const auto written = table.change(id, what); !written)
        luban::journal::append(home.journal(), {.kind = luban::journal::Kind::Ops, .ts = {},
                                                 .fields = {{"run", id}, {"what", "not written"}, {"why", written.error()}}});
}

void Board::note(luban::journal::Kind kind, std::string_view what, const Record& r, Json more) const {
    Json fields {{"run", r.id}, {"actor", r.actor}, {"what", what}};
    if (r.parent) fields["parent"] = *r.parent;
    fields.update(all_without_secrets(home, std::move(more)));    // the words of a program may hold a key
    luban::journal::append(home.journal(), {.kind = kind, .ts = {}, .fields = std::move(fields)});
}

std::optional<subos::Unit> Board::reached(RunId id, bool by_a_hand) {
    std::optional<subos::Unit> unit;
    for (bool there = false; !there; std::this_thread::sleep_for(there ? 0ms : 10ms)) {
        const std::scoped_lock one{lock};
        const auto it = held.find(id);
        if (it != held.end() && by_a_hand) unit = it->second.unit;
        there = it == held.end() || unit || it->second.supervised || Clock::now() >= it->second.patience;
    }
    return unit;
}

std::string Board::supervisor(RunId id) const {
    const std::scoped_lock one{lock};
    const auto* r = table.find(id);
    return supervisor_of(id, r ? r->term : 1);
}

std::expected<void, std::string> Board::act(RunId id, std::string_view what) {
    if (auto unit = reached(id, what != "ask")) {
        const auto done = what == "pause" ? unit->pause() : what == "resume" ? unit->resume() : unit->stop();
        if (!done) return std::unexpected(done.error().what);
        return {};
    }
    const auto said = node->call(supervisor(id), Json{{"do", what}}.dump(), 10s);
    if (!said) return std::unexpected("its supervisor does not answer, and nothing else has a hand on its programs");
    if (const auto done = answer_of(*said | std::views::join | std::ranges::to<std::string>()); !done)
        return std::unexpected(text_of(done.error()));
    return {};
}

Json Board::use_of(RunId id) {
    std::optional<subos::Unit> unit;
    {
        const std::scoped_lock one{lock};
        const auto it = held.find(id);
        if (it == held.end()) return nullptr;
        unit = it->second.unit;
        if (!unit && !it->second.supervised) return nullptr;
    }
    if (!unit) {
        const auto said = node->call(supervisor(id), Json{{"do", "use"}}.dump(), 2s);
        if (!said) return nullptr;
        return answer_of(*said | std::views::join | std::ranges::to<std::string>()).value_or(nullptr);
    }
    return use_json(*unit);
}

RunId Board::at_the_top(RunId id) const {
    const std::scoped_lock one{lock};
    for (const auto* r = table.find(id); r;) {
        const auto  above = r->parent ? r->parent : r->beside;
        const auto* next  = above ? table.find(*above) : nullptr;
        if (!next) return r->id;
        r = next;
    }
    return id;
}

bool Board::at_work(RunId top) const {
    std::vector<RunId> active;
    {
        const std::scoped_lock one{lock};
        for (const auto& r : table.all() | std::views::values)
            if (r.active()) active.push_back(r.id);
    }
    return std::ranges::any_of(active, [&](RunId id) { return at_the_top(id) == top; });
}

std::uint64_t Board::given(RunId id) const {
    const auto    it  = held.find(id);
    std::uint64_t all = it == held.end() ? 0 : it->second.looks;
    for (const auto& other : table.all() | std::views::values)
        if (other.carried() && other.parent == id) all += other.environment.limits.memory_bytes.value_or(0);
    return all;
}

std::expected<void, std::string> Board::share_out(RunId id) {
    std::uint64_t own = 0;
    {
        const std::scoped_lock one{lock};
        const auto* r = table.find(id);
        if (!r || !r->carried() || !r->environment.limits.memory_bytes) return {};
        own = *r->environment.limits.memory_bytes;
        own -= std::min(own, given(id));
    }
    // One that uses more than it would be left with is not ended for that.
    if (const auto use = use_of(id); use.is_object() && use.value("memory", std::uint64_t{0}) >= own)
        return std::unexpected(std::format("run {} uses {} bytes now, and would be left with {}", id, use.value("memory", std::uint64_t{0}), own));
    static_cast<void>(reached(id, false));
    const auto said = node->call(supervisor(id), Json{{"do", "limit"}, {"memory", own}}.dump(), 10s);
    if (!said) return std::unexpected("its supervisor does not answer");
    if (const auto done = answer_of(*said | std::views::join | std::ranges::to<std::string>()); !done) return std::unexpected(text_of(done.error()));
    return {};
}

}  // namespace luban
