// Action flows (openas 10): code that asks for one thing after another is done as whoever asked for it, where they are, and goes no further
// than was said before; who has to be asked is asked once, about the whole of it.
import std;
import luban.test;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;
constexpr int kAsked = 2;

// The home of somebody who tries action flows: they are off where nobody says so.
struct Tries : Luban {
    Tries() { expect(fatal(eq((*this)({"setup", "--try", "aflow"}).status, 0))); }
};

// An answer, of which a part that is not there is null.
struct Given {
    Json is;
    Json operator[](std::string_view at) const { return is.value(Json::json_pointer{std::string{at}}, Json{}); }
    std::string dump() const { return is.dump(); }
};
Given read_as(std::string_view out) {
    auto json = Json::parse(out, nullptr, false);
    expect(fatal(json.is_object())) << out;
    return {std::move(json)};
}
Given read_as(const Said& said) { return read_as(said.out.empty() ? said.err : said.out); }
// The words of a program as the code has them.
std::string in_code(const Words& words) { return Json(words).dump(); }

Said flow(const Luban& luban, std::string_view text, Words more = {}) {
    write(luban.here / "flow.ts", std::string{text});
    Words words {"aflow", "flow.ts", "--json"};
    words.append_range(more);
    return luban(words);
}

// The same as an agent of that name says it.
Said flow_of(const Luban& luban, const std::string& name, std::string_view text, Words more = {}) {
    write(luban.here / "flow.ts", std::string{text});
    Words asks {"aflow", "flow.ts", "--json"};
    asks.append_range(more);
    Words words {"run", "--as", name, "--"};
    words.append_range(agent("ask", asks));
    return luban(words);
}

// Asks for a flow as `luban aflow` does, and does other things in the name of its first request: `cheats <the question, a file> <a file
// with what it tries, each a list of words>`. It says with what each ended, or the refusal of the flow.
const child kCheats{"cheats", [](Words a) {
    auto outside = luban::Outside::of_this_run();
    if (!outside || !*outside) return 99;
    const auto begun = (*outside)->ask("flow", Json::parse(read(a.at(0))));
    if (!begun) {
        const auto& where = begun.error().front().where;    // `question 6`
        return std::println("{}", Json{{"question", std::atoi(where.substr(where.rfind(' ') + 1).c_str())}}.dump()), kAsked;
    }
    const auto id   = begun->at("run").get<RunId>();
    const auto next = (*outside)->wait("flow-next", {{"run", id}});
    if (!next || !next->contains("n")) return 98;
    Json       codes  = Json::array();
    const auto tries  = [&](const Words& words) {
        auto command = luban_command();
        spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
        how.args.append_range(Words{std::string{luban::kFlow}, std::format("{}:{}", id, next->at("n").get<int>()), "--json"});
        how.args.append_range(words);
        const auto ended = os::process::run(how, os::process::bounds{.hard = 60s});
        codes.push_back(ended ? ended->status.shell_code() : 97);
    };
    const auto all = Json::parse(read(a.at(1))).get<std::vector<Words>>();
    for (const auto& one : all) tries(one);
    static_cast<void>((*outside)->ask("flow-did", {{"run", id}, {"n", next->at("n")}, {"status", 0}, {"exitCode", 0}, {"said", Json::object()}, {"request", all.front()}}));
    tries(all.back());
    std::println("{}", codes.dump());
    return 0;
}};

}  // namespace

