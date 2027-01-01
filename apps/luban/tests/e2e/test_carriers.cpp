// What carries a run comes and goes, and the run is the same: it sleeps with nothing left of it but what is written down, it goes
// on where it was, and one program takes the place of another without two of them ever acting.
import std;
import luban.test;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;

// The numbers it wrote, each one more than the one before it, and the terms, none smaller than the one before it: so nothing
// was done twice, nothing left out, and never did two of them act.
struct Counted {
    int  last { 0 };
    int  term { 0 };
    std::string wrong;
};
Counted counted(const fs::path& log) {
    Counted out;
    for (const auto& line : lines(read(log))) {
        int number = 0, term = 0;
        std::istringstream{line} >> number >> term;
        if (number != out.last + 1 || term < out.term) out.wrong += std::format("{} {} after {} {}; ", number, term, out.last, out.term);
        out.last = number, out.term = term;
    }
    return out;
}
bool goes_on(const fs::path& log, int term) {
    const auto from = counted(log).last;
    return eventually([&] { const auto now = counted(log); return now.last > from + 2 && now.term == term; });
}

// One that goes on by itself.
struct Onward : Luban {
    fs::path log = here / "log";
    explicit Onward(Words options = {}) {
        Words words {"run", "--detach"};
        words.append_range(options);
        words.push_back("--");
        words.append_range(agent("onward", {luban::plain(log.string())}));
        const auto said = (*this)(words);
        expect(fatal(eq(said.status, 0))) << said.out << said.err;
        if (!of(1).terminal) skip(of(1).notes.front().what);
        expect(fatal(goes_on(log, 1))) << read(log) << how_it_stands();
    }
    void enough() const { std::ofstream{log.string() + std::string{kEnough}} << "."; }
};

bool stands(const Luban& luban, State state) { return eventually([&] { return luban.of(1).state == state; }); }
// The programs of luban's and of its runs that belong to this home, by the marks they leave: a run that sleeps has none.
bool supervised(const Luban& luban) { return luban({"show", "1", "--json"}).out.contains("\"use\""); }

}  // namespace

UTest Carrier__ARunSleepsAndGoesOnWhereItWas{"Carrier.ARunSleepsAndGoesOnWhereItWas", tag{"run"}, clause{"RUN-SLEEP"}, [] {
    const Onward luban;
    // Whoever waits for its end waits on.
    std::atomic<int> told {-1};
    std::jthread     waits {[&] {
        auto manager = luban::Outside::manager(luban.home);
        if (!manager) return;
        const auto said = manager->wait("wait", {{"run", 1}});
        const auto r    = said ? luban::read_record(*said) : std::unexpected(std::string{});
        told = r && r->ending ? r->ending->status : -2;
    }};
    const auto slept = luban({"sleep", "1"});
    expect(fatal(eq(slept.status, 0))) << slept.err << luban.how_it_stands();
    const auto sleeps = luban.of(1);
    expect(eq(sleeps.state, State::asleep) && eq(sleeps.saved, "saved-2") && !supervised(luban));
    expect(luban({"ps"}).out.contains("asleep")) << luban({"ps"}).out;
    expect(stays(luban.log)) << "nothing of it acts";
    // Asked again it is so already.
    expect(eq(luban({"sleep", "1"}).status, 0));
    const auto woken = luban({"wake", "1"});
    expect(fatal(eq(woken.status, 0))) << woken.err;
    expect(goes_on(luban.log, 2)) << read(luban.log) << luban.how_it_stands();
    const auto is = luban.of(1);
    expect(eq(is.state, State::running) && eq(is.term, 2u) && eq(is.started, sleeps.started) && eventually([&] { return luban.of(1).saved.empty(); }));
    expect(eq(luban({"wake", "1"}).status, 0) && eq(luban.of(1).term, 2u)) << "one that is awake is there already";
    // And a second time.
    expect(eq(luban({"sleep", "1"}).status, 0) && eq(luban({"wake", "1"}).status, 0) && goes_on(luban.log, 3)) << luban.how_it_stands();
    luban.enough();
    expect(ended(luban, 1) && eq(luban.of(1).ending->status, 0) && eventually([&] { return told == 0; })) << told;
    expect(eq(counted(luban.log).wrong, "")) << counted(luban.log).wrong;
}};

