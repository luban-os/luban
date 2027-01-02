// luban.authority.may: whether somebody may do what they ask of luban, by openas's rules (its chapter 5). What a run can reach
// is settled by its environment, beyond which nothing here lets it. Within that, what it does to itself and to the runs
// it asked for is its own; what is done to anything else needs a grant that names the place.
//
// Nobody starts one that may do more than they may: what an actor may is what it was given, as far as the one that
// started it may as well, up to the owner, who may all beneath the cap. What goes with being the admin is data like any
// grant: `[admin]` of may.toml.
export module luban.authority.may;

import std;
export import luban.home;
export import luban.home.terms;
export import luban.authority.verbs;
import openas;

export namespace luban {

// `[admin]` of may.toml: what the agent `admin` may where somebody else is whose system this is. Without a word of it,
// nearly all its owner may. It asks first for a program beside its environment, which has all a person may, and for what
// cannot be had back: an agent that is removed, a branch that is dropped before anybody decided on it.
struct Admin {
    openas::Cap              may { openas::Effect::external };    // the highest effect it has, unasked, on what is not its own
    std::vector<std::string> asks { "run.beside", "agent.remove", "run.drop", "tradeoff.set", "tradeoff.rule" };    // of what is not its own, asked for first
    std::vector<std::string> never;                               // not let at all; both name verbs, or `<word>.*`
    // What it may let others do for longer than once, as a grant says it without whose it is: `reversible@agent.*#agents`. Where
    // nothing is written it is what the owner said with an answer.
    std::optional<std::vector<std::string>> gives;
    bool                     asks_to_give { true };               // whether the owner is asked for that with a question
    std::optional<std::chrono::seconds> unused { std::chrono::days{7} };    // what it let ends once it was not used for so long
    std::chrono::seconds     most { std::chrono::days{90} };      // and after this in any case
};

// What a program may still do of itself once it has read what somebody outside wrote, who may have written it to lead it. The
// later one is the narrower.
enum class Model : std::uint8_t {
    open,       // as before; that it read such a thing is written down
    guarded,    // what goes to others or cannot be had back is asked for, but where a grant names it
    strict      // that is asked for wherever it is done, whatever was granted beforehand
};
inline constexpr std::string_view kModels[] = {"open", "guarded", "strict"};

// `may.toml` of luban's directory, which a person writes, and luban only where the owner takes a grant back: `owner`,
// whose system this is (`person`, or an agent that has a name); `cap`, the highest effect anybody but a person who is the
// owner may have, or `none`; `[admin]`; `grants`, each as openas writes one; `model`, and `[models]` for agents that are to
// have a narrower one.
struct May {
    openas::Actor              owner {openas::Kind::person, {}, {}};
    openas::Cap                cap;
    Admin                      admin;
    std::vector<openas::Grant> grants;
    bool                       strict { false };    // a cap or a grant is stated: what a run does to its own is judged too
    Model                      model { Model::guarded };
    std::map<std::string, Model, std::less<>> models;    // of agents, by their names

