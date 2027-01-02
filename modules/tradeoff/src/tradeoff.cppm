// luban.tradeoff: the choices of this system that have no better side. Whoever owns one declares what it gives and what it costs
// (`tradeoffs.toml`, which build.mcpp gathers); what is in force is a word of settings.toml, by the name of the trade-off, or what holds
// without one. What is read here means nothing to this module: whoever owns it asks for its value, and no other.
export module luban.tradeoff;

import std;
export import luban.home;
export import luban.home.terms;

export namespace luban {

struct Tradeoff {
    enum class Takes : std::uint8_t { words, time, bytes };
    struct Said { std::string says, gives, costs; };

    std::string              name;
    Said                     said, in_chinese;
    Takes                    takes { Takes::words };
    std::vector<std::string> values;      // of one that takes words: these
    std::string              normally;    // until somebody chooses
    std::map<std::string, std::string, std::less<>> under;    // what it is instead, by what the system prefers (`kPrefers`)
};
// The one the others follow where nobody chose them: what this system prefers of speed, memory and energy.
inline constexpr std::string_view kPrefers = "luban.prefer";
// Those of one owner, or what is wrong with how it declares them.
std::expected<std::vector<Tradeoff>, Problems> read_tradeoffs(std::string_view toml);
// All there are, by their names; and the one of that name.
std::span<const Tradeoff> tradeoffs();
const Tradeoff*           tradeoff(std::string_view name);
// Whether it can have that value; else what it can have.
std::expected<void, Problems> takes(const Tradeoff& one, std::string_view value);
std::string                   values_of(const Tradeoff& one);    // `off or on`

// What is in force on this system, as it stood when this was made: what was chosen, else what a rule has it be (luban.tradeoff.rules), else
// what holds without either. A value that is none of its own is not taken.
class Chosen {
public:
    explicit Chosen(const Home& home);
    std::string          word(std::string_view name) const;
    bool                 on(std::string_view name) const { return word(name) == "on"; }
    std::chrono::seconds time(std::string_view name) const;
    std::uint64_t        bytes(std::string_view name) const;
    // What a program is told of it in `KAL_RESOURCES` (openkal): what may be spent for its speed. Nothing: as it finds right.
    std::string_view     resources() const;
    bool                 by_somebody(std::string_view name) const { return words_.contains(name); }    // chosen, and by no rule
    // All of one: its value, who chose it and when, where luban was asked to, and what it was before.
    Json told(const Tradeoff& one) const;

private:
    std::map<std::string, std::string, std::less<>> words_;    // that were chosen
    Json                                            by_, ruled_;
};
// From now on it is `value`, `by` whom; without one it is again as it is when nobody chooses.
std::expected<void, Problems> choose(const Home& home, const Tradeoff& one, std::optional<std::string_view> value, std::string_view by);

}  // namespace luban

module :private;

import luban.home.settings;
import luban.tradeoff.declared;

