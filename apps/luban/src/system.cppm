// luban.cli.system: the commands about the system and those who work on it: who one is here and what waits, what may be
// done, the agents that have a name and the one that looks after the system, what happened, what is known, and luban's
// services. Each asks the luban outside of a run, or the manager of this home, which judges it and answers.
export module luban.cli.system;

import std;
export import luban.cli.command_tree;

export namespace luban {

// The status of the command; nothing where it is none of these.
std::optional<int> of_the_system(const Typed& t);
// `luban show` of one that is no run.
int show(const Typed& t, std::string_view kind, const std::string& name);

}  // namespace luban

module :private;

import luban.ipc.client;
import luban.cli.attach;
import luban.home;
import luban.environment.catalog;
import luban.provision.places;
import luban.home.services;
import luban.cli.asking;
import luban.cli.at;
import luban.cli.standby;
import luban.cli.visit;
import luban.authority.verbs;
import luban.xbus.node;
import openas;
import openbus;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import mcpplibs.os.terminal;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using Rows   = std::vector<std::vector<std::string>>;    // what is known of one thing
using Things = std::vector<std::vector<Cell>>;           // a row for each

// ── what may be done ─────────────────────────────────────────────────

// Whoever asks it is told how to wait, and whoever may answer how to answer.
Steps next_of_question(const Json& q, bool mine) {
    mine             = mine && !q.value("answerable", false);    // in a run, and yet it may answer this one
    const auto id    = std::to_string(q.value("question", 0u));
    const auto state = word(q, "state");
    if (state == "let") return mine ? Steps{} : Steps{{"take it back", {"luban", "deny", id}}};
    if (state != "waits") return {};
    if (mine) return {{"wait for the answer", {"luban", "may", id, "--wait"}}, {"take the question back", {"luban", "deny", id}}};
    // Of the host such a thing is let for the run that asks, and for every run of the one that asks where that was let before.
    const bool of_the_host = word(q, "verb").starts_with("host.");
    Steps next {{of_the_host ? "let it do such things until that run is over" : "let it be done once", {"luban", "allow", id}}, {"say no to it", {"luban", "deny", id}}};
    if (of_the_host && q.contains("before")) next.insert(next.end() - 1, {"let it do such things in every run", {"luban", "allow", id, "--always"}});
    if (q.contains("proposed")) next.insert(next.begin() + 1, {"let it for as long as the admin would", {"luban", "allow", id, "--for", std::format("{}h", std::max<std::int64_t>(1, q["proposed"].get<std::int64_t>() / 3600))}});
    if (q.contains("like")) next.insert(next.end() - 1, {"let it, and leave the like to the admin from now on", {"luban", "allow", id, "--admin"}});
    return next;
}

std::string until(const Json& q) {
    if (q.contains("holds_for")) return std::format("as long as run {}", q["holds_for"].get<RunId>());
    const auto grant = openas::parse_grant(word(q, "grant"));
    if (!grant) return {};
    if (grant->until) return std::format("for another {}", since(now(), std::chrono::duration_cast<std::chrono::milliseconds>(grant->until->time_since_epoch()).count()));
    return grant->runs ? "once" : "always";
}

void show_flow(const Json& flow) {
    std::vector<std::vector<std::string>> rows;
    const auto may = flow.value("may", std::vector<std::string>{});
    for (std::string_view head = "does at most"; const auto& one : may) rows.push_back({std::string{std::exchange(head, "")}, one});
    if (may.empty()) rows.push_back({"does at most", "nothing: it only reads"});
    rows.push_back({"requests", std::to_string(flow.value("requests", 0u))});
    rows.push_back({"takes at most", std::format("{}s", flow.value("seconds", 0ull))});
    if (flow.contains("args")) rows.push_back({"args", flow["args"].dump()});
    facts(rows);
    put("{}", legible(flow.value("text", std::string{}), true));
}

std::string line_of_question(const Json& q) {
    const auto state = word(q, "state");
    auto line = std::format("question {} of {}: {}", q.value("question", 0u), who_of(word(q, "who")), word(q, "what"));
    if (state == "let") line += std::format("; let {}", until(q));
    else if (state != "waits") line += std::format("; {}", state);
    if (const auto before = q.value("before", 0); before != 0 && state == "waits") line += std::format("; the like was let {} before", before == 1 ? "once" : std::format("{} times", before));
    if (q.contains("proposed")) line += "; the admin would let it for longer";
    return line;
}

// A grant that lasts, as a row a person reads: by what word it is taken back, whose it is, what it lets, and for how long.
std::string what_it_lets(const Json& g) {
    if (g.contains("class")) return std::format("lets others for longer: {}", word(g, "class"));
    if (g.contains("what")) return word(g, "what");
    auto out = g.contains("answers") ? std::format("answers for the owner what {} asks, up to {}", word(g, "answers") == "*" ? "anybody" : who_of(word(g, "answers")), word(g, "effect")) : word(g, "effect");
    for (const auto& [name, says] : {std::pair{"verbs", ": "}, {"places", ", at "}, {"asks_first", "; asks first: "}, {"never", "; never: "}})
        if (const auto those = words_of(g, name); !those.empty()) out += says + joined_words(those);
    return out;
}

std::string how_long(const Json& g) {
    if (g.contains("run")) return std::format("as long as run {}", g["run"].get<RunId>());
    if (g.contains("until")) return std::format("for another {}", since(now(), g["until"].get<std::int64_t>()));
    const auto left = g.value("left", 0u);
    return left == 0 ? "always" : left == 1 ? "once more" : std::format("{} times more", left);
}
std::string last_used(const Json& g) { return g.contains("used") ? std::format("{} ago", since(g["used"].get<std::int64_t>(), now())) : ""; }

void list_lasting(const Json& all) {
    Things rows;
    for (const auto& g : all) rows.push_back({word(g, "word"), who_of(word(g, "who")), how_long(g), last_used(g), word(g, "by"), what_it_lets(g)});
    list({{"PERMISSION"}, {"WHO"}, {"FOR HOW LONG", 1}, {"LAST USED", 3}, {"BY", 2}, {"MAY", 0, Holds::words}}, rows);
}

int show_lasting(const Typed& t, const Json& g, bool can_take_back) {
    Steps next;
    if (const auto back = words_of(g, "back"); can_take_back && !back.empty()) next.push_back({"take it back", back});
    if (t.json()) return give(g, next);
    Rows rows {{"permission", word(g, "word")}, {"who", who_for_whom(word(g, "who"))}, {"may", what_it_lets(g)}, {"for how long", how_long(g)}, {"last used", g.contains("used") ? last_used(g) : "never"}, {"by", word(g, "by")}};
    if (g.contains("instead")) rows.push_back({"instead", word(g, "instead")});
    facts(rows);
    go_on(next);
    return 0;
}

// One that is no answer to a question has a word for a number: `g` and six digits, and `c` where it is what the admin may let others do.
bool is_a_permission(std::string_view word) { return word.size() == 7 && (word.starts_with('g') || word.starts_with('c')); }

// A question at another node of the owner's, `study:12`, is that node's to show and to answer.
std::optional<int> at_its_node(const Typed& t) {
    const auto colon = t.words.empty() ? std::string::npos : t.words.front().find(':');
    if (colon == std::string::npos) return std::nullopt;
    Typed there = t;
    there.words = {t.words.front().substr(0, colon), t.command, t.words.front().substr(colon + 1)};
    there.words.insert(there.words.end(), t.words.begin() + 1, t.words.end());
    for (const auto& [option, value] : t.options) {
        there.words.push_back(option);
        if (!value.empty()) there.words.push_back(value);
    }
    there.command = "at";
    return at(there);
}