UTest Carrier__OneThatSleepsEndsWhenItIsStopped{"Carrier.OneThatSleepsEndsWhenItIsStopped", tag{"run"}, clause{"RUN-SLEEP"}, clause{"RUN-STOP"}, [] {
    const Onward luban;
    expect(fatal(eq(luban({"sleep", "1"}).status, 0)));
    expect(eq(luban({"stop", "1"}).status, 0));
    const auto r = luban.of(1);
    expect(eq(r.state, State::ended) && r.stopped && r.ending.has_value());
    const auto again = luban({"wake", "1"});
    expect(ne(again.status, 0) && again.err.contains("has ended")) << again.err;
}};

// What is written of its program says how it is started to go on; it is asked to end, and does.
UTest Carrier__AProgramGoesOnByItsWords{"Carrier.AProgramGoesOnByItsWords", tag{"run"}, clause{"RUN-SLEEP"}, [] {
    const Luban luban;
    const auto  log = luban::plain((luban.here / "log").string());
    auto        program = agent("session", {log});
    const auto  start = [&](RunId id) {
        auto words = program;
        words.insert(words.begin(), {"run", "--detach", "--"});
        const auto said = luban(words);
        expect(fatal(eq(said.status, 0))) << said.err;
        if (!luban.of(id).terminal) skip(luban.of(id).notes.front().what);
    };
    start(1);
    const auto no = luban({"sleep", "1"});
    expect(ne(no.status, 0) && no.err.contains("cannot go on where it was") && no.err.contains("programs/") && eq(luban.of(1).state, State::running)) << no.err;
    expect(eq(luban({"stop", "1"}).status, 0));
    fs::remove(log);
    write(luban.home.programs() / (luban::called(program.front()) + ".toml"), "again = [\"--again\"]\n");
    start(2);
    expect(eventually([&] { return read(log) == "anew\n"; }));
    expect(luban({"run", "--explain", "--", program.front()}).out.contains("goes on with"));
    const auto slept = luban({"sleep", "2"});
    expect(fatal(eq(slept.status, 0))) << slept.err << luban.how_it_stands();
    expect(eq(luban.of(2).state, State::asleep) && eq(read(log), "anew\nends\n"));
    expect(eq(luban({"wake", "2"}).status, 0) && eventually([&] { return read(log) == "anew\nends\n--again\n"; })) << read(log) << luban.how_it_stands();
    const auto r = luban.of(2);
    expect(eq(r.term, 2u) && eq(r.arguments.back(), "--again"));
    // A newer one of it: the first has ended before the next begins.
    expect(eq(luban({"renew", "2"}).status, 0) && eventually([&] { return read(log) == "anew\nends\n--again\nends\n--again\n"; })) << read(log);
    write(log + std::string{kEnough}, ".");
    expect(ended(luban, 2) && eq(luban.of(2).ending->status, 0));
}};

