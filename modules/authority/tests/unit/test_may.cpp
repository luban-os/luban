// Who may do what, by openas's rules and by one more: nobody starts one that may do more than they may.
import std;
import luban.authority.may;
import openas;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {

const auto kNow = std::chrono::sys_days{std::chrono::year{2026} / 12 / 24} + std::chrono::hours{9};

openas::Actor who(std::string_view text) { return openas::parse(text).value(); }

struct Case {
    May                may;
    std::vector<Given> given;
    explicit Case(std::string_view toml = "") : may(read_may(toml).value()), given(given_by(may)) {}

    Says says(std::string_view actor, std::string_view name, std::string place = {}, bool own = true) const {
        return rule(may, given, {.verb = verb(name), .place = std::move(place), .own = own}, who(actor), kNow).says;
    }
    Says of_others(std::string_view actor, std::string_view name, std::string place) const { return says(actor, name, std::move(place), false); }
    // The owner says yes to what somebody asks.
    void answer(std::string_view actor, std::string_view name, std::string place, std::optional<std::uint32_t> runs = std::nullopt) {
        auto grant = grant_of({.verb = verb(name), .place = std::move(place), .own = false}, who(actor));
        grant.runs = runs;
        given.push_back({std::move(grant), Given::By::answered, 0});
    }
    // Whoever starts an actor passes on to it.
    void pass(std::string_view to, std::string_view text) { given.push_back({openas::parse_grant(std::format("{}={}", to, text)).value(), Given::By::passed, 0}); }
    bool may_answer(std::string_view answering, std::string_view asking, std::string_view name, std::string place = {}) const {
        return answers(may, given, {.verb = verb(name), .place = std::move(place), .own = false}, who(asking), who(answering), kNow).has_value();
    }
};

constexpr std::string_view kDev = "agent:dev;via=person:me", kAdminAgent = "agent:admin;via=person:me", kDevOfAdmin = "agent:dev;via=person:me,agent:admin",
                           kHelp = "agent:help;via=person:me,agent:admin";

}  // namespace

UTest May__WhatIsItsOwnARunMayDo{"May.WhatIsItsOwnARunMayDo", tag{"run"}, clause{"RUN-MAY"}, [] {
    const Case nothing_written;
    for (const auto* name : {"run.start", "run.stop", "run.drop", "connect"}) expect(nothing_written.says(kDev, name) == Says::yes) << name;
    // Of what is not, it is told nothing at all.
    for (const auto* name : {"run.show", "run.stop"}) expect(nothing_written.of_others(kDev, name, "runs/7") == Says::none) << name;
    // A person whose system it is does as they like.
    expect(nothing_written.of_others("person:me", "run.stop", "runs/7") == Says::yes);
}};

UTest May__AGrantLetsWhatItSays{"May.AGrantLetsWhatItSays", tag{"run"}, clause{"RUN-MAY"}, [] {
    const Case c {"grants = [\"agent:dev=external@run.start\", \"agent:dev=external@connect#github.com\"]\n"};
    expect(eq(c.may.grants.size(), 2uz));
    expect(c.says(kDev, "run.start") == Says::yes && c.says(kDev, "connect", "github.com") == Says::yes);
    // One that acts for the agent has, of its own, what the agent has.
    expect(c.says("program:make;via=person:me,agent:dev", "run.start") == Says::yes);
    expect(c.says(kDev, "connect", "example.org") == Says::ask && c.says("agent:other;via=person:me", "run.drop") == Says::ask);
    expect(c.says(kDev, "run.pause") == Says::yes) << "what can be taken back is not asked";
    const Case all {"grants = [\"person:me=external@run.start\"]"};
    expect(all.says("agent:dev;via=person:me,agent:other", "run.start") == Says::yes) << "all that act for a person";
}};