// What waits at the owner's other nodes: each is asked at once, and one that is away keeps nobody waiting for long.
constexpr auto kSoon = std::chrono::seconds{4};
struct Elsewhere {
    std::string node, called;
    Answer      said;
};
std::vector<Elsewhere> elsewhere(Outside& outside) {
    const auto self = outside.ask("node");
    std::vector<Elsewhere> all;
    if (!self || !self->value("on", false)) return all;
    for (const auto& one : self->value("nodes", std::vector<std::string>{}))
        if (one != self->value("node", std::string{})) all.push_back({one, word(self->value("names", Json::object()), one.c_str()), Json::object()});
    std::vector<std::jthread> asks;
    for (auto& one : all)
        asks.emplace_back([&one] {
            auto own = Outside::here();    // each has a way of its own
            one.said = own ? told_there(*own, one.node, {"may", "--here"}, kSoon) : Answer{std::unexpected(own.error())};
        });
    asks.clear();
    return all;
}

int may(const Typed& t) {
    if (const auto there = at_its_node(t)) return *there;
    if (!t.words.empty()) {
        const auto id = number<std::uint32_t>(t.words.front());
        if (is_a_permission(t.words.front()))
            return asks(t, "may", Json::object(), "the permission is not known", [&](Outside& outside, const Json& said) {
                for (const auto* those : {"lasting", "gives"})
                    for (const auto& g : said.value(those, Json::array()))
                        if (word(g, "word") == t.words.front()) return show_lasting(t, g, !outside.in_a_run());
                return refuse("the permission is not known", {{t.words.front(), std::string{kNotThere}, "luban may"}}, t.json());
            });
        if (!id) return misunderstood(std::format("`{}` is no question's number, and no permission's word", t.words.front()), t.command);
        return asks(t, "may", {{"question", *id}, {"wait", t.has("--wait")}}, "the question is not known", [&](Outside& outside, const Json& q) {
            if (t.json()) give(q, next_of_question(q, outside.in_a_run()));
            else {
                tell("{}", line_of_question(q));
                // Of a program all that it would have, as `luban run --explain` says it.
                if (const auto record = q.contains("would") ? read_record(q["would"]) : std::unexpected(std::string{})) static_cast<void>(show_explained(*record, q["would"]));
                // Of an action flow its bounds, and its code whole: that is what a yes is to.
                else if (q.contains("would") && q["would"].contains("text")) show_flow(q["would"]);
            }
            // Whoever waited goes on by the status.
            const auto state = word(q, "state");
            return state == "let" || state == "used" ? 0 : state == "waits" ? kAsked : kNo;
        });
    }
    return asks(t, "may", Json::object(), "what may be done is not known", [&](Outside& outside, Json said) {
        const bool others = !t.has("--here") && !outside.in_a_run();
        if (t.json()) {
            if (others)
                for (const auto& one : elsewhere(outside)) {
                    Json waits = Json::array();
                    if (one.said)
                        for (const auto& q : one.said->value("questions", Json::array()))
                            if (word(q, "state") == "waits") waits.push_back(q);
                    said["elsewhere"].push_back({{"node", one.node}, {"called", one.called}, {"reached", one.said.has_value()}, {"questions", waits}});
                }
            return give(said);
        }
        const auto questions = said.value("questions", Json::array());
        std::size_t shown = 0;
        // What was let for longer is with all else that lasts.
        const auto lasts = [](const Json& q) { return word(q, "state") == "let" && until(q) != "once"; };
        for (const bool waits : {true, false})
            for (const auto& q : questions)
                if ((word(q, "state") == "waits") == waits && !lasts(q)) {
                    tell("{}", line_of_question(q));
                    // The first, and what is there for this one alone.
                    go_on(next_of_question(q, outside.in_a_run()), 1 + (q.contains("proposed") ? 1 : 0) + (q.contains("like") ? 1 : 0) + (q.contains("before") && word(q, "verb").starts_with("host.") ? 1 : 0));
                    ++shown;
                }
        if (shown == 0) tell("nothing waits for a word");
        for (const auto& one : others ? elsewhere(outside) : std::vector<Elsewhere>{}) {
            const auto name = one.called.empty() ? one.node.substr(0, 12) : one.called;
            if (!one.said) tell("{} is not reached now: what waits there is not known", name);
            else
                for (const auto& q : one.said->value("questions", Json::array())) {
                    if (word(q, "state") != "waits") continue;
                    tell("{}: {}", name, line_of_question(q));
                    go_on({{"let it be done", {"luban", "allow", std::format("{}:{}", name_to_type(one.called, one.node), q.value("question", 0u))}}});
                }
        }
        auto lasting = said.value("lasting", Json::array());
        for (const auto& one : said.value("gives", Json::array())) lasting.push_back(one);
        if (!lasting.empty()) {
            heading("what may be done without a word");
            list_lasting(lasting);
        }
        tell("the owner is {}{}", word(said, "owner"), said.contains("cap") ? std::format("; nothing above {} is done for anybody else", word(said, "cap")) : "");
        if (!lasting.empty()) go_on({{"one of them in full, and how it is taken back", {"luban", "may", "<permission>"}}});
        return 0;
    });
}

int answer(const Typed& t) {
    if (const auto there = at_its_node(t)) return *there;
    const bool let = t.command == "allow";
    const auto id  = number<std::uint32_t>(t.words.front());
    if (!id && !let && is_a_permission(t.words.front()))
        return asks(t, t.command, {{"grant", t.words.front()}}, "nothing was taken back", [&](Outside&, const Json& g) {
            if (t.json()) return give(g);
            did("taken back from {}: {}", who_of(word(g, "who")), what_it_lets(g));
            return 0;
        });
    if (!id) return misunderstood(std::format("`{}` is no question's number{}: `luban may` lists them", t.words.front(), let ? "" : ", and no grant's word"), t.command);
    if (t.has("--for") && t.has("--always")) return misunderstood("--for and --always are two answers to one question", t.command);
    Json with {{"question", *id}, {"always", t.has("--always")}, {"admin", t.has("--admin")}};
    if (const auto time = t.value("--for")) {
        const auto lasts = read_time(*time);
        if (!lasts) return misunderstood(std::format("`{}` is no time, as in 30m or 2h", *time), t.command);
        with["lasts"] = lasts->count();
    }
    return asks(t, t.command, with, "nothing was said", [&](Outside&, const Json& q) {
        if (t.json()) return give(q);
        did("{}", line_of_question(q));
        if (let) tell("whoever asked goes on when it asks again; take it back: luban deny {}", *id);
        return 0;
    });
}

// ── who one is ───────────────────────────────────────────────────────

std::string line_of_notice(const Json& n) {
    const auto times = n.value("times", 1u);
    return std::format("{} {}: {}{} ({} ago)", who_of(word(n, "from")), word(n, "kind"), word(n, "what"), times > 1 ? std::format(", {} times", times) : "", since(n.value("when", std::int64_t{0}), now()));
}

