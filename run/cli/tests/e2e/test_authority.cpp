// Who may do what to a system: what is not one's own is asked of the owner, who answers when they come to it, or of one
// the owner let answer; the admin may nearly all its owner may; nobody answers for themselves, nobody starts one that may
// do more; whoever sees what runs may stop it, and anybody may stop everything.
import std;
import luban.run.test;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;

constexpr int kAsked = 2;

// What luban says to an agent of that name that asks it one thing.
Said asks(const Luban& luban, const std::string& name, Words words, Words options = {}) {
    Words all {"run", "--as", name};
    all.append_range(options);
    all.push_back("--");
    all.append_range(agent("ask", std::move(words)));
    return luban(all);
}

Json questions(const Luban& luban) {
    const auto said = Json::parse(luban({"may", "--json"}).out, nullptr, false);
    expect(fatal(said.is_object()));
    return said["questions"];
}

// A run of the person's that counts until it is ended.
struct Works {
    const Luban& luban;
    fs::path     counter;
    RunId        id { 0 };
    process      program;
    explicit Works(const Luban& l, std::string name = "counter") : luban(l), counter(l.here.parent_path() / name), program(l.start({}, agent("count", {counter.string()}), id)) {}
    std::string number() const { return std::to_string(id); }
};

}  // namespace

UTest Authority__WhatIsNotOnesOwnIsAskedOnce{"Authority.WhatIsNotOnesOwnIsAskedOnce", tag{"authority"}, clause{"RUN-QUESTIONS"}, clause{"RUN-ADMIN-MAY"}, [] {
    const Luban luban;
    Works one{luban};
    expect(eq(luban({"agent", "new", "dev"}).status, 0) && eq(luban({"agent", "new", "spare"}).status, 0));
    // One that has no such task is told of nothing; the one that looks after the system holds a run and lets it go on.
    const auto dev = asks(luban, "dev", {"stop", one.number()});
    expect(ne(dev.status, 0) && ne(dev.status, kAsked) && dev.err.contains("is not there for whoever asks")) << dev.err;
    expect(eq(asks(luban, "admin", {"pause", one.number()}).status, 0) && stays(one.counter));
    expect(eq(asks(luban, "admin", {"resume", one.number()}).status, 0));
    // What cannot be had back is a question; asked again it is the same one, and nobody was kept waiting.
    const Words removes {"agent", "rm", "--yes", "spare"};
    const auto first = asks(luban, "admin", removes), again = asks(luban, "admin", removes);
    expect(eq(first.status, kAsked) && first.err.contains("question 1") && again.err.contains("question 1")) << first.err;
    expect(eq(questions(luban).size(), 1uz) && fs::exists(luban.home.agents() / "spare"));
    const auto told = Json::parse(asks(luban, "admin", {"agent", "rm", "--yes", "spare", "--json"}).out, nullptr, false);
    expect(eq(told.value("code", std::string{}), "needs-answer") && eq(told.value("question", 0), 1) && eq(told["next"][0]["request"], Json({"luban", "may", "1", "--wait"}))) << told.dump();
    // It is there after the manager went, and so is its answer.
    luban.end("runs");
    expect(luban({"may"}).out.contains("question 1 of agent admin"));
    expect(eq(luban({"allow", "1"}).status, 0));
    luban.end("runs");
    const auto let = asks(luban, "admin", removes);
    expect(eq(let.status, 0) && !fs::exists(luban.home.agents() / "spare")) << let.err;
    // It was let for that one, once.
    const Words another {"agent", "rm", "--yes", "dev"};
    expect(eq(asks(luban, "admin", another).status, kAsked));
    expect(eq(luban({"deny", "2"}).status, 0));
    const auto denied = asks(luban, "admin", another);
    expect(eq(denied.status, 1) && denied.err.contains("was denied") && questions(luban).empty() && fs::exists(luban.home.agents() / "dev")) << denied.err;
    // A no is taken back like a yes.
    expect(eq(luban({"allow", "2", "--for", "1h"}).status, 0) && luban({"may"}).out.contains("let for another"));
    expect(eq(asks(luban, "admin", another).status, 0) && !fs::exists(luban.home.agents() / "dev"));
}};

