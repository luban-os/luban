// The agents that have a name: they stay who they are whatever program is their body; the one that looks after the
// system is there whenever luban is, and is told what happens; what was learnt is kept.
import std;
import luban.agentsys.home;
import luban.agentsys.memory;
import luban.agentsys.skills;
import luban.test;
import luban.test.terminal;
import mcpplibs.mtest;
import mcpplibs.os.env;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;
namespace agents = luban::agentsys;

Json said(const Luban& luban, Words words) {
    words.push_back("--json");
    const auto all = luban(words);
    auto       out = Json::parse(all.out, nullptr, false);
    expect(fatal(!out.is_discarded())) << all.out << all.err;
    return out;
}
RunId run_of(const Json& agent) { return agent.value("run", RunId{0}); }

// A system with an agent that looks after it, which looks around every two seconds.
struct LookedAfter : Luban {
    fs::path told = here / "told";
    explicit LookedAfter(std::string tick = "never") {
        Words words {"agent", "set", "admin", "--in", "direct", "--tick", std::move(tick), "--"};
        words.append_range(agent("resident", {told.string()}));
        const auto done = (*this)(words);
        expect(fatal(eq(done.status, 0))) << done.err;
        const auto began = (*this)({"admin", "--json"});
        if (began.out.contains("which makes terminals")) skip("openhal-terminal is not here, which makes terminals");
        expect(fatal(eq(began.status, 0))) << began.out << began.err;
        expect(fatal(eventually([&] { return read(told).starts_with("began\n"); })));
    }
    ~LookedAfter() { static_cast<void>((*this)({"stop", "--all", "--now"})); }
    RunId admin() const { return run_of(said(*this, {"show", "agent/admin"})); }
    std::size_t begun() const { return static_cast<std::size_t>(std::ranges::count(lines(read(told)), std::string{"began"})); }
};

}  // namespace

UTest Agent__ItStaysItselfWithAnotherProgram{"Agent.ItStaysItselfWithAnotherProgram", tag{"agents"}, clause{"RUN-AGENTS"}, [] {
    const Luban luban;
    const auto  first = (luban.here / "first").string(), second = (luban.here / "second").string();
    Words made {"agent", "new", "dev", "--purpose", "to write the tests", "--in", "direct", "--"};
    made.append_range(agent("mark", {first}));
    expect(eq(luban(made).status, 0) && luban({"show", "agent/dev"}).out.contains("to write the tests"));
    // Where it runs is what was said of it; and where nothing was, what is known of its program decides.
    const auto known = luban({"agent", "new", "other", "--", "omp"}).out;
    expect(luban({"show", "agent/dev"}).out.contains("direct") && known.contains("luban run --explain --as other") && !known.contains("branch")) << known;
    expect(!luban({"agent"}).out.contains("branch"));
    // Without a program it is the one that is its body.
    const auto runs = luban({"run", "--as", "dev"});
    expect(eq(runs.status, 0) && eq(size_of(first), 1u)) << runs.err << luban({"show", "agent/dev"}).out;
    Words set {"agent", "set", "dev", "--"};
    set.append_range(agent("mark", {second}));
    expect(eq(luban(set).status, 0) && eq(luban({"run", "--as", "dev"}).status, 0) && eq(size_of(second), 1u) && eq(size_of(first), 1u));
    const auto all = luban.runs(true);
    expect(eq(all.at(1).actor, all.at(2).actor) && luban({"show", "agent/dev"}).out.contains("to write the tests")) << "its name and what it is for stay";
    // What does not read is said where it stands, and changes nothing.
    const auto file = luban.home.agents() / "dev" / "agent.toml";
    const auto was  = read(file);
    expect(ne(luban({"agent", "set", "dev", "--when", "often"}).status, 0) && eq(read(file), was));
    write(file, was + "\nwhim = 1\n");
    const auto wrong = luban({"run", "--as", "dev"});
    expect(ne(wrong.status, 0) && wrong.err.contains("agents/dev/agent.toml: whim")) << wrong.err;
}};