int me(const Typed& t) {
    return asks(t, "me", Json::object(), "who this is cannot be told", [&](Outside& outside, Json m) {
        if (const auto more = outside.ask("mine")) m.update(*more);    // of an agent; the rest is there without it
        const bool in_a_run = outside.in_a_run(), owner = m.value("owner", false);
        const auto rights    = m.value("may", Json::object());
        const auto undecided = m.value("undecided", std::vector<RunId>{});
        const auto admin     = m.value("admin", Json::object());
        Steps next;
        for (const auto& q : rights.value("questions", Json::array()))
            if (word(q, "state") == "waits") next.append_range(next_of_question(q, !owner));
        for (const auto id : undecided | std::views::take(3)) next.push_back({std::format("decide on what run {} changed", id), {"luban", "diff", std::to_string(id)}});
        if (owner && !in_a_run && admin.contains("name") && words_of(admin, "program").empty()) next.push_back({"choose the agent that looks after this system", {"luban", "admin"}});
        if (m.value("notices", Json::array()).size() > 5) next.push_back({"all you have not seen", {"luban", "notices"}});
        if (in_a_run) next.push_back({"wait for what happens next", {"luban", "events", "--wait"}});
        if (t.json() || in_a_run) next.push_back({"every command, and what each does to the world", {"luban", "help", "--json"}});
        if (t.json()) return give(m, next);

        const auto whom = words_of(m, "for");
        Rows rows {{"you are", std::format("{}{}{}", who_of(word(m, "who")), whom.empty() ? "" : ", for " + (whom | std::views::transform([](const auto& w) { return who_of(w); }) | std::views::join_with(std::string_view{", for "}) | std::ranges::to<std::string>()),
                                           owner ? ", whose system this is" : "")}};
        if (const auto purpose = word(m, "purpose"); !purpose.empty()) rows.push_back({"to", purpose});
        if (const auto r = m.contains("run") ? read_record(m["run"]) : std::unexpected(std::string{})) rows.push_back({"in", std::format("run {}, {}, at {}", r->id, r->environment.name, r->work)});
        if (m.contains("system")) rows.push_back({"system", word(m["system"], "line")});
        if (admin.contains("name")) {
            const auto body = words_of(admin, "program");
            rows.push_back({"looked after", body.empty() ? "by nobody yet" : std::format("by agent admin ({}), {}", body.front(), admin.contains("run") ? std::format("run {}", admin["run"].get<RunId>()) : word(admin, "why"))});
        }
        if (const auto runs = m.value("runs", std::vector<RunId>{}); !runs.empty()) rows.push_back({"your runs", runs | std::views::transform([](RunId id) { return std::to_string(id); }) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()});
        // Whoever has a system may do all with it; what others may do there has a page.
        if (const auto others = rights.value("lasting", Json::array()).size(); owner && others != 0) {
            rows.push_back({"others may", std::format("do {} without a word of yours", count(others, "thing"))});
            next.push_back({"what others may do here", {"luban", "may"}});
        }
        for (std::string_view head = "may"; const auto& g : owner ? Json::array() : rights.value("given", Json::array())) {
            rows.push_back({std::string{std::exchange(head, "")}, word(g, "grant")});
            for (const auto& [name, says] : {std::pair{"asks_first", "of what is not its own, asked first: "}, {"never", "never: "}})
                if (const auto those = words_of(g, name); !those.empty()) rows.push_back({"", says + joined_words(those)});
        }
        if (!owner) rows.push_back({"", "all with your own runs; the rest is asked of the owner"});
        for (std::string_view head = "waits"; const auto& q : rights.value("questions", Json::array()))
            if (word(q, "state") == "waits") rows.push_back({std::string{std::exchange(head, "")}, line_of_question(q)});
        if (!undecided.empty() && !m.contains("system"))    // which tells of all of them
            rows.push_back({"undecided", std::format("what {} {} changed", undecided.size() == 1 ? "run" : "runs", undecided | std::views::transform([](RunId id) { return std::to_string(id); }) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>())});
        for (std::string_view head = "happened"; const auto& e : m.value("events", Json::array()) | std::views::take(5))
            rows.push_back({std::string{std::exchange(head, "")}, std::format("{} ({} ago)", word(e, "what"), since(e.value("when", std::int64_t{0}), now()))});
        for (std::string_view head = "known"; const auto& l : m.value("known", Json::array())) rows.push_back({std::string{std::exchange(head, "")}, word(l, "how")});
        for (std::string_view head = "notices"; const auto& n : m.value("notices", Json::array()) | std::views::take(5)) rows.push_back({std::string{std::exchange(head, "")}, line_of_notice(n)});
        facts(rows);
        go_on(next, 6);
        return 0;
    });
}

// ── the agents ───────────────────────────────────────────────────────

// Whether another node of the owner's went on with it (luban.standby).
bool gone(const Json& a) { return a.contains("there") && a["there"].contains("over"); }

int show_agent(const Json& a) {
    // Where its definition does not say in what it runs, that is found out each time it starts.
    const auto in = a.contains("in") || words_of(a, "program").empty() ? word(a, "in") : std::format("as is known of its program: luban run --explain --as {}", word(a, "name"));
    Rows rows {{"agent", word(a, "name")}, {"for", word(a, "purpose")}, {"program", joined_words(words_of(a, "program"))}, {"in", in}};
    rows.push_back({"runs", a.value("always", false) ? "whenever luban does" : "when it is asked for"});
    if (a.contains("tick")) rows.push_back({"looks around", std::format("after {} without an event", since(0, a["tick"].get<std::int64_t>() * 1000))});
    for (std::string_view head = "woken by"; const auto& one : words_of(a, "wake")) rows.push_back({std::string{std::exchange(head, "")}, one});
    if (a.contains("limit")) rows.push_back({"at most", std::format("{} times a day", a["limit"].get<std::uint32_t>())});
    if (a.contains("idle")) rows.push_back({"sleeps", std::format("after {} with nothing in hand", since(0, a["idle"].get<std::int64_t>() * 1000))});
    if (gone(a)) rows.push_back({"goes on at", std::format("{}, as {}: here it does nothing any more", word(a["there"], "at"), word(a["there"], "over"))});
    else if (a.contains("standby")) {
        const auto there = a.value("there", Json::object());
        rows.push_back({"goes on at", word(a, "standby") + (a.contains("lease") ? std::format(", by itself, where that is not reached for {}", since(0, a["lease"].get<std::int64_t>() * 1000)) : ", when you say so there: luban agent takeover")});
        if (there.value("held", false)) rows.push_back({"", "it does nothing here until that is reached again: by now it may go on there"});
        rows.push_back({"", there.contains("why") ? std::format("not sent: {}", word(there, "why")) : there.contains("when") ? std::format("sent there as it was {} ago", since(there["when"].get<std::int64_t>(), now())) : "it is being sent there for the first time"});
    }
    if (a.contains("there") && a["there"].contains("alone")) rows.push_back({"was sent to", std::format("{}, which is told that it goes on here when it is reached", word(a["there"], "alone"))});
    if (a.contains("run")) rows.push_back({"now", std::format("{} run {}", word(a, "state") == "asleep" ? "asleep, in" : "in", a["run"].get<RunId>())});
    else if (a.contains("why")) rows.push_back({"now", word(a, "why")});
    rows.push_back({"home", word(a, "home")});
    rows.push_back({"written in", word(a, "definition")});
    std::erase_if(rows, [](const auto& row) { return row.back().empty(); });
    facts(rows);
    return 0;
}