UTest Authority__NobodyAnswersForThemselves{"Authority.NobodyAnswersForThemselves", tag{"authority"}, clause{"RUN-QUESTIONS"}, clause{"RUN-ANSWERS"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0) && eq(luban({"agent", "new", "spare"}).status, 0));
    expect(eq(asks(luban, "admin", {"agent", "rm", "--yes", "spare"}).status, kAsked));
    const auto said = asks(luban, "admin", {"allow", "1"});
    expect(eq(said.status, 1) && said.err.contains("is not agent:admin's to answer")) << said.err;
    // Nor does what they start, or an agent that was not let answer.
    const auto through = asks(luban, "admin", {"run", "--", luban_command().back(), "allow", "1"});
    expect(ne(through.status, 0) && eq(questions(luban)[0]["state"], "waits")) << through.err;
    expect(ne(asks(luban, "dev", {"may", "1"}).status, 0) && ne(asks(luban, "dev", {"allow", "1"}).status, 0));
    // Whoever waits for the answer has it when it is given.
    std::jthread later {[&] {
        std::this_thread::sleep_for(500ms);
        static_cast<void>(luban({"allow", "1"}));
    }};
    expect(eq(asks(luban, "admin", {"may", "1", "--wait"}).status, 0));
    // One that waits is taken back by whoever asked it, and by no other agent; what was answered is not.
    expect(ne(asks(luban, "admin", {"deny", "1"}).status, 0));
    expect(eq(asks(luban, "admin", {"agent", "rm", "--yes", "dev"}).status, kAsked) && ne(asks(luban, "dev", {"deny", "2"}).status, 0));
    const auto back = asks(luban, "admin", {"deny", "2"});
    expect(eq(back.status, 0) && back.out.contains("taken back") && std::ranges::none_of(questions(luban), [](const Json& q) { return q["state"] == "waits"; })) << back.out << back.err;
}};

UTest Authority__TheAdminAnswersForOthers{"Authority.TheAdminAnswersForOthers", tag{"authority"}, clause{"RUN-ANSWERS"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    // Where a cap is written, a run of dev's own that reaches outside waits for a word.
    write(luban.home.root / "may.toml", "cap = \"external\"\n");
    Words starts {"run", "--"}, beside {"run", "--beside", "--"};
    starts.append_range(agent("exit", {"0"}));
    beside.append_range(agent("exit", {"0"}));
    expect(eq(asks(luban, "dev", starts).status, kAsked) && eq(asks(luban, "dev", beside).status, kAsked));
    const auto told = Json::parse(asks(luban, "admin", {"may", "--json"}).out, nullptr, false);
    expect(fatal(told.is_object() && told["questions"].size() == 2));
    expect(told["questions"][0].value("answerable", false) && !told["questions"][1].value("answerable", false)) << told.dump();
    // The admin answers the one, for that once, and not the other, which it would have to ask for itself.
    const auto always = asks(luban, "admin", {"allow", "1", "--always"});
    expect(eq(always.status, 1) && always.err.contains("let once")) << always.err;
    const auto not_its = asks(luban, "admin", {"allow", "2"});
    expect(eq(not_its.status, 1) && not_its.err.contains("is not agent:admin's to answer")) << not_its.err;
    const auto answered = asks(luban, "admin", {"allow", "1"});
    expect(eq(answered.status, 0)) << answered.err;
    const auto started = asks(luban, "dev", starts);
    expect(eq(started.status, 0)) << started.err;
    // Who answered is written down.
    expect(std::ranges::any_of(lines(read(luban.home.journal())), [](const auto& l) { return l.contains("\"what\":\"let\"") && l.contains("\"actor\":\"agent:admin;via=person"); }));
    // What the owner said stays: the admin does not take it back.
    expect(eq(asks(luban, "dev", starts).status, kAsked) && eq(luban({"deny", "3"}).status, 0));
    const auto over = asks(luban, "admin", {"allow", "3"});
    expect(eq(over.status, 1) && over.err.contains("the owner's to change")) << over.err;
    // Another agent answers where an approval was passed to its run.
    expect(eq(luban({"agent", "new", "helper"}).status, 0) && eq(asks(luban, "helper", {"allow", "2"}).status, 1));
    const auto passed_on = asks(luban, "helper", {"allow", "2"}, {"--may", "external|answers=*"});
    expect(eq(passed_on.status, 0)) << passed_on.err;
}};