UTest Flows__WhatTheCodeAsksForIsDoneWhereItWasAskedFor{"Flows.WhatTheCodeAsksForIsDoneWhereItWasAskedFor", tag{"flow"}, clause{"FLOW-DOES"}, [] {
    const Tries luban;
    const auto  text = std::format(R"(
interface Did {{ exitCode: number; run?: number }}
const one: Did = await run.start({}, {{ in: "direct" }})
print("ran", one.exitCode)
const shown = await run.show(one.run)
return {{ run: one.run, state: shown.state, given: args.given }}
)", in_code(agent("does", {"write", "made", "by the flow\n"})));
    const auto said = flow(luban, text, {"--may", "external@run.start", "--args", R"({"given": [1, 2]})"});
    const auto end  = read_as(said);
    expect(fatal(eq(said.status, 0))) << said.out << said.err;
    // What it names is a file where the flow was asked for.
    expect(eq(read(luban.here / "made"), "by the flow\n"));
    expect(end["/result/state"] == "ended" && end["/result/given"] == Json({1, 2}) && end["/printed"] == Json({"ran 0"})) << end.dump();
    expect(fatal(end["/did"].size() == 1)) << end.dump();
    const auto did = Given{end["/did/0"]};
    expect(did["/verb"] == "run.start" && did["/effect"] == "external" && did["/exitCode"] == 0 && did["/run"] == end["/result/run"] && did["/request/0"] == "luban" && did["/request/1"] == "run") << did.dump();
    // The run of its engine says which code that was, and has it.
    const auto id     = end["/run"].get<RunId>();
    const auto record = luban.of(id);
    expect(fatal(record.flow.has_value()));
    expect(eq(record.flow->name, end["/flow"].get<std::string>()) && eq(record.flow->may, Words{"external@run.start"}));
    expect(eq(read(luban.home.run(id) / "flow.ts"), text));
    // To a person it is lines: what it printed, what came of it, and what it did.
    const auto person = luban({"aflow", "flow.ts", "--may", "external@run.start", "--args", R"({"given": 0})"});
    expect(eq(person.status, 0) && person.out.starts_with("ran 0\n") && person.out.contains("what it did") && person.out.contains("luban run --in=direct -- ")) << person.out << person.err;
}};

UTest Flows__BeyondItsBoundNothingIsDone{"Flows.BeyondItsBoundNothingIsDone", tag{"flow"}, clause{"FLOW-BOUNDS"}, [] {
    // Where the bounds did not hold, it is a home of the case's own that its systems would be made in.
    Tries luban;
    luban.lives_in(luban.here.parent_path());
    const auto  writes = in_code(agent("does", {"write", "made", "1\n"}));
    const auto  only   = std::format(R"(
const codes: string[] = []
const tries = [() => run.start({0}), () => run.stop(99999), () => node.set({{ called: "x" }}), () => system.enter("box"), () => aflow.run("flow.ts")]
for (const one of tries) await one().catch(e => codes.push(e.code + " " + e.message))
return {{ codes, runs: (await run.list()).length }}
)", writes);
    // One without a bound reads.
    const auto none = read_as(flow(luban, only));
    const auto codes = none["/result/codes"];
    expect(fatal(codes.size() == 5uz)) << none.dump();
    const auto code = [&](std::size_t n) { return codes[n].get<std::string>(); };
    expect(code(0).starts_with("refused run.start is beyond what this action flow says")) << codes.dump();
    expect(code(2).contains("the owner's own") && code(3).contains("at a terminal") && code(4).contains("not asked for in a flow")) << codes.dump();
    expect(!fs::exists(luban.here / "made") && none["/result/runs"] == 1) << "the engine alone runs: " << none.dump();
    // What a person does with their systems nobody else judges: the flow's bounds hold there as well, before anything is started for it.
    const auto systems = [&](std::string_view command, Words more = {}) { return read_as(flow(luban, std::format("await {}", command), std::move(more))); };
    for (const auto* one : {"system.new('box')", "system.remove('box', { yes: true })", "system.rollback('box')"}) {
        const auto refused = systems(one);
        expect(refused["/code"] == "refused" && refused["/why/0/what"].dump().contains("is beyond what this action flow says") && refused["/did"].empty()) << one << refused.dump();
    }
    const auto elsewhere = systems("system.remove('box', { yes: true })", {"--may", "irreversible@system.remove#systems/other"});
    expect(elsewhere["/why/0/what"].dump().contains("it is at systems/box")) << elsewhere.dump();
    const auto there = systems("system.remove('box', { yes: true })", {"--may", "irreversible@system.remove#systems/box"});
    expect(there["/did"].size() == 1u && !there["/why/0/what"].dump().contains("is beyond")) << there.dump();
    const auto unsaid = systems("notify(['x'])", {"--may", "external@notify#anywhere"});
    expect(unsaid["/why/0/what"].dump().contains("is beyond")) << "a place that nobody looks at holds nothing: " << unsaid.dump();
    // What it may of one kind it may not of another.
    const auto other = read_as(flow(luban, only, {"--may", "irreversible@run.stop"}));
    expect(other["/result/codes/0"].dump().contains("refused run.start") && other["/result/codes/1"].dump().contains("not-found")) << other.dump();
    expect(!fs::exists(luban.here / "made"));
    // Uncaught, it is the flow that has failed, and where is said.
    const auto fails = flow(luban, std::format("\nawait run.start({})", writes));
    const auto why   = read_as(fails);
    expect(eq(fails.status, 1) && why["/code"] == "refused" && why["/why/0/where"].dump().starts_with("\"flow.ts:2:")) << fails.out;
    expect(eq(luban({"aflow", "flow.ts", "--may", "everything"}).status, 1) && eq(luban({"aflow", "nothing.ts"}).status, 1));
}};

