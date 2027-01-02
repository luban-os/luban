// luban.run.doing: what a run does at this moment, or what it waits for: the first thing whoever looks at it wants to know. It is
// told from what is known without asking the run's programs: its record, the questions that wait, the hosts it is connected to by
// luban, and what it used in a short while.
export module luban.run.doing;

import std;
import luban.run.record;

export namespace luban {

// What was seen beside the record. Times are milliseconds since 1970, but for `silent`: how long ago it was that a host was told something.
struct Question_of { std::uint32_t id { 0 }; RunId run { 0 }; std::int64_t asked { 0 }; };
struct Host_of { std::string name; bool connecting { false }; std::chrono::milliseconds silent {}; };
struct Used { std::chrono::milliseconds processor {}, within {}; };
struct Seen {
    std::vector<Question_of>   questions {};    // that wait, of the run and of those beneath it
    std::vector<Host_of>       hosts {};        // that were told something and have not answered yet
    std::optional<std::uint64_t> memory {};
    std::optional<Used>        used {};
};

struct Doing {
    enum class Is : std::uint8_t { prepares, asks, paused, rests, moves, full, waits, computes, quiet, ends } is { Is::quiet };
    std::uint32_t question { 0 };          // asks
    RunId         run { 0 };               // ... and where: of this one, or of one beneath it
    std::string   host {};                 // waits; or the node it moves to
    bool          connecting { false };
    std::int64_t  lasts { 0 };             // milliseconds of it, where it is known
    std::uint64_t memory { 0 }, most { 0 };
    double        processors { 0 };        // computes: on how many
    bool operator==(const Doing&) const = default;
};

// Nothing of a run that is over or lost, about which its record says all there is.
std::optional<Doing> doing_of(const Record& record, const Seen& seen, std::int64_t now);

Json                 to_json(const Doing& doing);
std::optional<Doing> read_doing(const Json& json);

}  // namespace luban

module :private;

namespace luban {

namespace {

constexpr std::array<std::string_view, 10> kIs {"prepares", "asks", "paused", "rests", "moves", "full", "waits", "computes", "quiet", "ends"};
constexpr std::chrono::milliseconds kSilent {1000};    // a host that answers sooner keeps nobody waiting
constexpr double kBusy = 0.05, kFull = 0.95;           // of a processor; of the memory it may have

}  // namespace

std::optional<Doing> doing_of(const Record& r, const Seen& seen, std::int64_t now) {
    using Is = Doing::Is;
    if (!r.active() || r.state == State::lost) return std::nullopt;
    if (r.away) return Doing{.is = Is::moves, .host = r.away->called};
    if (r.state == State::preparing) return Doing{.is = Is::prepares, .lasts = now - r.asked};
    if (r.state == State::paused) return Doing{.is = Is::paused};
    if (r.state == State::asleep) return Doing{.is = Is::rests};
    if (r.state == State::stopping) return Doing{.is = Is::ends};
    // A question is the person's to answer, so it comes before all that goes on by itself; the one that waits longest, and its own first.
    if (!seen.questions.empty()) {
        const auto& q = std::ranges::min(seen.questions, {}, [&](const auto& one) { return std::pair{one.run != r.id, one.asked}; });
        return Doing{.is = Is::asks, .question = q.id, .run = q.run, .lasts = now - q.asked};
    }
    if (const auto most = r.environment.limits.memory_bytes; most && seen.memory && static_cast<double>(*seen.memory) >= kFull * static_cast<double>(*most))
        return Doing{.is = Is::full, .memory = *seen.memory, .most = *most};
    const auto processors = seen.used && seen.used->within.count() > 0 ? static_cast<double>(seen.used->processor.count()) / static_cast<double>(seen.used->within.count()) : 0.0;
    const Doing computes {.is = Is::computes, .processors = processors};
    if (processors >= 0.5) return computes;
    if (!seen.hosts.empty())
        if (const auto& h = std::ranges::max(seen.hosts, {}, &Host_of::silent); h.silent >= kSilent)
            return Doing{.is = Is::waits, .host = h.name, .connecting = h.connecting, .lasts = h.silent.count()};
    return processors >= kBusy ? computes : Doing{.is = Is::quiet};
}

Json to_json(const Doing& d) {
    Json out {{"is", kIs[static_cast<std::size_t>(d.is)]}};
    if (d.question) out["question"] = d.question, out["run"] = d.run;
    if (!d.host.empty()) out["host"] = d.host;
    if (d.connecting) out["connecting"] = true;
    if (d.lasts > 0) out["milliseconds"] = d.lasts;
    if (d.most) out["memory"] = d.memory, out["most"] = d.most;
    if (d.is == Doing::Is::computes) out["processors"] = std::round(d.processors * 100) / 100;
    return out;
}

std::optional<Doing> read_doing(const Json& j) {
    const auto at = j.is_object() ? std::ranges::find(kIs, j.value("is", std::string{})) : kIs.end();
    if (at == kIs.end()) return std::nullopt;
    return Doing{.is = static_cast<Doing::Is>(at - kIs.begin()), .question = j.value("question", 0u), .run = j.value("run", RunId{0}), .host = j.value("host", std::string{}),
                 .connecting = j.value("connecting", false), .lasts = j.value("milliseconds", std::int64_t{0}), .memory = j.value("memory", std::uint64_t{0}),
                 .most = j.value("most", std::uint64_t{0}), .processors = j.value("processors", 0.0)};
}

}  // namespace luban