UTest May__WhatIsNotItsOwnIsHadWhereItWasNamed{"May.WhatIsNotItsOwnIsHadWhereItWasNamed", tag{"run"}, clause{"RUN-MAY"}, [] {
    const Case c {"grants = [\"agent:dev=external\", \"agent:watch=read@run.*#runs\", \"agent:five=irreversible@run.drop#runs/5\"]\n"};
    expect(c.of_others(kDev, "run.show", "runs/7") == Says::none) << "a grant that names no place is about its own";
    expect(c.of_others("agent:watch;via=person:me", "run.show", "runs/7") == Says::yes);
    expect(c.of_others("agent:watch;via=person:me", "run.pause", "runs/7") == Says::ask) << "one that sees a thing may ask for more";
    expect(c.of_others("agent:five;via=person:me", "run.drop", "runs/5") == Says::yes && c.of_others("agent:five;via=person:me", "run.drop", "runs/55") == Says::none);
}};

UTest May__TheAdminLooksAfterAll{"May.TheAdminLooksAfterAll", tag{"run"}, clause{"RUN-ADMIN-MAY"}, [] {
    const Case c;
    // Without a word of it, all its owner may but for five things.
    expect(c.may.admin.may == openas::Cap{openas::Effect::external} && c.may.admin.never.empty());
    expect(eq(c.may.admin.asks, std::vector<std::string>{"run.beside", "agent.remove", "run.drop", "tradeoff.set", "tradeoff.rule"}));
    for (const auto& [name, place] : {std::pair{"run.show", "runs/7"}, {"run.pause", "runs/7"}, {"run.resume", "runs/7"}, {"run.stop", "runs/7"}, {"run.take", "runs/7"}, {"run.attach", "runs/7"},
                                      {"service.restart", "services/bus"}, {"agent.new", "agents/dev"}, {"agent.set", "agents/dev"}, {"agent.tell", "agents/dev"}, {"skill.share", "skills/unstick"},
                                      {"skill.reflex", "agents/dev/skills/unstick"}, {"memory.forget", "agents/dev/memory"}, {"may.list", "questions"}, {"tradeoff.list", "tradeoffs"}})
        expect(c.of_others(kAdminAgent, name, place) == Says::yes) << name;
    for (const auto& [name, place] : {std::pair{"run.beside", "runs/new/0a1b"}, {"agent.remove", "agents/dev"}, {"run.drop", "runs/7"}, {"tradeoff.set", "tradeoffs/xfs.spare"}, {"tradeoff.rule", "tradeoffs/rules"}})
        expect(c.of_others(kAdminAgent, name, place) == Says::ask) << name;
    // What is the owner's alone no right of the admin reaches.
    for (const auto* name : {"may.allow", "may.deny"}) expect(c.of_others(kAdminAgent, name, "questions/1") == Says::no) << name;
    // A branch of its own it drops as any run does; where a cap is written, what reaches outside needs no word of it either.
    const Case capped {"cap = \"external\"\n"};
    expect(c.says(kAdminAgent, "run.drop") == Says::yes && capped.says(kAdminAgent, "run.drop") == Says::yes && capped.says(kAdminAgent, "run.start") == Says::yes);
    expect(capped.says(kAdminAgent, "connect", "github.com") == Says::yes && capped.says(kDev, "connect", "github.com") == Says::ask);
    // Nobody is the admin by being called so by another.
    expect(c.of_others("agent:admin;via=person:me,agent:dev", "run.show", "runs/7") == Says::none);
}};