// What was let beside an agent has what its owner has, and is the agent's to put to sleep and to wake: with what its owner would give it, and
// with nothing of the agent's, or whoever may wake it would say what it does.
UTest Carrier__OneBesideGoesOnWithNothingOfWhoeverWakesIt{"Carrier.OneBesideGoesOnWithNothingOfWhoeverWakesIt", tag{"run"}, tag{"authority"}, clause{"RUN-SLEEP"}, [] {
    const Luban luban;
    const auto  log = luban::plain((luban.here.parent_path() / "log").string());
    auto        program = agent("session", {log});
    write(luban.home.programs() / (luban::called(program.front()) + ".toml"), "again = [\"--again\"]\n");
    expect(fatal(eq(luban({"agent", "new", "dev"}).status, 0)));
    Words beside {"luban", "run", "--beside", "--detach", "--"};
    beside.append_range(program);
    const auto dev = [&](const Words& steps) {
        Words words {"run", "--as", "dev", "--"};
        words.append_range(agent("does", steps));
        return luban(words);
    };
    static_cast<void>(dev(beside));
    expect(fatal(eq(luban({"allow", "1"}).status, 0)));
    // The run of the agent, and the one it asks for, each time: 1 and 2, then 3 and 4.
    auto all = beside;
    all.append_range(Words{";", "await", log, ";", "set", "SAYS", "theirs", ";", "luban", "sleep", "4", ";", "luban", "wake", "4"});
    const auto said = dev(all);
    const auto is   = luban.of(4);
    expect(fatal(is.beside.has_value())) << said.out << said.err;
    if (!is.terminal) skip(is.notes.front().what);
    expect(eq(said.status, 0)) << said.out << said.err;
    expect(eventually([&] { return read(log).ends_with("--again\n"); }) && !read(log).contains("theirs")) << read(log);
    write(log + std::string{kEnough}, ".");
    expect(ended(luban, 4));
}};

UTest Carrier__OneTakesThePlaceOfAnother{"Carrier.OneTakesThePlaceOfAnother", tag{"run"}, clause{"RUN-RENEW"}, [] {
    const Onward luban;
    for (int term = 2; term < 5; ++term) {
        const auto said = luban({"renew", "1"});
        expect(fatal(eq(said.status, 0))) << said.err << luban.how_it_stands();
        expect(goes_on(luban.log, term)) << read(luban.log);
    }
    expect(eq(luban.of(1).term, 4u) && eq(luban.of(1).next, 0u) && luban.of(1).saved.empty());
    // One that does not come to where the first was: that one goes on, and nothing has happened.
    write(luban.log.string() + ".fails", ".");
    const auto failed = luban({"renew", "1"});
    expect(ne(failed.status, 0) && failed.err.contains("ended before it had read what was saved")) << failed.err;
    expect(goes_on(luban.log, 4) && eq(luban.of(1).state, State::running) && eq(luban.of(1).term, 4u)) << luban.how_it_stands();
    fs::remove(luban.log.string() + ".fails");
    // One that is in the middle of something is not moved.
    write(luban.log.string() + ".busy", ".");
    const auto busy = luban({"renew", "1"});
    expect(ne(busy.status, 0) && busy.err.contains("in the middle of something") && goes_on(luban.log, 4)) << busy.err;
    fs::remove(luban.log.string() + ".busy");
    // The first ends by itself, once it has saved what it holds: the next goes on from there all the same.
    write(luban.log.string() + ".dies", ".");
    const auto alone = luban({"renew", "1"});
    fs::remove(luban.log.string() + ".dies");
    expect(eq(alone.status, 0) && goes_on(luban.log, static_cast<int>(luban.of(1).term))) << alone.err << luban.how_it_stands();
    const auto last = luban({"renew", "1"});
    expect(eq(last.status, 0) && goes_on(luban.log, static_cast<int>(luban.of(1).term))) << last.err << luban.how_it_stands();
    expect(eq(counted(luban.log).wrong, "")) << counted(luban.log).wrong;
}};

// One that was woken and could not go on sleeps still, with what it had saved.
UTest Carrier__WhatCannotBeWokenSleepsStill{"Carrier.WhatCannotBeWokenSleepsStill", tag{"run"}, clause{"RUN-SLEEP"}, [] {
    const Onward luban;
    expect(fatal(eq(luban({"sleep", "1"}).status, 0)));
    write(luban.log.string() + ".fails", ".");
    static_cast<void>(luban({"wake", "1"}));
    expect(stands(luban, State::asleep) && luban({"events"}).out.contains("could not be woken")) << luban.how_it_stands();
    fs::remove(luban.log.string() + ".fails");
    expect(eq(luban({"wake", "1"}).status, 0) && goes_on(luban.log, static_cast<int>(luban.of(1).term))) << luban.how_it_stands();
    expect(eq(counted(luban.log).wrong, "")) << counted(luban.log).wrong;
}};