    // The narrowest of all of whom somebody acts for.
    Model model_of(const openas::Actor& who) const;
};
std::expected<May, Problems> read_may(const Home& home);
std::expected<May, Problems> read_may(std::string_view toml);
// The text of that file without one of its grants, however it is written there; the rest is as it was.
std::expected<std::string, Problems> without_grant(std::string_view toml, const openas::Grant& grant);

// The places there are that are not a host: what is in one is at `<place>/<its name>`.
namespace at {
inline constexpr std::string_view runs = "runs", agents = "agents", services = "services", questions = "questions", memory = "memory", skills = "skills", systems = "systems", nodes = "nodes", host = "host", tradeoffs = "tradeoffs";
}

// A grant that holds, and where it comes from.
struct Given {
    openas::Grant grant;
    enum class By : std::uint8_t { written, answered, built_in, passed } by { By::written };
    std::uint32_t ran { 0 };    // how often it was used
    std::vector<std::string> except {};    // verbs, or `<word>.*`, it leaves to the owner where they are on another's
};
// Those of the file, and those that go with being the admin.
std::vector<Given> given_by(const May& may);

// What is asked, as it is judged.
struct Act {
    const Verb& verb;
    std::string place;            // what it is done to: `runs/12`, `github.com`; empty: nothing but the run itself
    bool        own { true };     // it is the asker's own: its run, one it asked for
    bool        known { false };  // it is not, and whoever asks knows of it: what they would have made
    bool        within { false };     // it is within what is allowed to whoever it is with, which is a grant as well
    bool        outside { false };    // whoever asks has read what came from outside of this system
};

enum class Says : std::uint8_t {
    yes,
    ask,     // whoever may answers it
    no,
    none     // there is no such thing for whoever asks
};
struct Ruling {
    Says                     says { Says::no };
    std::vector<std::size_t> by;      // the grants it is let by, whose uses are counted: its own, and those of whoever is above it
    std::string              why;     // of a no
};

// A function of what it is given.
Ruling rule(const May& may, std::span<const Given> given, const Act& act, const openas::Actor& who, std::chrono::sys_seconds now);
// Whether it may look at a place that is not its own.
bool sees(const May& may, std::span<const Given> given, std::string_view place, const openas::Actor& who, std::chrono::sys_seconds now);
bool is_owner(const May& may, const openas::Actor& who);
// The name of the agent somebody is; empty where they are none, or have none.
std::string name_of_agent(const openas::Actor& who);
// Whether `answering` may answer what `asking` asks: the owner, or whoever the owner let answer for it, as far as that
// one may itself; the admin unless [admin] says otherwise. With which of `given` let it. `Act::outside` is of whoever asked:
// nobody else answers while what they read may lead them, which is for whoever calls this to see to.
std::optional<std::vector<std::size_t>> answers(const May& may, std::span<const Given> given, const Act& act, const openas::Actor& asking, const openas::Actor& answering, std::chrono::sys_seconds now);
// What the admin may let others do for longer, read; nothing where it does not read.
std::optional<openas::Grant> read_class(std::string_view text);
// Whether an act is of one. What cannot be had back and what others have of it is only where it is named, and by no `*`.
bool is_of(const openas::Grant& of, const Act& act);
// The one an act is of, and all like it: that verb, in places of that kind.
std::string class_of(const Act& act);
// What an answer lets: that, by that one, there.
openas::Grant grant_of(const Act& act, const openas::Actor& who);

}  // namespace luban

module :private;

import luban.home.config;

namespace luban {

namespace {

// Verbs of an earlier luban: a person's file that names one is read as if it did not.
constexpr std::string_view kGone[] = {"aflow.run"};

using std::chrono::sys_seconds;

// A grant by a name alone is for whoever has that name, whoever started them; `person` is for any.
bool names(const openas::Grant& g, const openas::Actor& who) {
    return g.actor.via.empty() && g.actor.kind == who.kind && (g.actor.name == who.name || (g.actor.name.empty() && who.kind == openas::Kind::person));
}

openas::Actor above(const openas::Actor& who) {
    auto out = openas::parse(who.via.back()).value_or(openas::Actor{});
    out.via.assign(who.via.begin(), who.via.end() - 1);
    return out;
}

// Whether a verb is one of those named, each by itself or as `<word>.*`.
bool among(std::span<const std::string> named, std::string_view verb) {
    return std::ranges::any_of(named, [&](std::string_view one) { return one == verb || (one.ends_with(".*") && verb.starts_with(one.substr(0, one.size() - 1))); });
}

// Whether `never` of [admin] keeps somebody from it: the admin, and whoever it started. Stopping is kept from nobody.
bool barred(const May& may, const Verb& verb, const openas::Actor& who) {
    if (verb.stops || !among(may.admin.never, verb.name)) return false;
    for (auto link = who;; link = above(link)) {
        if (link.kind == openas::Kind::agent && link.name == kAdmin && !is_owner(may, link)) return true;
        if (link.via.empty()) return false;
    }
}

// Whether an approval is for the questions of that one (openas 5.9): anyone's, or those of an actor of that name,
// whoever started it, and of what acts for one.
bool for_questions_of(const openas::Grant& g, const openas::Actor& asking) {
    return g.answers && (*g.answers == "*" || *g.answers == openas::short_form(asking) || std::ranges::contains(asking.via, *g.answers));
}

// Whether what somebody asks is to be seen by another first, since what they read may lead them. A person decides for
// themselves, and to stop something is let to all.
bool in_doubt(const May& may, const Act& act, const openas::Actor& who) {
    if (!act.outside || act.verb.stops || (who.kind == openas::Kind::person && who.via.empty())) return false;
    if (!openas::asks_first(act.verb.effect) && !act.verb.leaves) return false;
    const auto model = may.model_of(who);
    return model == Model::strict || (model == Model::guarded && !act.within && (!act.own || act.verb.leaves));
}

class Judging {
public:
    Judging(const May& may, std::span<const Given> given, const Act& act, sys_seconds now, std::optional<Model> doubt = {}) : may_(may), given_(given), act_(act), now_(now), doubt_(doubt) {}

