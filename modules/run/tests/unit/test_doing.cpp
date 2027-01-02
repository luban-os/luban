// What a run does now, from what is known of it: one reason is said, and it is the one that whoever asks can do something about.
import std;
import luban.run.doing;
import luban.run.record;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace luban;

namespace {

using Is = Doing::Is;
constexpr std::int64_t kNow = 100'000;

Record running(std::optional<std::uint64_t> memory = {}) {
    Record r {.id = 7, .state = State::running, .asked = kNow - 9000, .started = kNow - 8000};
    r.environment.limits.memory_bytes = memory;
    return r;
}
Is is(const Record& r, const Seen& seen = {}) { return doing_of(r, seen, kNow).value().is; }

}  // namespace

UTest Doing__OneReasonIsSaid{"Doing.OneReasonIsSaid", tag{"run"}, clause{"RUN-DOING"}, [] {
    const Question_of its {3, 7, kNow - 5000}, beneath {2, 9, kNow - 7000};
    const Host_of     slow {"example.org", false, 4000ms}, slower {"example.net", true, 6000ms}, quick {"example.com", false, 300ms};
    const Used        busy {190ms, 200ms}, little {30ms, 200ms}, none {1ms, 200ms};

    expect(is(running()) == Is::quiet && is(running(), {.used = none}) == Is::quiet && is(running(), {.hosts = {quick}, .used = none}) == Is::quiet);
    // A question is the person's to answer: before all else, and its own before that of a run beneath, which waits longer.
    const auto asks = doing_of(running(100), {.questions = {beneath, its}, .hosts = {slow}, .memory = 100, .used = busy}, kNow).value();
    expect(asks.is == Is::asks && eq(asks.question, 3u) && eq(asks.run, RunId{7}) && eq(asks.lasts, std::int64_t{5000}));
    expect(eq(doing_of(running(), {.questions = {beneath}}, kNow)->run, RunId{9}));
    // Memory slows what computes, so it is said before that.
    const auto full = doing_of(running(1000), {.memory = 960, .used = busy}, kNow).value();
    expect(full.is == Is::full && eq(full.memory, 960u) && eq(full.most, 1000u));
    expect(is(running(1000), {.memory = 900, .used = busy}) == Is::computes && is(running(), {.memory = 960, .used = busy}) == Is::computes);
    // Of what is connected only who was asked and is silent keeps it waiting: the one that is silent longest.
    const auto waits = doing_of(running(), {.hosts = {quick, slow, slower}, .used = little}, kNow).value();
    expect(waits.is == Is::waits && eq(waits.host, "example.net") && waits.connecting && eq(waits.lasts, std::int64_t{6000}));
    const auto computes = doing_of(running(), {.hosts = {slow}, .used = busy}, kNow).value();
    expect(computes.is == Is::computes && computes.processors > 0.9 && computes.processors < 1.0);
    expect(is(running(), {.used = little}) == Is::computes);
}};

UTest Doing__ItsRecordComesFirst{"Doing.ItsRecordComesFirst", tag{"run"}, clause{"RUN-DOING"}, [] {
    auto r = running();
    for (const auto& [state, what] : std::initializer_list<std::pair<State, Is>>{{State::preparing, Is::prepares}, {State::paused, Is::paused}, {State::asleep, Is::rests}, {State::stopping, Is::ends}}) {
        r.state = state;
        expect(is(r, {.questions = {{3, 7, 0}}, .used = Used{200ms, 200ms}}) == what) << name_of(state);
    }
    for (const auto state : {State::ended, State::lost}) {
        r.state = state;
        expect(!doing_of(r, {}, kNow)) << name_of(state);
    }
}};

UTest Doing__WhatIsWrittenIsWhatIsRead{"Doing.WhatIsWrittenIsWhatIsRead", tag{"run"}, clause{"RUN-DOING"}, [] {
    for (const Doing d : {Doing{.is = Is::asks, .question = 3, .run = 7, .lasts = 10}, Doing{.is = Is::waits, .host = "example.org", .connecting = true, .lasts = 9}, Doing{.is = Is::full, .memory = 5, .most = 6},
                          Doing{.is = Is::computes, .processors = 1.25}, Doing{.is = Is::quiet}})
        expect(read_doing(to_json(d)) == d) << to_json(d).dump();
    expect(!read_doing(Json{}) && !read_doing({{"is", "dances"}}));
}};