Cell how_it_is(const Json& a) {
    if (gone(a)) return {std::format("goes on at {}", word(a["there"], "at")), Tone::quiet};
    if (a.contains("there") && a["there"].value("held", false)) return {std::format("held still: {} is not reached", word(a, "standby")), Tone::waits};
    if (a.contains("run")) return {std::format("{} in run {}", word(a, "state"), a["run"].get<RunId>()), word(a, "state") == "running" ? Tone::good : Tone::quiet};
    return {a.value("why", a.value("always", false) ? std::string{"not there"} : std::string{"not asked for"}), Tone::quiet};
}

Steps next_of_agent(const Json& a) {
    const auto name = word(a, "name");
    if (a.contains("run")) return {{"see it at its terminal", {"luban", "attach", std::to_string(a["run"].get<RunId>())}}, {"say more of its run", {"luban", "show", std::to_string(a["run"].get<RunId>())}}};
    if (words_of(a, "program").empty()) return {{"give it a program that is its body", {"luban", "agent", "set", name, "--", "PROGRAM"}}};
    if (name == "admin") return {{"start it, and come to it", {"luban", "admin"}}};
    return {{"start it", {"luban", "run", "--as", name}}};
}

// What a line of its history has beside what happened: each value, a name of 64 digits by its first twelve. All of it is in `--json`.
std::string with_what(const Json& with) {
    std::string out;
    for (auto is = with.begin(); is != with.end(); ++is) {
        auto text = is->is_string() ? is->get<std::string>() : is->dump();
        if (text.size() == 64 && text.find_first_not_of("0123456789abcdef") == text.npos) text.resize(12);
        out += std::format("{}{} {}", out.empty() ? "" : ", ", is.key(), text);
    }
    return out;
}

// Where an agent comes from, and the lines of its history, the latest last.
int history(const Typed& t, const std::string& name) {
    return asks(t, "agent-history", {{"name", name}}, "its history is not known", [&](Outside&, const Json& self) {
        if (t.json()) return give(self);
        const auto parent = word(self, "parent");
        tell("agent {}, number {}, {} by {} {} ago", name, word(self, "number"), parent.empty() ? word(self, "origin") : std::format("forked from {}", parent), who_of(word(self, "by")), since(self.value("when", std::int64_t{0}), now()));
        Things rows;
        for (const auto& e : self["history"] | std::views::reverse) rows.push_back({std::to_string(e["n"].get<std::uint64_t>()), since(e.value("when", std::int64_t{0}), now()) + " ago", word(e, "what"), with_what(e["with"])});
        list({{"NUMBER", 1, Holds::number}, {"WHEN"}, {"WHAT"}, {"WITH", 0, Holds::text}}, rows);
        return 0;
    });
}

// Another agent from one; or the self of one, given into a directory and brought from there.
constexpr std::string_view kItsKey = "key";    // beside it, where it was asked for
int handed_on(const Typed& t, std::string_view what) {
    if (what == "export") {
        const auto to = path_here(t.words.at(1)), name = t.words.front();
        return asks(t, "agent-export", {{"name", name}, {"to", to}}, "nothing was given", [&](Outside& outside, const Json& said) {
            if (t.has("--with-key")) {
                constexpr std::string_view kNot = "its self was given, and its key was not";
                const auto keys = outside.ask("agent-keys", {{"name", name}});
                const auto key  = keys ? outside.ask("key-out", {{"subject", word(*keys, "name")}}) : keys;
                if (!key) return refuse(kNot, key.error(), t.json());
                const auto file = std::filesystem::path{to} / kItsKey;
                if (const auto wrote = write_file(file, key->value("key", std::string{}) + "\n"); !wrote) {
                    static_cast<void>(outside.ask("key-in", {{"keys", (*keys)["keys"]}, {"key", (*key)["key"]}}));    // it is where it was
                    return refuse(kNot, {{file.string(), wrote.error(), {}}}, t.json());
                }
            }
            if (t.json()) return give(said);
            put("{}", to);
            if (t.has("--with-key")) warned(Stream::Err, "Whoever has this directory can speak as agent {}: give it to nobody else, and remove the agent here once it is there.", name);
            tell_notes(said);
            return 0;
        });
    }
    Json with;
    if (what == "import") {
        with = {{"to", path_here(t.words.front())}};
        if (const auto as = t.value("--as")) with["as"] = *as;
    } else {
        with = {{"name", t.words.front()}, {"as", t.words.at(1)}, {"all", t.has("--all")}, {"words", t.values("--about")}};
        if (const auto purpose = t.value("--purpose")) with["purpose"] = *purpose;
        if (t.words.size() > 2) with["program"] = std::vector<std::string>(t.words.begin() + 2, t.words.end());
    }
    return asks(t, what == "import" ? "agent-import" : "agent-fork", with, "no agent was made", [&](Outside& outside, const Json& a) {
        // With its next key it is the one others know, from here on: that key is taken up at once, and nothing the one before it signs
        // holds any more.
        const auto file = std::filesystem::path{path_here(t.words.front())} / kItsKey;
        if (const auto key = what == "import" ? read_file(file).value_or(std::nullopt) : std::nullopt) {
            const auto name = word(a, "name");
            const auto keys = outside.ask("agent-keys", {{"name", name}});
            const auto in   = keys ? outside.ask("key-in", {{"keys", (*keys)["keys"]}, {"key", *key}, {"called", name}}) : keys;
            const auto has  = in ? outside.ask("agent-rekey", {{"name", name}}) : in;
            if (!has) return refuse(std::format("agent {} is here, and does not speak as the one others know", name), has.error(), t.json());
            std::error_code none;
            std::filesystem::remove(file, none);    // it is the current one now, and is kept with the others
        }
        if (t.json()) return give(a, next_of_agent(a));
        show_agent(a);
        tell_notes(a);
        return 0;
    });
}

int notify(const Typed& t) {
    return asks(t, "notify", {{"text", joined_words(t.words)}}, "the owner was not told", [&](Outside&, const Json& said) { return done(t, said); });
}

int notices(const Typed& t) {
    return asks(t, "notices", {{"all", t.has("--all")}}, "there are none for whoever asks", [&](Outside&, const Json& all) {
        if (t.json()) return give(all);
        if (all.empty()) return tell("{}", t.has("--all") ? "there is none" : "nothing you have not seen"), 0;
        for (const auto& n : all | std::views::reverse) tell("{}", line_of_notice(n));
        return 0;
    });
}

// The name others know an agent by, and each of its keys with what said that it is the next.
int show_keys(const Typed& t, const Json& said) {
    if (t.json()) return give(said);
    put("{}", word(said, "name"));
    put(Stream::Out, text_in(said, "keys"));
    return 0;
}

// What only a person does: its next key is had elsewhere, so that whoever has this computer cannot give the agent another one.
int keys_of(const Typed& t, const std::string& name) {
    constexpr std::string_view kNot = "its key is where it was";
    return asks(t, "agent-keys", {{"name", name}}, "its keys are not known", [&](Outside& outside, const Json& said) {
        if (t.has("--take-out")) {
            const auto key = outside.ask("key-out", {{"subject", word(said, "name")}});
            if (!key) return refuse(kNot, key.error(), t.json());
            if (t.json()) return give(*key);
            put(Stream::Out, key->value("key", std::string{}));
            warned(Stream::Err, "This is the next key of agent {}, and it is nowhere else now: keep it where this computer is not. `luban agent keys {} --bring <file>` takes it back.", name, name);
            return 0;
        }
        if (const auto file = t.value("--bring")) {
            const auto text = text_given(*file);
            if (!text) return refuse(kNot, text.error(), t.json());
            const auto done = outside.ask("key-in", {{"keys", said["keys"]}, {"key", *text}});
            return done ? 0 : refuse(kNot, done.error(), t.json());
        }
        return show_keys(t, said);
    });
}

