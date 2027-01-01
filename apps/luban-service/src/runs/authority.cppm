// luban.service.runs.authority: what waits for the owner's word, and what was let. Whoever asks for something no rule lets is not
// kept waiting: the question is written down with a number, and answered when the owner comes to it. An answer is a
// grant as openas writes one, for a time, for a number of uses or for good, and is taken back by the same number.
//
// The rules are luban.authority.may's; here is what is remembered between two questions, on the disk after each change.
export module luban.service.runs.authority;

import std;
export import luban.ipc.client;
export import luban.authority.may;
export import luban.service.runs.flows;
import openas;
import openas.aflow;

export namespace luban {

struct Question {
    std::uint32_t        id { 0 };
    openas::Actor        who;
    std::string          verb;
    std::vector<std::string> places;           // of each thing it is asked for, once there; empty: of nothing but the run itself
    bool                 own { false };        // all of these are the asker's own
    std::string          what;                 // for whoever answers: all that would be done
    Json                 would {};             // of a program that would be started: what it would have (luban.provision.explained)
    std::optional<RunId> run;                  // where it was asked
    std::set<RunId>      of {};                // the runs at the top that it came of
    std::int64_t         asked { 0 }, said { 0 };
    enum class State : std::uint8_t { waits, let, denied } state { State::waits };
    std::optional<openas::Grant> grant;        // once it is let
    std::uint32_t        ran { 0 };
    bool                 lapsed { false };     // it was let for a time, that is over, and it was said
    bool                 by_admin { false };   // it was let for longer by the admin
    std::optional<std::chrono::seconds> unused {};    // ... and ends once it was not used for so long
    std::optional<std::chrono::seconds> proposed {};  // the admin would let it for so long, which is the owner's to say
};

// Where this stands in what a question says, its number is said.
inline constexpr std::string_view kItsNumber = "\x01";

// Why a request of an action flow was not done that nobody was asked about.
inline constexpr std::string_view kNeedsAWord = "needs the owner's word, and nobody was asked about this flow";

// How somebody lets it.
struct Let {
    std::optional<std::chrono::seconds> lasts;     // from now
    bool                                always { false };
    bool                                and_the_like { false };    // the admin may let the like from now on
};

// Whoever asks: who they are, the grants that they and those above them were started with, and whether they have read what came
// from outside of this system.
struct Whoever {
    openas::Actor      who;
    std::vector<Given> passed {};
    bool               outside { false };
};

// What a run was started with, of its own or of what it may do to others: it holds for as long as that goes on.
struct Handed {
    openas::Grant grant;
    RunId         run { 0 };
    std::int64_t  since { 0 };
};

class Authority {
public:
    explicit Authority(const Home& home);
    // Told of each question that begins to wait; called where this is held, and asks nothing of it.
    std::function<void(const Question&)> asks;
    // Of the runs: the one at the top that a run comes of, and whether something of what comes of that one is at work.
    std::function<RunId(RunId)> at_the_top;
    std::function<bool(RunId)>  at_work;
    std::function<std::vector<Handed>()> handed;    // of all that run
    // The request of an action flow that this is asked for, if it is for one.
    std::function<std::optional<In_flow>(std::optional<RunId> by, const Act& act, const Is_it& is_it, bool now)> in_flow;
    // Whether somebody who asks for a flow with this bound would be asked about what is within it, their own.
    bool would_ask(const openas::aflow::Bound& bound, const Whoever& by);

    // Nothing where it may, and then a grant with a number of uses has one less; else why not, or the question that
    // waits now. `what` is said whole; `would` is asked for only where a question is made of it; `is_it` where the place does not say
    // whether this is what the code of a flow asked for.
    std::expected<void, Problems> judge(Act act, const Whoever& by, std::string what, std::optional<RunId> run, const std::function<Json()>& would = {}, const Is_it& is_it = {});
    // Of several things of one verb that are asked for together: those that wait for a word are one question, which is why not. Nothing is
    // let by this: each is judged by itself when it is done, and has its part of the answer. `what`: said of those, by their positions.
    std::expected<void, Problems> asks_for(std::vector<Act> acts, const Whoever& by, const std::function<std::string(std::span<const std::size_t>)>& what, std::optional<RunId> run, const Is_it& is_it);
    bool sees(std::string_view place, const Whoever& by);
    // Whether it is let as things are: nobody is asked where it is not, and what a yes is counted where it is.
    bool let_now(Act act, const Whoever& by);
    // What waits once the runs at the top it came of are over: a program may be started again and asks the same, so the last
    // of these stay; an agent without a name of its own is another one then. Those that went now, as they are told.
    std::vector<Json> gone_with_their_runs();
    // Those let for a time that is over by now, each once.
    std::vector<Json> lapsed();