UTest May__WhatTheAdminMayIsWritten{"May.WhatTheAdminMayIsWritten", tag{"run"}, clause{"RUN-ADMIN-MAY"}, [] {
    // `may`: the highest effect it has on what is not its own, unasked.
    const Case looks {"[admin]\nmay = \"read\"\n"};
    expect(looks.of_others(kAdminAgent, "run.show", "runs/7") == Says::yes && looks.of_others(kAdminAgent, "run.pause", "runs/7") == Says::ask);
    expect(looks.says(kAdminAgent, "run.start") == Says::yes) << "what is its own is not judged for that";
    const Case none {"[admin]\nmay = \"none\"\n"};
    expect(none.of_others(kAdminAgent, "run.show", "runs/7") == Says::none);
    const Case back {"[admin]\nmay = \"reversible\"\n"};
    expect(back.of_others(kAdminAgent, "run.pause", "runs/7") == Says::yes && back.of_others(kAdminAgent, "run.take", "runs/7") == Says::ask);
    // `asks`: what is written stands in the place of the five.
    const Case asks {"[admin]\nasks = [\"run.take\", \"agent.*\"]\n"};
    expect(asks.of_others(kAdminAgent, "run.take", "runs/7") == Says::ask && asks.of_others(kAdminAgent, "agent.new", "agents/dev") == Says::ask);
    expect(asks.of_others(kAdminAgent, "run.drop", "runs/7") == Says::yes && asks.of_others(kAdminAgent, "run.beside", "runs/new/0a") == Says::yes);
    expect(Case{"[admin]\nasks = []\n"}.of_others(kAdminAgent, "agent.remove", "agents/dev") == Says::yes);
    // A word of an earlier luban's, which a person's file may still have, is read over, and the rest of the file holds.
    const Case before {"[admin]\nasks = [\"aflow.run\", \"run.take\"]\n"};
    expect(before.of_others(kAdminAgent, "run.take", "runs/7") == asks.of_others(kAdminAgent, "run.take", "runs/7"));
    // `never`: not asked but refused, its own included; the rest stays.
    const Case never {"[admin]\nnever = [\"run.take\", \"skill.*\", \"connect\"]\n"};
    expect(never.of_others(kAdminAgent, "run.take", "runs/7") == Says::no && never.of_others(kAdminAgent, "skill.share", "skills/x") == Says::no);
    expect(never.says(kAdminAgent, "connect", "github.com") == Says::no && never.says(kDev, "connect", "github.com") == Says::yes);
    expect(never.of_others(kAdminAgent, "run.pause", "runs/7") == Says::yes);
    expect(rule(never.may, never.given, {.verb = verb("connect"), .place = "github.com"}, who(kAdminAgent), kNow).why.contains("`never` of [admin]"));
}};

// What it may let others do for longer than once: kinds of things, each named where it cannot be had back.
UTest May__WhatTheAdminMayGiveIsWritten{"May.WhatTheAdminMayGiveIsWritten", tag{"run"}, clause{"RUN-ADMIN-GIVES"}, [] {
    const auto is = [](std::string_view of, std::string_view one, std::string place) { return is_of(read_class(of).value(), {.verb = verb(one), .place = std::move(place), .own = false}); };
    expect(is("reversible@agent.*#agents", "agent.set", "agents/dev") && !is("reversible@agent.*#agents", "agent.remove", "agents/dev") && !is("reversible@agent.*#agents", "run.pause", "runs/7"));
    expect(is("reversible", "run.pause", "runs/7") && !is("external", "run.take", "runs/7") && !is("external@run.*", "run.take", "runs/7") && is("external@run.take", "run.take", "runs/7")) << "what cannot be had back is named by itself";
    expect(!read_class("agent:dev=read") && !read_class("reversible|answers=*") && !read_class("much"));
    const Act takes {.verb = verb("run.take"), .place = "runs/7", .own = false};
    expect(eq(class_of(takes), "irreversible@run.take#runs") && is_of(read_class(class_of(takes)).value(), takes));
    const auto may = read_may(std::string_view{"[admin]\ngives = [\"reversible@agent.*#agents\"]\nunused = \"never\"\nmost = \"30d\"\nasks_to_give = false\n"}).value();
    expect(may.admin.gives->size() == 1 && !may.admin.unused && may.admin.most == std::chrono::days{30} && !may.admin.asks_to_give);
    const auto plain = read_may(std::string_view{""}).value();
    expect(!plain.admin.gives && plain.admin.unused == std::chrono::days{7} && plain.admin.most == std::chrono::days{90} && plain.admin.asks_to_give);
    for (const std::string_view wrong : {"[admin]\ngives = [\"all\"]\n", "[admin]\nunused = \"long\"\n", "[admin]\nmost = \"never\"\n"}) expect(!read_may(wrong)) << wrong;
}};