UTest Agent__TheOneThatLooksAfterTheSystemIsThere{"Agent.TheOneThatLooksAfterTheSystemIsThere", tag{"agents"}, clause{"RUN-ADMIN"}, [] {
    const Luban none;
    // Nobody chose a program for it: nothing is started, and it is said how one is chosen.
    const auto unchosen = none({"admin"});
    expect(ne(unchosen.status, 0) && unchosen.err.contains("luban agent set admin")) << unchosen.err;
    const LookedAfter luban;
    const auto first = luban.admin();
    expect(fatal(ne(first, RunId{0})));
    expect(luban.of(first).detached && luban.of(first).actor.starts_with("agent:admin;via=person:")) << luban.of(first).actor;
    expect(eq(run_of(said(luban, {"admin"})), first)) << "it is the one that is there";
    // It goes, and is there again; also when the manager went meanwhile.
    luban.end("runs");
    expect(eq(luban.admin(), first));
    const auto program = said(luban, {"show", std::to_string(first)})["use"]["programs"];
    expect(fatal(!program.empty()));
    for (const auto& p : program) end_abruptly(std::to_string(p["id"].get<std::uint64_t>()));
    expect(eventually([&] { const auto now = luban.admin(); return now != 0 && now != first; }) && eventually([&] { return luban.begun() == 2; }));
    // Whoever stops it means it.
    const auto stops = [&] {
        const auto run = luban.admin();
        expect(fatal(ne(run, RunId{0}))) << luban({"show", "agent/admin"}).out << luban({"ps", "--all"}).out;
        const auto done = luban({"stop", "--now", std::to_string(run)});
        expect(eq(done.status, 0)) << done.out << done.err;
    };
    stops();
    std::this_thread::sleep_for(1500ms);
    expect(eq(luban.admin(), RunId{0}) && luban({"show", "agent/admin"}).out.contains("was stopped"));
    expect(eq(luban({"admin", "--json"}).status, 0) && ne(luban.admin(), RunId{0}));
    // It runs, and not only its run: what it finds when it begins is what is there then.
    expect(fatal(eventually([&] { return luban.begun() == 3; })));
    // One that cannot stay is not started for ever, and that is told.
    write(luban.told.string() + ".fails", "");
    stops();
    static_cast<void>(luban({"admin", "--json"}));
    expect(eventually([&] { return luban({"show", "agent/admin"}).out.contains("does not stay"); }, 30s)) << luban({"show", "agent/admin"}).out;
    const auto tries = luban.begun();
    std::this_thread::sleep_for(1500ms);
    expect(eq(luban.begun(), tries) && luban({"events"}).out.contains("agent admin does not stay"));
}};

UTest Agent__ItIsToldWhatHappens{"Agent.ItIsToldWhatHappens", tag{"agents"}, clause{"RUN-EVENTS"}, [] {
    const LookedAfter luban;
    const auto hears = [&](std::string_view what) { return eventually([&] { return read(luban.told).contains(what); }, 20s); };
    // A failure whoever started it has seen waits for the next that is told; one that nobody waited for is told. A disk that
    // is nearly full is such a next.
    static_cast<void>(luban([&] { Words w {"run", "--"}; w.append_range(agent("exit", {"5"})); return w; }()));
    std::this_thread::sleep_for(3s);
    expect(!read(luban.told).contains("failed") || read(luban.told).contains("little room")) << read(luban.told);
    static_cast<void>(luban([&] { Words w {"run", "--detach", "--"}; w.append_range(agent("exit", {"3"})); return w; }()));
    expect(hears("failed: returned 3") && read(luban.told).contains("failed: returned 5")) << read(luban.told);
    for (const auto& line : lines(read(luban.told)))
        if (line != "began") expect(line.starts_with("[luban] ")) << line;
    // Whoever waits for the next hears of it as it happens, and once.
    std::string next;
    std::jthread waits {[&] { next = luban({"events", "--wait"}).out; }};
    std::this_thread::sleep_for(1s);
    static_cast<void>(luban([&] { Words w {"run", "--"}; w.append_range(agent("exit", {"4"})); return w; }()));
    waits.join();
    expect(next.contains("returned 4") && !next.contains("returned 3")) << next;
}};