UTest Carrier__WhatIsInUseDoesNotSleep{"Carrier.WhatIsInUseDoesNotSleep", tag{"run"}, clause{"RUN-SLEEP"}, [] {
    const Luban luban;
    RunId id = 0;
    auto  one = luban.start({}, agent("count", {(luban.here / "counter").string()}), id);
    const auto here = luban({"sleep", "1"});
    expect(ne(here.status, 0) && here.err.contains("waited for where it was started")) << here.err;
    expect(eq(luban({"stop", "1"}).status, 0));
    // One that has another at work in it.
    write(luban.home.programs() / (luban::called(agent("send", {}).front()) + ".toml"), "again = [\"--again\"]\n");
    Words words {"run", "--detach", "--"};
    Words inner {(luban.here / "outer").string(), "run", "--"};
    inner.append_range(agent("count", {(luban.here / "inner").string()}));
    words.append_range(agent("send", inner));
    expect(fatal(eq(luban(words).status, 0)));
    if (!luban.of(2).terminal) skip(luban.of(2).notes.front().what);
    expect(fatal(counts(luban.here / "inner")));
    const auto busy = luban({"sleep", "2"});
    expect(ne(busy.status, 0) && busy.err.contains("has run 3 at work in it") && counts(luban.here / "inner")) << busy.err;
}};

// Its branch stays as it was left.
UTest Carrier__ItsFilesWaitForIt{"Carrier.ItsFilesWaitForIt", tag{"run"}, clause{"RUN-SLEEP"}, clause{"RUN-BRANCH"}, [] {
    Luban luban;
    git(luban.here, {"init", "-q"});
    write(luban.here / "kept", "as it was\n");
    git(luban.here, {"add", "."});
    git(luban.here, {"commit", "-qm", "first"});
    const auto log = luban::plain((luban.here / "log").string());
    Words words {"run", "--detach", "--branch", "--"};
    words.append_range(agent("onward", {log}));
    const auto said = luban(words);
    expect(fatal(eq(said.status, 0))) << said.err;
    if (!luban.of(1).terminal) skip(luban.of(1).notes.front().what);
    std::this_thread::sleep_for(100ms);
    const auto slept = luban({"sleep", "1"});
    expect(fatal(eq(slept.status, 0))) << slept.err << luban.how_it_stands();
    expect(!fs::exists(log) && !luban({"take", "1", "--yes"}).err.empty()) << "what one that sleeps changed is nobody's to take yet";
    expect(fatal(eq(luban({"wake", "1"}).status, 0)));
    // It goes on once it has written, which on a machine that is busy takes its time.
    const auto wrote = [&] { return std::ranges::any_of(lines(luban({"diff", "1"}).out), [](const auto& line) { return line.starts_with('+') && line.ends_with(" 2"); }); };
    expect(eventually(wrote, 60s)) << luban.how_it_stands();
    expect(eq(luban({"stop", "1"}).status, 0) && luban({"diff", "1"}).out.contains("log"));
    expect(eq(luban({"take", "1", "--yes"}).status, 0));
    const auto all = counted(log);
    expect(eq(all.wrong, "") && eq(all.term, 2) && all.last > 2) << all.wrong << read(log);
}};