// Nearly all its owner may, without a word: but what would be lost, and what runs beside its environment.
UTest Authority__TheAdminTakesChangesAndAsksWhereTheyWouldBeLost{"Authority.TheAdminTakesChangesAndAsksWhereTheyWouldBeLost", tag{"authority"}, clause{"RUN-ADMIN-MAY"}, clause{"RUN-BESIDE"}, [] {
    const Luban luban;
    const auto  app = luban.here / "app";
    fs::create_directories(app);
    git(app, {"init", "-q"});
    write(app / "file", "original\n");
    git(app, {"add", "."});
    git(app, {"commit", "-q", "-m", "first"});
    // A run of the person's that changed the project on a branch.
    const auto changes = [&](std::string file) {
        Words words {"run", "--branch", "--"};
        words.append_range(agent("does", {"write", std::move(file), "of the run\n"}));
        auto how = luban.how(words);
        how.cwd = app;
        const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value() && eq(done->status.shell_code(), 0))) << (done ? done->err : "");
        return luban.runs(true).rbegin()->first;
    };
    const auto  first = changes("first"), second = changes("second");
    const Words direct {"--in", "direct"};
    const auto  takes = asks(luban, "admin", {"take", "--yes", std::to_string(first)}, direct);
    expect(eq(takes.status, 0) && eq(read(app / "first"), "of the run\n") && questions(luban).empty()) << takes.out << takes.err;
    const Words drops {"drop", "--yes", std::to_string(second)};
    const auto  dropped = asks(luban, "admin", drops, direct);
    expect(eq(dropped.status, kAsked) && luban.of(second).outcome == run::Outcome::undecided) << dropped.err;
    // A program beside its environment has all a person may: that is asked for as well.
    const auto marks = luban.here / "marks";
    Words      beside {"run", "--beside", "--"};
    beside.append_range(agent("mark", {marks.string()}));
    const auto asked = asks(luban, "admin", beside);
    expect(eq(asked.status, kAsked) && asked.err.contains("beside") && size_of(marks) == 0u) << asked.err;
    expect(eq(luban({"allow", "1"}).status, 0) && eq(asks(luban, "admin", drops, direct).status, 0) && luban.of(second).outcome == run::Outcome::dropped);
    expect(eq(luban({"allow", "2"}).status, 0) && eq(asks(luban, "admin", beside).status, 0) && eventually([&] { return size_of(marks) == 1; }));
}};

UTest Authority__APersonSaysWhatTheAdminMay{"Authority.APersonSaysWhatTheAdminMay", tag{"authority"}, clause{"RUN-ADMIN-MAY"}, [] {
    const Luban luban;
    Works one{luban};
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    write(luban.home.root / "may.toml", "cap = \"external\"\n[admin]\nmay = \"read\"\n");
    // It only looks: the rest is asked, and it answers nobody.
    expect(eq(asks(luban, "admin", {"show", one.number()}).status, 0));
    expect(eq(asks(luban, "admin", {"pause", one.number()}).status, kAsked) && counts(one.counter));
    Words starts {"run", "--"};
    starts.append_range(agent("exit", {"0"}));
    expect(eq(asks(luban, "dev", starts).status, kAsked));
    const auto answers = asks(luban, "admin", {"allow", "2"});
    expect(eq(answers.status, 1) && answers.err.contains("is not agent:admin's to answer")) << answers.err;
    // What is never let is not asked.
    write(luban.home.root / "may.toml", "[admin]\nnever = [\"run.pause\"]\n");
    const auto never = asks(luban, "admin", {"pause", one.number()});
    expect(eq(never.status, 1) && never.err.contains("never let to the admin") && counts(one.counter)) << never.err;
    expect(eq(questions(luban).size(), 2uz)) << "and no question of it";
    const auto me = asks(luban, "admin", {"me"});
    expect(me.out.contains("asked first: run.beside agent.remove run.drop") && me.out.contains("never: run.pause")) << me.out;
    // A word that cannot be meant is said, with where it stands.
    write(luban.home.root / "may.toml", "[admin]\nasks = [\"run.fly\"]\n");
    const auto wrong = luban({"pause", one.number()});
    expect(ne(wrong.status, 0) && wrong.err.contains("run.fly") && wrong.err.contains("admin.asks")) << wrong.err;
    const auto agents = luban({"agent"});
    expect(ne(agents.status, 0) && agents.err.contains("admin.asks") && !agents.err.contains("not there")) << agents.err;
}};