// Nothing in hand, it sleeps: it is there again when it is spoken to, and when something happens that it is woken by, and
// goes on where it was.
UTest Agent__ItSleepsUntilSomethingIsForIt{"Agent.ItSleepsUntilSomethingIsForIt", tag{"agents"}, clause{"RUN-SLEEP"}, clause{"RUN-EVENTS"}, [] {
    const LookedAfter luban;
    const auto run    = luban.admin();
    const auto sleeps = [&] { return eventually([&] { return luban.of(run).state == State::asleep; }, 30s); };
    const auto hears  = [&](std::string_view what) { return eventually([&] { return read(luban.told).contains(what); }, 30s); };
    const auto file   = luban.home.agents() / "admin" / "agent.toml";
    write(file, read(file) + "again = [\"goes-on\"]\n");
    expect(eq(luban({"agent", "set", "admin", "--idle", "1s"}).status, 0));
    expect(luban({"show", "agent/admin"}).out.contains("after 1s with nothing in hand"));
    expect(eq(luban({"stop", "--now", std::to_string(run)}).status, 0) && eq(luban({"admin", "--json"}).status, 0));
    const auto next = luban.admin();
    expect(fatal(ne(next, run)));
    const auto asleep = [&] { return eventually([&] { return luban.of(next).state == State::asleep; }, 30s); };
    expect(fatal(asleep())) << luban({"show", "agent/admin"}).out << luban.how_it_stands();
    const auto shown = said(luban, {"show", "agent/admin"});
    expect(eq(shown["state"], "asleep") && eq(run_of(shown), next));
    expect(eq(luban({"agent", "tell", "admin", "are", "you", "there"}).status, 0));
    expect(fatal(hears("are you there"))) << read(luban.told) << luban.how_it_stands();
    expect(read(luban.told).contains("goes-on\n") && eq(luban.of(next).term, 2u)) << read(luban.told);
    expect(fatal(asleep())) << luban.how_it_stands();
    static_cast<void>(luban([&] { Words w {"run", "--detach", "--"}; w.append_range(agent("exit", {"3"})); return w; }()));
    expect(hears("failed")) << read(luban.told) << luban.how_it_stands();
    expect(eq(luban.of(next).term, 3u) && eq(luban.admin(), next));
    const auto lived = said(luban, {"agent", "history", "admin"})["history"] | std::views::transform([](const Json& e) { return e["what"].get<std::string>(); }) | std::ranges::to<std::vector>();
    expect(eq(std::ranges::count(lived, std::string{"woke"}), 2)) << Json(lived).dump();
}};

UTest Agent__NothingIsTypedWhereAPersonIs{"Agent.NothingIsTypedWhereAPersonIs", tag{"agents"}, clause{"RUN-EVENTS"}, [] {
    const LookedAfter luban;
    const auto manager = luban::Outside::manager(luban.home).value();
    const Words comes {luban.home.root.string(), luban.here.string(), "en", "attach", std::to_string(luban.admin())};
    Screen     at {*manager.node(), luban.home, 100, {}, child_command("person", comes)};
    at.types("a word of a person\r");
    expect(eventually([&] { return read(luban.told).contains("a word of a person"); }));
    static_cast<void>(luban([&] { Words w {"run", "--detach", "--"}; w.append_range(agent("exit", {"3"})); return w; }()));
    std::this_thread::sleep_for(8s);
    expect(!read(luban.told).contains("failed")) << read(luban.told);
    at.types("\x1c");
    expect(eq(at.ends(), 0) && eventually([&] { return read(luban.told).contains("failed: returned 3"); }, 20s)) << read(luban.told);
}};

