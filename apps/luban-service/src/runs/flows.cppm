// luban.service.runs.flows: action flows (openas 10). A flow is code that asks for one thing after another. Its engine is a run that has
// nothing: it is started here with the code as it was judged, and what the code asks for goes by here to whoever asked for the flow, who
// does it where they are, as themselves. So nobody can say of another request that the code asked for it, and the code cannot be
// another one than what was let.
export module luban.service.runs.flows;

import std;
export import luban.ipc.client;
export import luban.run.record;
export import luban.authority.may;
import mcpplibs.os.channel;
import openas;
import openas.aflow;

export namespace luban {

// How much a flow may take at most, whatever it says.
inline constexpr openas::aflow::Limits kMostOfAFlow {.seconds = 3600, .requests = 1000, .bytes = 256 << 20};
inline constexpr std::size_t           kLongestFlow = 64 << 10;    // bytes of its code

// What can be said of a taking, as `luban take` names it.
inline constexpr std::array<std::string_view, 6> kHow = {"files", "ignored", "mine", "theirs", "marks", "undo"};

// The way of a taking where nothing is said of it, and that of one whose parts somebody does by their own hand. Each
// is a place of its own beneath the run, like the ways `kHow` names.
inline constexpr std::string_view kAsItIs = "plain", kByHand = "by-hand";

struct Wanted_flow {
    openas::aflow::Flow flow;
    std::string         text;
    Json                args;
    std::string         work;                // the directory it is asked for in, where what it asks for is done
    bool                wanted { false };    // that it is asked about before it begins
    bool                tries { false };     // nothing but reading is done
    std::string         say;                 // what it is for, in the words of whoever asks
};
std::expected<Wanted_flow, Problems> read_flow(const Json& with);
// What whoever is asked reads of it, and what they are shown whole.
std::string line_of(const Wanted_flow& flow);
Json        whole(const Wanted_flow& flow);
// Its place, where it is judged: by its name, and beneath that by its arguments, its bounds and its limits. A yes is for all of these:
// the same code with others is another question.
std::string place_of(const Wanted_flow& flow);

// Why a request is not done that a flow did not say it would make; `place` where that is why.
subos::Problem beyond(std::string_view verb, openas::Effect effect, std::string_view place);

// Which request of a flow something is asked for, as judging needs it.
struct In_flow {
    openas::aflow::Flow flow;
    std::uint32_t       made { 0 };           // before it
    bool                answered { false };
    bool                asked { false };      // the code asked for this, and it is not done yet: else this is a part of what luban does for it
};
// Whether something is what the code said, by the `args` and `options` it gave.
using Is_it = std::function<bool(const Json& said)>;

// Whether something asked of the run `id` is what the code said, or a part of it where that is of several: the question by its name, and
// what goes with it.
bool is_said_of_a_run(const Json& said, std::string_view asked, RunId id, const Json& with);
// The same of a system, by the words of the command that does it.
bool is_said_of_a_system(const Json& said, std::span<const std::string> command);

class Flows {
public:
    void begin(RunId id, From from, Wanted_flow flow, bool answered);
    // What its engine is started with in the place of a terminal: nothing to read, and somewhere to write what it cannot say to luban
    // any more. It is let go once the engine has begun.
    struct Streams {
        std::vector<mcpplibs::os::channel::stream> held;
        Handles                                    given;
    };
    Streams listens(RunId id);

    // What the engine is to run; and what it says.
    Answer text(RunId id);
    // One request of the code. `call` is answered once it is done, unless the answer is here already.
    Answer ask(RunId id, const Json& with, xbus::Call& call, bool& later);
    Answer end(RunId id, const Json& with);
    // A line it prints: whoever asked for the flow has it before what comes after.
    Answer print(RunId id, const Json& with);

    // For whoever asked for the flow: the next request, or how it ended; waited for where there is neither.
    Answer next(RunId id, From from, xbus::Call& call, bool& later);
    Answer did(RunId id, From from, const Json& with);

