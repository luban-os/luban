// The record of a run: what is written is what is read, and its state changes only as it may.
import std;
import luban.run.record;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
namespace subos = luban::subos;

namespace {

Record full() {
    Record r {.id = 7, .parent = 3, .actor = "agent:omp-7;via=person:me", .agent = true, .path = "/usr/bin/omp",
              .arguments = {"omp", "-p", "ä\n"}, .work = "/work", .files = "original", .detached = true, .terminal = true,
              .environment = {.name = "agent", .places = {{.at = "/work", .from = "xfs:app", .write = true, .hidden = {".env"}, .read_only = {"tests"}},
                                                          {.at = "/usr", .from = "host:/usr"}},
                              .tools = {"xim:git"}, .devices = {"gpu"}, .network = subos::Network::named, .hosts = {"example.org"},
                              .isolation = subos::Isolation::kernel, .limits = {8ull << 30, 4, std::chrono::hours{2}},
                              .changes = subos::Changes::branch, .life = subos::Life::agent},
              .boundary = subos::Isolation::kernel,
              .notes = {{"unit", "may be incomplete", ""}},
              .branches = {{"/work", "sha256:1", 3}, {"/repository", "", std::nullopt}}, .shares = 2, .copies = {".gitconfig"},
              .keys = {"KEY"}, .tools = "/usr/bin", .elsewhere = {{"/work", "/kept/run-7/files"}}, .still = true, .outcome = Outcome::dropped,
              .undo = Undo{{{"/work", "refs/heads/main", "", "a1"}}, 40}, .going = true, .uncounted = true,
              .state = State::lost, .before = State::paused, .tried = true,
              .reference = "R;1", .belonging = "kept", .asked = 10, .started = 20, .over = 30,
              .ending = Ending{How::terminated, 9, {{"a", "b", "c"}}}, .term = 4, .next = 5, .given = 5, .again = {"omp", "--continue"}, .saved = "saved-5", .lies_down = true, .before_this = 7, .since = 25};
    return r;
}

const std::map<State, std::set<Happened>>& may() {
    using enum Happened;
    static const std::map<State, std::set<Happened>> all {
        {State::preparing, {started, found, slept, stop_asked, ended, not_told}},
        {State::running, {started, found, paused, slept, stop_asked, ended, not_told}},
        {State::paused, {started, found, resumed, slept, stop_asked, ended, not_told}},
        {State::asleep, {woken, stop_asked, ended}},
        {State::stopping, {started, found, slept, stop_asked, ended, not_told}},
        {State::ended, {}},
    };
    return all;
}

constexpr Happened kAll[] = {Happened::started, Happened::paused, Happened::resumed, Happened::slept, Happened::woken, Happened::stop_asked,
                             Happened::ended, Happened::not_told, Happened::found};

}  // namespace

UTest Record__WhatIsWrittenIsRead{"Record.WhatIsWrittenIsRead", tag{"run"}, clause{"RUN-RECORD"}, [] {
    const auto json = to_json(full());
    const auto back = read_record(Json::parse(json.dump()));
    expect(fatal(back.has_value())) << (back ? "" : back.error());
    expect(eq(to_json(*back), json));
    expect(eq(back->environment.limits.time->count(), 7200));
    expect(eq(back->environment.places.front().hidden, (std::vector<std::string>{".env"})));
    expect(back->branches == full().branches && back->outcome == Outcome::dropped && eq(back->shares.value_or(0), 2ull) && back->still && back->uncounted);
    expect(back->environment == full().environment && back->terminal && back->detached);
    expect(eq(back->term, 4u) && eq(back->next, 5u) && eq(back->coming(), 6u) && eq(Record{}.coming(), 2u) && eq(back->again, full().again) && eq(back->saved, "saved-5") && back->lies_down);
    expect(eq(back->copies, full().copies) && eq(back->keys, full().keys) && back->elsewhere == full().elsewhere && eq(back->tools, full().tools));
}};

// What a second taking moved is added to what the first had: each name goes back to where it was before both.
// A table of runs outlives the luban that wrote it: what this one has no field for is read over.
UTest Record__AFieldThatIsNoneIsReadOver{"Record.AFieldThatIsNoneIsReadOver", tag{"run"}, clause{"RUN-RECORD"}, [] {
    auto json = to_json(full());
    json["flow"] = {{"name", "sha256:1"}, {"may", {"irreversible@run.stop"}}};
    const auto back = read_record(Json::parse(json.dump()));
    expect(fatal(back.has_value())) << (back ? "" : back.error());
    expect(eq(to_json(*back), to_json(full())));
}};