UTest Authority__WhoeverSeesARunMayStopIt{"Authority.WhoeverSeesARunMayStopIt", tag{"authority"}, clause{"RUN-MAY-STOP"}, [] {
    const Luban luban;
    Works one{luban}, other{luban, "other"};
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    // One that does not see it is told it is not there.
    const auto dev = asks(luban, "dev", {"stop", "--now", one.number()});
    expect(ne(dev.status, 0) && ne(dev.status, kAsked) && dev.err.contains("is not there for whoever asks") && counts(one.counter)) << dev.err;
    // One that sees it stops it without a word, whatever is written of what else it may.
    write(luban.home.root / "may.toml", "cap = \"read\"\n[admin]\nmay = \"read\"\nnever = [\"run.stop\"]\n");
    const auto stops = asks(luban, "admin", {"stop", "--now", one.number()});
    expect(eq(stops.status, 0) && ended(luban, one.id) && comes_to_stay(one.counter) && questions(luban).empty()) << stops.err;
    expect(counts(other.counter));
}};

UTest Authority__OneBesideIsAskedOfTheOwner{"Authority.OneBesideIsAskedOfTheOwner", tag{"authority"}, clause{"RUN-BESIDE"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    const auto marks  = luban.here / "marks";
    const auto beside = [&](std::string child, std::string word) {
        Words words {"run", "--beside", "--"};
        words.append_range(agent(child, {std::move(word)}));
        return words;
    };
    // What would run is said in a run as anywhere: nothing is started, and nobody is asked.
    for (Words words : {Words{"run", "--explain", "--"}, Words{"run", "--beside", "--explain", "--"}}) {
        words.append_range(agent("mark", {marks.string()}));
        const auto told = asks(luban, "dev", words);
        expect(eq(told.status, 0) && told.out.contains("network")) << told.out << told.err;
    }
    expect(questions(luban).empty() && !fs::exists(marks));
    const auto first = asks(luban, "dev", beside("mark", marks.string()));
    expect(eq(first.status, kAsked) && first.err.contains("beside")) << first.err;
    expect(eq(asks(luban, "dev", beside("exit", "0")).status, kAsked) && eq(questions(luban).size(), 2uz)) << "another program is another question";
    expect(eq(luban({"allow", "1"}).status, 0));
    expect(eq(asks(luban, "dev", beside("exit", "0")).status, kAsked)) << "what was let is that program and no other";
    expect(eq(asks(luban, "dev", beside("mark", marks.string())).status, 0) && eventually([&] { return size_of(marks) == 1; }));
    const auto all = luban.runs(true);
    const auto it  = std::ranges::find_if(all, [](const auto& r) { return r.second.beside.has_value(); });
    expect(fatal(it != all.end()));
    expect(!it->second.parent && it->second.actor.contains("agent:dev")) << it->second.actor;
}};

// Only as far as the one that started it may, and what is passed on is said.
UTest Authority__NobodyStartsOneThatMayMore{"Authority.NobodyStartsOneThatMayMore", tag{"authority"}, clause{"RUN-MAY"}, clause{"RUN-NEVER-MORE"}, [] {
    const Luban luban;
    Works one{luban};
    expect(eq(luban({"agent", "new", "spare"}).status, 0));
    const auto of_admins = [&](Words options, Words words) {
        Words all {"run"};
        all.append_range(options);
        all.push_back("--");
        all.append_range(agent("ask", std::move(words)));
        return asks(luban, "admin", all);
    };
    const auto helper = of_admins({"--agent"}, {"pause", one.number()});
    expect(ne(helper.status, 0) && helper.err.contains("is not there for whoever asks")) << "what the admin may do to others is not passed on by itself" << helper.err;
    expect(eq(of_admins({"--agent", "--may", "reversible@run.*#runs"}, {"pause", one.number()}).status, 0) && stays(one.counter));
    expect(eq(luban({"resume", one.number()}).status, 0));
    // What the admin asks for first is asked for those it starts, though the grant says it.
    expect(eq(of_admins({"--agent", "--may", "external@agent.*#agents"}, {"agent", "rm", "--yes", "spare"}).status, kAsked) && fs::exists(luban.home.agents() / "spare"));
    Words beside {"run", "--beside", "--"};
    beside.append_range(agent("exit", {"0"}));
    expect(eq(of_admins({"--agent", "--may", "external@run.*#runs"}, beside).status, kAsked));
    // What the admin has is taken from all it was passed on to.
    write(luban.home.root / "may.toml", "[admin]\nmay = \"read\"\n");
    expect(eq(of_admins({"--agent", "--may", "reversible@run.*#runs"}, {"pause", one.number()}).status, kAsked) && counts(one.counter));
}};