int agent(const Typed& t) {
    const auto what = t.command.substr(t.command.rfind(' ') + 1);
    if (t.command == "agent")
        return asks(t, "agents", Json::object(), "the agents are not known", [&](Outside&, const Json& all) {
            if (t.json()) return give(all);
            Things rows;
            for (const auto& a : all)
                rows.push_back({word(a, "name"), how_it_is(a), in_short(joined_words(words_of(a, "program")), 40), word(a, "in"), a.contains("by") ? who_of(word(a, "by")) : "", word(a, "purpose")});
            list({{"AGENT"}, {"NOW"}, {"PROGRAM", 1}, {"IN", 2}, {"STARTED BY", 3}, {"FOR", 0, Holds::words}}, rows);
            return 0;
        });
    if (what == "receive") return receive_agent(t);
    if (what == "takeover") return take_over(t);
    const auto name = t.words.front();
    Json with {{"name", name}};
    if (what == "keys") return keys_of(t, name);
    if (what == "rekey") return asks(t, "agent-rekey", with, "its keys are as they were", [&](Outside&, const Json& said) { return show_keys(t, said); });
    if (what == "tell") {
        with["text"] = joined_words({t.words.begin() + 1, t.words.end()});
        return asks(t, "agent-tell", with, "nothing was said", [&](Outside&, const Json& said) {
            return t.json() ? give(said, {{"what it does with it", {"luban", "attach", std::to_string(said["run"].get<RunId>())}}}) : 0;
        });
    }
    if (what == "history") return history(t, name);
    if (what == "import" || what == "export" || what == "fork") return handed_on(t, what);
    if (what == "rm") {
        if (!t.has("--yes")) {
            const auto agreed = agreed_here(std::format("Remove agent {}, with its home and what it knows?", name));
            if (!agreed) return refuse("nothing was done", {{"this", "is for a person to agree to, and there is none at this terminal", "--yes"}}, t.json());
            if (!*agreed) return not_agreed();
        }
        return asks(t, "agent-remove", with, "the agent was not removed", [&](Outside&, const Json& said) { return tell_notes(said), done(t, said); });
    }
    for (const auto option : {"purpose", "in", "when", "tick", "limit", "idle", "standby", "lease"})
        if (const auto said = t.value(std::format("--{}", option))) with[option] = *said;
    if (with.value("standby", std::string{}) == "primary") {
        auto       outside = Outside::here();
        const auto node    = outside ? outside->ask("node") : Answer{std::unexpected(outside.error())};
        const auto one     = node ? node_meant(*node, "primary") : std::unexpected(node.error());
        if (!one) return refuse("the agent is as it was", one.error(), t.json());
        with["standby"] = *one;
    }
    if (t.has("--wake")) with["wake"] = t.values("--wake");
    if (t.words.size() > 1) {
        std::vector<std::string> body {t.words.begin() + 1, t.words.end()};
        // By its name wherever it is found then, or the file that is meant here.
        if (body.front().contains('/') || body.front().contains('\\')) body.front() = path_here(body.front());
        with["program"] = body;
    }
    return asks(t, what == "new" ? "agent-new" : "agent-set", with, what == "new" ? "no agent was made" : "the agent is as it was", [&](Outside&, const Json& a) {
        if (t.json()) return give(a, next_of_agent(a));
        show_agent(a);
        if (a.contains("later")) tell("{}", word(a, "later"));
        go_on(next_of_agent(a), 1);
        return 0;
    });
}

// The programs that are agents, of those luban knows, which are on this person's path.
std::vector<std::string> bodies() {
    std::vector<std::string> out;
    for (const auto& name : known_programs())
        if (const auto known = known_of(name); known && known->agent.value_or(false) && os::env::find_executable(name)) out.push_back(name);
    return out;
}

std::expected<std::string, Problems> body_chosen() {
    const auto all = bodies();
    if (all.empty()) return refused("no agent program", "is on the path of those luban knows", "install one (xlings install), or name it: luban agent set admin -- <program>");
    tell(Stream::Err, "The agent that looks after this system needs a program that is its body. It stays the same agent when you choose another later.");
    for (std::size_t i = 0; i < all.size(); ++i) tell(Stream::Err, "{}  {}", i + 1, all[i]);
    const auto said = asked_here(all.size() == 1 ? std::format("{}? [Y/n]", all.front()) : std::format("Which? [1-{}]", all.size()));
    if (!said) return refused("its program", "is for a person to choose, and there is none at this terminal", std::format("luban agent set admin -- {}", all.front()));
    if (all.size() == 1 && (said->empty() || *said == "y" || *said == "Y" || *said == "yes")) return all.front();
    if (const auto n = number<std::size_t>(*said); n && *n <= all.size()) return all[*n - 1];
    if (std::ranges::contains(all, *said)) return *said;
    return refused("nothing", "was chosen", "luban agent set admin -- <program>");
}

int admin(const Typed& t) {
    constexpr std::string_view kNot = "the agent that looks after this system is not there";
    auto outside = Outside::here();
    if (!outside) return refuse(kNot, outside.error(), t.json());
    if (outside->in_a_run()) return refuse(kNot, {{"its terminal", "is for a person to come to, and this is asked in a run", "luban show agent/admin"}}, t.json());
    const auto is = outside->ask("agents", {{"name", "admin"}});
    if (!is) return refuse(kNot, is.error(), t.json());
    if (words_of(*is, "program").empty()) {
        const auto body = body_chosen();
        if (!body) return refuse(kNot, body.error(), t.json());
        if (const auto set = outside->ask("agent-set", {{"name", "admin"}, {"program", std::vector{*body}}}); !set) return refuse(kNot, set.error(), t.json());
    }
    const auto run = outside->ask("want", {{"name", "admin"}, {"variables", os::env::variables()}});
    if (!run) return refuse(kNot, run.error(), t.json());
    const auto id = run->at("run").get<RunId>();
    if (t.json()) return give(*run, {{"see it at its terminal", {"luban", "attach", std::to_string(id)}}});
    // What this system does not do for it is said before its screen is there.
    const auto shown  = outside->ask("show", {{"run", id}});
    const auto record = shown ? read_record(*shown) : std::unexpected(std::string{});
    for (const auto& note : record ? record->notes : Problems{}) aside("{}", line_of(note));
    if (!os::terminal::interactive(os::terminal::stream::in)) return put("{}", id), 0;
    return attach(*outside, id, false);
}

// ── what happened, what is known, what was written down ──────────────