UTest Flows__TheWholeOfItIsAskedAboutOnce{"Flows.TheWholeOfItIsAskedAboutOnce", tag{"flow"}, tag{"authority"}, clause{"FLOW-ASKED"}, [] {
    const Tries luban;
    write(luban.home.root / "may.toml", "cap = \"external\"\n");
    expect(fatal(eq(luban({"agent", "new", "dev"}).status, 0)));
    const auto  out  = luban.here.parent_path() / "counted";
    const auto  code = std::format("const made = {}\nfor (const n of [1, 2, 3]) await run.beside([...made, {} + n, 'x'])\nreturn 'all'\n", in_code(agent("does", {"write"})), Json(luban::plain(out.string())).dump());
    const Words may {"--may", "external@run.beside", "--say", "write three files"};
    const auto  asked = flow_of(luban, "dev", code, may);
    expect(fatal(eq(asked.status, kAsked))) << asked.out << asked.err;
    const auto question = read_as(asked);
    expect(question["/code"] == "needs-answer") << asked.out;
    // Whoever answers reads what it is for, how far it goes, and the code whole.
    const auto shown = luban({"may", question["/question"].dump()});
    expect(shown.out.contains("write three files") && shown.out.contains("external@run.beside") && shown.out.contains(code)) << shown.out;
    expect(eq(luban({"allow", question["/question"].dump()}).status, 0));
    // With another byte it is another flow.
    const auto changed = flow_of(luban, "dev", code + "\n", may);
    expect(eq(changed.status, kAsked)) << changed.out << changed.err;
    const auto let = flow_of(luban, "dev", code, may);
    expect(eq(let.status, 0) && read_as(let)["/did"].size() == 3u) << let.out << let.err;
    for (const auto* n : {"1", "2", "3"}) expect(fs::exists(out.string() + n)) << n;
    // Once is once; and what was let to a flow is not let to its agent.
    expect(eq(flow_of(luban, "dev", code, may).status, kAsked));
    Words alone {"run", "--as", "dev", "--"};
    Words beside {"run", "--beside", "--"};
    beside.append_range(agent("does", {"write", out.string() + "4", "x"}));
    alone.append_range(agent("ask", beside));
    expect(eq(luban(alone).status, kAsked) && !fs::exists(out.string() + "4"));
    // The person is asked about none of their own, but where they want to be.
    expect(eq(flow(luban, "return 1", {"--may", "external"}).status, 0));
}};