UTest May__NobodyStartsOneThatMayMore{"May.NobodyStartsOneThatMayMore", tag{"run"}, clause{"RUN-NEVER-MORE"}, [] {
    // `dev` may drop runs, and the admin asks before it does.
    Case c {"grants = [\"agent:dev=irreversible@run.*#runs\"]\n"};
    expect(c.of_others(kDev, "run.drop", "runs/7") == Says::yes) << "a person started it";
    expect(c.of_others(kDevOfAdmin, "run.drop", "runs/7") == Says::ask) << "started by the admin, no further than the admin";
    expect(c.of_others(kDevOfAdmin, "run.pause", "runs/7") == Says::yes) << "and as far";
    expect(c.of_others("agent:dev;via=person:me,agent:other", "run.show", "runs/7") == Says::none);
    // What the admin has over others does not go to those it starts, but where it says so.
    expect(c.of_others(kHelp, "run.show", "runs/7") == Says::none);
    c.pass(kHelp, "external@*#runs,agents");
    expect(c.of_others(kHelp, "run.pause", "runs/7") == Says::yes);
    for (const auto& [name, place] : {std::pair{"run.drop", "runs/7"}, {"agent.remove", "agents/dev"}, {"run.beside", "runs/new/0a"}})
        expect(c.of_others(kHelp, name, place) == Says::ask) << "what the admin asks for is asked for those it started: " << name;
    constexpr std::string_view kBelow = "agent:helper;via=person:me,agent:admin,agent:help";
    c.pass(kBelow, "external@*#runs");
    expect(c.of_others(kBelow, "run.pause", "runs/7") == Says::yes && c.of_others(kBelow, "run.drop", "runs/7") == Says::ask) << "and for those they start";
    c.pass("agent:help;via=person:me,agent:other", "external@run.*#runs");
    expect(c.of_others("agent:help;via=person:me,agent:other", "run.show", "runs/7") == Says::none) << "nobody passes on what they have not";
    c.answer(kHelp, "run.drop", "runs/7");
    expect(c.of_others(kHelp, "run.drop", "runs/7") == Says::yes) << "the owner's word about exactly this one";
    // What is taken from the admin is taken from those it started.
    const Case taken {"grants = [\"agent:dev=irreversible@run.*#runs\"]\n[admin]\nmay = \"none\"\n"};
    expect(taken.of_others(kDevOfAdmin, "run.pause", "runs/7") == Says::none);
    const Case never {"grants = [\"agent:dev=irreversible@run.*#runs\"]\n[admin]\nnever = [\"run.pause\"]\n"};
    expect(never.of_others(kDevOfAdmin, "run.pause", "runs/7") == Says::no && never.of_others(kDev, "run.pause", "runs/7") == Says::yes);
}};

UTest May__WhoeverSeesWhatRunsMayStopIt{"May.WhoeverSeesWhatRunsMayStopIt", tag{"run"}, clause{"RUN-MAY-STOP"}, [] {
    for (const auto* written : {"", "cap = \"read\"\n", "cap = \"none\"\n", "[admin]\nmay = \"read\"\n", "[admin]\nasks = [\"run.*\"]\nnever = [\"run.stop\"]\n"})
        expect(Case{written}.of_others(kAdminAgent, "run.stop", "runs/7") == Says::yes) << written;
    const Case watch {"grants = [\"agent:watch=read@run.*#runs\"]\ncap = \"read\"\n"};
    expect(watch.of_others("agent:watch;via=person:me", "run.stop", "runs/7") == Says::yes);
    expect(Case{}.of_others(kDev, "run.stop", "runs/7") == Says::none) << "one that does not see it is told it is not there";
    expect(Case{"[admin]\nmay = \"none\"\n"}.of_others(kAdminAgent, "run.stop", "runs/7") == Says::none);
}};

UTest May__AnAnswerLetsThatAndNoMore{"May.AnAnswerLetsThatAndNoMore", tag{"run"}, clause{"RUN-QUESTIONS"}, [] {
    Case c;
    c.answer(kDevOfAdmin, "run.drop", "runs/7", 1);
    c.given.push_back({openas::parse_grant("agent:dev=read@run.*#runs").value(), Given::By::written, 0});
    expect(c.of_others(kDevOfAdmin, "run.drop", "runs/7") == Says::yes) << "the owner's word about exactly this one goes past the one above it";
    expect(c.of_others(kDevOfAdmin, "run.drop", "runs/8") == Says::ask && c.of_others(kDev, "run.drop", "runs/7") == Says::ask);
    const auto by = rule(c.may, c.given, {.verb = verb("run.drop"), .place = "runs/7", .own = false}, who(kDevOfAdmin), kNow).by;
    expect(fatal(eq(by.size(), 1uz)));
    c.given[by.front()].ran = 1;
    expect(c.of_others(kDevOfAdmin, "run.drop", "runs/7") == Says::ask) << "once";
    c.answer(kDevOfAdmin, "run.drop", "runs/7");
    c.given.back().grant.until = kNow;
    expect(c.of_others(kDevOfAdmin, "run.drop", "runs/7") == Says::ask) << "its time is over";
    // What is had through another is counted against that one as well.
    Case chain;
    chain.given = {{openas::parse_grant("agent:dev=reversible@run.*#runs").value(), Given::By::written, 0}, {openas::parse_grant("agent:admin=reversible@run.*#runs").value(), Given::By::written, 0}};
    expect(eq(rule(chain.may, chain.given, {.verb = verb("run.pause"), .place = "runs/7", .own = false}, who(kDevOfAdmin), kNow).by, std::vector{0uz, 1uz}));
}};