int events(const Typed& t) {
    Json with {{"wait", t.has("--wait")}};
    if (const auto text = t.value("--since")) {
        const auto since = number<std::uint64_t>(*text);
        if (!since && *text != "0") return misunderstood(std::format("`{}` is no event's number", *text), t.command);
        with["since"] = since.value_or(0);
    }
    return asks(t, "events", with, "what happened is not known", [&](Outside&, const Json& said) {
        const auto last = std::to_string(said.value("last", std::uint64_t{0}));
        if (t.json()) return give(said, {{"wait for the next", {"luban", "events", "--wait", "--since", last}}});
        Things rows;
        for (const auto& e : said.value("events", Json::array()))
            rows.push_back({std::to_string(e.value("id", std::uint64_t{0})), std::format("{} ago", since(e.value("when", std::int64_t{0}), now())), e.value("times", 1) > 1 ? std::to_string(e["times"].get<int>()) : "",
                            {theirs(word(e, "what")), word(e, "weight") == "now" ? Tone::waits : Tone::plain}});
        if (rows.empty()) tell("nothing happened that you may see");
        else list({{"EVENT", 1, Holds::number}, {"WHEN"}, {"TIMES", 2, Holds::number}, {"WHAT", 0, Holds::text}}, rows);
        return 0;
    });
}

std::string line_of_lesson(const Json& l) {
    std::string out = std::format("{:>4}  {}", l.value("id", 0u), text_in(l, "how"));
    if (const auto why = word(l, "why"); !why.empty()) out += std::format(" ({})", why);
    std::vector<std::string> more;
    if (const auto about = words_of(l, "about"); !about.empty()) more.push_back("about " + joined_words(about));
    if (const auto by = word(l, "by"); !by.empty()) more.push_back("by " + by);
    if (word(l, "of").empty()) more.push_back("for all");
    if (l.value("helped", 0) != 0) more.push_back(std::format("helped {}", l["helped"].get<int>()));
    if (l.value("wrong", 0) != 0) more.push_back(std::format("did not {}", l["wrong"].get<int>()));
    return more.empty() ? out : std::format("{}\n      {}", out, more | std::views::join_with(std::string_view{"; "}) | std::ranges::to<std::string>());
}

// Whose memory is meant, where that is not one's own.
Json of_an_agent(const Typed& t, Json with) {
    if (const auto name = t.value("--agent")) with["agent"] = *name;
    return with;
}

int recall(const Typed& t) {
    if (t.has("--cases"))
        return asks(t, "cases", of_an_agent(t, Json::object()), "what was met is not known", [&](Outside&, const Json& all) {
            if (t.json()) return give(all);
            for (const auto& c : all) {
                quote(std::format("{:>4}  {}  {}  {}", c.value("id", 0u), word(c, "state"), word(c, "print"), word(c, "what")));
                for (const auto& did : words_of(c, "did")) quote(did);
            }
            if (all.empty()) tell("nothing was met yet");
            return 0;
        });
    // A word that is a verb, a place or a print is what it is about.
    Json with = of_an_agent(t, Json::object());
    std::vector<std::string> words;
    for (const auto& w : t.words) {
        if (is_verb(w)) with["verb"] = w;
        else if (w.starts_with("problem-")) with["print"] = w;
        else if (w.contains('/')) with["place"] = w;
        else words.push_back(w);
    }
    with["words"] = words;
    return asks(t, "recall", with, "what is known cannot be told", [&](Outside&, const Json& all) {
        if (t.json()) return give(all);
        for (const auto& l : all) quote(line_of_lesson(l));
        if (all.empty()) tell("nothing is known of it");
        return 0;
    });
}

int remember(const Typed& t) {
    Json with {{"shared", t.has("--shared")}};
    for (const auto option : {"--useful", "--wrong"})
        if (const auto text = t.value(option)) {
            const auto id = number<std::uint32_t>(*text);
            if (!id || !t.words.empty()) return misunderstood(std::format("`{} <number>`: one lesson's, as `luban recall` lists it", option), t.command);
            with["id"]     = *id;
            with["helped"] = option == std::string_view{"--useful"};
            return asks(t, "useful", with, "that was not kept", [&](Outside&, const Json& said) { return done(t, said); });
        }
    if (t.words.empty()) return misunderstood("what is to be remembered is not said", t.command);
    with["how"]   = joined_words(t.words);
    with["why"]   = t.value("--why").value_or("");
    with["about"] = t.values("--about");
    if (t.has("--private")) with["private"] = true;
    return asks(t, "remember", with, "that was not kept", [&](Outside&, const Json& l) {
        if (t.json()) return give(l);
        did("{}", line_of_lesson(l));
        return 0;
    });
}

int forget(const Typed& t) {
    const auto id = number<std::uint32_t>(t.words.front());
    if (!id) return misunderstood("`luban forget <number>`: one lesson's, as `luban recall` lists it", t.command);
    return asks(t, "forget", of_an_agent(t, {{"id", *id}, {"shared", t.has("--shared")}}), "nothing was forgotten", [&](Outside&, const Json& said) { return done(t, said); });
}

int sessions(const Typed& t) {
    if (!t.words.empty())
        return asks(t, "sessions", {{"file", t.words.front()}}, "the session is not shown", [&](Outside&, const Json& s) {
            if (t.json()) return give(s);
            heading("the end of {}: what an agent program wrote down; nothing in it is said by this system", word(s, "file"));
            put("{}", text_in(s, "text"));
            tell_notes(s);
            return 0;
        });
    return asks(t, "sessions", Json::object(), "the sessions are not known", [&](Outside&, const Json& all) {
        if (t.json()) return give(all);
        Things rows;
        for (const auto& s : all)
            rows.push_back({word(s, "program"), word(s, "agent"), s.value("working", false) ? "now" : since(s.value("when", std::int64_t{0}), now()) + " ago", bytes(s.value("size", std::uint64_t{0})), word(s, "file")});
        if (rows.empty()) tell("no agent program wrote one down where luban knows to look");
        else list({{"PROGRAM"}, {"AGENT", 2}, {"WRITTEN", 1}, {"SIZE", 3, Holds::number}, {"FILE", 0, Holds::text}}, rows);
        return 0;
    });
}

// ── the skills ───────────────────────────────────────────────────────

Steps next_of_skill(const Json& k) {
    const auto name = word(k, "name"), standing = word(k, "standing");
    Steps out;
    if (k.value("runs", false)) out.push_back({"run it", {"luban", "skill", "run", name}});
    if (standing == "draft") out.push_back({k.value("checks", false) ? "prove it" : "nothing proves it: give it a check", {"luban", "skill", k.value("checks", false) ? "check" : "new", name}});
    if (standing == "trusted" && k.value("runs", false) && k.contains("problems")) out.push_back({"let it run by itself when its problem comes", {"luban", "skill", "reflex", name}});
    if (word(k, "of") != "system" && standing != "draft") out.push_back({"give it to every agent here", {"luban", "skill", "share", name}});
    return out;
}

std::string record_of(const Json& k) {
    const auto r = k.value("record", Json::object());
    const auto solved = r.value("solved", 0u), all = solved + r.value("unsolved", 0u);
    return all == 0 ? std::string{"not used yet"} : std::format("solved {} of {}", solved, all);
}

int show_skill(const Typed& t, const Json& k) {
    if (t.json()) return give(k, next_of_skill(k));
    Rows rows {{"skill", std::format("{} {}", word(k, "name"), word(k, "version"))}, {"when", word(k, "description")}, {"whose", word(k, "of")}, {"stands", std::format("{}, {}", word(k, "standing"), record_of(k))}, {"may do", word(k, "effect")}};
    for (const auto* what : {"problems", "verbs", "places"})
        if (k.contains(what)) rows.push_back({std::string_view{what} == "problems" ? "for" : "", joined_words(words_of(k, what))});
    rows.push_back({"is in", word(k, "at")});
    facts(rows);
    if (k.contains("how")) put("--- SKILL.md, as its writer has it\n{}", text_in(k["how"], "text"));
    go_on(next_of_skill(k), 2);
    return 0;
}