    // What waits and what was let, and every grant that lasts: all there is for whoever sees questions, and else their own.
    Answer list(const Whoever& by);
    Answer let(std::uint32_t id, const Let& how, const Whoever& by);
    Answer deny(std::uint32_t id, const Whoever& by);
    // A grant that lasts and is no answer, by the word `list` has for it: one of may.toml goes out of the file.
    Answer take_back(std::string_view word, const Whoever& by);
    // Writes down what only this knows: when each grant was used last. Called now and then, and at the end.
    void settle();
    // One question as it is told, where it is there for whoever asks.
    std::optional<Json> one(std::uint32_t id, const Whoever& by);

private:
    std::expected<May, Problems> rules(std::vector<Given>& given, std::span<const Given> passed);
    // As whoever asks is told of it; nothing where it is not there for them.
    std::optional<Json> told(const Question& q, const May& may, std::span<const Given> given, const Whoever& by) const;
    Json told(const Question& q) const;
    // A question that is made, or waits already, for what `acts` are: why they are not done now.
    std::expected<void, Problems> wait(std::span<const Act> acts, const openas::Actor& who, std::string what, std::optional<RunId> run, std::optional<RunId> top, const std::function<Json()>& would);
    // The question by which this was denied to that one.
    std::optional<std::uint32_t> denied(const Act& act, const openas::Actor& who) const;
    bool open(const Question& q) const;    // a grant that still lets something, or a question that waits
    // Whether it is an agent's that has a name: it asks again in its next run.
    bool named(const openas::Actor& who) const { return who.kind == openas::Kind::agent && is_agent(home_, who.name); }
    // Whether it is there for one run only: an agent without a name of its own is called by its run's number, and what it
    // starts acts for it.
    bool of_one_run(const openas::Actor& who) const;
    // Whether a question waits, and no run it came of is at work.
    bool left(const Question& q) const;
    // What is remembered. It is changed in a copy, which holds once it is written: what is not written did not happen.
    struct Book {
        std::uint32_t                        next { 1 };
        std::vector<Question>                all;
        std::map<std::string, std::uint32_t> written;    // how often a person's own grants with a number of uses were used
        std::map<std::string, std::int64_t>  gives;      // what the admin may let others do, and since when
    };
    std::expected<void, Problems> keep(Book book);
    // Each is used now, and one that is for so many uses has one less; whether any is.
    bool use(Book& book, std::span<const std::size_t> by, std::span<const Given> given, std::string_view place = {});
    Json lasting(const Given& g, const May& may) const;
    // What the admin may let others do for longer: what the file says, or else what the owner said with their answers.
    std::vector<std::string> given_to_the_admin(const May& may) const;
    bool in_use(const Question& q) const;    // it was used of late, where it ends otherwise

    std::filesystem::path file_;
    const Home&           home_;
    std::mutex            lock_;
    Book                  book_;
    // When a grant that lasts was used last. It lets nothing, so it is written with what is written next, or by `settle`.
    std::map<std::string, std::int64_t, std::less<>> used_;
    bool                                             unsettled_ { false };
};

}  // namespace luban

module :private;

import luban.journal;
import luban.secrets.unsaid;
import luban.sha.sha256;
import luban.subos.core.path;

namespace luban {

namespace {

constexpr std::size_t kClosed = 100;     // that are over and still told of
constexpr std::size_t kRead   = 4000;    // bytes: who answers a question has read it, and one that is longer is not asked
constexpr std::size_t kShown  = 64 << 10;    // bytes: of what a program that would be started would have, likewise
// Questions that wait at once, of one asker and in all: the owner answers them one by one. One asker is one run a person
// started, with all that comes of it, and one agent that has a name.
constexpr std::ptrdiff_t kOfOne = 20, kWaiting = 200, kLeft = 20;    // the last: of runs that are over
constexpr std::string_view kAnswered = "was answered already, and is the owner's to change";
constexpr std::string_view kGives = "gives: ";    // before what the admin may give, where that is a word
constexpr std::string_view kStates[] = {"waits", "let", "denied"};

openas::Actor the_admin() { return {openas::Kind::agent, std::string{kAdmin}, {}}; }
std::chrono::sys_seconds clock() { return std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()); }

Json to_json(const Question& q) {
    Json out {{"question", q.id}, {"who", openas::format(q.who)}, {"verb", q.verb}, {"what", q.what}, {"asked", q.asked}, {"state", kStates[std::to_underlying(q.state)]}};
    if (q.places.size() == 1) out["place"] = q.places.front();
    else if (!q.places.empty()) out["places"] = q.places;
    if (!q.would.is_null()) out["would"] = q.would;
    if (q.own) out["own"] = true;
    if (q.run) out["run"] = *q.run;
    if (!q.of.empty()) out["of"] = q.of;
    if (q.said) out["said"] = q.said;
    if (q.grant) out["grant"] = openas::format(*q.grant);
    if (q.ran) out["ran"] = q.ran;
    if (q.lapsed) out["lapsed"] = true;
    if (q.by_admin) out["by_admin"] = true;
    if (q.unused) out["unused"] = q.unused->count();
    if (q.proposed) out["proposed"] = q.proposed->count();
    return out;
}

std::optional<Question> read_question(const Json& json) {
    Question q {.id = json.value("question", 0u), .who = {}, .verb = json.value("verb", std::string{}), .places = json.value("places", std::vector<std::string>{}),
                .own = json.value("own", false), .what = json.value("what", std::string{}), .would = json.value("would", Json{}), .run = std::nullopt,
                .asked = json.value("asked", std::int64_t{0}), .said = json.value("said", std::int64_t{0}), .state = {}, .grant = std::nullopt, .ran = json.value("ran", 0u), .lapsed = json.value("lapsed", false)};
    const auto who   = openas::parse(json.value("who", std::string{}));
    const auto state = std::ranges::find(kStates, json.value("state", std::string{}));
    if (!who || q.id == 0 || !is_verb(q.verb) || state == std::end(kStates)) return std::nullopt;
    if (json.contains("place")) q.places = {json["place"].get<std::string>()};
    q.who   = *who;
    q.state = static_cast<Question::State>(state - std::begin(kStates));
    if (json.contains("run")) q.run = json["run"].get<RunId>();
    q.of = json.value("of", std::set<RunId>{});
    q.by_admin = json.value("by_admin", false);
    if (json.contains("unused")) q.unused = std::chrono::seconds{json["unused"].get<std::int64_t>()};
    if (json.contains("proposed")) q.proposed = std::chrono::seconds{json["proposed"].get<std::int64_t>()};
    if (json.contains("grant")) q.grant = openas::parse_grant(json["grant"].get<std::string>());
    return q;
}

// What it is asked for, each as it is judged.
std::vector<Act> acts_of(const Question& q) {
    std::vector<Act> out;
    for (const auto& place : q.places) out.push_back({.verb = verb(q.verb), .place = place, .own = q.own});
    if (out.empty()) out.push_back({.verb = verb(q.verb), .own = q.own});
    return out;
}

// Whether all of it is that one's to answer, and the grants they answer it by.
std::optional<std::vector<std::size_t>> answers(const May& may, std::span<const Given> given, const Question& q, const openas::Actor& who) {
    std::vector<std::size_t> by;
    for (const auto& act : acts_of(q)) {
        const auto one = luban::answers(may, given, act, q.who, who, clock());
        if (!one) return std::nullopt;
        for (const auto i : *one)
            if (!std::ranges::contains(by, i)) by.push_back(i);
    }
    return by;
}

// An answer that lets several things once lets each of them once: what was done is no part of it any more.
void has_done(openas::Grant& grant, std::uint32_t& ran, std::string_view place) {
    const auto one = std::ranges::find_if(grant.places, [&](const auto& p) { return subos::below(place, p).has_value(); });
    if (grant.places.size() > 1 && one != grant.places.end()) grant.places.erase(one);
    else ++ran;
}

// What a grant that is no answer is called by: one of may.toml has no number, and is another one where a word of it changes.
std::string word_of(std::string_view gives) { return "c" + sha256::hex(std::format("{}{}", kGives, gives)).substr(0, 6); }
std::string word_of(const openas::Grant& g) { return "g" + sha256::hex(openas::format(g)).substr(0, 6); }
// Whether it is for more than the one time a question was asked for.
bool lasts(const Given& g) { return g.by != Given::By::answered || g.grant.runs != 1u; }
std::int64_t in_ms(std::chrono::sys_seconds at) { return std::chrono::duration_cast<std::chrono::milliseconds>(at.time_since_epoch()).count(); }

}  // namespace

