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
    if (!one.value("chosen", false)) return "nobody: it is as luban has it";
    if (!one.contains("by")) return "whoever wrote settings.toml";
    return std::format("{}, {} ago", who_of(word(one, "by")), since(one.value("when", std::int64_t{0}), now()));
}

Step as_nobody_chose(const std::string& name) { return {"as it is when nobody chooses", {"luban", "tradeoff", "set", name, std::string{kNormally}}}; }

int list_tradeoffs(const Json& all) {
    std::vector<std::vector<Cell>> rows;
    for (const auto& one : all)
        rows.push_back({word(one, "name"), {word(one, "is"), one.value("chosen", false) ? Tone::good : Tone::plain}, one.value("chosen", false) ? one.contains("by") ? who_of(word(one, "by")) : "settings.toml" : "", said(one, "gives", &Tradeoff::Said::gives), said(one, "costs", &Tradeoff::Said::costs)});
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

}  // namespace

int choose_tradeoff(const Typed& t, const std::string& name, std::string_view value) {
    Json with {{"name", name}};
    if (value != kNormally) with["value"] = value;
    return asks(t, "tradeoff-set", with, "nothing was changed", [&](Outside&, const Json& one) {
        if (t.json()) return give(one);
        did("the trade-off {} is {}", word(one, "name"), word(one, "is"));
        tell("It gives: {}", said(one, "gives", &Tradeoff::Said::gives));
        tell("It costs: {}", said(one, "costs", &Tradeoff::Said::costs));
        if (one.value("chosen", false)) go_on({as_nobody_chose(name)});
        return 0;
    });
}

int tradeoff(const Typed& t) {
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