UTest Record__WhatWasTakenGoesBackForAWhile{"Record.WhatWasTakenGoesBackForAWhile", tag{"run"}, clause{"RUN-TAKE-UNDONE"}, [] {
    Undo undo;
    undo.add({{"/a", "refs/heads/main", "1", "2"}, {"/a", "refs/stash", "", "s"}});
    undo.add({{"/a", "refs/heads/main", "2", "3"}, {"/a", "refs/stash", "", "t"}, {"/b", "refs/heads/main", "8", "9"}});
    expect(undo.names == std::vector<Undo::Name>{{"/a", "refs/heads/main", "1", "3"}, {"/a", "refs/stash", "", "s"}, {"/a", "refs/stash", "", "t"}, {"/b", "refs/heads/main", "8", "9"}});
    // The first moved nothing, and its person went on: to where they had it.
    Undo failed;
    failed.add({{"/a", "index", "t1", ""}, {"/a", "refs/heads/main", "1", "2"}});
    failed.add({{"/a", "index", "t2", ""}, {"/a", "refs/heads/main", "1b", "3"}});
    expect(failed.names == std::vector<Undo::Name>{{"/a", "index", "t2", ""}, {"/a", "refs/heads/main", "1b", "3"}});
    failed.add({{"/a", "index", "t3", ""}, {"/a", "refs/heads/main", "3", "4"}});
    expect(failed.names == std::vector<Undo::Name>{{"/a", "index", "t2", ""}, {"/a", "refs/heads/main", "1b", "4"}});
    auto r = full();
    expect(!r.can_be_undone(39) && !r.half_taken());
    r.outcome = Outcome::undecided;
    expect(r.half_taken() && r.can_be_undone(100)) << "one that was ended on its way goes back whenever that is";
    r.outcome = Outcome::taken;
    expect(r.can_be_undone(39) && !r.can_be_undone(40));
    r.undo->until = 0;
    expect(!r.can_be_undone(1));
}};

UTest Record__ItWaitsForAWordOnItsChanges{"Record.ItWaitsForAWordOnItsChanges", tag{"run"}, clause{"RUN-RECORD"}, [] {
    Record r {.id = 1, .state = State::running};
    expect(!r.waits());
    r.branches = {{"/work", "sha256:1", std::nullopt}};
    expect(!r.waits()) << "it goes on";
    r.state = State::ended;
    expect(r.waits());
    for (const auto known : {Outcome::none, Outcome::taken, Outcome::dropped}) {
        r.outcome = known;
        expect(!r.waits() && !r.decided_already()) << name_of(known);
    }
    // Nobody has to say so where all of it was to be forgotten, or where there never was anything.
    r.outcome = Outcome::undecided;
    r.ending  = Ending{How::returned, 0, {}};
    expect(r.waits() && !r.decided_already());
    r.environment.changes = subos::Changes::discard;
    expect(r.decided_already() == Outcome::dropped && !r.waits() && r.undecided()) << "what is left to do is nobody's to say";
    r.environment.changes = subos::Changes::branch;
    r.branches.front().began.clear();
    expect(r.decided_already() == Outcome::none);
    r.started = 1;
    expect(!r.decided_already()) << "it was started, and worked somewhere";
    r.ending = Ending{How::refused, 126, {}};
    expect(r.decided_already() == Outcome::none);
}};

UTest Record__WhatDoesNotReadIsSaid{"Record.WhatDoesNotReadIsSaid", tag{"run"}, clause{"RUN-RECORD"}, [] {
    const auto good = to_json(full());
    expect(!read_record(Json::array()).has_value());
    for (const auto& [name, value] : {std::pair<std::string, Json>{"run", "x"}, {"state", "dreaming"}, {"environment", {{"network", 4}}},
                                      {"environment", {{"places", {{{"at", 1}}}}}}, {"arguments", "omp"}, {"ending", {{"how", "?"}}}}) {
        auto bad = good;
        bad[name] = value;
        const auto read = read_record(bad);
        expect(fatal(!read.has_value())) << name;
        expect(read.error().contains(name)) << read.error();
    }
    auto none = good;
    none.erase("run");
    expect(!read_record(none).has_value());
}};