    // A run is no more: the engine of a flow, which may not have said how it ends, or whoever asked for some.
    void over(RunId id, const Ending& ending, bool stopped);

    // A run was begun by the request of that word: it is told with the answer. Whether there is one.
    bool began(std::string_view word, From from, RunId run);

    // By the word of `in_a_flow`; nothing where that is none of `from`'s. Whoever does what the code asks for may say another thing in
    // its name, or the same again: what is judged is held against what the code said, and is let once. What cannot be held against it is
    // none of the flow's (openas 10.5).
    // `now`: it is about to be done; else it is only looked at.
    std::optional<In_flow> of(std::string_view word, From from, const Act& act, const Is_it& is_it, bool now = true);

private:
    struct Request {
        std::uint32_t             n { 0 };
        std::string               verb;
        Json                      what;      // `args` and `options`, as the code gave them
        std::optional<xbus::Call> waits;     // the engine, for the answer
        bool                      given { false };    // to whoever does it
        std::optional<RunId>      began {};           // the run that is what it asked for
        std::set<std::string>     at {};              // the places it was judged at, each once
    };
    // What an engine wrote, the end of it.
    struct Written {
        std::mutex              lock;
        std::condition_variable changed;
        std::string             last;
        bool                    over { false };
    };
    struct Live {
        From                      from;
        Wanted_flow               is;
        bool                      answered { false };
        std::uint32_t             made { 0 };
        std::vector<Request>      requests;    // not done yet
        std::vector<std::string>  lines;       // printed, and not told yet
        Json                      did = Json::array();
        std::optional<xbus::Call> waits;       // whoever does them, for the next
        std::optional<Json>       ended;
        bool                      told { false };    // how it ended, to whoever asked for it
        std::shared_ptr<Written>  written;
    };
    // Under the lock. What whoever asked for it is told next, if there is something.
    static std::optional<Json> next_of(Live& live);
    static void                go_on(Live& live);
    static std::pair<RunId, std::uint32_t> read(std::string_view word);

    std::mutex            lock_;
    std::map<RunId, Live> live_;
};

}  // namespace luban

module :private;

import luban.authority.verbs;
import luban.authority.words;
import luban.sha.sha256;
import openkal.types;

