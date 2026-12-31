// The engine of action flows: what the code finds, what becomes of its errors, and that it finds nothing else.
import std;
import luban.aflow.engine;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::flow;
using namespace std::chrono_literals;

namespace {

struct Asked {
    std::mutex               lock;
    std::vector<std::string> all, printed;
    std::atomic<int>         at_once { 0 }, most { 0 };
    Asks asks() {
        return [this](const std::string& verb, const std::string& what) -> std::string {
            {
                const std::scoped_lock held{lock};
                all.push_back(verb + what);
            }
            const auto now = ++at_once;
            for (auto m = most.load(); m < now && !most.compare_exchange_weak(m, now);) {}
            std::this_thread::sleep_for(20ms);
            --at_once;
            if (verb == "run.drop") return R"({"status":1,"said":{"code":"refused","why":[{"where":"run 3","what":"is not yours","help":"luban ps"}]}})";
            if (verb == "run.start") return R"({"status":2,"said":{"code":"needs-answer","why":[{"where":"question 4","what":"waits"}]}})";
            return R"({"status":0,"said":{"runs":[{"run":1,"age":10},{"run":2,"age":7200}]}})";
        };
    }
};

Ended ran(std::string text, Asked& asked, std::string args = "null") {
    return run({.text = std::move(text), .args = std::move(args), .verbs = {"me", "run.list", "run.stop", "run.drop", "run.start", "may", "may.list", "agent.and-more"}, .bytes = 16 << 20, .turn = 500ms, .prints = [&](const std::string& line) { asked.printed.push_back(line); }}, asked.asks());
}

}  // namespace

UTest Flow__AsksForOneThingAfterAnotherAndGivesOneResult{"Flow.AsksForOneThingAfterAnotherAndGivesOneResult", tag{"flow"}, clause{"FLOW-CODE"}, [] {
    Asked asked;
    const auto e = ran(R"(
interface Run { run: number; age: number }
const old: Run[] = (await run.list()).runs.filter((r: Run) => r.age > args.over)
for (const r of old) await run.stop(r.run, { now: true, andMore: "x" })
print("stopped", old.length, { of: 2 })
return { stopped: old.map(r => r.run) }
)", asked, R"({"over": 3600})");
    expect(eq(e.status, 0) && eq(e.result, R"({"stopped":[2]})") && e.error.empty()) << e.error;
    expect(eq(asked.printed, std::vector<std::string>{R"(stopped 1 {"of":2})"}));
    expect(eq(asked.all, std::vector<std::string>{R"(run.list{"args":[],"options":{}})", R"(run.stop{"args":[2],"options":{"now":true,"andMore":"x"}})"}));
    Asked none;
    expect(eq(ran("print('only this')", none).result, "") && eq(ran("return (await may.list()).runs.length + (await may()).runs.length", none).result, "4")) << "a word that has more beneath it";
    expect(eq(ran("await agent.andMore(['a', 'b'], 1)", none).status, 0) && none.all.back().starts_with(R"(agent.and-more{"args":["a","b",1])"));
}};

UTest Flow__SeveralAtOnce{"Flow.SeveralAtOnce", tag{"flow"}, clause{"FLOW-CODE"}, [] {
    Asked asked;
    const auto from = std::chrono::steady_clock::now();
    const auto e    = ran("const all = await Promise.all([...Array(24).keys()].map(async i => { await run.stop(i); return i })); await wait(0.01); return all.length", asked);
    expect(eq(e.status, 0) && eq(e.result, "24")) << e.error;
    expect(asked.most > 1 && asked.most <= 8) << asked.most.load();
    expect(std::chrono::steady_clock::now() - from < 2s);
}};

UTest Flow__AnErrorIsToldWithItsCodeAndItsPlace{"Flow.AnErrorIsToldWithItsCodeAndItsPlace", tag{"flow"}, clause{"FLOW-CODE"}, [] {
    Asked asked;
    const auto no = ran("\nawait run.drop(3)", asked);
    expect(eq(no.status, 1) && no.error.contains(R"("code":"refused")") && no.error.contains("run 3 is not yours") && no.error.contains(R"("hint":"luban ps")")) << no.error;
    const auto caught = ran("try { await run.drop(3) } catch (e) { return [e.code, e instanceof Failure] }", asked);
    expect(eq(caught.result, R"(["refused",true])")) << caught.error;
    expect(eq(ran("await run.start(['make'])", asked).status, 2)) << "it needs an answer";
    const auto thrown = ran("const x = 1\n\nthrow new Error('no ' + x)", asked);
    expect(eq(thrown.status, 1) && thrown.error.contains("no 1") && thrown.error.contains("flow.ts:3")) << thrown.error;
    const auto wrong = ran("const x = 1\nenum A { b }", asked);
    expect(eq(wrong.status, 1) && wrong.error.contains("2:")) << wrong.error;
    const auto unknown = ran("await run.fly()", asked);
    expect(eq(unknown.status, 1) && unknown.error.contains("not a function")) << unknown.error;
    expect(eq(ran("await new Promise(() => {})", asked).status, 1)) << "nobody answers that";
}};

UTest Flow__NothingElseIsThere{"Flow.NothingElseIsThere", tag{"flow"}, clause{"FLOW-CODE"}, [] {
    Asked asked;
    for (const auto* one : {"eval", "Function", "Date", "process", "require", "fetch", "luban", "setTimeout", "std", "os", "__begin"}) expect(eq(ran(std::format("return typeof globalThis['{}']", one), asked).result, "\"undefined\"")) << one;
    for (const auto* one : {"(() => {}).constructor('return 1')()", "(async () => {}).constructor('return 1')()", "Object.getPrototypeOf(function* () {}).constructor('yield 1')", "await import('./other.js')", "import('std')"})
        expect(ne(ran(std::format("return {}", one), asked).status, 0)) << one;
    const auto other = temp_dir() / "other.js";
    std::ofstream{other} << "export const x = 1";
    for (const auto& name : {other.string(), std::string{"./other.js"}, std::string{"mlibs/knob"}}) {
        const auto e = ran(std::format("return (await import('{}')).x", name), asked);
        expect(ne(e.status, 0) && e.error.contains("is not imported")) << name << e.error;
    }
    expect(asked.all.empty());
    // One without an end, and one that takes all there is.
    const auto endless = ran("for (;;) {}", asked);
    expect(eq(endless.status, 1) && endless.error.contains("timeout")) << endless.error;
    expect(eq(ran("const a = []; for (;;) a.push('x'.repeat(100000) + a.length)", asked).status, 1));
    expect(eq(ran("const f = () => f(); f()", asked).status, 1));
}};