UTest May__AnAgentMayBeTheOwner{"May.AnAgentMayBeTheOwner", tag{"run"}, clause{"RUN-OWNER"}, [] {
    const Case c {"owner = \"agent:admin\"\ncap = \"irreversible\"\n"};
    expect(c.of_others("agent:admin", "run.drop", "runs/7") == Says::yes && c.of_others("agent:admin", "run.beside", "runs/new/0a") == Says::no) << "beneath the cap, which is nobody's to raise";
    const Case d {"owner = \"agent:admin\"\n"};
    expect(d.of_others("agent:admin", "may.allow", "questions/1") == Says::yes);
    // The person looks at all of it, and asks for the rest.
    expect(d.of_others("person:me", "run.show", "runs/7") == Says::yes && d.of_others("person:me", "run.pause", "runs/7") == Says::ask);
    expect(d.of_others("person:me", "run.beside", "runs/new/0a") == Says::ask && d.of_others("person:me", "may.allow", "questions/1") == Says::no);
    // Who is started by the owner acts for the owner.
    expect(d.of_others("agent:dev;via=agent:admin", "run.show", "runs/7") == Says::none && d.says("agent:dev;via=agent:admin", "run.start") == Says::yes);
    // An admin that acts for a person is not the owner.
    expect(d.of_others(kAdminAgent, "may.allow", "questions/1") == Says::no);
    // [admin] does not hold for an owner, nor for what it starts; the cap does.
    Case e {"owner = \"agent:admin\"\ncap = \"irreversible\"\n[admin]\nmay = \"none\"\nnever = [\"run.*\"]\n"};
    e.pass("agent:help;via=agent:admin", "external@*#runs");
    expect(e.of_others("agent:admin", "run.drop", "runs/7") == Says::yes && e.of_others("agent:help;via=agent:admin", "run.drop", "runs/7") == Says::yes);
    expect(e.of_others("agent:help;via=agent:admin", "run.beside", "runs/new/0a") == Says::no);
    // Under another owner the admin is held to it.
    const Case f {"owner = \"agent:boss\"\n"};
    constexpr std::string_view kUnderBoss = "agent:admin;via=agent:boss";
    expect(f.of_others(kUnderBoss, "run.drop", "runs/7") == Says::ask && f.of_others(kUnderBoss, "run.take", "runs/7") == Says::yes);
    expect(f.of_others("agent:boss", "run.drop", "runs/7") == Says::yes);
}};

UTest May__OneAnswersForTheOwnerWhereItWasLet{"May.OneAnswersForTheOwnerWhereItWasLet", tag{"run"}, clause{"RUN-QUESTIONS"}, [] {
    const Case c {"grants = [\"agent:lead=irreversible@run.*#runs|answers=agent:dev\"]\n"};
    const Act  stop {.verb = verb("run.stop"), .place = "runs/7", .own = false}, start {.verb = verb("run.start"), .place = "runs/new/0a", .own = false};
    const auto may = [&](const Act& act, std::string_view asking, std::string_view answering) { return answers(c.may, c.given, act, who(asking), who(answering), kNow).has_value(); };
    expect(may(stop, kDev, "agent:lead;via=person:me") && !may(start, kDev, "agent:lead;via=person:me")) << "an effect above the grant's";
    expect(!may(stop, "agent:other;via=person:me", "agent:lead;via=person:me") && !may(stop, "agent:lead;via=person:me", "agent:lead;via=person:me"));
    expect(!may(stop, "agent:dev;via=person:me,agent:lead", "agent:lead;via=person:me")) << "not for one it started";
    expect(may(stop, "program:make;via=person:me,agent:dev", "agent:lead;via=person:me")) << "and for what acts for the one named";
    expect(may(start, kDev, "person:me"));
    // One that is for so many answers is had so often.
    Case once {"grants = [\"agent:lead=irreversible@run.*#runs|runs=1|answers=agent:dev\"]\n"};
    const auto by = [&] { return answers(once.may, once.given, stop, who(kDev), who("agent:lead;via=person:me"), kNow); };
    const auto first = by();
    expect(fatal(first.has_value() && eq(first->size(), 1uz)));
    once.given[first->front()].ran = 1;
    expect(!by().has_value());
}};