namespace luban {

namespace aflow = openas::aflow;

namespace {

std::vector<std::string> texts_in(const Json& of) {
    std::vector<std::string> out;
    for (const auto& one : of.is_array() ? of : Json::array({of}))
        if (one.is_string()) out.push_back(one.get<std::string>());
        else if (one.is_number()) out.push_back(one.dump());
    return out;
}

bool is_a_number(std::string_view one) { return !one.empty() && std::ranges::all_of(one, [](char c) { return c >= '0' && c <= '9'; }); }

// How what was done is taken back, where one command does that.
std::vector<std::string> undo_of(std::string_view verb, const Json& what, const Json& said) {
    const auto those = texts_in(what.value("args", Json::array()));
    if (those.empty()) return {};
    const auto& first = those.front();
    const auto  of_all = [&](std::vector<std::string> command) { return command.append_range(those), command; };
    if (verb == "run.pause") return of_all({"luban", "resume"});
    if (verb == "run.resume") return of_all({"luban", "pause"});
    if (verb == "run.sleep") return of_all({"luban", "wake"});
    if (verb == "run.take") return of_all({"luban", "take", "--undo"});
    if (verb == "system.rollback" && said.is_object() && said.contains("from") && said["from"].is_number_integer()) return {"luban", "rollback", first, "--to", said["from"].dump()};
    return {};
}

// Where that is, so far as the words say it, each of several: what is judged later is seen again where it is.
std::vector<std::string> places_of(std::string_view verb, const Json& args) {
    static constexpr std::string_view of_a_system[] = {"system.new", "system.config", "system.upgrade", "system.rollback", "system.remove", "system.export"};
    const auto those = texts_in(args);
    if (those.empty()) return {};
    if (std::ranges::contains(of_a_system, verb)) return {"systems/" + those.front()};
    if (!verb.starts_with("run.") || verb == "run.start" || verb == "run.beside") return {};
    const auto runs = those | std::views::take_while(is_a_number);
    return runs | std::views::transform([](const auto& one) { return "runs/" + one; }) | std::ranges::to<std::vector>();
}

// A person's own commands about systems are done where they are, and judged by nobody: that a flow goes no further than it said is seen
// here, for every request, before any program of luban's is started for it.
bool within(const openas::aflow::Flow& flow, const Verb& does, const Json& args) {
    if (does.effect == openas::Effect::read) return true;
    const openas::Verb verb {.name = std::string{does.name}, .summary = {}, .effect = does.effect};
    const auto         is_at = [&](std::optional<std::string_view> place) { return std::ranges::any_of(flow.may, [&](const aflow::Bound& b) { return b.holds(verb, place); }); };
    // One that names no place, as to stop everything, is at none, and within no bound that says where.
    const auto places = places_of(does.name, args);
    return places.empty() ? is_at(std::nullopt) : std::ranges::all_of(places, is_at);
}

}  // namespace

bool is_said_of_a_run(const Json& said, std::string_view asked, RunId id, const Json& with) {
    const auto words = in_words(said.value("args", Json::array()), said.value("options", Json::object()));
    if (!words || !std::ranges::contains(words->words, std::to_string(id)) || !std::ranges::all_of(words->words, is_a_number)) return false;
    std::set<std::string> options;
    for (const auto& [option, value] : words->options) {
        if (value) return false;
        // That nobody at a terminal is to be asked is no part of what is done.
        if (option != "--yes") options.insert(option);
    }
    const auto are = [&](std::set<std::string> those) { return options == those; };
    if (asked == "stop") return are(with.contains("grace") ? std::set<std::string>{"--now"} : std::set<std::string>{}) && with.value("grace", std::int64_t{0}) == 0;
    if (asked == "bring") return are(kHow | std::views::filter([&](std::string_view w) { return with.value(w, false); }) | std::views::transform([](std::string_view w) { return std::format("--{}", w); }) | std::ranges::to<std::set<std::string>>());
    if (asked == "wake") return are({}) && !with.contains("arguments");
    return (asked == "pause" || asked == "resume" || asked == "sleep" || asked == "renew" || asked == "decide") && are({});
}

bool is_said_of_a_system(const Json& said, std::span<const std::string> command) {
    const auto words = in_words(said.value("args", Json::array()), said.value("options", Json::object()));
    return words && !command.empty() && are_those(command.subspan(1), *words);
}

subos::Problem beyond(std::string_view verb, openas::Effect effect, std::string_view place) {
    return {std::string{verb}, std::format("is beyond what this action flow says it does at most{}", place.empty() || place.starts_with("runs/new/") ? "" : std::format(": it is at {}", place)),
            std::format("--may {}@{} lets it", openas::name(effect), verb)};
}

std::expected<Wanted_flow, Problems> read_flow(const Json& with) {
    Wanted_flow out;
    out.text   = with.at("text").get<std::string>();
    out.args   = with.value("args", Json{});
    out.work   = with.value("work", std::string{});
    out.wanted = with.value("ask", false);
    out.tries  = with.value("try", false);
    out.say    = with.value("say", std::string{});
    if (out.text.size() > kLongestFlow || !is_text(out.text)) return refused("the flow", std::format("is no text (UTF-8) of at most {} bytes", kLongestFlow));
    if (out.say.size() > 200 || out.say.contains('\n')) return refused("--say", "is one line of at most 200 bytes");
    out.flow.name = sha256::hex(out.text);
    for (const auto& one : with.value("may", std::vector<std::string>{})) {
        auto bound = aflow::parse_bound(one);
        if (!bound) return refused("--may", std::format("`{}` does not read", one), "<effect>[@<verb>,...][#<place>,...], as in irreversible@run.stop");
        out.flow.may.push_back(std::move(*bound));
    }
    aflow::Limits limits;
    limits.seconds  = with.value("seconds", limits.seconds);
    limits.requests = with.value("requests", limits.requests);
    limits.bytes    = with.value("bytes", limits.bytes);
    out.flow.limits = limits.within(kMostOfAFlow);
    if (out.tries) out.flow.may.clear();
    return out;
}

std::string line_of(const Wanted_flow& f) {
    const auto may = f.flow.may | std::views::transform([](const auto& b) { return aflow::format(b); }) | std::views::join_with(std::string_view{"; "}) | std::ranges::to<std::string>();
    return std::format("run the action flow {}{}, which asks for {} things at most, within: {}", f.flow.name.substr(0, 12), f.say.empty() ? "" : std::format(" ({})", f.say), f.flow.limits.requests, may);
}

Json whole(const Wanted_flow& f) {
    Json out {{"flow", f.flow.name}, {"text", f.text}, {"may", Json::array()}, {"requests", f.flow.limits.requests}, {"seconds", f.flow.limits.seconds}};
    for (const auto& b : f.flow.may) out["may"].push_back(aflow::format(b));
    if (!f.args.is_null()) out["args"] = f.args;
    if (!f.work.empty()) out["work"] = f.work;
    return out;
}

std::string place_of(const Wanted_flow& f) {
    auto rest = whole(f);
    rest.erase("text");
    rest["bytes"] = f.flow.limits.bytes;
    return std::format("flows/{}/{}", f.flow.name, sha256::hex(rest.dump()).substr(0, 16));
}

void Flows::begin(RunId id, From from, Wanted_flow flow, bool answered) {
    const std::scoped_lock held{lock_};
    live_.insert_or_assign(id, Live{.from = from, .is = std::move(flow), .answered = answered});
}

Flows::Streams Flows::listens(RunId id) {
    using mcpplibs::os::channel::stream;
    constexpr std::size_t kKept = 4096;
    Streams out;
    auto    nothing = stream::pipe(), writes = stream::pipe();
    if (!nothing || !writes) return out;
    nothing->second.close();
    const auto written = std::make_shared<Written>();
    {
        const std::scoped_lock held{lock_};
        if (const auto it = live_.find(id); it != live_.end()) it->second.written = written;
    }
    std::thread([written, from = std::move(writes->first)]() mutable {
        for (auto some = from.read(); some && !some->empty(); some = from.read()) {
            const std::scoped_lock held{written->lock};
            written->last += *some;
            if (written->last.size() > kKept) written->last.erase(0, written->last.size() - kKept);
        }
        {
            const std::scoped_lock held{written->lock};
            written->over = true;
        }
        written->changed.notify_all();
    }).detach();
    out.held.push_back(std::move(nothing->first)), out.held.push_back(std::move(writes->second));
    for (const auto which : {0, 1, 1}) out.given.push_back(Handle::lent(static_cast<std::intptr_t>(out.held[static_cast<std::size_t>(which)].handle()), kal::kind::stream));
    return out;
}

std::optional<Json> Flows::next_of(Live& live) {
    if (!live.lines.empty()) return Json{{"print", std::exchange(live.lines, {})}};
    if (const auto next = std::ranges::find(live.requests, false, &Request::given); next != live.requests.end()) {
        next->given = true;
        auto out    = next->what;
        out["n"]    = next->n;
        out["verb"] = next->verb;
        return out;
    }
    if (!live.ended) return std::nullopt;
    live.told = true;
    return Json{{"end", *live.ended}};
}

void Flows::go_on(Live& live) {
    if (!live.waits) return;
    if (auto next = next_of(live)) answer_call(*std::exchange(live.waits, {}), std::move(*next));
}

Answer Flows::text(RunId id) {
    const std::scoped_lock held{lock_};
    const auto it = live_.find(id);
    if (it == live_.end()) return refused("the flow", "is none of this run's");
    Json verbs = Json::array();
    for (const auto& v : kVerbs) verbs.push_back(v.name);    // one that is none of a flow's is refused with why
    return Json{{"text", it->second.is.text}, {"args", it->second.is.args}, {"verbs", std::move(verbs)}, {"bytes", it->second.is.flow.limits.bytes}, {"seconds", it->second.is.flow.limits.seconds}};
}

Answer Flows::ask(RunId id, const Json& with, xbus::Call& call, bool& later) {
    const auto name = with.at("verb").get<std::string>();
    const std::scoped_lock held{lock_};
    const auto it = live_.find(id);
    if (it == live_.end() || it->second.ended) return refused("the flow", "is over");
    auto& live = it->second;
    if (!is_verb(name)) return refused(name, "is nothing luban does", "luban help --types");
    const auto& does = verb(name);
    if (live.made >= live.is.flow.limits.requests) return refused(name, std::format("is asked for beyond the {} requests of this flow", live.is.flow.limits.requests), "--requests");
    if (!for_a_flow(does)) return refused(name, does.owners ? "is the owner's own, and not for a flow" : name == "aflow.run" ? "is not asked for in a flow" : "is for somebody at a terminal");
    Json what {{"args", with.value("args", Json::array())}, {"options", with.value("options", Json::object())}};
    const auto n = ++live.made;
    if (!live.is.tries && !within(live.is.flow, does, what["args"])) return std::unexpected(Problems{beyond(name, does.effect, places_of(name, what["args"]) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>())});
    if (does.effect != openas::Effect::read) {
        live.did.push_back({{"n", n}, {"verb", name}, {"args", what["args"]}, {"options", what["options"]}, {"effect", openas::name(does.effect)}});
        if (live.is.tries) return live.did.back()["tried"] = true, Json{{"status", 0}, {"said", Json::object()}};
    }
    live.requests.push_back({.n = n, .verb = name, .what = std::move(what), .waits = call});
    later = true;
    go_on(live);
    return nothing();
}

Answer Flows::next(RunId id, From from, xbus::Call& call, bool& later) {
    const std::scoped_lock held{lock_};
    const auto it = live_.find(id);
    if (it == live_.end() || it->second.from != from) return refused("the flow", "is none of whoever asks");
    auto& live = it->second;
    if (auto next = next_of(live)) {
        if (live.told) live_.erase(it);
        return std::move(*next);
    }
    live.waits = call;
    later      = true;
    return nothing();
}

Answer Flows::did(RunId id, From from, const Json& with) {
    const std::scoped_lock held{lock_};
    const auto it = live_.find(id);
    if (it == live_.end() || it->second.from != from) return refused("the flow", "is none of whoever asks");
    auto&      live = it->second;
    const auto n    = with.at("n").get<std::uint32_t>();
    const auto one  = std::ranges::find(live.requests, n, &Request::n);
    if (one == live.requests.end() || !one->given) return refused(std::format("request {}", n), "is not one that waits");
    const auto status = with.value("status", 1);
    auto       said   = with.value("said", Json{});
    if (one->began && said.is_object()) said["run"] = *one->began;
    for (auto& d : live.did)
        if (d["n"] == n) {
            d["exitCode"] = with.value("exitCode", status);    // of a program, its own
            if (one->began) d["run"] = *one->began;
            if (const auto undo = status == 0 ? undo_of(one->verb, one->what, said) : std::vector<std::string>{}; !undo.empty()) d["undo"] = undo;
        }
    if (one->waits) answer_call(*one->waits, Json{{"status", status}, {"said", said}});
    live.requests.erase(one);
    return nothing();
}

Answer Flows::end(RunId id, const Json& with) {
    const std::scoped_lock held{lock_};
    const auto it = live_.find(id);
    if (it == live_.end()) return refused("the flow", "is over");
    auto& live = it->second;
    if (live.ended) return nothing();
    live.ended = Json{{"exitCode", with.value("exitCode", 1)}, {"requests", live.made}, {"did", live.did}, {"flow", live.is.flow.name}, {"run", id}};
    for (const auto* one : {"result", "error"})
        if (with.contains(one)) (*live.ended)[one] = with[one];
    if (live.is.tries) (*live.ended)["tried"] = true;
    // What nobody waits for any more is not begun; what is begun ends as it does.
    std::erase_if(live.requests, [](const Request& r) { return !r.given; });
    go_on(live);
    return nothing();
}

Answer Flows::print(RunId id, const Json& with) {
    const std::scoped_lock held{lock_};
    const auto it = live_.find(id);
    if (it == live_.end() || it->second.ended) return refused("the flow", "is over");
    it->second.lines.push_back(with.at("line").get<std::string>());
    go_on(it->second);
    return nothing();
}

void Flows::over(RunId id, const Ending& ending, bool stopped) {
    std::shared_ptr<Written> written;
    {
        const std::scoped_lock held{lock_};
        std::erase_if(live_, [&](const auto& f) { return f.second.from == id || (f.first == id && f.second.told); });
        const auto it = live_.find(id);
        if (it == live_.end() || it->second.ended) return;
        written = it->second.written;
    }
    auto why = !ending.why.empty() ? text_of(ending.why) : ending.how == How::returned ? std::format("returned {}", ending.status) : std::string{name_of(ending.how)};
    if (written) {
        std::unique_lock held{written->lock};
        written->changed.wait_for(held, std::chrono::seconds{1}, [&] { return written->over; });
        while (!written->last.empty() && written->last.back() <= ' ' && written->last.back() >= 0) written->last.pop_back();
        if (!written->last.empty()) why += ", and wrote: " + legible(written->last);
    }
    Json error {{"code", "failed"}, {"message", std::format("its engine ended: {}", why)}};
    if (ending.how == How::time) error = {{"code", "timeout"}, {"message", "it took longer than it may"}, {"hint", "--time"}};
    else if (stopped || ending.how == How::terminated) error = {{"code", "failed"}, {"message", "it was stopped"}};
    static_cast<void>(end(id, {{"exitCode", 1}, {"error", std::move(error)}}));
}

// `12:3`: the third request of the flow of run 12.
std::pair<RunId, std::uint32_t> Flows::read(std::string_view word) {
    std::pair<RunId, std::uint32_t> out;
    const auto colon = std::min(word.find(':'), word.size());
    std::from_chars(word.data(), word.data() + colon, out.first);
    if (colon < word.size()) std::from_chars(word.data() + colon + 1, word.data() + word.size(), out.second);
    return out;
}

bool Flows::began(std::string_view word, From from, RunId run) {
    const auto [id, n] = read(word);
    const std::scoped_lock held{lock_};
    const auto it = live_.find(id);
    if (it == live_.end() || it->second.from != from) return false;
    const auto one = std::ranges::find(it->second.requests, n, &Request::n);
    if (one == it->second.requests.end() || !one->given) return false;
    one->began = run;
    return true;
}

std::optional<In_flow> Flows::of(std::string_view word, From from, const Act& act, const Is_it& is_it, bool now) {
    const auto [id, n] = read(word);
    const std::scoped_lock held{lock_};
    const auto it = live_.find(id);
    if (it == live_.end() || it->second.from != from) return std::nullopt;
    auto&      live = it->second;
    const auto one  = std::ranges::find(live.requests, n, &Request::n);
    auto       said = one != live.requests.end() ? one->what : Json{};
    said["work"]    = live.is.work;
    const bool is   = one != live.requests.end() && one->given && one->verb == act.verb.name && !one->at.contains(act.place) && !live.ended && is_it && is_it(said);
    if (!is) return In_flow{.flow = live.is.flow, .made = live.made, .answered = false, .asked = false};
    if (now) one->at.insert(act.place);
    return In_flow{.flow = live.is.flow, .made = n - 1, .answered = live.answered, .asked = true};
}

}  // namespace luban