int skill(const Typed& t) {
    if (t.command == "skill")
        return asks(t, "skills", {{"print", t.value("--for").value_or("")}}, "the skills are not known", [&](Outside&, const Json& said) {
            if (t.json()) return give(said);
            Things rows;
            for (const auto& k : said["skills"]) rows.push_back({word(k, "name"), {word(k, "standing"), word(k, "standing") == "draft" ? Tone::quiet : Tone::plain}, word(k, "of"), record_of(k), word(k, "description")});
            if (rows.empty()) tell("there is none{}", t.has("--for") ? " for that" : " yet");
            else list({{"SKILL"}, {"STANDS", 1}, {"WHOSE", 2}, {"RECORD", 3}, {"WHEN", 0, Holds::words}}, rows);
            if (rows.empty() && !t.has("--for")) go_on({{"write the first", {"luban", "skill", "new", "<name>"}}});
            for (const auto& u : said.value("unread", Json::array())) tell("not read: {} {}", word(u, "where"), word(u, "what"));
            return 0;
        });
    const auto what = t.command.substr(t.command.rfind(' ') + 1), name = t.words.front();
    Json with {{"name", name}, {"replace", t.has("--replace")}, {"shared", t.has("--shared")}};
    const auto then_shown = [&](Outside&, const Json& k) { return show_skill(t, k); };
    if (what == "new") {
        with["description"] = t.value("--description").value_or("");
        // Read here, by whoever may read them.
        for (const auto option : {"how", "run", "check", "about"})
            if (const auto file = t.value(std::format("--{}", option))) {
                auto text = text_given(*file);
                if (!text) return refuse("no skill was made", text.error(), t.json());
                with[option] = std::move(*text);
            }
        return asks(t, "skill-new", with, "no skill was made", then_shown);
    }
    if (what == "check") {
        with["work"]      = path_here({});
        with["variables"] = os::env::variables();
        with["wait"]      = true;
        return asks(t, "skill-check", with, "the skill was not checked", [&](Outside&, const Json& k) {
            const bool passed = k.value("passed", false);
            if (t.json()) return give(k, next_of_skill(k)), passed ? 0 : kNo;
            answered(passed, std::format("{}: {} is {}", passed ? "its check passed" : "its check failed", name, word(k, "standing")));
            return passed ? 0 : kNo;
        });
    }
    if (what == "rm") return asks(t, "skill-remove", with, "the skill was not removed", [&](Outside&, const Json& said) { return done(t, said); });
    if (what == "reflex") with["on"] = !t.has("--off");
    return asks(t, what == "share" ? "skill-share" : "skill-reflex", with, "the skill is as it was", then_shown);
}

// ── luban's services ─────────────────────────────────────────────────

// What a service tells of itself, and the end of what it wrote.
int show_service(const Service& service, bool json) {
    constexpr std::size_t kLast = 20;
    const auto home = Home::of_this_person();
    if (!home) return refuse("the service is not known", {{"luban's directory", home.error(), {}}}, json);
    const auto node = xbus::Node::connect({.name = "luban", .router = name_in(home->bus()), .telemetry = false});
    Json out {{"name", service.name}, {"called", service.called}, {"answers_at", std::string{service.path} + "/"}, {"log", plain(home->log(service.name).string())}};
    if (node)
        for (const auto& one : (*node)->resolve("node/*/telemetry", "openbus.telemetry@0.1").value_or(std::vector<xbus::Resolved>{}))
            if (one.name == std::format("luban-{}", service.name))
                if (const auto said = (*node)->call(one.path, "dump", std::chrono::seconds{10})) out["telemetry"] = read_json(*said | std::views::join | std::ranges::to<std::string>());
    std::deque<std::string> last;
    std::ifstream log {home->log(service.name)};
    for (std::string line; std::getline(log, line);) {
        last.push_back(std::move(line));
        if (last.size() > kLast) last.pop_front();
    }
    out["said"] = last;
    const Steps next {{"start it again", {"luban", "services", "restart", std::string{service.name}}}};
    if (json) return give(out, next);
    const auto told = out.value("telemetry", Json::object());
    Rows rows {{"service", std::string{service.called}}, {"answers at", out["answers_at"]}, {"log", out["log"]}};
    rows.push_back({"running", told.is_object() && told.contains("uptime_ns") ? since(0, static_cast<std::int64_t>(told["uptime_ns"].get<double>() / 1e6)) : "not needed now"});
    const auto metrics = told.is_object() ? told.value("metrics", Json::object()) : Json::object();
    for (const auto& [name, n] : metrics.value("counters", Json::object()).get<std::map<std::string, Json>>())
        if (n != 0) rows.push_back({name, n.dump()});
    for (const auto& [name, h] : metrics.value("histograms", Json::object()).get<std::map<std::string, Json>>())
        if (h.is_object() && h.value("count", 0) != 0) rows.push_back({name, std::format("{}: half within {:.3f} ms, 99 of 100 within {:.3f} ms", h["count"].dump(), h.value("p50", 0.0) / 1e6, h.value("p99", 0.0) / 1e6)});
    facts(rows);
    for (const auto& line : last) put("  {}", line);
    return 0;
}

int list_services(const Json& listed) {
    if (listed.empty()) return tell("none runs: they are started where they are needed, and end when nothing is asked of them"), 0;
    Things rows;
    for (const auto& one : listed) {
        const bool runs = one.value("running", false);
        rows.push_back({word(one, "name"), runs ? Cell{"running", Tone::good} : one.contains("fails") ? Cell{"fails", Tone::bad} : Cell{"not needed", Tone::quiet}, runs ? since(one.value("since", std::int64_t{0}), now()) : "",
                        runs ? std::to_string(one.value("program", std::uint64_t{0})) : "", one.value("again", 0) == 0 ? "" : std::to_string(one["again"].get<int>()), theirs(word(one, "called"))});
    }
    list({{"SERVICE"}, {"STATE"}, {"FOR", 1}, {"PROGRAM", 2, Holds::number}, {"STARTED AGAIN", 3, Holds::number}, {"WHAT", 0, Holds::words}}, rows);
    for (const auto& one : listed)
        if (one.contains("fails")) warned("{} cannot be had: {}", word(one, "called"), word(one, "fails"));
    return 0;
}

// ── the networks between machines ────────────────────────────────────

int list_links(const Json& listed) {
    if (listed.empty()) {
        tell("no machine is on a link; links.toml says what a link is like");
        return go_on({{"put one there", {"luban", "run", "--link", "home", "--in", "<environment>"}}}), 0;
    }
    Things rows;
    for (const auto& one : listed) {
        std::vector<std::string> is;
        if (one.contains("behind")) is.push_back(std::format("behind {}", word(one, "behind")));
        if (one.contains("delay")) is.push_back(std::format("{} ms", one.value("delay", 0)));
        if (one.contains("forgets")) is.push_back(std::format("its router forgets after {} s", one.value("forgets", 0)));
        if (one.value("apart", false)) is.push_back("nobody sees another");
        const auto name = word(one, "link");
        rows.push_back({name.empty() ? "none" : name, "", name.empty() ? "" : std::format("{}.*", word(one, "range")), "", is | std::views::join_with(std::string_view{"; "}) | std::ranges::to<std::string>()});
        for (const auto& m : one["machines"]) rows.push_back({"", word(m, "as"), word(m, "address"), std::to_string(m.value("run", RunId{0})), word(m, "environment")});
    }
    return list({{"LINK"}, {"NAME"}, {"ADDRESS", 1}, {"RUN", 2, Holds::number}, {"ENVIRONMENT", 0, Holds::text}}, rows), 0;
}