UTest May__TheAdminAnswersForOthers{"May.TheAdminAnswersForOthers", tag{"run"}, clause{"RUN-ANSWERS"}, [] {
    const Case c;
    // Of another, as far as its own rights go.
    expect(c.may_answer(kAdminAgent, kDev, "run.start") && c.may_answer(kAdminAgent, kDev, "skill.share", "skills/x") && c.may_answer(kAdminAgent, kDev, "connect", "github.com"));
    expect(c.may_answer(kAdminAgent, "agent:other;via=person:me,agent:dev", "run.take", "runs/7"));
    // Never what it would have to ask for.
    for (const auto& [name, place] : {std::pair{"run.beside", "runs/new/0a"}, {"agent.remove", "agents/dev"}, {"run.drop", "runs/7"}})
        expect(!c.may_answer(kAdminAgent, kDev, name, place)) << name;
    // Never its own, in whichever run; nor of whom it started, or was started by.
    expect(!c.may_answer(kAdminAgent, kAdminAgent, "run.start") && !c.may_answer(kAdminAgent, "agent:admin;via=person:me,agent:dev", "run.start"));
    expect(!c.may_answer(kAdminAgent, kDevOfAdmin, "run.start") && !c.may_answer(kAdminAgent, "program:make;via=person:me,agent:admin", "run.start"));
    expect(!c.may_answer("agent:admin;via=person:me,agent:boss", "agent:boss;via=person:me", "run.start"));
    // What it started holds no approval, and one called `admin` by another is not it.
    expect(!c.may_answer(kHelp, kDev, "run.start") && !c.may_answer("agent:admin;via=person:me,agent:boss", kDev, "run.start"));
    // As far as [admin] and the cap say.
    for (const auto* written : {"[admin]\nmay = \"read\"\n", "[admin]\nmay = \"none\"\n", "cap = \"reversible\"\n", "[admin]\nasks = [\"run.start\"]\n", "[admin]\nnever = [\"run.start\"]\n"})
        expect(!Case{written}.may_answer(kAdminAgent, kDev, "run.start")) << written;
    expect(Case{"[admin]\nasks = []\n"}.may_answer(kAdminAgent, kDev, "run.drop", "runs/7"));
    // An approval passed on answers as far as whoever passed it on may.
    Case helped;
    helped.pass(kHelp, "external|answers=*");
    expect(helped.may_answer(kHelp, kDev, "run.start") && !helped.may_answer(kHelp, kDev, "run.drop", "runs/7"));
    // The owner's word about exactly this one holds whoever is above it, whatever else is written before it.
    constexpr std::string_view kOfBoss = "agent:help;via=person:me,agent:boss";
    const auto by_name = std::string{"grants = [\"agent:help=external|answers=*\""};
    expect(!Case{by_name + "]\n"}.may_answer(kOfBoss, kDev, "run.start"));
    expect(Case{by_name + std::format(", \"{}=external|answers=*\"]\n", kOfBoss)}.may_answer(kOfBoss, kDev, "run.start"));
}};