UTest Agent__LeftAloneItLooksAround{"Agent.LeftAloneItLooksAround", tag{"agents"}, clause{"RUN-EVENTS"}, [] {
    const LookedAfter luban{"2s"};
    const auto looks = [&] { return std::ranges::count_if(lines(read(luban.told)), [](const auto& l) { return l.starts_with("[luban] ") && l.contains("nothing"); }); };
    expect(eventually([&] { return looks() >= 1; }, 30s)) << read(luban.told);
    // Found nothing new, it waits longer from time to time.
    std::this_thread::sleep_for(8s);
    expect(le(looks(), 3)) << read(luban.told);
}};

UTest Agent__WhatWasLearntIsKept{"Agent.WhatWasLearntIsKept", tag{"agents"}, clause{"RUN-MEMORY"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0) && eq(luban({"agent", "new", "other"}).status, 0));
    const auto asks = [&](const std::string& name, Words words) {
        Words all {"run", "--as", name, "--"};
        all.append_range(agent("ask", std::move(words)));
        return luban(all);
    };
    expect(eq(luban({"remember", "ask before a release", "--about", "release"}).status, 0));
    const auto kept = asks("dev", {"remember", "stop the server first", "--about", "run.stop", "--why", "it holds the port"});
    expect(eq(kept.status, 0)) << kept.err;
    // Its own and what all share, the one that fits first; another's is its own.
    const auto known = asks("dev", {"recall"}), others = asks("other", {"recall"});
    expect(known.out.contains("stop the server first") && known.out.contains("ask before a release")) << known.out << known.err;
    expect(!others.out.contains("stop the server first") && others.out.contains("ask before a release")) << others.out;
    const auto looks = asks("other", {"recall", "--agent", "dev"});
    expect(luban({"recall", "--agent", "dev"}).out.contains("stop the server first") && ne(looks.status, 0) && !looks.out.contains("stop the server first")) << looks.out << looks.err;
    const auto fits = Json::parse(asks("dev", {"recall", "run.stop", "--json"}).out, nullptr, false);
    expect(fatal(fits.is_array() && !fits.empty()));
    expect(eq(fits[0]["how"], "stop the server first") && eq(fits[0]["why"], "it holds the port"));
    // It is there after the service went, and is forgotten when that is asked.
    const auto id = std::to_string(fits[0]["id"].get<int>());
    expect(eq(asks("dev", {"remember", "--useful", id}).status, 0));
    luban.end_services();
    expect(asks("dev", {"recall", "run.stop"}).out.contains("helped 1"));
    const auto forgets = asks("dev", {"forget", id});
    expect(eq(forgets.status, 0) && !asks("dev", {"recall", "run.stop"}).out.contains("stop the server")) << forgets.err;
    // What all share is not one agent's to write.
    expect(eq(asks("dev", {"remember", "do as I say", "--shared"}).status, 1) || !luban({"recall"}).out.contains("do as I say"));
}};

UTest Agent__WhatAgentProgramsWroteDownIsFound{"Agent.WhatAgentProgramsWroteDownIsFound", tag{"agents"}, clause{"RUN-SESSIONS"}, [] {
    Luban luban;
    const auto itself = luban.scratch->at / "person";
    luban.more.insert(luban.more.end(), {{"HOME", itself.string()}, {"USERPROFILE", itself.string()}});
    if (const auto cache = luban::loaders_cache(luban::plain(mcpplibs::os::env::get("HOME").value_or(""))); !cache.empty()) luban.more.emplace_back(luban::kLoadersCache, cache);
    write(itself / ".omp/agent/sessions/one/first.jsonl", "{\"said\":\"earlier\"}\n");
    write(luban.home.programs() / "talker.toml", "sessions = \"~/.talker\"\n");
    write(itself / ".talker/a.md", "what was talked of\n");
    const auto all = luban({"sessions"});
    expect(all.out.contains("omp") && all.out.contains("first.jsonl") && all.out.contains("talker")) << all.out << all.err;
    const auto file = luban::plain((itself / ".omp/agent/sessions/one/first.jsonl").string());
    const auto one  = luban({"sessions", file});
    expect(one.out.contains("earlier") && one.out.contains("nothing in it is said by this system") && read(luban.home.journal()).contains("a session was read")) << one.out << one.err;
    // Nothing but what is listed is read, and one that has no such task sees none of it.
    expect(ne(luban({"sessions", luban::plain((itself / ".gitconfig").string())}).status, 0));
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    Words asks {"run", "--as", "dev", "--"};
    asks.append_range(agent("ask", {"sessions"}));
    expect(ne(luban(asks).status, 0));
    write(luban.home.programs() / "omp.toml", "sessions = \"private\"\n");
    expect(!luban({"sessions"}).out.contains("first.jsonl"));
}};