Authority::Authority(const Home& home) : file_(home.root / "authority.json"), home_(home) {
    const auto text = read_file(file_);
    const auto json = text && *text ? read_json(**text) : Json{};
    if (!json.is_object()) return;
    book_.next = json.value("next", 1u);
    for (const auto& one : json.value("questions", Json::array()))
        if (auto q = read_question(one)) book_.all.push_back(std::move(*q));
    book_.written = json.value("written", std::map<std::string, std::uint32_t>{});
    used_         = json.value("used", decltype(used_){});
    book_.gives   = json.value("gives", decltype(book_.gives){});
}

bool Authority::in_use(const Question& q) const {
    if (!q.unused || !q.grant) return true;
    const auto used = used_.find(openas::format(*q.grant));
    const auto last = std::max(q.said, used == used_.end() ? std::int64_t{0} : used->second);
    return now() - last <= std::chrono::duration_cast<std::chrono::milliseconds>(*q.unused).count();
}

std::vector<std::string> Authority::given_to_the_admin(const May& may) const {
    return may.admin.gives ? *may.admin.gives : book_.gives | std::views::keys | std::ranges::to<std::vector>();
}

bool Authority::open(const Question& q) const {
    if (q.state == Question::State::waits) return true;
    return q.state == Question::State::let && q.grant && q.grant->holds_at(clock()) && q.grant->within(q.ran) && in_use(q);
}

// Under the lock.
std::expected<void, Problems> Authority::keep(Book book) {
    auto closed = std::ranges::count_if(book.all, [&](const Question& q) { return !open(q); });
    std::erase_if(book.all, [&](const Question& q) { return !open(q) && closed > static_cast<std::ptrdiff_t>(kClosed) && closed-- > 0; });
    Json out {{"next", book.next}, {"questions", Json::array()}, {"written", book.written}, {"used", used_}, {"gives", book.gives}};
    for (const auto& q : book.all) out["questions"].push_back(to_json(q));
    if (const auto kept = write_file(file_, out.dump(1, ' ', false, Json::error_handler_t::replace)); !kept) {
        luban::journal::append(home_.journal(), {.kind = luban::journal::Kind::Ops, .ts = {}, .fields = {{"what", "what was let is not written"}, {"why", kept.error()}}});
        return refused(file_.string(), std::format("cannot be written, and nothing is done: {}", kept.error()));
    }
    book_      = std::move(book);
    unsettled_ = false;
    return {};
}

void Authority::settle() {
    const std::scoped_lock held{lock_};
    if (std::exchange(unsettled_, false)) static_cast<void>(keep(book_));
}

// All that holds now: what a person wrote, what goes with being the admin, what was answered, what was passed on.
std::expected<May, Problems> Authority::rules(std::vector<Given>& given, std::span<const Given> passed) {
    auto may = read_may(home_);
    if (!may) return may;
    given = given_by(*may);
    for (auto& g : given)
        if (const auto ran = book_.written.find(openas::format(g.grant)); ran != book_.written.end()) g.ran = ran->second;
    for (const auto& q : book_.all)
        if (q.state == Question::State::let && q.grant && in_use(q)) given.push_back({*q.grant, Given::By::answered, q.ran});
    given.insert(given.end(), passed.begin(), passed.end());
    return may;
}

bool Authority::use(Book& book, std::span<const std::size_t> by, std::span<const Given> given, std::string_view place) {
    bool counted = false;
    for (const auto& one : by | std::views::transform([&](std::size_t i) -> const Given& { return given[i]; })) {
        if (lasts(one) && one.by != Given::By::passed) {
            // Those that are no more go when another comes.
            if (used_.insert_or_assign(openas::format(one.grant), now()).second)
                std::erase_if(used_, [&](const auto& u) { return std::ranges::none_of(given, [&](const Given& g) { return openas::format(g.grant) == u.first; }); });
            unsettled_ = true;
        }
        if (!one.grant.runs) continue;
        counted = true;
        if (one.by == Given::By::written) ++book.written[openas::format(one.grant)];
        for (auto& q : book.all)
            if (one.by == Given::By::answered && q.grant == one.grant && q.ran == one.ran) { has_done(*q.grant, q.ran, place); break; }
    }
    return counted;
}

