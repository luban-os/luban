// luban.tradeoff.rules: trade-offs that are chosen by themselves, where a person said so in tradeoffs.toml: when to look, what has to be so,
// what is chosen then, and until when. Without that file nothing here does anything.
//
// What holds is a function of the rules, of what held before and of what happened, time as well: the same again gives the same. A rule
// can choose nothing but what is declared, to a value it can have; what a person chose themselves stands before it.
export module luban.tradeoff.rules;

import std;
export import luban.run.record;
export import luban.run.reports;
export import luban.tradeoff;

export namespace luban {

// What is known as something happens: a word, or a number, of so many where that is known.
struct Fact {
    std::string                  word {};
    std::optional<std::uint64_t> number {}, of {};
};
using Facts = std::map<std::string, Fact, std::less<>>;
Facts facts_of(const Record& run);
Facts facts_of(const Computer& computer);

struct Condition {
    enum class Is : std::uint8_t { like, more, least, less, most } is { Is::like };
    std::string fact, value;    // a word, where `*` stands for anything; or a number, a size (8G) or a part (10%)
};
struct Rule {
    std::string                                      name;
    std::vector<std::string>                         on;       // of `kRunStarted`, `kMemory` and `kDisk`
    std::vector<Condition>                           needs;    // all of them
    std::chrono::seconds                             lasting { 0 };    // so long, before it holds
    std::vector<std::pair<std::string, std::string>> sets;     // a trade-off, and what it is then
    std::string                                      until;    // `kRunEnded`; else as long as what it needs is so
};
inline constexpr std::string_view kRunStarted = "run.started", kRunEnded = "run.ended", kMemory = "memory", kDisk = "disk";

std::expected<std::vector<Rule>, Problems> read_rules(std::string_view toml);
bool                                       is_so(const Rule& rule, const Facts& facts);
std::string                                line_of(const Condition& needs);
std::optional<Condition>                   read_condition(std::string_view line);    // as `line_of` has it, and `run.command=make*`
// The same text with one more, which has to read; and without the one of that name.
std::expected<std::string, Problems> with_rule(std::string_view toml, const Rule& rule);
std::expected<std::string, Problems> without_rule(std::string_view toml, std::string_view name);

// How one of them stands.
struct Standing {
    bool                      holds { false };
    std::vector<RunId>        runs {};           // that it holds for, of one that is about runs
    std::int64_t              since { 0 };       // it is as it is
    std::int64_t              so { 0 };          // what it needs is, and it does not hold yet
    std::vector<std::int64_t> turns {};          // in the last hour
    bool                      off { false };     // it went back and forth too often, until the file is written again
    bool operator==(const Standing&) const = default;
};
using Standings = std::map<std::string, Standing, std::less<>>;
// What happened: one of the words above.
struct Moment {
    std::string_view what;
    RunId            run { 0 };
    Facts            facts {};
    std::int64_t     now { 0 };
};
Standings after(std::span<const Rule> rules, Standings before, const Moment& moment);
// What each trade-off is by the rules that hold, and by which: of two the one that is written later.
std::map<std::string, std::pair<std::string, std::string>> chosen_by(std::span<const Rule> rules, const Standings& now);

Json      to_json(const Standings& all);
Standings read_standings(const Json& json);

}  // namespace luban

module :private;

import luban.home.config;
import openas;

namespace luban {

namespace {

constexpr std::int64_t kStays = 30'000, kHour = 3'600'000;    // it stays so long as it is; and how far back its turns are counted
constexpr std::size_t  kTurns = 6;                            // three times there and back

using Is = Condition::Is;
constexpr std::pair<std::string_view, Is> kSigns[] = {{">=", Is::least}, {"<=", Is::most}, {">", Is::more}, {"<", Is::less}};    // the longer first
constexpr std::string_view kNumbers[] = {"memory.free", "disk.free"}, kWords[] = {"run.command", "run.program", "run.environment", "run.directory", "run.agent"};

std::string joined(std::span<const std::string_view> all) { return all | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>(); }

// `8G`, `8 GiB` and `8GB` are one size here.
std::optional<std::uint64_t> size_in(std::string_view text) {
    std::string plain;
    for (const char c : text)
        if (c != ' ') plain += c;
    for (const std::string_view end : {"iB", "B"})
        if (plain.size() > end.size() && plain.ends_with(end)) {
            plain.resize(plain.size() - end.size());
            break;
        }
    return read_bytes(plain);
}
std::optional<std::uint64_t> part_in(std::string_view text) {
    std::uint64_t n = 0;
    if (!text.ends_with('%')) return std::nullopt;
    text.remove_suffix(1);
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), n);
    return error == std::errc{} && end == text.data() + text.size() && n <= 100 ? std::optional{n} : std::nullopt;
}