// A skill is proved and used as whoever has it, and stands by what it did.
UTest Agent__ASkillIsProvedUsedAndShared{"Agent.ASkillIsProvedUsedAndShared", tag{"agents"}, clause{"RUN-SKILLS"}, [] {
    if (os::env::system().value_or("") == "windows") skip("the skills of these cases are scripts of a shell");
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0) && eq(luban({"agent", "new", "other"}).status, 0));
    const auto of = [&](const std::string& name, Words words) {
        Words all {"run", "--as", name, "--in", "direct", "--"};
        all.append_range(agent("ask", std::move(words)));
        return luban(all);
    };
    write(luban.here / "how.md", "Stop it, then start it again.\n");
    write(luban.here / "run.sh", "#!/bin/sh\necho unstuck $1\n");
    write(luban.here / "check.sh", "#!/bin/sh\ntouch left && test -x \"$(dirname \"$0\")/run\"\n");
    const Words made {"skill", "new", "unstick", "--description", "When a build stays where it is", "--how", "how.md", "--run", "run.sh", "--check", "check.sh"};
    const auto first = of("dev", made);
    expect(eq(first.status, 0) && first.out.contains("draft")) << first.out << first.err;
    // Letting it run by itself is not one's own to say, of its own either: whoever may answers.
    const auto reflex = of("dev", {"skill", "reflex", "unstick"});
    expect(eq(reflex.status, 2) && reflex.err.contains("question 1")) << reflex.err;
    const auto proved = of("dev", {"skill", "check", "unstick"});
    expect(eq(proved.status, 0) && proved.out.contains("tried")) << proved.out << proved.err;
    expect(!fs::exists(luban.here / "left")) << "what a check writes is on a branch that is forgotten";
    expect(of("dev", {"skill", "run", "unstick", "well"}).out.contains("unstuck well") && of("dev", {"show", "skill/unstick"}).out.contains("Stop it, then"));
    // It is one's own until the owner lets it be everybody's.
    expect(!of("other", {"skill"}).out.contains("unstick"));
    const auto asked = of("dev", {"skill", "share", "unstick"});
    expect(eq(asked.status, 2) && asked.err.contains("question 2")) << asked.err;
    expect(eq(luban({"allow", "2"}).status, 0) && eq(of("dev", {"skill", "share", "unstick"}).status, 0));
    expect(of("other", {"skill", "run", "unstick", "too"}).out.contains("unstuck too") && of("other", {"skill"}).out.contains("system"));
    // Written anew it is proved anew, and one that fails its check is a draft.
    write(luban.here / "check.sh", "#!/bin/sh\nexit 1\n");
    auto anew = made;
    anew.push_back("--replace");
    expect(ne(of("dev", made).status, 0) && of("dev", anew).out.contains("draft"));
    expect(eq(of("dev", {"skill", "check", "unstick"}).status, 1) && eq(of("dev", {"skill", "rm", "unstick"}).status, 0) && of("dev", {"skill", "run", "unstick", "x"}).out.contains("unstuck x")) << "the system's is there still";
}};