// Its limit of time is of all the time it had a program, and of no other.
UTest Record__WhileItSleepsNoTimeIsUsed{"Record.WhileItSleepsNoTimeIsUsed", tag{"run"}, clause{"RUN-SLEEP"}, [] {
    Record r {.id = 1, .state = State::running, .before_this = 1'000, .since = 5'000};
    expect(eq(r.carried(7'000), 3'000) && eq(r.carried(4'000), 1'000));
    expect(r.happen(Happened::slept) && r.active() && !r.carried());
    expect(eq(r.carried(9'000), 1'000));
}};

UTest Record__AStateChangesOnlyAsItMay{"Record.AStateChangesOnlyAsItMay", tag{"run"}, clause{"RUN-STATES"}, [] {
    for (const auto& [state, allowed] : may())
        for (const auto what : kAll) {
            Record r {.id = 1, .state = state};
            expect(eq(r.happen(what), allowed.contains(what))) << name_of(state) << " and " << static_cast<int>(what);
            if (!allowed.contains(what)) expect(eq(r.state, state)) << name_of(state);
        }
}};

UTest Record__ALostRunIsWhatItWasOnceFound{"Record.ALostRunIsWhatItWasOnceFound", tag{"run"}, clause{"RUN-STATES"}, [] {
    for (const auto state : {State::preparing, State::running, State::paused, State::stopping}) {
        Record r {.id = 1, .state = state};
        expect(r.happen(Happened::not_told) && r.happen(Happened::not_told));
        expect(eq(r.state, State::lost)) << "it is not taken for ended";
        expect(r.active());
        expect(r.happen(Happened::found));
        expect(eq(r.state, state));
    }
    // One that is asked to end stays asked, whatever is said of it meanwhile.
    Record r {.id = 1, .state = State::running};
    expect(r.happen(Happened::stop_asked) && r.happen(Happened::not_told) && r.happen(Happened::started));
    expect(eq(r.state, State::stopping));
    expect(r.happen(Happened::ended) && !r.happen(Happened::found) && !r.active());
}};

// Of many, each is told in a line: a record that reads, without what nobody reads there.
UTest Record__InALineItIsARecord{"Record.InALineItIsARecord", tag{"run"}, clause{"RUN-LIST"}, [] {
    Record r {.id = 7, .parent = 3, .actor = "program:x;via=person:me", .path = "/usr/bin/make.exe", .arguments = {"/usr/bin/make.exe", "-j", std::string(100, 'x')}, .work = "/w", .asked = 5, .started = 6};
    r.environment.name = "direct";
    r.belonging        = "grouped";
    expect(command_line(r).starts_with("make -j x"));
    const auto line = in_a_line(r, command_line(r));
    const auto read = read_record(line);
    expect(fatal(read.has_value()));
    expect(eq(read->id, 7u) && eq(*read->parent, 3u) && eq(read->actor, r.actor) && eq(read->started, 6) && eq(read->environment.name, "direct") && eq(read->belonging, "grouped"));
    expect(le(line["command"].get<std::string>().size(), 60uz) && !line.contains("work") && !line.contains("waits"));
    r.state = State::ended, r.ending = Ending{.how = How::returned, .status = 2}, r.branches = {{.at = "/w", .began = "1", .changed = 1, .marked = {}}};
    const auto over = in_a_line(r, "make");
    expect(over["waits"] == true && eq(read_record(over)->ending->status, 2));
}};

// What is cut to be shown in a line is still text: a letter is there whole or not at all.
UTest Record__WhatIsCutIsCutBetweenLetters{"Record.WhatIsCutIsCutBetweenLetters", tag{"run"}, clause{"RUN-RECORD"}, [] {
    const std::string text {"aä€𝄞ä€𝄞ä€𝄞"};
    for (std::size_t most = 3; most <= text.size() + 1; ++most) {
        const auto out = in_short(text, most);
        expect(out.size() <= most) << most;
        expect(!Json(out).dump(-1, ' ', false, Json::error_handler_t::replace).contains("\xef\xbf\xbd")) << most << ' ' << out;
    }
    expect(eq(in_short(text, text.size()), text) && eq(in_short("one\ntwo", 20), std::string{"one..."}));
    expect(eq(begin_of("项目项目", 7), std::string_view{"项目"}) && eq(begin_of("项目", 6), std::string_view{"项目"}) && begin_of("项目", 2).empty());
    expect(is_text("") && is_text(text) && !is_text("a\xff" "b") && !is_text(std::string_view{text}.substr(0, 2)));
}};

UTest Record__AMachineHasNoNetworkOfThisSystems{"Record.AMachineHasNoNetworkOfThisSystems", tag{"run"}, clause{"RUN-NETWORK"}, [] {
    using subos::Kernel, subos::Network;
    // Each host is asked for; by a proxy where the environment has no network card.
    for (const auto& [kernel, network, asks, by] : {std::tuple{Kernel::outer, Network::none, false, false}, {Kernel::outer, Network::named, true, true}, {Kernel::outer, Network::all, false, false},
                                                    {Kernel::own_linux, Network::none, false, false}, {Kernel::own_linux, Network::named, true, false}, {Kernel::own_linux, Network::all, true, false}})
        expect(eq(asks_for_hosts({.kernel = kernel, .network = network}), asks) && eq(by_a_proxy({.kernel = kernel, .network = network}), by));
}};
