// luban.cli.tradeoffs: what has two sides here (luban.tradeoff): all of them, one of them, and a choice. Who runs luban's services is asked
// for each, so that an agent in a run sees them as a person does, and is asked about before it changes one.
export module luban.cli.tradeoffs;

import std;
import luban.cli.command_tree;

export namespace luban {

int tradeoff(const Typed& t);
int choose_tradeoff(const Typed& t, const std::string& name, std::string_view value);

}  // namespace luban

module :private;

import luban.cli.asking;
import luban.cli.output;
import luban.tradeoff;

namespace luban {

namespace {

constexpr std::string_view kNormally = "default";    // the word for a value nobody chose

// Its owner says it in Chinese as well; of one this program was not built with there is the English alone.
std::string said(const Json& one, const char* of, std::string Tradeoff::Said::* in) {
    const auto* known = in_chinese_here() ? tradeoff(one.value("name", std::string{})) : nullptr;
    return known ? known->in_chinese.*in : word(one, of);
}

std::string chosen_by(const Json& one) {
    if (one.contains("rule")) return std::format("the rule `{}`, {} ago", word(one, "rule"), since(one.value("when", std::int64_t{0}), now()));
    if (one.contains("prefers")) return std::format("nobody: it follows luban.prefer, which is {}", word(one, "prefers"));
    if (!one.value("chosen", false)) return "nobody: it is as luban has it";
    if (!one.contains("by")) return "whoever wrote settings.toml";
    return std::format("{}, {} ago", who_of(word(one, "by")), since(one.value("when", std::int64_t{0}), now()));
}

Step as_nobody_chose(const std::string& name) { return {"as it is when nobody chooses", {"luban", "tradeoff", "set", name, std::string{kNormally}}}; }

int list_tradeoffs(const Json& all) {
    std::vector<std::vector<Cell>> rows;
    for (const auto& one : all)
        rows.push_back({word(one, "name"), {word(one, "is"), one.value("chosen", false) || one.contains("rule") || one.contains("prefers") ? Tone::good : Tone::plain}, one.contains("prefers") ? std::string{kPrefers} : one.contains("rule") ? word(one, "rule") : one.value("chosen", false) ? one.contains("by") ? who_of(word(one, "by")) : "settings.toml" : "", said(one, "gives", &Tradeoff::Said::gives), said(one, "costs", &Tradeoff::Said::costs)});
    list({{"TRADE-OFF"}, {"VALUE"}, {"BY WHOM", 2}, {"IT GIVES", 0, Holds::text}, {"IT COSTS", 1, Holds::text}}, rows);
    if (!rows.empty()) go_on({{"all about one", {"luban", "tradeoff", rows.front().front().text}}});
    return 0;
}

int show_tradeoff(const Json& one) {
    const auto name = word(one, "name"), is = word(one, "is"), was = word(one, "was");
    facts({{"trade-off", name}, {"about", said(one, "says", &Tradeoff::Said::says)}, {"gives", said(one, "gives", &Tradeoff::Said::gives)}, {"costs", said(one, "costs", &Tradeoff::Said::costs)},
           {"value", is}, {"chosen by", chosen_by(one)}, {"can be", word(one, "values")}});
    Steps next;
    if (const auto* known = tradeoff(name))
        for (const auto& value : known->values)
            if (value != is) next.push_back({"choose it", {"luban", "tradeoff", "set", name, value}});
    if (one.value("chosen", false)) next.push_back(as_nobody_chose(name));
    go_on(next);
    return 0;
}

std::string listed(const std::vector<std::string>& all) { return all | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>(); }

int list_rules(const Json& all) {
    if (all.empty()) {
        tell("There is no rule: each trade-off is as it was chosen, or as luban has it.");
        return go_on({{"write one", {"luban", "help", "tradeoff", "rule"}}}), 0;
    }
    std::vector<std::vector<Cell>> rows;
    for (const auto& one : all) {
        std::vector<std::string> sets;
        for (auto it = one["set"].begin(); it != one["set"].end(); ++it) sets.push_back(legible(std::format("{}={}", it.key(), it->get<std::string>())));
        auto needs = words_of(one, "needs");
        if (one.contains("for")) needs.push_back(std::format("{}s", one.value("for", std::int64_t{0})));
        rows.push_back({word(one, "name"), one.value("off", false) ? Cell{"let go", Tone::bad} : one.value("holds", false) ? Cell{"holds", Tone::good} : Cell{"waits", Tone::quiet}, listed(words_of(one, "on")), listed(needs), listed(sets),
                        one.contains("fits") ? std::format("{} / {}", one.value("fits", 0), one.value("of", 0)) : ""});
    }
    list({{"RULE"}, {"STATE"}, {"LOOKED AT", 2}, {"WHERE", 0, Holds::text}, {"CHOOSES"}, {"FITTED RUNS", 1}}, rows);
    if (std::ranges::any_of(all, [](const Json& one) { return one.value("off", false); })) warned("One that was let go went back and forth three times in an hour: write what it needs wider, or a time with --for.");
    return 0;
}

int rules(const Typed& t) {
    if (t.command == "tradeoff rules") return asks(t, "rules", Json::object(), "the rules do not read", [&](Outside&, const Json& all) { return t.json() ? give(all) : list_rules(all); });
    const auto& name = t.words.front();
    if (t.has("--remove")) return asks(t, "rule-rm", {{"name", name}}, "nothing was changed", [&](Outside&, const Json& said) { return t.json() ? give(said) : (did("the rule {} is taken out", name), 0); });
    const auto on = t.value("--on").value_or("");
    if (on.empty() || t.values("--set").empty()) return misunderstood("a rule says when it is looked at, and what it chooses: --on, --set", t.command);
    Json with {{"name", name}, {"on", {on}}, {"if", t.values("--if")}, {"set", t.values("--set")}};
    if (const auto lasting = t.value("--for")) with["for"] = *lasting;
    if (on.starts_with("run.")) with["until"] = "run.ended";    // there is nothing else it could be
    return asks(t, "rule-add", with, "nothing was changed", [&](Outside&, const Json& said) {
        if (t.json()) return give(said);
        did("the rule {} is written", name);
        return go_on({{"how it stands", {"luban", "tradeoff", "rules"}}}), 0;
    });
}

}  // namespace

int choose_tradeoff(const Typed& t, const std::string& name, std::string_view value) {
    Json with {{"name", name}};
    if (value != kNormally) with["value"] = value;
    return asks(t, "tradeoff-set", with, "nothing was changed", [&](Outside&, const Json& one) {
        if (t.json()) return give(one);
        did("the trade-off {} is {}", word(one, "name"), word(one, "is"));
        tell("It gives: {}", said(one, "gives", &Tradeoff::Said::gives));
        tell("It costs: {}", said(one, "costs", &Tradeoff::Said::costs));
        // What follows it, and how it is now.
        std::vector<std::vector<std::string>> follow;
        for (const auto& other : one.value("with_it", Json::array())) follow.push_back({word(other, "name"), word(other, "is")});
        if (!follow.empty()) tell("With it, where nobody chose otherwise:"), facts(follow);
        if (one.value("chosen", false)) go_on({as_nobody_chose(name)});
        return 0;
    });
}

int tradeoff(const Typed& t) {
    if (t.command.starts_with("tradeoff rule")) return rules(t);
    if (t.command == "tradeoff set") return choose_tradeoff(t, t.words[0], t.words[1]);
    const auto typed = t.words.empty() ? std::string{} : t.words.front();
    return asks(t, "tradeoffs", Json::object(), "the trade-offs are not known", [&](Outside&, const Json& all) {
        if (typed.empty()) return t.json() ? give(all) : list_tradeoffs(all);
        const auto one = std::ranges::find_if(all, [&](const Json& o) { return word(o, "name") == typed; });
        if (one == all.end()) return refuse("the trade-off is not known", {{std::format("the trade-off {}", typed), std::string{kNotThere}, "luban tradeoff"}}, t.json());
        return t.json() ? give(*one) : show_tradeoff(*one);
    });
}

}  // namespace luban