// A yes is for the code with its arguments and its bounds, and for what the code asks for, each once: whoever does it for the code is the one that
// was asked about.
UTest Flows__AYesIsForThatAndNothingElse{"Flows.AYesIsForThatAndNothingElse", tag{"flow"}, tag{"authority"}, clause{"FLOW-ASKED"}, [] {
    const Tries luban;
    write(luban.home.root / "may.toml", "cap = \"external\"\n");
    expect(fatal(eq(luban({"agent", "new", "dev"}).status, 0)));
    const auto top    = luban.here.parent_path();
    const auto writes = [&](std::string_view name) { return agent("does", {"write", luban::plain((top / name).string()), "x"}); };
    const auto code   = std::format("await run.beside({})", in_code(writes("said")));
    const Words may {"--may", "external@run.beside"};
    const auto lets   = [&](const Said& asked) {
        const auto question = read_as(asked)["/question"];
        expect(fatal(eq(asked.status, kAsked) && question.is_number())) << asked.out << asked.err;
        expect(eq(luban({"allow", question.dump()}).status, 0));
    };
    // The same code with more bounds, with more requests or with other arguments is another question, whichever was let.
    lets(flow_of(luban, "dev", code, may));
    for (const Words& more : {Words{"--may", "external@run.beside", "--may", "reversible@run.pause"}, Words{"--may", "external"}, Words{"--may", "external@run.beside", "--requests", "9"},
                              Words{"--may", "external@run.beside", "--args", "[1]"}}) {
        const auto other = flow_of(luban, "dev", code, more);
        expect(eq(other.status, kAsked)) << more.back() << other.out << other.err;
    }
    expect(eq(flow_of(luban, "dev", code, may).status, 0) && fs::exists(top / "said"));

    // Whoever does what the code asks for says another thing in its name, and the same again.
    fs::remove(top / "said");
    const auto beside = [](Words options, const Words& program) {
        options.insert_range(options.begin(), Words{"run", "--beside"});
        options.push_back("--");
        options.append_range(program);
        return options;
    };
    write(luban.here / "asked.json", Json{{"text", code}, {"may", Json({"external@run.beside"})}, {"person", ""}, {"work", luban::plain(luban.here.string())}}.dump());
    write(luban.here / "tries.json", Json{beside({}, writes("another")), beside({"--in", "direct"}, writes("said")), beside({}, writes("said")), beside({}, writes("said"))}.dump());
    Words cheats {"run", "--as", "dev", "--"};
    cheats.append_range(agent("cheats", {"asked.json", "tries.json"}));
    lets(luban(cheats));
    const auto done = luban(cheats);
    expect(eq(done.status, 0) && Json::parse(done.out, nullptr, false) == Json({kAsked, kAsked, 0, kAsked, kAsked})) << done.out << done.err;
    expect(fs::exists(top / "said") && !fs::exists(top / "another"));

    // A system is the one the code named, with what it said of it.
    const auto tried = [&](std::string_view text, std::string_view bound, const Json& tries) {
        write(luban.here / "asked.json", Json{{"text", text}, {"may", Json::array({bound})}, {"person", ""}, {"work", luban::plain(luban.here.string())}}.dump());
        write(luban.here / "tries.json", tries.dump());
        lets(luban(cheats));
        return luban(cheats).out;
    };
    const auto of_systems = tried("await system.remove('build-box', { yes: true })", "irreversible@system.remove", Json::array({Words{"rm", "--yes", "build-box-prod"}, Words{"rm", "build-box"}, Words{"rm", "--yes", "build-box"}}));
    expect(eq(of_systems, std::format("[{0},{0},1,{0}]\n", kAsked))) << "the last but one is let, and finds no such system";

    // That an agent may ask for flows says nothing of what is in one.
    write(luban.home.root / "may.toml", "cap = \"external\"\ngrants = [\"agent:dev=external@aflow.run\"]\n");
    expect(eq(flow_of(luban, "dev", code + " ", may).status, kAsked));
    // One that names no place is within no bound that says where.
    const auto all = read_as(flow(luban, "await run.stop({ all: true })", {"--may", "irreversible@run.stop#runs/99999"}));
    expect(all["/code"] == "refused" && all["/why/0/what"].dump().contains("is beyond")) << all.dump();
}};