std::expected<void, Problems> Authority::judge(Act act, const Whoever& by, std::string what, std::optional<RunId> run, const std::function<Json()>& would, const Is_it& is_it) {
    const auto& who = by.who;
    act.outside     = by.outside;
    what            = without_secrets(home_, what);
    // Asked before this is held: it takes the table's lock.
    const auto top = run && at_the_top ? std::optional{at_the_top(*run)} : std::nullopt;
    const auto flow = in_flow ? in_flow(run, act, is_it, true) : std::nullopt;
    const std::scoped_lock held{lock_};
    std::vector<Given> given;
    const auto may = rules(given, by.passed);
    if (!may) return std::unexpected(may.error());
    if (act.by_an_answer) std::erase_if(given, [&](const Given& g) { return g.by != Given::By::answered || !std::ranges::contains(g.grant.places, act.place); });
    const auto ruling = luban::rule(*may, given, act, who, clock());
    if (flow && flow->asked) {
        // It does what it said before and what its actor may, and no more (openas 10.2 to 10.6).
        const auto alone = ruling.says == Says::yes ? openas::Decision::run : ruling.says == Says::ask ? openas::Decision::ask : openas::Decision::refuse;
        const openas::Verb asked {.name = std::string{act.verb.name}, .summary = {}, .effect = act.verb.effect, .person = act.verb.owners, .stops = act.verb.stops};
        const auto decided = openas::aflow::decide(flow->flow, asked, act.place.empty() ? std::nullopt : std::optional<std::string_view>{act.place}, flow->made, flow->answered, alone);
        if (decided == openas::Decision::refuse && alone != openas::Decision::refuse) return std::unexpected(Problems{beyond(act.verb.name, act.verb.effect, act.place)});
        if (decided == openas::Decision::ask) return refused(std::string{act.verb.name}, std::string{kNeedsAWord}, "`luban aflow --ask` has the whole flow asked about before it begins");
        if (decided == openas::Decision::run && alone == openas::Decision::ask) return {};
    }
    switch (ruling.says) {
        case Says::yes: {
            Book next = book_;
            if (!use(next, ruling.by, given, act.place)) return {};
            return keep(std::move(next));
        }
        case Says::no: return refused(std::string{act.verb.name}, ruling.why);
        case Says::none: return refused(act.place, std::string{kNotThere});
        case Says::ask: break;
    }
    return wait(std::span{&act, 1}, who, std::move(what), run, top, would);
}

std::expected<void, Problems> Authority::asks_for(std::vector<Act> acts, const Whoever& by, const std::function<std::string(std::span<const std::size_t>)>& what, std::optional<RunId> run, const Is_it& is_it) {
    const auto top = run && at_the_top ? std::optional{at_the_top(*run)} : std::nullopt;
    std::vector<std::optional<In_flow>> flows;
    for (auto& act : acts) act.outside = by.outside, flows.push_back(in_flow ? in_flow(run, act, is_it, false) : std::nullopt);
    const std::scoped_lock held{lock_};
    std::vector<Given> given;
    const auto may = rules(given, by.passed);
    if (!may) return std::unexpected(may.error());
    std::vector<Act>         wait_for_it;
    std::vector<std::size_t> which;
    for (std::size_t i = 0; i < acts.size(); ++i) {
        // What is let, refused or of a flow, which was asked about before, is found when it is done. What was denied stays so.
        const auto& act = acts[i];
        if ((flows[i] && flows[i]->asked) || luban::rule(*may, given, act, by.who, clock()).says != Says::ask) continue;
        if (denied(act, by.who)) continue;
        wait_for_it.push_back(act), which.push_back(i);
    }
    if (wait_for_it.empty()) return {};
    return wait(wait_for_it, by.who, without_secrets(home_, what(which)), run, top, {});
}

std::optional<std::uint32_t> Authority::denied(const Act& act, const openas::Actor& who) const {
    const auto same = std::ranges::find_if(book_.all, [&](const Question& q) {
        return q.state == Question::State::denied && q.who == who && q.verb == act.verb.name && (act.place.empty() ? q.places.empty() : std::ranges::contains(q.places, act.place));
    });
    return same == book_.all.end() ? std::nullopt : std::optional{same->id};
}