UTest Authority__AnAgentMayBeTheOwner{"Authority.AnAgentMayBeTheOwner", tag{"authority"}, clause{"RUN-OWNER"}, [] {
    const Luban luban;
    Works one{luban}, other{luban, "other"};
    write(luban.home.root / "may.toml", "owner = \"agent:admin\"\ncap = \"irreversible\"\n");
    // The person looks on: they see everything, and ask for what is not theirs.
    expect(luban({"me"}).out.contains("you are") && !luban({"me"}).out.contains("whose system this is"));
    const auto stops = asks(luban, "admin", {"stop", "--now", one.number()});
    expect(eq(stops.status, 0) && ended(luban, one.id)) << "beneath the cap it does what it holds right" << stops.err;
    const auto id = luban.runs(true).rbegin()->first;
    expect(eq(luban.of(id).actor, "agent:admin")) << "it acts for nobody";
    const auto run = luban({"run", "--as", "admin", "--", "true"});
    expect(luban({"show", std::to_string(id)}).status == 0) << run.err;
    const auto stop = luban({"stop", std::to_string(id)});
    expect(ne(stop.status, 0) || luban.of(id).state == State::ended);
    // And everybody may stop everything.
    expect(eq(luban({"stop", "--all", "--now"}).status, 0) && ended(luban, other.id) && comes_to_stay(other.counter));
}};

// What luban starts for an agent that is always there has what a person has: who may not start that may not say it either.
UTest Authority__AnAgentIsNoWayAroundItsEnvironment{"Authority.AnAgentIsNoWayAroundItsEnvironment", tag{"authority"}, clause{"RUN-BESIDE"}, [] {
    const Luban luban;
    const auto  marks = luban.here / "marks";
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    Words set {"agent", "set", "dev", "--in", "direct", "--when", "always", "--"};
    set.append_range(agent("mark", {marks.string()}));
    Words anew = set;
    anew[1] = "new", anew[2] = "other";
    for (const auto& words : {set, anew}) {
        const auto asked = asks(luban, "admin", words);
        expect(eq(asked.status, kAsked) && asked.err.contains("question")) << asked.out << asked.err;
    }
    expect(eq(asks(luban, "admin", {"agent", "set", "dev", "--purpose", "to write the tests"}).status, 0)) << "what it is for is the admin's to say";
    std::this_thread::sleep_for(1500ms);
    expect(!fs::exists(marks));
}};

UTest Authority__AnybodyStopsEverything{"Authority.AnybodyStopsEverything", tag{"authority"}, clause{"RUN-OWNER"}, clause{"RUN-STOP"}, [] {
    const Luban luban;
    Works one{luban}, other{luban, "other"};
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    static_cast<void>(asks(luban, "dev", {"stop", "--all", "--now"}));    // it ends with them
    expect(ended(luban, one.id) && ended(luban, other.id) && comes_to_stay(one.counter) && comes_to_stay(other.counter));
    expect(read(luban.home.journal()).contains("everything is stopped"));
}};

UTest Authority__WhoeverAsksIsToldWhoTheyAre{"Authority.WhoeverAsksIsToldWhoTheyAre", tag{"authority"}, clause{"RUN-ME"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev", "--purpose", "to write the tests"}).status, 0));
    const auto dev = asks(luban, "dev", {"me"});
    for (const auto* said : {"agent dev, for person", "to write the tests", "luban events --wait"}) expect(dev.out.contains(said)) << dev.out << dev.err;
    const auto json = Json::parse(asks(luban, "dev", {"me", "--json"}).out, nullptr, false);
    expect(fatal(json.is_object()));
    expect(json["who"].get<std::string>().starts_with("agent:dev;via=person:") && !json.contains("system") && eq(json.value("owner", true), false)) << json.dump();
    const auto admin = asks(luban, "admin", {"me"});
    expect(admin.out.contains("agent:admin=external") && admin.out.contains("asked first: run.beside agent.remove run.drop")) << admin.out << admin.err;
    const auto person = luban({"me"});
    expect(person.out.contains("whose system this is") && person.out.contains("looked after") && person.out.contains("luban admin")) << person.out;
    // Every command a program is told of is one.
    const auto help = Json::parse(luban({"help", "--json"}).out, nullptr, false);
    expect(fatal(help.is_object() && help["verbs"].size() > 30uz));
    for (const auto& step : json["next"]) expect(eq(step["request"][0], "luban"));
}};