    // Whether it may, and by which grant. `first`: it is the one that asks, and none above it.
    std::optional<Ruling> lets(const openas::Actor& who, bool look = false, bool first = true) const {
        const bool doubted = doubt_ && first;
        if (!doubted && is_owner(may_, who)) return Ruling{Says::yes, {}, {}};
        // Its grant, with what those above it are let the same by.
        const auto with = [&](std::size_t one, std::optional<Ruling> above) {
            if (above) above->by.insert(above->by.begin(), one);
            return above;
        };
        const auto by = [&](auto&& holds) { return std::ranges::find_if(given_, [&](const Given& g) { return usable(g, look) && (!doubted || in_spite(g)) && holds(g); }); };
        // The owner's word about exactly this one, whoever is above it.
        if (const auto g = by([&](const Given& g) { return g.by != Given::By::passed && !g.grant.actor.via.empty() && g.grant.actor == who; }); g != given_.end())
            return Ruling{Says::yes, {index(g)}, {}};
        // What it was given by its name, or by the one that started it: as far as that one may.
        const auto its = by([&](const Given& g) { return names(g.grant, who) || (g.by == Given::By::passed && g.grant.actor == who); });
        if (its != given_.end())
            if (auto let = with(index(its), who.via.empty() ? Ruling{Says::yes, {}, {}} : lets(above(who), look, false))) return let;
        // What is its own it may as the one above it may; what is not goes to nobody that was not named.
        if (act_.own && !look)
            for (auto up = who; !up.via.empty();) {
                up = above(up);
                const auto from_above = by([&](const Given& g) { return names(g.grant, up) || g.grant.actor == up; });
                if (from_above != given_.end())
                    if (auto let = up.via.empty() ? Ruling{Says::yes, {index(from_above)}, {}} : lets(up, false, false)) return let;
            }
        return std::nullopt;
    }

    // Whether it may answer that question for the owner: by an approval it holds, as everyone above it does
    // (openas 5.10). With which.
    std::optional<std::vector<std::size_t>> approves(const openas::Actor& asking, const openas::Actor& who) const {
        if (is_owner(may_, who)) return std::vector<std::size_t>{};
        const auto holds = [&](const Given& g) { return for_questions_of(g.grant, asking) && !among(g.except, act_.verb.name) && in_force(g) && covered(g); };
        // The owner's word about exactly this one, whoever is above it.
        const auto exactly = std::ranges::find_if(given_, [&](const Given& g) { return g.by != Given::By::passed && !g.grant.actor.via.empty() && g.grant.actor == who && holds(g); });
        if (exactly != given_.end()) return std::vector{index(exactly)};
        const auto one = std::ranges::find_if(given_, [&](const Given& g) { return (names(g.grant, who) || g.grant.actor == who) && holds(g); });
        if (one == given_.end()) return std::nullopt;
        auto by = who.via.empty() ? std::vector<std::size_t>{} : approves(asking, above(who));
        if (by) by->push_back(index(one));
        return by;
    }

private:
    bool in_force(const Given& g) const { return g.grant.holds_at(now_) && g.grant.within(g.ran); }
    bool there(const Given& g) const { return g.grant.reaches(act_.place.empty() ? std::nullopt : std::optional<std::string_view>{act_.place}); }
    bool covered(const Given& g) const { return there(g) && act_.verb.effect <= g.grant.effect && g.grant.covers(act_.verb.name); }
    bool usable(const Given& g, bool look) const {
        if (g.grant.answers || !in_force(g)) return false;
        // What lies outside of whoever asks is had where it was named, and not where it is left to the owner.
        if (!act_.own && (g.grant.places.empty() || (!look && among(g.except, act_.verb.name)))) return false;
        // What goes with being the admin names places for what is another's: its own is wherever it is, a host too.
        if (!(act_.own && g.by == Given::By::built_in) && !there(g)) return false;
        return look || (act_.verb.effect <= g.grant.effect && g.grant.covers(act_.verb.name));
    }
    // Whether a grant lets it to one that read what came from outside: it names this; or it is an answer to the very question.
    bool in_spite(const Given& g) const { return *doubt_ == Model::strict ? g.by == Given::By::answered : g.grant.names(act_.verb.name); }
    std::size_t index(auto it) const { return static_cast<std::size_t>(it - given_.begin()); }