UTest May__NothingIsAboveTheCap{"May.NothingIsAboveTheCap", tag{"run"}, clause{"RUN-MAY"}, [] {
    const Case c {"cap = \"reversible\"\ngrants = [\"agent:dev=external@*\"]\n"};
    expect(c.says(kDev, "connect", "github.com") == Says::no && c.says(kDev, "run.pause") == Says::yes);
    expect(rule(c.may, c.given, {.verb = verb("connect"), .place = "github.com"}, who(kDev), kNow).why.contains("no program may have"));
    expect(Case{"cap = \"none\"\n"}.says("agent:dev;via=person:me", "run.pause") == Says::no);
}};

UTest May__WhatDoesNotReadIsSaid{"May.WhatDoesNotReadIsSaid", tag{"run"}, clause{"RUN-MAY"}, [] {
    const auto wrong = read_may("cap = \"all\"\ngrants = [\"dev may\"]\nowner = \"program:x\"\nadmin = \"read\"\nmore = 1\n");
    expect(fatal(!wrong.has_value()));
    expect(eq(wrong.error().size(), 5uz)) << wrong.error().front().where;
    // Each word of [admin] that cannot be meant, with where it stands: no effect, no verb, no list, no word of the table.
    const auto words = read_may("[admin]\nmay = \"much\"\nasks = [\"run.fly\", \"boat.*\", \"*\"]\nnever = \"run.take\"\nalso = 1\n");
    expect(fatal(!words.has_value()));
    expect(eq(words.error().size(), 6uz));
    for (const auto& p : words.error()) expect(p.where.starts_with("admin.") && p.where.contains("(line ")) << p.where << p.what;
}};

namespace {

// Of one that has read what came from outside.
Says led(const Case& c, std::string_view actor, std::string_view name, std::string place = {}, bool own = true, bool within = false) {
    return rule(c.may, c.given, {.verb = verb(name), .place = std::move(place), .own = own, .within = within, .outside = true}, who(actor), kNow).says;
}

}  // namespace

UTest May__WhoeverReadWhatCameFromOutsideAsksForMore{"May.WhoeverReadWhatCameFromOutsideAsksForMore", tag{"run"}, clause{"RUN-OUTSIDE"}, [] {
    const Case usual;
    // What stays with it is let as before; what others have from it is asked for, whether or not it can be had back.
    for (const auto* name : {"run.start", "run.drop", "connect", "memory.remember", "work.note", "relation.list"}) expect(led(usual, kDev, name) == Says::yes) << name;
    for (const auto* name : {"matter.say", "matter.deliver", "work.publish", "agent.new", "agent.set", "relation.set", "skill.share"}) {
        expect(led(usual, kDev, name) == Says::ask) << name;
        expect(usual.says(kDev, name) == Says::yes) << name << " of one that has not";
    }
    // Within what is allowed to whoever it is with it goes on; and to stop what runs is let to all.
    expect(led(usual, kDev, "matter.deliver", "agents/dev", true, true) == Says::yes && led(usual, kDev, "run.stop") == Says::yes);
    // A person decides for themselves.
    expect(led(usual, "person:me", "matter.deliver") == Says::yes && led(usual, "person:me", "run.drop", "runs/7", false) == Says::yes);

    // A grant lets it where it names the thing, and not where it lets all of a kind.
    const Case named {"grants = [\"agent:dev=external@matter.deliver#agents/dev\"]"}, all {"grants = [\"agent:dev=external#agents/dev,runs\"]"};
    expect(led(named, kDev, "matter.deliver", "agents/dev") == Says::yes && led(all, kDev, "matter.deliver", "agents/dev") == Says::ask);
    expect(all.of_others(kDev, "run.drop", "runs/7") == Says::yes && led(all, kDev, "run.drop", "runs/7", false) == Says::ask);
    Case answered;
    answered.answer(kDev, "work.publish", "agents/dev/x");
    expect(led(answered, kDev, "work.publish", "agents/dev/x") == Says::yes && led(answered, kDev, "work.publish", "agents/dev/y") == Says::ask);
    // What it starts is as it is, by the mark of its own run; what the one above it was let by name it is let as well.
    expect(led(named, "program:make;via=person:me,agent:dev", "matter.deliver", "agents/dev") == Says::yes);
    // What goes with being the admin names nothing.
    expect(usual.of_others(kAdminAgent, "run.take", "runs/7") == Says::yes && led(usual, kAdminAgent, "run.take", "runs/7", false) == Says::ask);
}};