bool like(std::string_view word, std::string_view form) {
    std::size_t w = 0, f = 0, star = form.npos, from = 0;
    while (w < word.size()) {
        if (f < form.size() && form[f] == '*') star = f++, from = w;
        else if (f < form.size() && form[f] == word[w]) ++f, ++w;
        else if (star != form.npos) f = star + 1, w = ++from;
        else return false;
    }
    while (f < form.size() && form[f] == '*') ++f;
    return f == form.size();
}

bool is_so(const Condition& c, const Facts& facts) {
    const auto it = facts.find(c.fact);
    if (it == facts.end()) return false;
    const auto& fact = it->second;
    if (c.is == Is::like) return like(fact.word, c.value);
    if (!fact.number) return false;
    const auto part  = part_in(c.value);
    if (part && !fact.of) return false;
    const auto limit = part ? *fact.of / 100 * *part : size_in(c.value).value_or(0);
    switch (c.is) {
        case Is::more: return *fact.number > limit;
        case Is::least: return *fact.number >= limit;
        case Is::less: return *fact.number < limit;
        case Is::most: return *fact.number <= limit;
        case Is::like: break;
    }
    return false;
}

Condition condition_of(std::string fact, std::string_view text) {
    Condition out {.fact = std::move(fact), .value = std::string{text}};
    for (const auto& [sign, is] : kSigns)
        if (text.starts_with(sign)) {
            out.is = is, out.value = text.substr(std::min(text.find_first_not_of(' ', sign.size()), text.size()));
            break;
        }
    return out;
}

Rule rule_of(Written& table) {
    Rule out {.name = table.word("name").value_or("")};
    if (!table.has("name")) table.say("name", "is not said: a rule is known by it");
    out.on = table.words_or_word("on").value_or(std::vector<std::string>{});
    const auto about_runs = std::ranges::contains(out.on, kRunStarted);
    constexpr std::string_view kOn[] = {kRunStarted, kMemory, kDisk};
    if (out.on.empty()) table.say("on", "is not said: what it is looked at for", joined(kOn));
    for (const auto& one : out.on)
        if (!std::ranges::contains(kOn, one)) table.say("on", std::format("is `{}`, which is not known here", one), joined(kOn));
    if (about_runs && out.on.size() > 1) table.say("on", "is about runs and about the computer: that is two rules");
    auto needs = table.table("if");
    for (const auto& fact : needs.names()) {
        if (fact == "for") {
            out.lasting = needs.time("for").value_or(std::chrono::seconds{0});
            continue;
        }
        const auto text = needs.word(fact);
        if (!text) continue;
        auto one = condition_of(fact, *text);
        const bool number = std::ranges::contains(kNumbers, fact), word = std::ranges::contains(kWords, fact);
        if (!number && !word) needs.say(fact, "is not known here", joined(kNumbers) + ", " + joined(kWords));
        else if (word && !about_runs) needs.say(fact, "is known of a run that starts alone", "on = \"run.started\"");
        else if (word != (one.is == Is::like)) needs.say(fact, number ? "is a number: it says how it is compared" : "is a word, and is not compared", number ? "\">= 8G\", or \"< 10%\"" : "\"make*\"");
        else if (number && !size_in(one.value) && !part_in(one.value)) needs.say(fact, std::format("is `{}`, which is no size", one.value), "8G, or 10%");
        out.needs.push_back(std::move(one));
    }
    auto sets = table.table("set");
    for (const auto& name : sets.names()) {
        const auto value = sets.word(name);
        const auto* one  = tradeoff(name);
        if (!one) sets.say(name, "is no trade-off", "luban tradeoff");
        else if (const auto may = value ? takes(*one, *value) : std::expected<void, Problems>{}; !may) sets.say(name, may.error().front().what, may.error().front().help);
        if (value) out.sets.emplace_back(name, *value);
    }
    if (out.sets.empty()) table.say("set", "is not said: what it chooses", "\"xfs.spare\" = \"on\"");
    out.until = table.word("until").value_or("");
    if (about_runs != (out.until == kRunEnded)) table.say("until", about_runs ? "is not said: a rule about runs holds until they end" : "is for a rule about runs: another holds as long as what it needs is so", "\"run.ended\"");
    return out;
}