namespace luban {

namespace {

using Takes = Tradeoff::Takes;

Json choices_of(const Home& home) {
    auto out = read_json(read_file(home.choices()).value_or(std::nullopt).value_or("{}"));
    return out.is_object() ? out : Json::object();
}

// Whoever asks for a time may count it in nanoseconds, in which there is room for 292 years.
std::optional<std::chrono::seconds> time_in(std::string_view value) {
    const auto time = read_time(value);
    return time && *time <= std::chrono::years{100} ? time : std::nullopt;
}

Tradeoff::Said said_in(Written& table, std::string_view of) {
    Tradeoff::Said out;
    for (const auto& [name, to] : {std::pair{std::string_view{"says"}, &out.says}, {"gives", &out.gives}, {"costs", &out.costs}})
        if (auto text = table.word(name)) *to = std::move(*text);
        else if (!table.has(name)) table.say(name, std::format("is not said of {}", of));
    return out;
}

}  // namespace

std::expected<std::vector<Tradeoff>, Problems> read_tradeoffs(std::string_view toml) {
    std::vector<Tradeoff> out;
    Written               file {toml};
    for (auto& table : file.tables("tradeoff")) {
        Tradeoff one {.name = table.word("name").value_or("")};
        if (const auto dot = one.name.find('.'); dot == 0 || dot >= one.name.size() - 1) table.say("name", "is not written as <owner>.<what>");
        one.said       = said_in(table, one.name);
        auto chinese   = table.table("zh");
        one.in_chinese = said_in(chinese, one.name);
        // A word is the kind of its values, and a list is the values themselves.
        if (table.is("values", "time")) one.takes = Takes::time;
        else if (table.is("values", "bytes")) one.takes = Takes::bytes;
        else one.values = table.words("values").value_or(std::vector<std::string>{});
        if (one.takes == Takes::words && one.values.size() < 2) table.say("values", "are not two words or more, time, or bytes");
        one.normally = table.word("normally").value_or("");
        if (!takes(one, one.normally)) table.say("normally", "is none of its values");
        for (auto under = table.table("under"); const auto& prefers : under.names())
            if (auto is = under.word(prefers)) takes(one, *is) ? void(one.under.emplace(prefers, std::move(*is))) : under.say(prefers, "is none of its values");
        out.push_back(std::move(one));
    }
    if (auto wrong = file.problems(); !wrong.empty()) return std::unexpected(std::move(wrong));
    return out;
}

std::span<const Tradeoff> tradeoffs() {
    static const auto all = [] {
        std::vector<Tradeoff> out;
        for (const auto text : kDeclared) out.append_range(read_tradeoffs(text).value_or(std::vector<Tradeoff>{}));
        std::ranges::sort(out, {}, &Tradeoff::name);
        return out;
    }();
    return all;
}

const Tradeoff* tradeoff(std::string_view name) {
    const auto all = tradeoffs();
    const auto one = std::ranges::find(all, name, &Tradeoff::name);
    return one == all.end() ? nullptr : &*one;
}

std::string values_of(const Tradeoff& one) {
    if (one.takes == Takes::time) return "a time, as in 30m, 12h or 7d";
    if (one.takes == Takes::bytes) return "a size, as in 512M or 10G";
    return one.values | std::views::join_with(std::string_view{one.values.size() == 2 ? " or " : ", "}) | std::ranges::to<std::string>();
}

std::expected<void, Problems> takes(const Tradeoff& one, std::string_view value) {
    const bool well = one.takes == Takes::time ? time_in(value).has_value() : one.takes == Takes::bytes ? read_bytes(value).has_value() : std::ranges::contains(one.values, value);
    if (!well) return std::unexpected(Problems{{one.name, std::format("cannot be `{}`", value), values_of(one)}});
    return {};
}

Chosen::Chosen(const Home& home) : by_(choices_of(home)), ruled_(Json::object()) {
    // Without the file of rules there is none that holds.
    std::error_code none;
    if (std::filesystem::exists(home.rules(), none))
        if (const auto ruled = read_json(read_file(home.ruled()).value_or(std::nullopt).value_or("{}")); ruled.is_object()) ruled_ = ruled.value("chosen", Json::object());
    auto settings = settings_of(home);
    for (const auto& one : tradeoffs())
        if (auto word = settings.word(one.name); word && takes(one, *word)) words_[one.name] = std::move(*word);
}

std::string Chosen::word(std::string_view name) const {
    if (const auto it = words_.find(name); it != words_.end()) return it->second;
    const auto* one = tradeoff(name);
    if (!one) return {};
    if (const auto it = ruled_.find(name); it != ruled_.end() && it->is_object())
        if (auto is = it->value("is", std::string{}); takes(*one, is)) return is;
    if (!one->under.empty())
        if (const auto it = one->under.find(word(kPrefers)); it != one->under.end()) return it->second;
    return one->normally;
}

std::string_view Chosen::resources() const {
    const auto prefers = word(kPrefers);
    return prefers == "speed" || prefers == "latency" ? "performance" : prefers == "memory" || prefers == "power" ? "economy" : "";
}

std::chrono::seconds Chosen::time(std::string_view name) const { return time_in(word(name)).value_or(std::chrono::seconds{0}); }
std::uint64_t        Chosen::bytes(std::string_view name) const { return read_bytes(word(name)).value_or(0); }

Json Chosen::told(const Tradeoff& one) const {
    Json out {{"name", one.name}, {"is", word(one.name)}, {"normally", one.normally}, {"chosen", words_.contains(one.name)}, {"values", values_of(one)},
              {"says", one.said.says}, {"gives", one.said.gives}, {"costs", one.said.costs}};
    const bool nobody = !words_.contains(one.name) && !ruled_.contains(one.name);
    if (const auto prefers = word(kPrefers); nobody && one.under.contains(prefers)) out["prefers"] = prefers;
    if (!words_.contains(one.name) && ruled_.contains(one.name)) out["rule"] = ruled_[one.name].value("rule", std::string{}), out["when"] = ruled_[one.name].value("when", std::int64_t{0});
    // A person writes the file as well: what was noted of another value is not about this one.
    else if (const auto it = by_.find(one.name); it != by_.end() && it->is_object() && it->value("is", std::string{}) == word(one.name))
        for (const auto* of : {"by", "when", "was"})
            if (it->contains(of)) out[of] = (*it)[of];
    return out;
}

std::expected<void, Problems> choose(const Home& home, const Tradeoff& one, std::optional<std::string_view> value, std::string_view by) {
    if (value)
        if (auto may = takes(one, *value); !may) return may;
    const auto was = Chosen{home}.word(one.name);
    const auto written = value.transform([](std::string_view v) { return as_toml(v); });
    if (auto done = choose(home, one.name, written.transform([](const std::string& v) { return std::string_view{v}; })); !done) return std::unexpected(Problems{{one.name, done.error(), {}}});
    // Who it was is for whoever asks later: that it is not known is no reason not to do it.
    auto all = choices_of(home);
    all[one.name] = {{"is", value.value_or(one.normally)}, {"by", by}, {"when", now()}, {"was", was}};
    static_cast<void>(write_file(home.choices(), all.dump()));
    return {};
}

}  // namespace luban