UTest May__HowFarThatGoesIsForWhoeversSystemItIs{"May.HowFarThatGoesIsForWhoeversSystemItIs", tag{"run"}, clause{"RUN-OUTSIDE"}, [] {
    const Case open {"model = \"open\"\n[models]\nops = \"strict\"\n"};
    expect(led(open, kDev, "matter.deliver") == Says::yes && led(open, "agent:ops;via=person:me", "matter.deliver") == Says::ask);
    // Whoever acts for one that is held to more is held to it.
    expect(led(open, "program:make;via=person:me,agent:ops", "work.publish") == Says::ask);
    // Strictly: all that is weighty, its own as well, whatever was granted beforehand; an answer to the very question lets it.
    Case strict {"model = \"strict\"\ngrants = [\"agent:dev=external@connect\"]\n"};
    expect(strict.says(kDev, "connect", "example.org") == Says::yes && led(strict, kDev, "connect", "example.org") == Says::ask && led(strict, kDev, "run.pause") == Says::yes);
    expect(led(strict, kDev, "matter.deliver", "agents/dev", true, true) == Says::ask);
    strict.answer(kDev, "connect", "example.org");
    expect(led(strict, kDev, "connect", "example.org") == Says::yes);
    // Where an agent is the owner there is nobody to ask: it is not done, and it is said why.
    const Case its {"owner = \"agent:admin\"\n"}, let {"owner = \"agent:admin\"\ngrants = [\"agent:admin=external@matter.deliver#agents\"]\n"};
    const auto of_owner = [](const Case& c, std::string_view name) {
        return rule(c.may, c.given, {.verb = verb(name), .place = "agents/admin", .own = true, .outside = true}, who("agent:admin"), kNow);
    };
    expect(of_owner(its, "matter.deliver").says == Says::no && of_owner(its, "matter.deliver").why.contains("nobody to ask") && of_owner(its, "run.start").says == Says::yes);
    expect(of_owner(let, "matter.deliver").says == Says::yes && of_owner(let, "matter.propose").says == Says::no);

    // One agent may be held to more than all are, and to no less.
    const auto wider = read_may("[models]\ndev = \"open\"\n");
    expect(!wider && wider.error().front().where.contains("models") && wider.error().front().what.contains("wider"));
    expect(!read_may("model = \"loose\"\n"));
}};

UTest May__AGrantIsTakenOutOfTheFile{"May.AGrantIsTakenOutOfTheFile", tag{"run"}, clause{"RUN-QUESTIONS"}, [] {
    const auto without = [](std::string_view toml, std::string_view grant) { return without_grant(toml, openas::parse_grant(grant).value()); };
    constexpr std::string_view kFirst = "agent:dev=external@connect#github.com", kSecond = "agent:dev=reversible@run.*#runs";
    // The rest of it stays as a person wrote it, their notes as well.
    const std::string file = std::format("cap = \"external\"   # the most\ngrants = [\n  # for the sources\n  \"{}\",   # since May\n  \"{}\"\n]\n\n[admin]\nnever = [\"run.drop\"]\n", kFirst, kSecond);
    expect(eq(without(file, kFirst).value_or(""), std::format("cap = \"external\"   # the most\ngrants = [\n  # for the sources\n  \"{}\"\n]\n\n[admin]\nnever = [\"run.drop\"]\n", kSecond)));
    expect(eq(without(file, kSecond).value_or(""), std::format("cap = \"external\"   # the most\ngrants = [\n  # for the sources\n  \"{}\",   # since May\n]\n\n[admin]\nnever = [\"run.drop\"]\n", kFirst)));
    // In one line, and written another way than openas writes it; the same twice goes twice.
    const auto line = std::format("grants = [\"{0}\", '{1}', \"{0}\"]", kFirst, kSecond);
    expect(eq(without(line, kFirst).value_or(""), std::format("grants = ['{}']", kSecond)));
    expect(eq(without(line, kSecond).value_or(""), std::format("grants = [\"{0}\", \"{0}\"]", kFirst)));
    // Where the last of them goes, what a run does to its own is judged as before.
    const auto none = without(std::format("grants = [\"{}\"]", kFirst), kFirst).value_or("");
    expect(eq(none, "grants = []") && read_may(none).value().strict);
}};