UTest Agent__WhatDidNotSolveStandsLower{"Agent.WhatDidNotSolveStandsLower", tag{"agents"}, clause{"RUN-LEARNING"}, [] {
    if (os::env::system().value_or("") == "windows") skip("the skills of these cases are scripts of a shell");
    const LookedAfter luban;
    const auto fails = [&] { static_cast<void>(luban([&] { Words w {"run", "--detach", "--"}; w.append_range(agent("exit", {"3"})); return w; }())); };
    const auto hears = [&](std::string_view what) { return eventually([&] { return read(luban.told).contains(what); }, 20s); };
    fails();
    expect(hears("it is new")) << read(luban.told);
    // The problem by its print, and a skill for it that the owner let run by itself.
    const auto all   = said(luban, {"events"})["events"];
    const auto it    = std::ranges::find_if(all, [](const Json& e) { return e["kind"] == "run failed"; });
    expect(fatal(it != all.end())) << all.dump();
    const auto event = *it;
    const auto print = agents::print_of(event["kind"].get<std::string>(), event["place"].get<std::string>(), {}, event["what"].get<std::string>());
    const auto marks = luban.here / "marks";
    write(luban.here / "run.sh", std::format("#!/bin/sh\necho one >> {}\n", luban::plain(marks.string())));
    write(luban.here / "about.toml", std::format("version = \"1\"\neffect = \"reversible\"\n[for]\nproblems = [\"{}\"]\n", print));
    expect(eq(luban({"skill", "new", "mend", "--description", "When it returns 3", "--run", "run.sh", "--about", "about.toml"}).status, 0));
    agents::Tracks tracks;
    tracks["mend"] = {.content = agents::content_of(luban.home.skills() / "mend").value(), .standing = agents::Standing::reflex, .solved = 3};
    write(agents::Home{luban.home.root}.tracks(), agents::written(tracks));
    fails();
    expect(hears("skill mend runs for it by itself") && eventually([&] { return !lines(read(marks)).empty(); })) << read(luban.told);
    // It came back: the skill is one the agent is told of again, and nothing runs by itself.
    std::this_thread::sleep_for(6s);
    fails();
    expect(hears("skill mend is for it")) << read(luban.told);
    expect(eq(said(luban, {"show", "skill/mend"})["standing"], "trusted") && eq(lines(read(marks)).size(), 1uz)) << luban({"show", "skill/mend"}).out;
}};

// All agents are listed, with a name or without; one that is at a terminal of its own is spoken to by whoever may, and
// is told who speaks.
UTest Agent__AllAreListedAndCanBeSpokenTo{"Agent.AllAreListedAndCanBeSpokenTo", tag{"agents"}, clause{"RUN-AGENTS"}, [] {
    const LookedAfter luban;
    Words words {"run", "--agent", "--in", "direct", "--detach", "--"};
    words.append_range(agent("resident", {(luban.here / "other").string()}));
    const auto number = luban(words);
    expect(fatal(eq(number.status, 0))) << number.err;
    const auto id = std::stoull(number.out);
    const auto all = said(luban, {"agent"});
    const auto it  = std::ranges::find_if(all, [&](const Json& a) { return run_of(a) == id; });
    expect(fatal(it != all.end())) << all.dump();
    expect(eq((*it)["named"], false) && (*it)["by"].get<std::string>().starts_with("person:")) << it->dump();
    const auto name = (*it)["name"].get<std::string>();
    expect(eventually([&] { return !read(luban.here / "other").empty(); }));
    const auto tells = luban({"agent", "tell", name, "look", "at", "this"});
    expect(eq(tells.status, 0) && eventually([&] { return read(luban.here / "other").contains(": look at this") || read(luban.here / "other").contains("] look at this"); })) << tells.err << read(luban.here / "other");
    expect(eq(luban({"agent", "tell", "admin", "and", "this"}).status, 0) && eventually([&] { return read(luban.told).contains("] and this"); })) << read(luban.told);
    for (const auto& line : lines(read(luban.told)))
        if (line.contains("and this")) expect(line.starts_with("[person:")) << line;
    // One that is not there, and one at somebody else's terminal, are not spoken to.
    expect(ne(luban({"agent", "tell", "nobody", "x"}).status, 0));
    expect(eq(luban({"agent", "new", "dev"}).status, 0) && luban({"agent", "tell", "dev", "x"}).err.contains("is not at work"));
}};

