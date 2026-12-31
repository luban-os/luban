// luban.aflow.engine: the code of one action flow (openas 10), run to its end. It has the language, `args`, `print`, `wait` and what luban
// does, each a function that asks and waits for the answer. Nothing else is there: no file, no network, no clock, nothing by chance.
export module luban.aflow.engine;

import std;

export namespace luban::flow {

struct Code {
    std::string              text;              // TypeScript whose types can be left out
    std::string              args { "null" };   // JSON
    std::vector<std::string> verbs;             // `run.stop`: each is `await run.stop(...)`
    std::uint64_t            bytes { 64 << 20 };
    std::chrono::milliseconds turn { 10'000 };  // how long it may think between two things that it waits for
    std::function<void(const std::string& line)> prints {};    // each line it prints, as it does; at most `kPrinted` bytes of them
};

inline constexpr std::size_t kPrinted = 1 << 20;

struct Ended {
    int                      status { 1 };    // 0; 1: an error that was not caught; 2: one that needs an answer
    std::string              result;          // JSON; empty: nothing came of it
    std::string              error;           // JSON: `code`, `message`, `hint`, `next`, `at`
};

// Asks for one thing: the verb, and `{"args": [...], "options": {...}}`; answers `{"status": 0, "said": ...}`. Called from several threads.
using Asks = std::function<std::string(const std::string& verb, const std::string& what)>;

Ended run(const Code& code, const Asks& asks);

}  // namespace luban::flow

module :private;

import mlibs.ts;
import nlohmann.json;

namespace luban::flow {

namespace {

namespace ts = mlibs::ts;
using Json   = nlohmann::json;
using namespace std::chrono_literals;

constexpr std::size_t kAtOnce = 8;    // requests in hand; more wait for one of these

// What the code finds. `luban` is taken away before the code is there.
constexpr std::string_view kPrelude = R"js(
(() => {
  const host = globalThis.luban
  delete globalThis.luban
  // The code is all there is to run: nothing it read becomes more of it.
  delete globalThis.eval
  const none = function () { throw new TypeError("code is not made of text in an action flow") }
  for (const one of [function () {}, async function () {}, function* () {}, async function* () {}]) Object.defineProperty(Object.getPrototypeOf(one), "constructor", { value: none })
  delete globalThis.Function
  class Failure extends Error {
    constructor(said) {
      const why = (said.why ?? []).map(w => [w.where, w.what].filter(Boolean).join(" "))
      super(why.join("; ") || said.message || "failed")
      this.name = "Failure"
      this.code = said.code ?? "failed"
      const hint = (said.why ?? []).map(w => w.help).find(Boolean)
      if (hint) this.hint = hint
      if (said.next) this.next = said.next
    }
  }
  const inCode = word => word.replace(/-([a-z])/g, (_, c) => c.toUpperCase())
  const plain = v => v !== null && typeof v === "object" && !Array.isArray(v)
  // Where in the text it was asked for: by the time it is refused, that is no longer known.
  const line = stack => (/flow\.ts:\d+:\d+/.exec(stack) ?? [])[0]
  const ask = verb => async (...given) => {
    const from = line(new Error().stack)
    const options = given.length && plain(given[given.length - 1]) ? given.pop() : {}
    const answer = JSON.parse(await host.ask(verb, JSON.stringify({ args: given.flat(), options })))
    if (answer.status === 0) return answer.said
    const failure = new Failure(plain(answer.said) ? answer.said : { message: String(answer.said ?? "failed") })
    failure.stack = from
    throw failure
  }
  for (const verb of JSON.parse(host.verbs())) {
    const parts = verb.split(".").map(inCode)
    let at = globalThis
    for (const part of parts.slice(0, -1)) at = at[part] ??= {}
    const last = parts[parts.length - 1]
    at[last] = Object.assign(ask(verb), at[last])
  }
  globalThis.args = JSON.parse(host.args())
  globalThis.print = (...what) => { host.print(what.map(w => typeof w === "string" ? w : JSON.stringify(w)).join(" ")) }
  globalThis.wait = async seconds => { await host.wait(Number(seconds)) }
  globalThis.Failure = Failure
  Object.defineProperty(globalThis, "__begin", { configurable: true, value: code => {
    delete globalThis.__begin
    host.ready().then(code).then(
      result => host.returned(result === undefined ? "" : JSON.stringify(result) ?? ""),
      e => host.threw(JSON.stringify(e instanceof Error ? { code: e.code ?? "failed", message: e.message, hint: e.hint, next: e.next, at: line(e.stack) } : { code: "failed", message: String(e) })))
  } })
})()
)js";

// Several requests at once, each on a thread, and their answers on the one of the script.
class Requests {
public:
    explicit Requests(const Asks& asks) : asks_(asks) {}
    ~Requests() {
        {
            const std::scoped_lock held{lock_};
            over_ = true;
        }
        changed_.notify_all();
    }
    void begin(ts::Settle settle, std::function<std::string()> does) {
        const std::scoped_lock held{lock_};
        todo_.push_back({std::move(settle), std::move(does)});
        ++open_;
        if (threads_.size() < kAtOnce && threads_.size() < open_) threads_.emplace_back([this] { work(); });
        changed_.notify_all();
    }
    // One that is answered; nothing where none is asked for.
    std::optional<std::pair<ts::Settle, std::string>> next() {
        std::unique_lock held{lock_};
        changed_.wait(held, [&] { return !done_.empty() || open_ == 0; });
        if (done_.empty()) return std::nullopt;
        auto one = std::move(done_.front());
        done_.pop_front();
        --open_;
        return one;
    }

private:
    struct Todo {
        ts::Settle                   settle;
        std::function<std::string()> does;
    };
    void work() {
        std::unique_lock held{lock_};
        for (;;) {
            changed_.wait(held, [&] { return over_ || !todo_.empty(); });
            if (over_) return;
            auto one = std::move(todo_.front());
            todo_.pop_front();
            held.unlock();
            auto said = one.does();
            held.lock();
            done_.emplace_back(std::move(one.settle), std::move(said));
            changed_.notify_all();
        }
    }