std::expected<void, Problems> Authority::wait(std::span<const Act> acts, const openas::Actor& who, std::string what, std::optional<RunId> run, std::optional<RunId> top, const std::function<Json()>& would) {
    const auto& act = acts.front();
    for (const auto& one : acts)
        if (const auto no = denied(one, who)) return refused(std::string{one.verb.name}, std::format("was denied: question {}", *no));
    const auto places = acts | std::views::transform(&Act::place) | std::views::filter([](const auto& p) { return !p.empty(); }) | std::ranges::to<std::vector>();
    // The same is asked once, however often it is tried.
    auto same = std::ranges::find_if(book_.all, [&](const Question& q) {
        return q.state == Question::State::waits && q.who == who && q.verb == act.verb.name && std::ranges::is_permutation(q.places, places);
    });
    // Looked at while this is held, so that none is added once those of its run are gone.
    if (top && of_one_run(who) && at_work && !at_work(*top))
        return refused(std::string{act.verb.name}, "needs the owner's word, and the run it comes of is over: nobody is there to have the answer");
    if (same == book_.all.end()) {
        for (auto at = what.find(kItsNumber); at != what.npos; at = what.find(kItsNumber)) what.replace(at, kItsNumber.size(), std::to_string(book_.next));
        if (what.size() > kRead)
            return refused(std::string{act.verb.name}, std::format("needs the owner's word, and is said in {} bytes: nobody reads more than {} before they answer", what.size(), kRead), "put what is long into a file, and ask with its name");
        const auto waits = [](const Question& q) { return q.state == Question::State::waits; };
        const auto of_one = [&](auto&& theirs) { return std::ranges::count_if(book_.all, [&](const Question& q) { return waits(q) && theirs(q); }) >= kOfOne; };
        if ((top && of_one([&](const Question& q) { return q.of.contains(*top); }))
            || (named(who) && of_one([&](const Question& q) { return q.who.kind == who.kind && q.who.name == who.name; }))
            || (!top && !named(who) && of_one([&](const Question& q) { return q.who == who; })))
            return refused(std::string{act.verb.name}, std::format("needs the owner's word, and {} questions of yours wait already", kOfOne), "`luban deny <number>` takes one back");
        if (std::ranges::count_if(book_.all, [&](const Question& q) { return waits(q) && !left(q); }) >= kWaiting)
            return refused(std::string{act.verb.name}, std::format("needs the owner's word, and {} questions wait already", kWaiting), "`luban may` lists them");
        auto shown = would ? would() : Json{};
        if (const auto size = shown.dump(-1, ' ', false, Json::error_handler_t::replace).size(); size > kShown)
            return refused(std::string{act.verb.name}, std::format("needs the owner's word, and what it would have is said in {} bytes: nobody reads more than {} before they answer", size, kShown), "state less, or name a directory rather than each file in it");
        Book next = book_;
        next.all.push_back({.id = next.next++, .who = who, .verb = std::string{act.verb.name}, .places = places, .own = std::ranges::all_of(acts, &Act::own), .what = std::move(what), .would = std::move(shown), .run = run,
                            .of = top ? std::set<RunId>{*top} : std::set<RunId>{}, .asked = now()});
        if (auto kept = keep(std::move(next)); !kept) return kept;
        same = std::prev(book_.all.end());
        if (asks) asks(*same);
    } else if (top && !same->of.contains(*top)) {
        // Another run waits for it as well: it is gone with the last of them.
        Book       next = book_;
        const auto id   = same->id;
        std::ranges::find(next.all, id, &Question::id)->of.insert(*top);
        if (auto kept = keep(std::move(next)); !kept) return kept;
        same = std::ranges::find(book_.all, id, &Question::id);
    }
    return refused(std::format("{}{}", kQuestion, same->id), std::format("waits for the owner's word: {}", same->what), std::format("luban may {} --wait", same->id));
}

bool Authority::would_ask(const openas::aflow::Bound& bound, const Whoever& by) {
    const std::scoped_lock held{lock_};
    std::vector<Given> given;
    const auto may = rules(given, by.passed);
    if (!may) return true;
    return std::ranges::any_of(kVerbs, [&](const Verb& v) {
        if (v.owners || v.stops || !openas::asks_first(v.effect) || !bound.holds({.name = std::string{v.name}, .summary = {}, .effect = v.effect}, bound.places.empty() ? std::nullopt : std::optional<std::string_view>{bound.places.front()})) return false;
        return luban::rule(*may, given, {.verb = v, .place = bound.places.empty() ? std::string{} : bound.places.front(), .own = true, .outside = by.outside}, by.who, clock()).says == Says::ask;
    });
}

bool Authority::sees(std::string_view place, const Whoever& by) {
    const std::scoped_lock held{lock_};
    std::vector<Given> given;
    const auto may = rules(given, by.passed);
    return may && luban::sees(*may, given, place, by.who, clock());
}

bool Authority::let_now(Act act, const Whoever& by) {
    const std::scoped_lock held{lock_};
    act.outside = by.outside;
    std::vector<Given> given;
    const auto may = rules(given, by.passed);
    if (!may) return false;
    const auto ruling = luban::rule(*may, given, act, by.who, clock());
    if (ruling.says != Says::yes) return false;
    Book next = book_;
    return !use(next, ruling.by, given, act.place) || keep(std::move(next)).has_value();
}

bool Authority::of_one_run(const openas::Actor& who) const {
    constexpr std::string_view kAgent = "agent:";
    const auto                 without = [&](std::string_view name) { return !is_agent(home_, name); };
    return (who.kind == openas::Kind::agent && without(who.name))
           || std::ranges::any_of(who.via, [&](std::string_view one) { return one.starts_with(kAgent) && without(one.substr(kAgent.size())); });
}

bool Authority::left(const Question& q) const {
    return q.state == Question::State::waits && !q.of.empty() && !named(q.who) && at_work && std::ranges::none_of(q.of, at_work);
}

std::optional<RunId> holds_for(const Question& q);

std::vector<Json> Authority::gone_with_their_runs() {
    const std::scoped_lock held{lock_};
    Book                    next = book_;
    std::vector<Json>       gone;
    std::set<std::uint32_t> go;
    auto                    stay = kLeft;
    for (const auto& q : next.all | std::views::reverse)
        if (left(q) && (of_one_run(q.who) || stay-- <= 0)) go.insert(q.id);
    std::erase_if(next.all, [&](const Question& q) {
        if (!go.contains(q.id)) return false;
        auto one     = to_json(q);
        one["state"] = "gone";
        gone.push_back(std::move(one));
        return true;
    });
    // What was let for one run is used once that is over.
    bool over = false;
    for (auto& q : next.all)
        if (const auto run = holds_for(q); run && at_work && open(q) && !at_work(*run)) q.grant->runs = q.ran = std::max(q.ran, 1u), over = true;
    if ((gone.empty() && !over) || !keep(std::move(next))) return {};
    return gone;
}

std::vector<Json> Authority::lapsed() {
    const std::scoped_lock held{lock_};
    std::vector<Json> out;
    for (auto& q : book_.all) {
        if (q.lapsed || q.state != Question::State::let || !q.grant || (q.grant->holds_at(clock()) && in_use(q))) continue;
        q.lapsed = unsettled_ = true;
        out.push_back(told(q));
    }
    return out;
}

