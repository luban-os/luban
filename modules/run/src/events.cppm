// luban.run.events: what happens on this system, for whoever looks after it: what it is about, how much it weighs, and
// when it is told. An event is told by luban and answered by nobody's word; what is to be done is for the agent to say.
//
// All of it is a function of what it is given, time as well.
export module luban.run.events;

import std;
export import luban.home.terms;

export namespace luban {

enum class Weight : std::uint8_t {
    later,    // with the next that is told
    soon,     // when the agent has nothing in hand
    now       // at once
};

struct Event {
    std::uint64_t id { 0 };
    std::int64_t  when { 0 };      // the last time, in milliseconds since 1970
    Weight        weight { Weight::later };
    std::string   kind;            // `run ended`, `question`
    std::string   place;           // what it is about, as a grant names one
    std::string   what;            // in a line
    std::uint32_t times { 1 };
    std::string   problem;         // which problem it is, where that is known better than by its words (luban.run.reports)
};
Json                 to_json(const Event& event);
std::optional<Event> read_event(const Json& json);

// Asked by several threads; `sees` is asked where nothing is held.
class Events {
public:
    // `after`: the number before the first one's, so that no two managers of one home give a number twice.
    explicit Events(std::uint64_t after = 0) : last_(after), told_(after) {}
    // The same thing about the same place is one event until somebody was told of it.
    void add(Event event);
    // Those after `told` that `sees` lets through, the weightiest first, and of one weight the latest.
    std::vector<Event> after(std::uint64_t told, const std::function<bool(const Event&)>& sees) const;
    std::uint64_t      last() const;
    void               told_up_to(std::uint64_t id);

private:
    static constexpr std::size_t kMost = 200;
    mutable std::mutex lock_;
    std::deque<Event> all_;
    std::uint64_t     last_, told_;
};

// How this system is at a moment, as far as whoever looks after it wants to know.
struct Snapshot {
    std::size_t                  running { 0 }, paused { 0 }, lost { 0 }, undecided { 0 }, questions { 0 };
    std::optional<std::uint64_t> room, whole;      // bytes left where luban keeps its files, and all there are
    std::vector<std::string>     services;         // that run
    bool operator==(const Snapshot&) const = default;
};
Json to_json(const Snapshot& snapshot);
Snapshot    read_snapshot(const Json& json);
std::string line_of(const Snapshot& now);
std::string size_of(std::uint64_t bytes);
bool        little_room(const Snapshot& now);    // less than 5 GiB, and less than a tenth of all there is

}  // namespace luban

module :private;

namespace luban {

namespace {

constexpr std::string_view kWeights[] = {"later", "soon", "now"};

std::string many(std::size_t n, std::string_view of) { return std::format("{} {}{}", n, of, n == 1 ? "" : "s"); }

}  // namespace

std::string size_of(std::uint64_t n) {
    constexpr std::string_view unit = "BKMGT";
    double      value = static_cast<double>(n);
    std::size_t i     = 0;
    for (; value >= 1000 && i + 1 < unit.size(); ++i) value /= 1024;
    return std::format("{:.0f}{}", value, unit[i]);
}

Json to_json(const Event& e) {
    Json out {{"id", e.id}, {"when", e.when}, {"weight", kWeights[std::to_underlying(e.weight)]}, {"kind", e.kind}, {"place", e.place}, {"what", e.what}, {"times", e.times}};
    if (!e.problem.empty()) out["problem"] = e.problem;
    return out;
}

std::optional<Event> read_event(const Json& json) {
    if (!json.is_object()) return std::nullopt;
    const auto weight = std::ranges::find(kWeights, json.value("weight", std::string{}));
    if (weight == std::end(kWeights)) return std::nullopt;
    return Event{.id = json.value("id", std::uint64_t{0}), .when = json.value("when", std::int64_t{0}), .weight = static_cast<Weight>(weight - std::begin(kWeights)),
                 .kind = json.value("kind", std::string{}), .place = json.value("place", std::string{}), .what = json.value("what", std::string{}), .times = json.value("times", 1u), .problem = json.value("problem", std::string{})};
}

std::uint64_t Events::last() const {
    const std::scoped_lock held{lock_};
    return last_;
}

void Events::told_up_to(std::uint64_t id) {
    const std::scoped_lock held{lock_};
    told_ = std::max(told_, id);
}

void Events::add(Event event) {
    const std::scoped_lock held{lock_};
    const auto same = std::ranges::find_if(all_, [&](const Event& e) { return e.id > told_ && e.kind == event.kind && e.place == event.place; });
    if (same != all_.end()) {
        event.times  = same->times + 1;
        event.weight = std::max(event.weight, same->weight);
        all_.erase(same);
    }
    event.id = ++last_;
    all_.push_back(std::move(event));
    if (all_.size() > kMost) all_.pop_front();
}

std::vector<Event> Events::after(std::uint64_t told, const std::function<bool(const Event&)>& sees) const {
    std::vector<Event> out;
    {
        const std::scoped_lock held{lock_};
        for (const auto& e : all_)
            if (e.id > told) out.push_back(e);
    }
    std::erase_if(out, [&](const Event& e) { return !sees(e); });
    std::ranges::sort(out, [](const Event& a, const Event& b) { return std::pair{a.weight, a.id} > std::pair{b.weight, b.id}; });
    return out;
}

Json to_json(const Snapshot& s) {
    Json out {{"running", s.running}, {"paused", s.paused}, {"lost", s.lost}, {"undecided", s.undecided}, {"questions", s.questions}, {"services", s.services}};
    if (s.room) out["room"] = *s.room;
    if (s.whole) out["whole"] = *s.whole;
    return out;
}

Snapshot read_snapshot(const Json& json) {
    const auto many = [&](const char* name) { return json.value(name, std::size_t{0}); };
    const auto room = [&](const char* name) { return json.contains(name) ? std::optional{json[name].get<std::uint64_t>()} : std::nullopt; };
    return {.running = many("running"), .paused = many("paused"), .lost = many("lost"), .undecided = many("undecided"), .questions = many("questions"),
            .room = room("room"), .whole = room("whole"), .services = json.value("services", std::vector<std::string>{})};
}

bool little_room(const Snapshot& s) {
    constexpr std::uint64_t kLittle = 5ull << 30;
    return s.room && s.whole && *s.room < std::min(kLittle, *s.whole / 10);
}

std::string line_of(const Snapshot& s) {
    std::string out = many(s.running, "run");
    if (s.paused != 0) out += std::format(", {} paused", s.paused);
    if (s.lost != 0) out += std::format(", {} lost", s.lost);
    if (s.undecided != 0) out += std::format(", changes of {} undecided", many(s.undecided, "run"));
    if (s.questions != 0) out += std::format(", {} open", many(s.questions, "question"));
    if (s.room && s.whole && *s.whole != 0) out += std::format(", {} of {} left on the disk", size_of(*s.room), size_of(*s.whole));
    return out;
}

}  // namespace luban