UTest Flows__ItEndsWithItsLimits{"Flows.ItEndsWithItsLimits", tag{"flow"}, clause{"FLOW-LIMITS"}, [] {
    const Tries luban;
    const auto  runs = in_code(agent("does", {"write", "made", "1\n"}));
    const auto  many = flow(luban, std::format("for (let i = 0; i < 9; ++i) await run.start({})", runs), {"--may", "external", "--requests", "2"});
    const auto  end  = read_as(many);
    expect(eq(many.status, 1) && end["/code"] == "refused" && end["/did"].size() == 2u && end["/requests"] == 2) << many.out;
    // The request in hand ends as it would alone, and no other begins.
    const auto from = std::chrono::steady_clock::now();
    const auto slow = flow(luban, std::format("await run.start({}); await wait(60); await run.start({})", runs, runs), {"--may", "external", "--time", "3s"});
    const auto late = read_as(slow);
    expect(eq(slow.status, 1) && late["/code"] == "timeout" && late["/did"].size() == 1u && std::chrono::steady_clock::now() - from < 30s) << slow.out;
    // Stopped, it says what it did.
    write(luban.here / "waits.ts", std::format("await run.start({}); await wait(60)", runs));
    auto how = luban.how({"aflow", "waits.ts", "--json", "--may", "external"});
    how.in = how.err = stdio::null;
    how.out = stdio::pipe;
    std::jthread stops {[&] {
        RunId engine = 0;
        static_cast<void>(eventually([&] {
            const auto all = luban.runs(true);
            for (const auto& [id, r] : all)
                if (r.flow && r.active() && std::ranges::any_of(all, [&](const auto& o) { return o.first > id && !o.second.active(); })) engine = id;
            return engine != 0;
        }, 60s));
        static_cast<void>(luban({"stop", std::to_string(engine)}));
    }};
    const auto stopped = os::process::run(how, os::process::bounds{.hard = 120s});
    expect(fatal(stopped.has_value() && eq(stopped->status.shell_code(), 1)));
    const auto last = read_as(stopped->out);
    expect(last["/did"].size() == 1u && last["/why/0/what"] == "it was stopped") << stopped->out;
}};

UTest Flows__OneThatIsTriedChangesNothing{"Flows.OneThatIsTriedChangesNothing", tag{"flow"}, clause{"FLOW-TRIED"}, [] {
    const Tries luban;
    const auto  runs = in_code(agent("does", {"write", "made", "1\n"}));
    const auto  said = flow(luban, std::format("await run.start({}, {{ branch: true }}); return (await run.list()).length", runs), {"--try"});
    const auto  end  = read_as(said);
    expect(eq(said.status, 0) && end["/tried"] == true && end["/result"] == 1 && end["/did"].size() == 1u && !fs::exists(luban.here / "made")) << said.out;
    expect(end["/did/0/tried"] == true && end["/did/0/exitCode"].is_null() && end["/did/0/request/2"] == "--branch") << end.dump();
    const auto person = luban({"aflow", "flow.ts", "--try"});
    expect(person.out.contains("what it would have done") && person.out.contains("not done")) << person.out;
}};

// One request about several runs is one request of the code: each of them is within what was said before, or none is ended.
UTest Flows__OneRequestMayBeAboutSeveralRuns{"Flows.OneRequestMayBeAboutSeveralRuns", tag{"flow"}, clause{"FLOW-BOUNDS"}, clause{"RUN-SEVERAL"}, [] {
    const Tries luban;
    std::array<RunId, 3> ids {};
    std::vector<process> programs;
    for (auto& id : ids) programs.push_back(luban.start({}, agent("count", {(luban.here / std::format("counter-{}", &id - ids.data())).string()}), id));
    const auto both = std::format("return await run.stop({}, {}, {{ now: true }})", ids[0], ids[1]);
    const auto one  = flow(luban, both, {"--may", std::format("irreversible@run.stop#runs/{}", ids[0])});
    expect(eq(one.status, 1) && read_as(one)["/code"] == "refused" && one.out.contains("is beyond what this action flow says") && luban.of(ids[0]).active() && luban.of(ids[1]).active()) << one.out;
    const auto two = flow(luban, both, {"--may", "irreversible@run.stop"});
    const auto end = read_as(two);
    expect(eq(two.status, 0) && end["/requests"] == 1 && end["/did"].size() == 1u && end["/result/done"].size() == 2u) << two.out;
    expect(!luban.of(ids[0]).active() && !luban.of(ids[1]).active() && luban.of(ids[2]).active());
    const auto none = flow(luban, std::format("return await run.stop({}, 999)", ids[2]), {"--may", "irreversible@run.stop"});
    expect(eq(none.status, 1) && none.out.contains("run 999") && !luban.of(ids[2]).active()) << none.out;
}};