// Of the host a kind is let for the run that asked, whose number its place ends with (of_the_host), unless it was let for every run.
std::optional<RunId> holds_for(const Question& q) {
    if (q.state != Question::State::let || !q.grant || q.places.size() != 1 || q.grant->places != q.places || !q.places.front().starts_with(std::format("{}/", at::host))) return std::nullopt;
    const std::string_view last {std::string_view{q.places.front()}.substr(q.places.front().rfind('/') + 1)};
    RunId                  run = 0;
    return std::from_chars(last.data(), last.data() + last.size(), run).ec == std::errc{} ? std::optional{run} : std::nullopt;
}

Json Authority::told(const Question& q) const {
    auto out = to_json(q);
    if (const auto run = holds_for(q)) out["holds_for"] = *run;
    if (q.state == Question::State::let && !open(q)) out["state"] = "used";
    // How often the owner let this one do such a thing there before.
    const auto kind_of_place = [](const Question& one) { return one.places.empty() ? std::string_view{} : std::string_view{one.places.front()}.substr(0, one.places.front().find('/')); };
    const auto before = std::ranges::count_if(book_.all, [&](const Question& o) {
        return o.id != q.id && o.state == Question::State::let && o.verb == q.verb && o.who.kind == q.who.kind && o.who.name == q.who.name && o.who.via == q.who.via
            && kind_of_place(o) == kind_of_place(q);
    });
    if (before != 0) out["before"] = before;
    return out;
}

// Whoever has read what came from outside may have been led by it, and answers for nobody but themselves.
bool answers_for_none(const May& may, const Whoever& by) {
    return by.outside && !(by.who.kind == openas::Kind::person && by.who.via.empty()) && may.model_of(by.who) != Model::open;
}

std::optional<Json> Authority::told(const Question& q, const May& may, std::span<const Given> given, const Whoever& by) const {
    const auto& who = by.who;
    if (!(q.who == who || openas::acts_for(q.who, who) || is_owner(may, who) || luban::sees(may, given, at::questions, who, clock()))) return std::nullopt;
    auto out = told(q);
    // Whoever may answer for the owner is told which.
    if (q.state == Question::State::waits && !is_owner(may, who) && !answers_for_none(may, by) && answers(may, given, q, who)) out["answerable"] = true;
    // The like was let before: whoever's system it is may leave the next to the admin.
    const auto act   = acts_of(q).front();    // all of them are of one kind
    const auto admin = the_admin();
    if (q.state == Question::State::waits && is_owner(may, who) && !is_owner(may, admin) && out.contains("before") && !may.admin.gives && may.admin.asks_to_give
        && !book_.gives.contains(class_of(act)) && answers(may, given, q, admin))
        out["like"] = class_of(act);
    return out;
}

Json Authority::lasting(const Given& g, const May& may) const {
    const auto text = openas::format(g.grant);
    const bool admins = g.by == Given::By::built_in && g.grant.actor.name == kAdmin;
    Json out {{"word", word_of(g.grant)}, {"grant", text}, {"who", openas::format(g.grant.actor)}, {"effect", openas::name(g.grant.effect)}};
    if (g.grant.scope != std::vector<std::string>{"*"}) out["verbs"] = g.grant.scope;
    if (!g.grant.places.empty()) out["places"] = g.grant.places;
    if (g.grant.answers) out["answers"] = *g.grant.answers;
    if (g.grant.until) out["until"] = in_ms(*g.grant.until);
    if (g.grant.runs) out["left"] = *g.grant.runs - g.ran;
    if (const auto used = used_.find(text); used != used_.end()) out["used"] = used->second;
    if (admins && !g.except.empty()) out["asks_first"] = g.except;
    if (admins && !may.admin.never.empty()) out["never"] = may.admin.never;
    switch (g.by) {
        case Given::By::written:
            out["by"]   = "may.toml";
            out["back"] = {"luban", "deny", out["word"]};
            break;
        case Given::By::built_in:
            out["by"]      = "luban";
            out["instead"] = admins ? "may = \"none\" in [admin] of may.toml; or `asks` and `never` there, for some of it" : "owner = \"person\" in may.toml";
            break;
        case Given::By::passed: out["by"] = "whoever started it"; break;
        case Given::By::answered: out["by"] = "answer"; break;
    }
    return out;
}

