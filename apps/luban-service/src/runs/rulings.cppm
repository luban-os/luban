// luban.service.runs.rulings: the rules a person wrote for trade-offs (luban.tradeoff.rules), looked at as things happen. What they choose is
// written down for whoever asks for a value (`Chosen`), and told as an event. Where nobody wrote a rule, nothing is looked at.
export module luban.service.runs.rulings;

import std;
import luban.home;
import luban.home.config;
export import luban.ipc.client;
export import luban.tradeoff.rules;

export namespace luban {

class Rulings {
public:
    // Of a change: which trade-off or rule, in a sentence; `soon`: somebody has to do something about it.
    using Told = std::function<void(const std::string& of, std::string what, bool soon)>;
    Rulings(const Home& home, Told told);

    bool any() const;    // whether there is a file of them
    void happened(const Moment& moment);
    // Of a manager that begins: a run that ended while there was none holds nothing.
    void begins(const std::function<bool(RunId)>& goes_on);
    // All of them and how each stands, and how many of these runs each would have been for.
    Answer list(std::span<const Record> recent) const;
    std::expected<void, Problems> add(const Rule& rule);
    std::expected<void, Problems> remove(const std::string& name);

private:
    void settle(std::span<const Rule> rules, Standings now);
    std::expected<void, Problems> write(const std::function<std::expected<std::string, Problems>(std::string_view)>& change);

    const Home&        home_;
    Told               told_;
    mutable std::mutex lock_;
    Standings          standings_;
    std::string        text_;    // of the file, as it was looked at last
};

// A rule as it is asked for, by words: `memory.free < 8G`, `xfs.spare=on`.
std::expected<Rule, Problems> read_rule(const Json& asked);

}  // namespace luban

module :private;