    const Asks&                                    asks_;
    std::mutex                                     lock_;
    std::condition_variable                        changed_;
    std::deque<Todo>                               todo_;
    std::deque<std::pair<ts::Settle, std::string>> done_;
    std::size_t                                    open_ { 0 };
    bool                                           over_ { false };
    std::vector<std::jthread>                      threads_;    // the last: they end before what they use
};

Ended wrong(std::string_view code, std::string message) { return {.status = 1, .result = {}, .error = Json{{"code", code}, {"message", std::move(message)}}.dump(-1, ' ', false, Json::error_handler_t::replace)}; }

}  // namespace

Ended run(const Code& code, const Asks& asks) {
    // On the line it begins on, so that a place in it is where it was written.
    const auto js = ts::strip_types("__begin(async () => {" + code.text + "\n})");
    if (!js) return wrong("invalid-argument", ts::to_text(js.error()));

    Ended    out;
    bool     over = false;
    Requests requests {asks};
    // No name is one to import, and no file is.
    const auto no_import = [](std::string_view name) { return std::format("`{}` is not imported: an action flow is one text", name); };
    const ts::Modules none {.root = "/nothing-is-imported", .refusal = no_import, .missing = no_import, .named = [no_import](std::string_view name) -> std::optional<std::expected<std::string, std::string>> { return std::unexpected(no_import(name)); }};
    // It is not taken down: this program ends with its one flow, and an engine that found no more memory cannot put away what it has.
    ts::Host& host = *new ts::Host{ts::Language::plain, {.time = code.turn, .memory_bytes = static_cast<std::size_t>(code.bytes)}, none};
    const auto nothing = [] { return ts::Answer{ts::Value{}}; };
    host.add("luban", "verbs", 0, [&](ts::Call&) { return ts::Answer{ts::Value{Json(code.verbs).dump()}}; });
    host.add("luban", "args", 0, [&](ts::Call&) { return ts::Answer{ts::Value{code.args}}; });
    host.add("luban", "print", 1, [&, printed = 0uz](ts::Call& call) mutable {
        const auto line = call.text(0);
        const auto then = printed + line.size() + 1;
        if (code.prints && printed <= kPrinted) code.prints(then > kPrinted ? std::string{"what is printed from here on is left out"} : line);
        printed = std::min(then, kPrinted + 1);
        return nothing();
    });
    host.add("luban", "returned", 1, [&](ts::Call& call) { return out.status = 0, out.result = call.text(0), over = true, nothing(); });
    host.add("luban", "threw", 1, [&](ts::Call& call) {
        out.error  = call.text(0);
        out.status = Json::parse(out.error, nullptr, false).value("code", std::string{}) == "needs-answer" ? 2 : 1;
        over       = true;
        return nothing();
    });
    // The code begins once all is there, and as a job: by each that is answered the others go on.
    std::optional<ts::Settle> ready;
    host.add("luban", "ready", 0, [&](ts::Call&) -> ts::Answer { return ts::Pending{[&](ts::Settle settle) { ready = std::move(settle); }}; });
    host.add("luban", "ask", 2, [&](ts::Call& call) -> ts::Answer {
        return ts::Pending{[&, verb = call.text(0), what = call.text(1)](ts::Settle settle) { requests.begin(std::move(settle), [&, verb, what] { return asks(verb, what); }); }};
    });
    host.add("luban", "wait", 1, [&](ts::Call& call) -> ts::Answer {
        const auto seconds = std::clamp(call.number(0), 0.0, 3600.0);
        return ts::Pending{[&, seconds](ts::Settle settle) { requests.begin(std::move(settle), [seconds] { return std::this_thread::sleep_for(std::chrono::duration<double>(seconds)), std::string{}; }); }};
    });
    std::optional<ts::ScriptError> broke;
    host.on_error([&](const ts::ScriptError& e) { if (!broke) broke = e; });
    const auto said = [](const ts::ScriptError& e) { return wrong(e.out_of_time ? "timeout" : "failed", e.text()); };
    if (const auto there = host.prepare(kPrelude, "luban"); !there) return said(there.error());
    if (const auto begun = host.prepare(*js, "flow.ts"); !begun) return said(begun.error());
    // What is stopped while it thinks says nothing: it is known by how long that was.
    bool       too_long = false;
    const auto go_on    = [&](const ts::Settle& settle, std::string with) {
        const auto from = std::chrono::steady_clock::now();
        settle(std::move(with));
        too_long = !over && std::chrono::steady_clock::now() - from >= code.turn;
    };
    if (ready) go_on(*ready, {});
    while (!over && !broke && !too_long) {
        auto one = requests.next();
        if (!one) break;
        go_on(one->first, std::move(one->second));
    }
    if (over) return out;
    return broke ? said(*broke) : too_long ? wrong("timeout", std::format("it thought for longer than {} without asking for anything", std::chrono::duration_cast<std::chrono::seconds>(code.turn)))
                       : wrong("failed", "it waits for something that nobody answers");
}

}  // namespace luban::flow