Answer Authority::list(const Whoever& by) {
    const auto& who = by.who;
    const auto  runs = handed ? handed() : std::vector<Handed>{};    // it takes the table's lock
    const std::scoped_lock held{lock_};
    std::vector<Given> given;
    const auto may = rules(given, by.passed);
    if (!may) return std::unexpected(may.error());
    Json out {{"questions", Json::array()}, {"given", Json::array()}};
    const bool all = is_owner(*may, who) || luban::sees(*may, given, at::questions, who, clock());
    for (const auto& q : book_.all | std::views::filter([&](const Question& one) { return open(one); }))
        if (auto one = told(q, *may, given, by)) {
            one->erase("would");    // each by its number
            out["questions"].push_back(std::move(*one));
        }
    out["owner"] = openas::short_form(may->owner);
    if (may->strict || may->cap != openas::Cap{}) out["cap"] = may->cap.effect ? std::string{openas::name(*may->cap.effect)} : "none";
    // What it may still do once it has read what came from outside, and whether it has.
    out["model"] = kModels[std::to_underlying(may->model_of(who))];
    if (by.outside) out["outside"] = true;
    for (const auto& g : given) {
        if (g.by == Given::By::answered || !(all || (g.grant.actor.kind == who.kind && g.grant.actor.name == who.name))) continue;
        Json one {{"grant", openas::format(g.grant)}, {"by", g.by == Given::By::written ? "may.toml" : g.by == Given::By::built_in ? "luban" : "whoever started it"}};
        // What goes with being the admin is told with what it leaves out.
        if (g.by == Given::By::built_in && g.grant.actor.name == kAdmin && !g.grant.answers) {
            if (!g.except.empty()) one["asks_first"] = g.except;
            if (!may->admin.never.empty()) one["never"] = may->admin.never;
        }
        out["given"].push_back(std::move(one));
    }
    // All of these in one list, with the answers that let more than one time, and the way each is taken back.
    out["lasting"] = Json::array();
    const auto theirs = [&](const openas::Actor& actor) { return all || (actor.kind == who.kind && actor.name == who.name); };
    for (const auto& q : book_.all) {
        const Given g {q.grant.value_or(openas::Grant{}), Given::By::answered, q.ran};
        if (q.state != Question::State::let || !open(q) || !lasts(g) || !theirs(q.who)) continue;
        auto one = lasting(g, *may);
        one.update({{"word", std::to_string(q.id)}, {"question", q.id}, {"what", q.what}, {"since", q.said}, {"back", {"luban", "deny", std::to_string(q.id)}}});
        if (const auto run = holds_for(q)) one["run"] = *run;
        if (q.by_admin) one["by"] = "admin";
        if (q.unused) one["unused"] = q.unused->count();
        out["lasting"].push_back(std::move(one));
    }
    if (all)
        for (const auto& one : given_to_the_admin(*may)) {
            const auto since = book_.gives.find(one);
            Json       row {{"word", word_of(one)}, {"class", one}, {"who", openas::format(the_admin())}, {"by", may->admin.gives ? "may.toml" : "answer"}};
            if (!may->admin.gives && since != book_.gives.end()) row["since"] = since->second, row["back"] = {"luban", "deny", row["word"]};
            else row["instead"] = "`gives` of [admin] in may.toml";
            out["gives"].push_back(std::move(row));
        }
    for (const auto& g : given)
        if ((g.by == Given::By::written || g.by == Given::By::built_in) && theirs(g.grant.actor) && g.grant.holds_at(clock()) && g.grant.within(g.ran)) out["lasting"].push_back(lasting(g, *may));
    for (const auto& r : runs) {
        if (!theirs(r.grant.actor)) continue;
        auto one = lasting({r.grant, Given::By::passed, 0}, *may);
        one.update({{"run", r.run}, {"since", r.since}, {"back", {"luban", "stop", std::to_string(r.run)}}});
        out["lasting"].push_back(std::move(one));
    }
    return out;
}

std::optional<Json> Authority::one(std::uint32_t id, const Whoever& by) {
    const std::scoped_lock held{lock_};
    const auto q = std::ranges::find(book_.all, id, &Question::id);
    std::vector<Given> given;
    const auto may = rules(given, by.passed);
    return q == book_.all.end() || !may ? std::nullopt : told(*q, *may, given, by);
}

// `host/run/12`, which is asked once, whatever else of the kind follows.
bool of_the_host(const Act& act) { return act.place.starts_with(std::format("{}/", at::host)); }

Answer Authority::let(std::uint32_t id, const Let& how, const Whoever& whoever) {
    const auto& by = whoever.who;
    const std::scoped_lock held{lock_};
    Book next = book_;
    const auto q = std::ranges::find(next.all, id, &Question::id);
    if (q == next.all.end()) return refused(std::format("{}{}", kQuestion, id), "is not there", "luban may");
    std::vector<Given> given;
    const auto may = rules(given, whoever.passed);
    if (!may) return std::unexpected(may.error());
    const bool longer = how.always || how.lasts, admins = !is_owner(*may, by) && name_of_agent(by) == kAdmin;
    // What the admin would let for longer and may not is told to whoever's system it is, with the question.
    const auto propose = [&](std::string why) -> Answer {
        q->proposed = how.always ? may->admin.most : std::min(*how.lasts, may->admin.most);
        if (auto kept = keep(std::move(next)); !kept) return std::unexpected(std::move(kept.error()));
        return refused(std::format("{}{}", kQuestion, id), std::move(why));
    };
    if (admins && longer && q->state == Question::State::waits && answers_for_none(*may, whoever)
        && answers(*may, given, *q, by))
        return propose("is not let by one that has read what came from outside: the owner is told that you would let it, and for how long");
    if (answers_for_none(*may, whoever))
        return refused(std::format("{}{}", kQuestion, id), "is not answered by one that has read what came from outside: that may have been written to lead it", "whoever's system this is answers, or an agent that has not read it");
    const auto act      = acts_of(*q).front();
    const auto approved = answers(*may, given, *q, by);
    if (!approved) return refused(std::format("{}{}", kQuestion, id), std::format("is not {}'s to answer: it is asked of {}", openas::short_form(by), openas::short_form(may->owner)));
    // Who answers for the owner answers what waits, and for that once: a grant is the owner's alone to give (openas 5.4).
    if (!is_owner(*may, by) && q->state != Question::State::waits) return refused(std::format("{}{}", kQuestion, id), std::string{kAnswered});
    const bool gives = admins && std::ranges::any_of(given_to_the_admin(*may), [&](const auto& one) { const auto of = read_class(one); return of && is_of(*of, act); });
    if (how.and_the_like && !is_owner(*may, by)) return refused("--admin", "is the owner's to say: what the admin may let others do for longer");
    if (how.and_the_like && may->admin.gives) return refused("--admin", "changes nothing: `gives` of [admin] in may.toml says what the admin may let others do for longer", "write it there");
    if (how.and_the_like && !answers(*may, given, *q, the_admin()))
        return refused("--admin", "is not for a question of the admin's own, of what it started, or of what it has to ask for itself");
    if (admins && longer && !gives) return propose("is let once by whoever answers for the owner: the owner is told that you would let it for longer");
    if (!is_owner(*may, by) && longer && !gives)
        return refused(std::format("{}{}", kQuestion, id), "is let once by whoever answers for the owner: for longer is the owner's to give", std::format("luban allow {}", id));
    if (q->state == Question::State::let && !open(*q)) return refused(std::format("{}{}", kQuestion, id), "was let, and that is used: whoever needs it again asks again");
    auto grant = grant_of(act, q->who);
    grant.places = q->places;
    if (admins && longer) grant.until = clock() + (how.always ? may->admin.most : std::min(*how.lasts, may->admin.most));
    else if (how.lasts) grant.until = clock() + *how.lasts;
    // Of the host a kind is let as a whole: for the run that asked, whose number its place ends with; or for every run of whoever asks.
    else if (of_the_host(act)) grant.places = {how.always ? act.place.substr(0, act.place.rfind('/')) : act.place};
    else if (!how.always) grant.runs = 1;
    q->by_admin = admins && longer;
    q->unused   = q->by_admin ? may->admin.unused : std::nullopt;
    q->proposed.reset();
    if (how.and_the_like) next.gives.try_emplace(class_of(act), now());
    q->grant  = std::move(grant);
    q->ran    = 0;
    q->lapsed = false;
    q->state  = Question::State::let;
    q->said   = now();
    use(next, *approved, given);
    auto out = told(*q);
    if (auto kept = keep(std::move(next)); !kept) return std::unexpected(std::move(kept.error()));
    return out;
}

