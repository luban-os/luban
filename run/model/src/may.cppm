// luban.run.may: what a program in a run may ask of luban without a person's word, by openas's rules (its chapter 5).
// What it may have is settled by its run's environment, beyond which nothing goes; here a person says less than
// that: the highest effect programs may have, and to whom which verbs are open. Where nobody wrote anything, a run
// may do all that is its own to do.
export module luban.run.may;

import std;
export import luban.run.home;
export import luban.run.record;
import openas;

export namespace luban::run {

// `may.toml` of luban's directory: `cap`, an effect or `none`, and `grants`, each as openas writes one. The file is a
// person's: an actor in it that acts for nobody named is one this person started.
struct May {
    openas::Cap                cap;
    std::vector<openas::Grant> grants;
};
std::expected<std::optional<May>, Problems> read_may(const Home& home);
std::expected<May, Problems>                read_may(std::string_view toml);

// Nothing where it may; else why not, and the line that would let it.
std::optional<subos::Problem> refusal(const May& may, std::string_view verb, openas::Effect effect, std::string_view actor, std::string_view place);

}  // namespace luban::run

module :private;

import luban.run.written;

namespace luban::run {

std::expected<May, Problems> read_may(std::string_view toml) {
    Written file {toml};
    May     out;
    if (const auto cap = file.word("cap")) {
        if (*cap == "none") out.cap = openas::Cap::none();
        else if (const auto effect = openas::parse_effect(*cap)) out.cap = {*effect};
        else file.say("cap", std::format("is `{}`, which is no effect", *cap), "none, read, reversible, irreversible, external");
    }
    for (const auto& text : file.words("grants").value_or(std::vector<std::string>{})) {
        if (auto grant = openas::parse_grant(text)) out.grants.push_back(std::move(*grant));
        else file.say("grants", std::format("holds `{}`, which does not read", text), "<actor>=<effect>[@<verb>,...][#<place>,...], as in agent:dev=external@connect#github.com");
    }
    auto wrong = file.problems();
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return out;
}

std::expected<std::optional<May>, Problems> read_may(const Home& home) {
    const auto file = home.root / "may.toml";
    const auto text = read_file(file);
    if (!text) return std::unexpected(Problems{{file.string(), text.error(), {}}});
    if (!*text) return std::nullopt;
    auto may = read_may(std::string_view{**text});
    if (may) return std::move(*may);
    for (auto& p : may.error()) p.where = std::format("{}: {}", file.string(), p.where);
    return std::unexpected(std::move(may.error()));
}

std::optional<subos::Problem> refusal(const May& may, std::string_view verb, openas::Effect effect, std::string_view actor, std::string_view place) {
    const auto who = openas::parse(actor);
    if (!who) return subos::Problem{std::string{verb}, "is asked by nobody that is known", {}};
    auto grants = may.grants;
    for (auto& g : grants)
        if (g.actor.via.empty() && g.actor.kind != openas::Kind::person && !who->via.empty()) g.actor.via = {who->via.front()};
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const openas::Verb    asked {.name = std::string{verb}, .summary = {}, .effect = effect};
    const openas::Context context {.place = place.empty() ? std::nullopt : std::optional{place}, .now = now};
    switch (openas::decide(asked, *who, false, may.cap, grants, context)) {
        case openas::Decision::run: return std::nullopt;
        case openas::Decision::refuse:
            return subos::Problem{std::string{verb}, std::format("has an effect ({}) no program may have here", openas::name(effect)), "a person's word: `cap` in luban's may.toml"};
        case openas::Decision::ask: break;
    }
    openas::Grant grant {.actor = *who, .effect = effect, .scope = {std::string{verb}}};
    if (!place.empty()) grant.places = {std::string{place}};
    if (who->via.size() == 1) grant.actor.via.clear();    // as a person writes one they started
    return subos::Problem{std::string{verb}, std::format("needs a person's word for {}", openas::short_form(*who)),
                          std::format("a person adds to `grants` in luban's may.toml: \"{}\"", openas::format(grant))};
}

}  // namespace luban::run