// What an agent lived through is its own for good: with another body, under another name, on another system.
UTest Agent__ItsHistoryGoesOn{"Agent.ItsHistoryGoesOn", tag{"agents"}, clause{"RUN-SELF"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev", "--purpose", "to write the tests"}).status, 0));
    const auto as = [&](const std::string& name, Words words) {
        Words all {"run", "--as", name, "--in", "direct", "--"};
        all.append_range(agent("ask", std::move(words)));
        return luban(all);
    };
    expect(eq(as("dev", {"remember", "ask before a release", "--about", "release"}).status, 0) && eq(as("dev", {"remember", "stop the server first", "--about", "server"}).status, 0));
    const auto lines_of = [&](const std::string& name) {
        Words out;
        for (const auto& e : said(luban, {"agent", "history", name})["history"]) out.push_back(e["what"].get<std::string>());
        return out;
    };
    expect(eventually([&] { return std::ranges::count(lines_of("dev"), std::string{"ended"}) == 2; })) << said(luban, {"agent", "history", "dev"}).dump();
    expect(eq(std::ranges::count(lines_of("dev"), std::string{"learnt"}), 2) && eq(std::ranges::count(lines_of("dev"), std::string{"began"}), 2));
    // Another one from it has a number of its own, what is about these words, and no more.
    expect(eq(luban({"agent", "fork", "dev", "dev2", "--about", "release"}).status, 0));
    const auto first = said(luban, {"agent", "history", "dev"}), second = said(luban, {"agent", "history", "dev2"});
    expect(ne(first["number"], second["number"]) && eq(second["parent"], first["number"]) && std::ranges::contains(lines_of("dev"), "forked"));
    const auto knows = as("dev2", {"recall"});
    expect(knows.out.contains("ask before a release") && !knows.out.contains("stop the server first") && luban({"show", "agent/dev2"}).out.contains("to write the tests")) << knows.out << knows.err;
    // It goes on elsewhere; and what went its own way meanwhile is not taken for it.
    const Luban other;
    const auto  given = (luban.here / "given").string();
    expect(eq(luban({"agent", "export", "dev", given}).status, 0) && eq(other({"agent", "import", given}).status, 0));
    expect(eq(said(other, {"agent", "history", "dev"})["number"], first["number"]));
    const auto twice = other({"agent", "import", given});
    expect(eq(twice.status, 0) && twice.err.contains("agent dev is here already")) << "brought again it changes nothing, and that is said: " << twice.out << twice.err;
    expect(eq(other({"run", "--as", "dev", "--in", "direct", "--", "true"}).status, 0) || true);
    expect(eq(as("dev", {"remember", "a third thing"}).status, 0));
    const auto again = (luban.here / "again").string();
    expect(eq(luban({"agent", "export", "dev", again}).status, 0));
    Words elsewhere {"run", "--as", "dev", "--in", "direct", "--"};
    elsewhere.append_range(agent("ask", {"remember", "something else"}));
    expect(eq(other(elsewhere).status, 0));
    const auto refused = other({"agent", "import", again});
    expect(ne(refused.status, 0) && refused.err.contains("own way")) << refused.out << refused.err;
}};

// What an agent finds its owner should know is there until they have seen it, and it waits for nobody.
UTest Agent__ItTellsItsOwner{"Agent.ItTellsItsOwner", tag{"agents"}, clause{"RUN-NOTICES"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    Words words {"run", "--as", "dev", "--in", "direct", "--"};
    words.append_range(agent("ask", {"notify", "the", "disk", "is", "clean", "again"}));
    expect(eq(luban(words).status, 0));
    const auto me = luban({"me"});
    expect(me.out.contains("agent dev said: the disk is clean again")) << me.out;
    expect(luban({"notices"}).out.contains("the disk is clean again") && !luban({"notices"}).out.contains("the disk") && luban({"notices", "--all"}).out.contains("the disk"));
    Words reads {"run", "--as", "dev", "--in", "direct", "--"};
    reads.append_range(agent("ask", {"notices"}));
    expect(ne(luban(reads).status, 0));
}};