void turns(Standing& s, bool holds, std::int64_t now) {
    s.holds = holds, s.since = now, s.so = 0;
    std::erase_if(s.turns, [&](std::int64_t when) { return now - when > kHour; });
    s.turns.push_back(now);
    if (s.turns.size() > kTurns) s.off = true, s.holds = false;
}

}  // namespace

Facts facts_of(const Record& r) {
    const auto command = r.arguments | std::views::join_with(' ') | std::ranges::to<std::string>();
    const auto name    = [](std::string_view path) { return std::string{path.substr(path.find_last_of("/\\") + 1)}; };
    const auto actor   = openas::parse(r.actor);
    Facts      out;
    for (const auto& [fact, word] : {std::pair{"run.command", command}, {"run.program", name(r.path)}, {"run.environment", r.environment.name}, {"run.directory", r.work}, {"run.agent", actor && actor->kind == openas::Kind::agent ? actor->name : std::string{}}}) out[fact] = {.word = word};
    return out;
}

Facts facts_of(const Computer& c) {
    Facts out;
    if (c.of_memory) out["memory.free"] = {.number = c.memory, .of = c.of_memory};
    if (c.of_room) out["disk.free"] = {.number = c.room, .of = c.of_room};
    return out;
}

std::string line_of(const Condition& c) {
    const auto sign = std::ranges::find(kSigns, c.is, &std::pair<std::string_view, Is>::second);
    return sign == std::end(kSigns) ? std::format("{} is {}", c.fact, c.value) : std::format("{} {} {}", c.fact, sign->first, c.value);
}

std::optional<Condition> read_condition(std::string_view line) {
    const auto trimmed = [](std::string_view text) {
        const auto from = text.find_first_not_of(' ');
        return from == text.npos ? std::string_view{} : text.substr(from, text.find_last_not_of(' ') - from + 1);
    };
    const auto at = line.find_first_of(" =<>");
    if (at == line.npos || at == 0) return std::nullopt;
    auto rest = trimmed(line.substr(at));
    if (rest.starts_with("is ")) rest = trimmed(rest.substr(3));
    else if (rest.starts_with('=')) rest = trimmed(rest.substr(1));
    else if (!rest.starts_with('<') && !rest.starts_with('>')) return std::nullopt;
    if (rest.empty()) return std::nullopt;
    return condition_of(std::string{line.substr(0, at)}, rest);
}

bool is_so(const Rule& rule, const Facts& facts) {
    return std::ranges::all_of(rule.needs, [&](const Condition& c) { return is_so(c, facts); });
}

std::expected<std::vector<Rule>, Problems> read_rules(std::string_view toml) {
    std::vector<Rule> out;
    Written           file {toml};
    for (auto& table : file.tables("rule")) {
        auto rule = rule_of(table);
        if (!rule.name.empty() && std::ranges::contains(out, rule.name, &Rule::name)) table.say("name", std::format("is `{}`, as that of another", rule.name));
        out.push_back(std::move(rule));
    }
    if (auto wrong = file.problems(); !wrong.empty()) return std::unexpected(std::move(wrong));
    return out;
}

std::expected<std::string, Problems> with_rule(std::string_view toml, const Rule& rule) {
    std::string out {toml};
    if (!out.empty() && !out.ends_with('\n')) out += '\n';
    if (!out.empty()) out += '\n';
    out += std::format("[[rule]]\nname  = {}\non    = {}\n", as_toml(rule.name), as_toml(std::span<const std::string>{rule.on}));
    std::vector<std::string> needs;
    for (const auto& c : rule.needs) {
        const auto sign = std::ranges::find(kSigns, c.is, &std::pair<std::string_view, Is>::second);
        needs.push_back(std::format("{} = {}", as_toml(c.fact), as_toml(sign == std::end(kSigns) ? c.value : std::format("{} {}", sign->first, c.value))));
    }
    if (rule.lasting > std::chrono::seconds{0}) needs.push_back(std::format("for = \"{}s\"", rule.lasting.count()));
    const auto in_a_table = [](const std::vector<std::string>& all) { return std::format("{{ {} }}", all | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()); };
    if (!needs.empty()) out += std::format("if    = {}\n", in_a_table(needs));
    out += std::format("set   = {}\n", in_a_table(rule.sets | std::views::transform([](const auto& s) { return std::format("{} = {}", as_toml(s.first), as_toml(s.second)); }) | std::ranges::to<std::vector>()));
    if (!rule.until.empty()) out += std::format("until = {}\n", as_toml(rule.until));
    if (auto reads = read_rules(out); !reads) return std::unexpected(std::move(reads.error()));
    return out;
}