Answer Authority::deny(std::uint32_t id, const Whoever& whoever) {
    const auto& by = whoever.who;
    const std::scoped_lock held{lock_};
    Book next = book_;
    const auto q = std::ranges::find(next.all, id, &Question::id);
    if (q == next.all.end()) return refused(std::format("{}{}", kQuestion, id), "is not there", "luban may");
    std::vector<Given> given;
    const auto may = rules(given, whoever.passed);
    if (!may) return std::unexpected(may.error());
    const auto approved = answers(*may, given, *q, by);
    // Whoever asked takes back what still waits: that lets nobody do anything, and asked again it is another question.
    const auto name = name_of_agent(by);
    if (!approved && q->state == Question::State::waits && (openas::acts_for(q->who, by) || (!name.empty() && name == name_of_agent(q->who)))) {
        auto out     = told(*q);
        out["state"] = "taken back";
        next.all.erase(q);
        if (auto kept = keep(std::move(next)); !kept) return std::unexpected(std::move(kept.error()));
        return out;
    }
    if (!approved)
        return refused(std::format("{}{}", kQuestion, id), std::format("is not {}'s to answer: it is asked of {}", openas::short_form(by), openas::short_form(may->owner)));
    // What the admin let for longer it takes back as well.
    const bool its = q->by_admin && name_of_agent(by) == kAdmin;
    if (!is_owner(*may, by) && q->state != Question::State::waits && !its) return refused(std::format("{}{}", kQuestion, id), std::string{kAnswered});
    q->state = Question::State::denied;
    q->proposed.reset();
    q->grant.reset();
    q->said = now();
    use(next, *approved, given);
    auto out = told(*q);
    if (auto kept = keep(std::move(next)); !kept) return std::unexpected(std::move(kept.error()));
    return out;
}

Answer Authority::take_back(std::string_view word, const Whoever& whoever) {
    const auto  where = std::format("grant {}", word);
    const auto  runs  = handed ? handed() : std::vector<Handed>{};
    const std::scoped_lock held{lock_};
    std::vector<Given> given;
    const auto may = rules(given, {});
    if (!may) return std::unexpected(may.error());
    if (!is_owner(*may, whoever.who)) return refused(where, std::format("is not {}'s to take back: that is for {}", openas::short_form(whoever.who), openas::short_form(may->owner)));
    if (const auto one = std::ranges::find(book_.gives, word, [](const auto& g) { return word_of(std::string_view{g.first}); }); one != book_.gives.end()) {
        Book next = book_;
        next.gives.erase(one->first);
        Json out {{"class", one->first}, {"grant", one->first}, {"who", openas::format(the_admin())}, {"state", "taken back"}};
        if (auto kept = keep(std::move(next)); !kept) return std::unexpected(std::move(kept.error()));
        return out;
    }
    if (const auto r = std::ranges::find(runs, word, [](const Handed& one) { return word_of(one.grant); }); r != runs.end())
        return refused(where, std::format("was given to run {} when it was started, and ends with it", r->run), std::format("luban stop {}", r->run));
    const auto g = std::ranges::find_if(given, [&](const Given& one) { return one.by != Given::By::answered && word_of(one.grant) == word; });
    if (g == given.end()) return refused(where, "is not there", "luban may");
    auto out = lasting(*g, *may);
    if (g->by == Given::By::built_in) return refused(where, "is luban's own: no word takes it back, and what you write does", std::format("{}", out["instead"].get<std::string>()));
    std::error_code ec;
    const auto file = std::filesystem::weakly_canonical(home_.root / "may.toml", ec);    // where it is a link, what that leads to
    const auto text = read_file(file);
    if (!text || !*text) return refused(file.string(), text ? "is not there" : text.error());
    const auto left = without_grant(**text, g->grant);
    if (!left) return std::unexpected(Problems{{std::format("{}: {}", file.string(), left.error().front().where), left.error().front().what, left.error().front().help}});
    if (const auto wrote = write_file(file, *left); !wrote) return refused(file.string(), std::format("cannot be written, and nothing is done: {}", wrote.error()));
    // Written there again it is another one, and none of it is used.
    Book next = book_;
    next.written.erase(openas::format(g->grant));
    used_.erase(openas::format(g->grant));
    static_cast<void>(keep(std::move(next)));
    out["state"] = "taken back";
    out.erase("back");
    return out;
}

}  // namespace luban
