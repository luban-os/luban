// luban.run.board: every run of a home as it is known now: its record, and what this program has of it beside that,
// first of all a hand on its programs. Two kinds of questions work on it, those of runs (luban.run.manager) and those of
// their files (luban.run.files); who may ask is luban.run.admission's.
export module luban.run.board;

import std;
export import luban.run.asking;
export import luban.run.home;
export import luban.run.proxy;
export import luban.run.record;
export import luban.run.table;
export import luban.journal;
export import luban.subos.core;
export import luban.xbus.node;

export namespace luban::run {

constexpr auto kUnspoken = std::chrono::seconds{10};    // what a guard is given until it speaks

// What this program has of a run beside its record.
struct Held {
    std::optional<subos::Unit> unit;       // where a unit can be given to another program, its guard gave it
    bool                       guarded { false };
    std::chrono::steady_clock::time_point patience { std::chrono::steady_clock::now() + kUnspoken };    // until its guard is missed
    std::vector<std::string>   variables;    // of one whose guard was started here, until its program has started
    Proxies                    proxies;      // the person's, for a run whose environment names hosts
    Problems                   refused;      // why the luban in its environment did not start its program
    std::set<std::string>      reached;      // the hosts it was connected to, each written down once
    std::vector<xbus::Call>    waiting;      // whoever wants to be told of its end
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

    // By this program's hand on the unit where it has one, which needs no guard; else by the guard's. Asking a
    // program to end is the guard's alone: it started the program.
    std::expected<void, std::string> act(RunId id, std::string_view what);
    Json                             use_of(RunId id);
    // Holds a run to what its own limit leaves beside those of the runs it asked for.
    std::expected<void, std::string> share_out(RunId id);
    // Another service: luban-init is asked for it when nobody answers, and again when it has gone.
    Answer ask_service(std::string_view service, std::string_view verb, const Json& with, Handles handles = {}, Handles* brought = nullptr);
};

std::string guard_of(RunId id);
std::string text_of(const Problems& problems);

}  // namespace luban::run

module :private;

import luban.run.services;
import luban.run.use;
import openbus;

namespace luban::run {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

std::string guard_of(RunId id) { return std::format("guard/{}", id); }

std::string text_of(const Problems& problems) {
    std::string out;
    for (const auto& p : problems) out += std::format("{}{} {}", out.empty() ? "" : "; ", p.where, p.what);
    return out;
}

void Board::change(RunId id, const std::function<void(Record&)>& what) {
    if (const auto written = table.change(id, what); !written)
        luban::journal::append(home.journal(), {.kind = luban::journal::Kind::Ops, .ts = {},
                                                 .fields = {{"run", id}, {"what", "not written"}, {"why", written.error()}}});
}

void Board::note(luban::journal::Kind kind, std::string_view what, const Record& r, Json more) const {
    Json fields {{"run", r.id}, {"actor", r.actor}, {"what", what}};
    if (r.parent) fields["parent"] = *r.parent;
    fields.update(more);
    luban::journal::append(home.journal(), {.kind = kind, .ts = {}, .fields = std::move(fields)});
}

std::expected<void, std::string> Board::act(RunId id, std::string_view what) {
    std::optional<subos::Unit> unit;
    {
        const std::scoped_lock one{lock};
        if (const auto it = held.find(id); it != held.end()) unit = it->second.unit;
    }
    if (unit && what != "ask") {
        const auto done = what == "pause" ? unit->pause() : what == "resume" ? unit->resume() : unit->stop();
        if (!done) return std::unexpected(done.error().what);
        return {};
    }
    const auto said = node->call(guard_of(id), Json{{"do", what}}.dump(), 10s);
    if (!said) return std::unexpected("its guard does not answer, and nothing else has a hand on its programs");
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
        if (!unit && !it->second.guarded) return nullptr;
    }
    if (!unit) {
        const auto said = node->call(guard_of(id), Json{{"do", "use"}}.dump(), 2s);
        if (!said) return nullptr;
        return answer_of(*said | std::views::join | std::ranges::to<std::string>()).value_or(nullptr);
    }
    return use_json(*unit);
}

std::expected<void, std::string> Board::share_out(RunId id) {
    std::uint64_t own = 0;
    std::optional<subos::Unit> unit;
    {
        const std::scoped_lock one{lock};
        const auto* r = table.find(id);
        if (!r || !r->active() || !r->environment.limits.memory_bytes) return {};
        own = *r->environment.limits.memory_bytes;
        for (const auto& other : table.all() | std::views::values)
            if (other.active() && other.parent == id) own -= std::min(own, other.environment.limits.memory_bytes.value_or(0));
        if (const auto it = held.find(id); it != held.end()) unit = it->second.unit;
    }
    // One that uses more than it would be left with is not ended for that.
    if (const auto use = use_of(id); use.is_object() && use.value("memory", std::uint64_t{0}) >= own)
        return std::unexpected(std::format("run {} uses {} bytes now, and would be left with {}", id, use.value("memory", std::uint64_t{0}), own));
    if (unit) {
        if (const auto done = unit->limit_memory(own); !done) return std::unexpected(done.error().what);
        return {};
    }
    const auto said = node->call(guard_of(id), Json{{"do", "limit"}, {"memory", own}}.dump(), 10s);
    if (!said) return std::unexpected("its guard does not answer");
    if (const auto done = answer_of(*said | std::views::join | std::ranges::to<std::string>()); !done) return std::unexpected(text_of(done.error()));
    return {};
}

Answer Board::ask_service(std::string_view service, std::string_view verb, const Json& with, Handles handles, Handles* brought) {
    const auto name = std::format("{}/{}", service, verb);
    const std::string called {run::service(service)->called};
    const auto body = with.dump(-1, ' ', false, Json::error_handler_t::replace);
    const auto until = Clock::now() + 10s;
    for (int attempt = 0;; ++attempt, std::this_thread::sleep_for(3ms)) {
        Handles lent;
        for (const auto& h : handles) lent.push_back(Handle::lent(h.value(), h.kind()));
        auto said = node->call_with(name, body, std::move(lent), kLong);
        if (said) return joined(*said, brought);
        const auto code = said.error().code;
        if ((code != openbus::ErrorCode::gone && code != openbus::ErrorCode::not_found) || (attempt >= 3 && Clock::now() > until))
            return refused(called, said.error().message, std::format("see the end of {}", home.journal().string()));
        if (const auto s = have_service(*node, service, 10s); !s) return refused(called, std::format("cannot be had: {}", s.error()));
    }
}

}  // namespace luban::run