namespace luban {

namespace {

Json held(const Home& home) {
    auto out = read_json(read_file(home.ruled()).value_or(std::nullopt).value_or("{}"));
    return out.is_object() ? out : Json::object();
}

}  // namespace

Rulings::Rulings(const Home& home, Told told) : home_(home), told_(std::move(told)) {
    const auto before = held(home_);
    standings_ = read_standings(before.value("standings", Json{}));
    text_      = before.value("text", std::string{});
}

bool Rulings::any() const {
    std::error_code none;
    return std::filesystem::exists(home_.rules(), none) || std::filesystem::exists(home_.ruled(), none);
}

// Under the lock. What changed of what is chosen, and of the rules themselves, is told.
void Rulings::settle(std::span<const Rule> rules, Standings now) {
    const auto before = held(home_).value("chosen", Json::object());
    const auto chosen = chosen_by(rules, now);
    const Chosen in_force {home_};    // what somebody chose is as it was, whatever a rule says of it
    Json       all    = Json::object();
    for (const auto& [name, by] : chosen) {
        const auto was = before.value(name, Json::object());
        const bool same = was.value("is", std::string{}) == by.first && was.value("rule", std::string{}) == by.second;
        all[name] = {{"is", by.first}, {"rule", by.second}, {"when", same ? was.value("when", std::int64_t{0}) : luban::now()}};
        if (!same && !in_force.by_somebody(name)) told_(name, std::format("the trade-off {} is {}, by the rule `{}`", name, by.first, by.second), false);
    }
    for (auto it = before.begin(); it != before.end(); ++it)
        if (!chosen.contains(it.key()) && !in_force.by_somebody(it.key())) told_(it.key(), std::format("the trade-off {} is no longer {}: the rule `{}` holds no more", it.key(), it->value("is", std::string{}), it->value("rule", std::string{})), false);
    for (const auto& [name, s] : now)
        if (const auto was = standings_.find(name); s.off && (was == standings_.end() || !was->second.off))
            told_(name, std::format("the rule `{}` went back and forth three times in an hour, and is left alone until it is written otherwise: luban tradeoff rules", name), true);
    standings_ = std::move(now);
    if (text_.empty()) {
        std::error_code none;
        std::filesystem::remove(home_.ruled(), none);
    } else static_cast<void>(write_passing(home_.ruled(), Json{{"standings", to_json(standings_)}, {"chosen", all}, {"text", text_}}.dump()));
}

void Rulings::happened(const Moment& moment) {
    const std::scoped_lock held{lock_};
    auto text = read_file(home_.rules()).value_or(std::nullopt).value_or("");
    if (text.empty() && text_.empty()) return;
    auto before = standings_;
    // Written otherwise, each has its chance again, and what it chooses is as it is written now.
    const bool other = text != text_;
    if (other) {
        text_ = std::move(text);
        for (auto& s : before | std::views::values) s.off = false, s.turns.clear();
        if (const auto reads = read_rules(text_); !reads) told_("rules", std::format("the rules for trade-offs do not read, and none holds: {} {}", reads.error().front().where, reads.error().front().what), true);
    }
    const auto rules = read_rules(text_).value_or(std::vector<Rule>{});
    auto       now   = after(rules, before, moment);
    if (other || now != standings_) settle(rules, std::move(now));
}

void Rulings::begins(const std::function<bool(RunId)>& goes_on) {
    const std::scoped_lock held{lock_};
    for (auto& s : standings_ | std::views::values) {
        const bool about_runs = !s.runs.empty();
        std::erase_if(s.runs, [&](RunId id) { return !goes_on(id); });
        if (about_runs && s.runs.empty()) s.holds = false;
    }
    if (!text_.empty()) settle(read_rules(text_).value_or(std::vector<Rule>{}), standings_);
}

Answer Rulings::list(std::span<const Record> recent) const {
    const std::scoped_lock held{lock_};
    const auto rules = read_rules(read_file(home_.rules()).value_or(std::nullopt).value_or(""));
    if (!rules) return std::unexpected(rules.error());
    Json out = Json::array();
    for (const auto& rule : *rules) {
        const auto it = standings_.find(rule.name);
        const auto s  = it == standings_.end() ? Standing{} : it->second;
        Json sets = Json::object(), needs = Json::array();
        for (const auto& [name, value] : rule.sets) sets[name] = value;
        for (const auto& one : rule.needs) needs.push_back(line_of(one));
        Json one {{"name", rule.name}, {"on", rule.on}, {"needs", std::move(needs)}, {"set", std::move(sets)}, {"holds", s.holds}, {"off", s.off}};
        if (!rule.until.empty()) one["until"] = rule.until;
        if (rule.lasting.count() > 0) one["for"] = rule.lasting.count();
        if (s.since) one["since"] = s.since;
        if (!s.runs.empty()) one["runs"] = s.runs;
        if (std::ranges::contains(rule.on, kRunStarted)) one["fits"] = std::ranges::count_if(recent, [&](const Record& r) { return is_so(rule, facts_of(r)); }), one["of"] = recent.size();
        out.push_back(std::move(one));
    }
    return out;
}

std::expected<void, Problems> Rulings::write(const std::function<std::expected<std::string, Problems>(std::string_view)>& change) {
    const std::scoped_lock held{lock_};
    const auto text = read_file(home_.rules());
    if (!text) return std::unexpected(Problems{{home_.rules().string(), text.error(), {}}});
    const auto changed = change(text->value_or(""));
    if (!changed) return std::unexpected(changed.error());
    if (const auto done = write_file(home_.rules(), *changed); !done) return std::unexpected(Problems{{home_.rules().string(), done.error(), {}}});
    return {};
}

std::expected<void, Problems> Rulings::add(const Rule& rule) {
    return write([&](std::string_view text) { return with_rule(text, rule); });
}
std::expected<void, Problems> Rulings::remove(const std::string& name) {
    return write([&](std::string_view text) { return without_rule(text, name); });
}

std::expected<Rule, Problems> read_rule(const Json& asked) {
    Rule out {.name = asked.value("name", std::string{}), .on = asked.value("on", std::vector<std::string>{}), .until = asked.value("until", std::string{})};
    for (const auto& one : asked.value("if", std::vector<std::string>{})) {
        auto read = read_condition(one);
        if (!read) return std::unexpected(Problems{{one, "is not read as what has to be so", "`memory.free < 8G`, `run.command is make*`"}});
        out.needs.push_back(std::move(*read));
    }
    if (const auto lasting = asked.value("for", std::string{}); !lasting.empty()) {
        const auto time = read_time(lasting);
        if (!time) return std::unexpected(Problems{{lasting, "is not a time", "90s, 5m"}});
        out.lasting = *time;
    }
    for (const auto& one : asked.value("set", std::vector<std::string>{})) {
        const auto at = one.find('=');
        if (at == one.npos) return std::unexpected(Problems{{one, "is not read as what it chooses", "`xfs.spare=on`"}});
        out.sets.emplace_back(one.substr(0, at), one.substr(at + 1));
    }
    return out;
}

}  // namespace luban