std::expected<std::string, Problems> without_rule(std::string_view toml, std::string_view name) {
    const auto all = read_rules(toml);
    if (!all) return std::unexpected(all.error());
    const auto which = std::ranges::find(*all, name, &Rule::name);
    if (which == all->end()) return std::unexpected(Problems{{std::format("the rule {}", name), "is not there", "luban tradeoff rules"}});
    // Each begins with its heading at the beginning of a line, and they stand in the order they were read in; what is said above one goes with it.
    std::vector<std::string_view> lines;
    for (const auto line : toml | std::views::split('\n')) lines.emplace_back(line);
    const auto heads  = [](std::string_view line) { return line.substr(std::min(line.find_first_not_of(" \t"), line.size())).starts_with("["); };
    std::vector<std::size_t> begins;
    for (std::size_t i = 0; i < lines.size(); ++i)
        if (heads(lines[i]) && lines[i].contains("[[") && lines[i].contains("rule")) begins.push_back(i);
    const auto nth = static_cast<std::size_t>(which - all->begin());
    if (begins.size() != all->size()) return std::unexpected(Problems{{std::format("the rule {}", name), "is not written as one of its own beneath [[rule]]", "take it out of the file"}});
    auto from = begins[nth], to = from + 1;
    while (to < lines.size() && !heads(lines[to])) ++to;
    const auto above = [&](std::size_t at) {
        while (at > 0 && lines[at - 1].starts_with('#')) --at;
        return at;
    };
    from = above(from);
    if (to < lines.size()) to = above(to);
    lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(from), lines.begin() + static_cast<std::ptrdiff_t>(to));
    auto out = lines | std::views::join_with('\n') | std::ranges::to<std::string>();
    while (out.ends_with("\n\n")) out.pop_back();
    return out == "\n" ? std::string{} : out;
}

Standings after(std::span<const Rule> rules, Standings before, const Moment& moment) {
    Standings out;
    for (const auto& rule : rules) {
        auto s = before.contains(rule.name) ? std::move(before[rule.name]) : Standing{};
        if (!s.off && rule.until == kRunEnded) {
            if (moment.what == kRunEnded) std::erase(s.runs, moment.run);
            else if (moment.what == kRunStarted && is_so(rule, moment.facts) && !std::ranges::contains(s.runs, moment.run)) s.runs.push_back(moment.run);
            if (s.holds == s.runs.empty()) s.holds = !s.holds, s.since = moment.now;
        } else if (!s.off && std::ranges::contains(rule.on, moment.what)) {
            const bool so = is_so(rule, moment.facts);
            s.so = !so || s.holds ? 0 : s.so ? s.so : moment.now;
            const bool may = s.since == 0 || moment.now - s.since >= kStays;
            const bool begins = so && !s.holds && moment.now - s.so >= std::chrono::milliseconds{rule.lasting}.count();
            if (may && (begins || (!so && s.holds))) turns(s, begins, moment.now);
        }
        out.emplace(rule.name, std::move(s));
    }
    return out;
}

std::map<std::string, std::pair<std::string, std::string>> chosen_by(std::span<const Rule> rules, const Standings& now) {
    std::map<std::string, std::pair<std::string, std::string>> out;
    for (const auto& rule : rules)
        if (const auto it = now.find(rule.name); it != now.end() && it->second.holds)
            for (const auto& [name, value] : rule.sets) out[name] = {value, rule.name};
    return out;
}

Json to_json(const Standings& all) {
    Json out = Json::object();
    for (const auto& [name, s] : all) out[name] = {{"holds", s.holds}, {"runs", s.runs}, {"since", s.since}, {"so", s.so}, {"turns", s.turns}, {"off", s.off}};
    return out;
}

Standings read_standings(const Json& json) {
    Standings out;
    if (json.is_object())
        for (auto it = json.begin(); it != json.end(); ++it)
            if (const auto& s = *it; s.is_object())
                out[it.key()] = {.holds = s.value("holds", false), .runs = s.value("runs", std::vector<RunId>{}), .since = s.value("since", std::int64_t{0}), .so = s.value("so", std::int64_t{0}), .turns = s.value("turns", std::vector<std::int64_t>{}), .off = s.value("off", false)};
    return out;
}

}  // namespace luban