int links(const Typed& t) {
    if (t.command == "link") return asks(t, "links", Json::object(), "the links are not known", [&](Outside&, const Json& all) { return t.json() ? give(all) : list_links(all); });
    const auto run = number<RunId>(t.words.front());
    if (!run) return misunderstood("`luban link move <run> <link>`: its number, as `luban link` lists it", t.command);
    return asks(t, "link-move", {{"run", *run}, {"link", t.words[1] == "none" ? "" : t.words[1]}}, std::format("run {} was not moved", *run), [&](Outside&, const Json& said) { return done(t, said); });
}

int services(const Typed& t) {
    if (t.command == "services start") {
        if (Outside::of_this_run()) return refuse("nothing was started", {{"this", "is asked in a run", "ask it outside of every run"}}, t.json());
        const auto home = Home::of_this_person();
        if (!home) return refuse("nothing was started", {{"luban's directory", home.error(), {}}}, t.json());
        // Whoever is asked anything sees to it that they are there.
        auto       there = Outside::manager(*home);
        const auto all   = there && t.json() ? there->ask("services") : there.transform([](const Outside&) { return Json{}; });
        return !all ? refuse("nothing was started", all.error(), t.json()) : t.json() ? give(*all) : 0;
    }
    const bool again = t.command != "services";
    if (again && !service(t.words.front())) return misunderstood(std::format("`{}` is none of luban's services: `luban services` lists them", t.words.front()), t.command);
    if (os::env::get(kOutside)) {
        if (again) return asks(t, "service-restart", {{"name", t.words.front()}}, std::format("{} was not started again", t.words.front()), [&](Outside&, const Json& said) { return done(t, said); });
        return asks(t, "services", Json::object(), "which run is not known", [&](Outside&, const Json& all) { return t.json() ? give(all) : list_services(all); });
    }
    // Of luban-init itself, for a person: also where the manager is what does not answer; and none is started for the question.
    const auto home = Home::of_this_person();
    if (!home) return refuse("luban's services are not known", {{"luban's directory", home.error(), {}}}, t.json());
    auto       node = xbus::Node::connect({.name = "luban", .router = name_in(home->bus()), .telemetry = false});
    const auto ask  = [&](std::string_view verb, const Json& with) {
        const auto said = ask_init(**node, verb, with);
        // The bus itself goes with the question.
        if (!said && said.error().code == openbus::ErrorCode::gone && word(with, "name") == "bus") return Answer{nothing()};
        return said ? answer_of(*said | std::views::join | std::ranges::to<std::string>()) : Answer{refused("luban-init", said.error().message)};
    };
    if (again) {
        const auto done = node ? ask("restart", {{"name", t.words.front()}}) : Answer{refused("luban's services", "do not run: they are started where they are needed")};
        return done ? luban::done(t, *done) : refuse(std::format("{} was not started again", t.words.front()), done.error(), t.json());
    }
    // Whoever sees to them holds this for as long as there are any.
    const auto there = [&] { return std::filesystem::exists(home->held()) && !os::fs::lock::acquire(home->held(), os::fs::lock::kind::exclusive, false); };
    const auto list  = [&] {
        auto said = node ? ask("list", Json::object()) : Answer{refused("the bus", "answers nobody", "ask again: luban-init starts another in its place")};
        return said || there() ? said : Answer{Json::array()};    // they may end while they are asked
    };
    auto listed = list();
    for (const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{2}; !listed && std::chrono::steady_clock::now() < until;) {
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
        node   = xbus::Node::connect({.name = "luban", .router = name_in(home->bus()), .telemetry = false});
        listed = list();
    }
    if (!listed) return refuse("which services run is not known", listed.error(), t.json());
    return t.json() ? give(*listed) : list_services(*listed);
}

// ── an environment ───────────────────────────────────────────────────

int show_environment(const std::string& name, bool json) {
    constexpr std::pair<std::string_view, std::string_view> built_in[] = {
        {"direct", "the person's own programs and files, as they are"},
        {"branch", "the same, but for the project, which is a branch: what is changed there waits to be taken"},
        {"confined", "nothing but the project, on a branch, the system's programs, and what its program is known to need"}};
    const auto one  = std::ranges::find(built_in, name, &std::pair<std::string_view, std::string_view>::first);
    const auto home = Home::of_this_person();
    const auto file = home ? home->environments() / (name + ".toml") : std::filesystem::path{};
    const auto text = home && !name.contains('/') ? read_file(file).value_or(std::nullopt) : std::nullopt;
    if (one == std::end(built_in) && !text) return refuse("the environment is not known", {{std::format("environment {}", name), std::string{kNotThere}, {}}}, json);
    const Steps next {{"what a program finds there", {"luban", "run", "--in", name, "--explain", "PROGRAM"}}};
    Json out {{"name", name}};
    if (text) out["file"] = plain(file.string()), out["definition"] = *text;
    else out["is"] = one->second;
    if (json) return give(out, next);
    if (text) put("{}, written in {}:\n{}", name, plain(file.string()), *text);
    else tell("{}: {}", name, one->second);
    go_on(next, 1);
    return 0;
}

}  // namespace

int show(const Typed& t, std::string_view kind, const std::string& name) {
    if (kind == "agent")
        return asks(t, "agents", {{"name", name}}, "the agent is not known", [&](Outside&, const Json& a) {
            if (t.json()) return give(a, next_of_agent(a));
            show_agent(a);
            go_on(next_of_agent(a), 1);
            return 0;
        });
    if (kind == "service") {
        const auto* one = service(name);
        return one ? show_service(*one, t.json()) : refuse("the service is not known", {{std::format("service {}", name), std::string{kNotThere}, "luban services"}}, t.json());
    }
    if (kind == "skill") return asks(t, "skills", {{"name", name}}, "the skill is not known", [&](Outside&, const Json& k) { return show_skill(t, k); });
    if (kind == "question") return may({.command = "may", .options = t.options, .words = {name}});
    return show_environment(name, t.json());
}

std::optional<int> of_the_system(const Typed& t) {
    using Does = int (*)(const Typed&);
    constexpr std::pair<std::string_view, Does> all[] = {
        {"me", me}, {"may", may}, {"allow", answer}, {"deny", answer}, {"agent", agent}, {"admin", admin}, {"events", events}, {"notify", notify}, {"notices", notices},
        {"recall", recall}, {"remember", remember}, {"forget", forget}, {"sessions", sessions}, {"skill", skill}, {"services", services}, {"link", links}};
    const auto first = std::string_view{t.command}.substr(0, t.command.find(' '));
    const auto one   = std::ranges::find(all, first, &std::pair<std::string_view, Does>::first);
    return one == std::end(all) ? std::nullopt : std::optional{one->second(t)};
}

}  // namespace luban