    const May&             may_;
    std::span<const Given> given_;
    const Act&             act_;
    sys_seconds            now_;
    std::optional<Model>   doubt_;    // whoever asks is in doubt, by this model
};

}  // namespace

Model May::model_of(const openas::Actor& who) const {
    auto out = model;
    for (auto link = who;; link = above(link)) {
        if (const auto it = link.kind == openas::Kind::agent ? models.find(link.name) : models.end(); it != models.end()) out = std::max(out, it->second);
        if (link.via.empty()) return out;
    }
}

std::expected<May, Problems> read_may(std::string_view toml) {
    Written file {toml};
    May     out;
    const auto cap = [](Written& table, std::string_view name, openas::Cap& into) {
        const auto word = table.word(name);
        if (!word) return false;
        if (*word == "none") into = openas::Cap::none();
        else if (const auto effect = openas::parse_effect(*word)) into = {*effect};
        else table.say(name, std::format("is `{}`, which is no effect", *word), "none, read, reversible, irreversible, external");
        return true;
    };
    const bool capped = cap(file, "cap", out.cap);
    {
        auto admin = file.table(kAdmin);
        static_cast<void>(cap(admin, "may", out.admin.may));
        for (const auto& [name, into] : {std::pair{"asks", &out.admin.asks}, {"never", &out.admin.never}}) {
            auto said = admin.words(name);
            if (!said) continue;
            for (const auto& one : *said)
                if (!std::ranges::contains(kGone, one) && std::ranges::none_of(kVerbs, [&](const Verb& v) { return among(std::span{&one, 1}, v.name); }))
                    admin.say(name, std::format("holds `{}`, which is no verb", one), "a verb as `luban help --json` names it, or a word and `.*`, as in run.*");
            *into = std::move(*said);
        }
        if (auto said = admin.words("gives")) {
            for (const auto& one : *said)
                if (!read_class(one)) admin.say("gives", std::format("holds `{}`, which does not read", one), "<effect>[@<verb>,...][#<place>,...], as in reversible@agent.*#agents");
            out.admin.gives = std::move(*said);
        }
        out.admin.asks_to_give = admin.yes("asks_to_give").value_or(true);
        const auto time_of = [&](std::string_view name, std::string_view help) -> std::optional<std::chrono::seconds> {
            const auto word = admin.word(name);
            const auto time = word ? read_time(*word) : std::nullopt;
            if (word && !(time && time->count() > 0)) admin.say(name, std::format("is `{}`, which is no time", *word), std::string{help});
            return time;
        };
        if (admin.is("unused", "never")) out.admin.unused.reset();
        else if (const auto time = time_of("unused", "as in 7d, or never")) out.admin.unused = time;
        if (const auto time = time_of("most", "as in 90d")) out.admin.most = *time;
    }
    if (const auto owner = file.word("owner")) {
        const auto who = openas::parse(*owner);
        if (who && who->via.empty() && (who->kind == openas::Kind::person || (who->kind == openas::Kind::agent && !who->name.empty()))) out.owner = *who;
        else file.say("owner", std::format("is `{}`, which is nobody whose system it can be", *owner), "person, or agent:<name>, as in agent:admin");
    }
    const auto grants = file.words("grants");
    for (const auto& text : grants.value_or(std::vector<std::string>{})) {
        if (auto grant = openas::parse_grant(text)) out.grants.push_back(std::move(*grant));
        else file.say("grants", std::format("holds `{}`, which does not read", text), "<actor>=<effect>[@<verb>,...][#<place>,...], as in agent:dev=external@connect#github.com");
    }
    out.strict = capped || grants;
    if (const auto is = file.one_of("model", kModels)) out.model = static_cast<Model>(*is);
    {
        auto models = file.table("models");
        for (const auto& name : models.names()) {
            const auto is = models.one_of(name, kModels);
            if (!is) continue;
            if (static_cast<Model>(*is) < out.model) models.say(name, std::format("is `{}`, which is wider than what all have: {}", kModels[*is], kModels[std::to_underlying(out.model)]), std::format("model = \"{}\", and the others in [models]", kModels[*is]));
            out.models.emplace(name, static_cast<Model>(*is));
        }
    }
    auto wrong = file.problems();
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return out;
}

std::expected<May, Problems> read_may(const Home& home) {
    const auto file = home.root / "may.toml";
    const auto text = read_file(file);
    if (!text) return std::unexpected(Problems{{file.string(), text.error(), {}}});
    if (!*text) return May{};
    auto may = read_may(std::string_view{**text});
    if (may) return may;
    for (auto& p : may.error()) p.where = std::format("{}: {}", file.string(), p.where);
    return may;
}

std::expected<std::string, Problems> without_grant(std::string_view toml, const openas::Grant& grant) {
    auto       text = without_those(toml, "grants", [&](std::string_view one) { return openas::parse_grant(one) == grant; });
    const auto left = text ? read_may(*text) : std::unexpected(Problems{});
    if (!left || std::ranges::contains(left->grants, grant)) return std::unexpected(Problems{{"grants", std::format("cannot be left without `{}` as it stands there", openas::format(grant)), "take it out of the file yourself"}});
    return std::move(*text);
}

std::vector<Given> given_by(const May& may) {
    std::vector<Given> out;
    for (const auto& g : may.grants) out.push_back({g, Given::By::written, 0});
    const std::vector<std::string> everywhere {std::string{at::runs}, std::string{at::agents}, std::string{at::services}, std::string{at::questions}, std::string{at::memory}, std::string{at::skills}, std::string{at::systems}, std::string{at::nodes}, std::string{at::tradeoffs}};
    // What goes with being the admin: to look after all there is, and to answer for the owner as far.
    if (const auto most = may.admin.may.effect) {
        const openas::Actor admin {openas::Kind::agent, std::string{kAdmin}, {}};
        out.push_back({{.actor = admin, .effect = *most, .places = everywhere}, Given::By::built_in, 0, may.admin.asks});
        out.push_back({{.actor = admin, .effect = *most, .answers = "*"}, Given::By::built_in, 0, may.admin.asks});
    }
    // A person whose system it is not looks at all of it.
    if (may.owner.kind != openas::Kind::person) out.push_back({{.actor = {openas::Kind::person, {}, {}}, .effect = openas::Effect::read, .places = everywhere}, Given::By::built_in, 0});
    return out;
}

std::string name_of_agent(const openas::Actor& who) { return who.kind == openas::Kind::agent && is_agents_name(who.name) ? who.name : std::string{}; }

bool is_owner(const May& may, const openas::Actor& who) {
    if (!who.via.empty() || who.kind != may.owner.kind) return false;
    return may.owner.name.empty() || may.owner.name == who.name;
}

bool sees(const May& may, std::span<const Given> given, std::string_view place, const openas::Actor& who, sys_seconds now) {
    // What all agents here can do is there for each of them; and an agent, with what is kept under its name, for itself.
    if (place == at::skills || place.starts_with("skills/")) return true;
    if (const auto name = name_of_agent(who); !name.empty() && std::format("{}/", place).starts_with(std::format("{}/{}/", at::agents, name))) return true;
    const Act looking {.verb = verb("run.show"), .place = std::string{place}, .own = false};
    return Judging{may, given, looking, now}.lets(who, true).has_value();
}

Ruling rule(const May& may, std::span<const Given> given, const Act& act, const openas::Actor& who, sys_seconds now) {
    const auto refuse = [](std::string why) { return Ruling{Says::no, {}, std::move(why)}; };
    const bool doubt  = in_doubt(may, act, who);
    const auto judged = [&] { return Judging{may, given, act, now, doubt ? std::optional{may.model_of(who)} : std::nullopt}.lets(who); };
    if (is_owner(may, who)) {
        if (who.kind != openas::Kind::person && !may.cap.allows(act.verb.effect)) return refuse(std::format("has an effect ({}) nobody may have here", openas::name(act.verb.effect)));
        if (!doubt) return {Says::yes, {}, {}};
        // There is nobody it could ask.
        if (auto let = judged()) return std::move(*let);
        return refuse("is not done by one that has read what came from outside, and there is nobody to ask: another run does it, or a grant in may.toml names it");
    }
    if (act.verb.owners) return refuse(std::format("is the owner's to say: {}", openas::short_form(may.owner)));
    if (barred(may, act.verb, who)) return refuse("is never let to the admin, or to what it started: `never` of [admin] in may.toml");
    // The cap and the grants of a file are for programs: a person at this computer has what is their own.
    if (act.own && !doubt && (act.verb.stops || !may.strict || (who.kind == openas::Kind::person && who.via.empty()))) return {Says::yes, {}, {}};
    if (!act.own && !act.known && !sees(may, given, act.place, who, now)) return {Says::none, {}, {}};
    // Whoever sees what runs may stop it (openas 5.11): it takes nothing away that was made.
    if (act.verb.stops) return {Says::yes, {}, {}};
    if (!may.cap.allows(act.verb.effect)) return refuse(std::format("has an effect ({}) no program may have here", openas::name(act.verb.effect)));
    if (auto let = judged()) return std::move(*let);
    if (act.own && !doubt && !openas::asks_first(act.verb.effect)) return {Says::yes, {}, {}};
    return {Says::ask, {}, {}};
}

std::optional<std::vector<std::size_t>> answers(const May& may, std::span<const Given> given, const Act& act, const openas::Actor& asking, const openas::Actor& answering, sys_seconds now) {
    if (is_owner(may, answering)) return std::vector<std::size_t>{};
    // Nobody answers for themselves, for whom they started or for whom they were started by. An agent is its name: what
    // it asks is its own in whichever run it asks.
    if (openas::acts_for(asking, answering) || openas::acts_for(answering, asking)) return std::nullopt;
    if (const auto name = name_of_agent(asking); !name.empty() && name == name_of_agent(answering)) return std::nullopt;
    if (!may.cap.allows(act.verb.effect) || barred(may, act.verb, answering)) return std::nullopt;
    return Judging{may, given, act, now}.approves(asking, answering);
}

std::optional<openas::Grant> read_class(std::string_view text) {
    auto grant = openas::parse_grant(std::format("agent:{}={}", kAdmin, text));
    return grant && !grant->answers && !grant->until && !grant->runs ? std::optional{std::move(*grant)} : std::nullopt;
}

bool is_of(const openas::Grant& of, const Act& act) {
    return act.verb.effect <= of.effect && of.covers(act.verb.name) && (act.verb.effect <= openas::Effect::reversible || std::ranges::contains(of.scope, act.verb.name))
        && (of.places.empty() || of.reaches(act.place.empty() ? std::nullopt : std::optional<std::string_view>{act.place}));
}

std::string class_of(const Act& act) {
    const auto kind = std::string_view{act.place}.substr(0, act.place.find('/'));
    return std::format("{}@{}{}{}", openas::name(act.verb.effect), act.verb.name, kind.empty() ? "" : "#", kind);
}

openas::Grant grant_of(const Act& act, const openas::Actor& who) {
    openas::Grant out {.actor = who, .effect = act.verb.effect, .scope = {std::string{act.verb.name}}};
    if (!act.place.empty()) out.places = {act.place};
    return out;
}

}  // namespace luban