// Whatever of luban ends in the middle, and whenever: of the two never both act, and the run goes on.
UTest Carrier__NothingThatEndsMeanwhileMakesTwo{"Carrier.NothingThatEndsMeanwhileMakesTwo", tag{"run"}, clause{"RUN-RENEW"}, [] {
    const Onward luban;
    const auto end_one = [&](std::string_view service) {
        if (const auto number = luban.service(service)) end_abruptly(std::to_string(number));
    };
    for (int round = 0; round < 10; ++round, std::this_thread::sleep_for(3s)) {    // one that ends too often is not started again
        const auto term = luban.of(1).term;
        auto how = luban.how({"renew", "1"});
        how.in = how.out = how.err = stdio::null;
        auto asked = process::spawn(how);
        expect(fatal(asked.has_value()));
        std::this_thread::sleep_for(std::chrono::milliseconds{round * 20});
        end_one(round % 2 == 0 ? "runs" : "bus");
        static_cast<void>(asked->wait_for(60s));
        // As the first or as the next: one of them goes on.
        const auto from = counted(luban.log).last;
        expect(fatal(eventually([&] { return counted(luban.log).last > from + 2 && luban.of(1).state == State::running && luban.of(1).next == 0; }, 120s)))
            << "round " << round << ", term " << term << luban.how_it_stands();
        const auto now = counted(luban.log);
        expect(fatal(eq(now.wrong, ""))) << "round " << round << ": " << now.wrong;
        expect(eq(static_cast<std::uint64_t>(now.term), luban.of(1).term)) << "round " << round << luban.how_it_stands();
    }
}};

// The bus ends once the program has done what it was asked, and its answer with it: that is not taken for one that did not.
UTest Carrier__AnAnswerThatIsLostIsNoRefusal{"Carrier.AnAnswerThatIsLostIsNoRefusal", tag{"run"}, clause{"RUN-RENEW"}, [] {
    const Onward luban;
    for (const std::string_view what : {"save", "begin"}) {
        const auto term = luban.of(1).term;
        std::ofstream{std::format("{}.ends-{}", luban.log.string(), what)} << luban.service("bus");
        const auto said = luban({"renew", "1"});
        expect(!fs::exists(std::format("{}.ends-{}", luban.log.string(), what))) << what << ": the bus ended in the middle of it";
        const auto now = luban.of(1);
        expect(fatal(now.state == State::running && now.term > term && now.next == 0 && now.saved.empty())) << what << ": " << said.err << luban.how_it_stands();
        expect(fatal(goes_on(luban.log, static_cast<int>(now.term)))) << what << luban.how_it_stands();
        expect(fatal(eq(counted(luban.log).wrong, ""))) << what << ": " << counted(luban.log).wrong;
    }
}};

// The manager ends in the moment in which it has a program go: whoever comes after it lets that one go, and what it saved is there.
UTest Carrier__WhatWasSavedOutlastsTheManager{"Carrier.WhatWasSavedOutlastsTheManager", tag{"run"}, clause{"RUN-RENEW"}, clause{"RUN-SLEEP"}, [] {
    const Onward luban;
    for (const std::string_view asked : {"renew", "sleep", "renew", "sleep"}) {
        std::this_thread::sleep_for(3s);    // one that ends too often is not started again
        const auto before  = luban.of(1);
        const auto manager = luban.service("runs");
        auto how = luban.how({std::string{asked}, "1"});
        how.in = how.out = how.err = stdio::null;
        auto asks = process::spawn(how);
        expect(fatal(asks.has_value()));
        // That it goes is written down before it is told so. Looked at without a rest: the moment is short.
        for (const auto end = std::chrono::steady_clock::now() + 20s; !read(luban.home.record(1)).contains("\"lies_down\"") && std::chrono::steady_clock::now() < end;) {}
        end_abruptly(std::to_string(manager));
        static_cast<void>(asks->wait_for(60s));
        if (asked == "sleep") {
            expect(fatal(stands(luban, State::asleep))) << luban.how_it_stands();
            expect(!luban.of(1).saved.empty()) << "what it saved is there" << luban.how_it_stands();
            expect(fatal(eq(luban({"wake", "1"}).status, 0)));
        }
        const auto goes_on = eventually([&] { return luban.of(1).state == State::running && luban.of(1).term > before.term && counted(luban.log).term > static_cast<int>(before.term); }, 60s);
        expect(fatal(goes_on)) << asked << luban.how_it_stands();
        // From where it was, and nothing twice.
        expect(fatal(eq(counted(luban.log).wrong, ""))) << asked << ": " << counted(luban.log).wrong;
    }
}};
