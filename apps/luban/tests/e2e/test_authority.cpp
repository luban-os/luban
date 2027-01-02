// Who may do what to a system: what is not one's own is asked of the owner, who answers when they come to it, or of one
// the owner let answer; the admin may nearly all its owner may; nobody answers for themselves, nobody starts one that may
// do more; whoever sees what runs may stop it, and anybody may stop everything.
import std;
import luban.test;
import mcpplibs.mtest;
import mcpplibs.os.env;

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

// What a run changed on its branch: a person's own run, or one a long-running run asked for.
RunId changed_in(const Luban& luban, const fs::path& app, std::vector<std::string> steps) {
    Words words {"run", "--branch", "--"};
    words.append_range(agent("does", std::move(steps)));
    auto how = luban.how(words);
    how.cwd = app;
    const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(done.has_value() && eq(done->status.shell_code(), 0))) << (done ? done->err : "");
    return luban.runs(true).rbegin()->first;
}

// An answer as a line, whichever side it has.
std::string said(const std::expected<Json, luban::Problems>& answer) { return answer ? answer->dump() : luban::text_of(answer.error()); }

// What the manager answers the person, who may ask in the place of a run.
auto in_place_of(const luban::Outside& outside, RunId asker) {
    return [&outside, asker](std::string_view verb, RunId of, Json with = Json::object()) mutable {
        with["run"] = of;
        with["for"] = asker;
        return const_cast<luban::Outside&>(outside).ask(verb, with);
    };
}

}  // namespace

// One yes for a taking is one taking: what merges and writes goes on from `meet`, and after the writing only that it
// was taken.
UTest Authority__OneYesIsOneTaking{"Authority.OneYesIsOneTaking", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    const Luban luban;
    const auto  app = luban.here / "app", ready = luban.here / "ready", over = luban.here / "over";
    write(app / "file", "original\n");
    Words parent {"run", "--agent", "--branch", "--", };
    Words child {"luban", "run", "--branch", "--"};
    child.append_range(agent("does", {"write", "file", "of the child\n"}));
    child.append_range(Words{";", "say", ready.string(), ";", "await", over.string()});
    parent.append_range(agent("does", std::move(child)));
    auto how = luban.how(parent);
    how.cwd  = app;
    how.in = how.out = how.err = stdio::null;
    auto works = process::spawn(how);
    expect(fatal(works.has_value() && eventually([&] { return fs::exists(ready); }, 60s)));
    const auto all   = luban.runs(true);
    const auto inner = std::ranges::find_if(all, [](const auto& r) { return r.second.parent.has_value(); });
    expect(fatal(inner != all.end()));
    const auto of = inner->first, asker = *inner->second.parent;
    write(luban.home.root / "may.toml", "cap = \"external\"\n");
    auto manager = luban::Outside::manager(luban.home);
    expect(fatal(manager.has_value()));
    auto ask = in_place_of(*manager, asker);
    // That it comes into one's own hands is no act: the parts are what is asked about, once.
    const auto yourself = ask("bring", of);
    expect(fatal(yourself.has_value() && yourself->value("yourself", false))) << said(yourself);
    const auto asked = ask("meet", of);
    expect(fatal(!asked.has_value() && luban::question_in(asked.error())));
    expect(eq(luban({"allow", std::to_string(*luban::question_in(asked.error()))}).status, 0));
    const auto met = ask("meet", of);
    expect(fatal(met.has_value())) << said(met);
    const Json joins {{"ours", met->at("ours")}, {"theirs", met->at("theirs")}, {"settled", {{"ours", Json::array()}, {"theirs", Json::array()}, {"made", Json::array()}}}};
    const auto merged = ask("merge", of, joins);
    expect(fatal(merged.has_value())) << said(merged);
    const Json writes {{"ours", met->at("ours")}, {"merged", merged->at("merged")}};
    const auto written = ask("write", of, writes);
    expect(fatal(written.has_value())) << said(written);
    for (const auto& [verb, with] : {std::pair{"merge", &joins}, std::pair{"write", &writes}}) {
        const auto again = ask(verb, of, *with);
        expect(!again.has_value() && luban::question_in(again.error())) << verb << " after the writing is another taking";
    }
    const auto decided = ask("decide", of, {{"outcome", "taken"}});
    expect(decided.has_value() && luban.of(of).outcome == luban::Outcome::taken) << said(decided);
    write(over, ".");
    static_cast<void>(works->wait());
}};

// What is written is what was made for this taking: who may take what one run changed names no other version, and writes it once.
UTest Authority__OnlyWhatWasMadeForItIsWritten{"Authority.OnlyWhatWasMadeForItIsWritten", tag{"authority"}, clause{"RUN-TAKE"}, [] {
    const Luban luban;
    const auto  app = luban.here / "app";
    write(app / "file", "original\n");
    const auto one = changed_in(luban, app, {"write", "one", "1\n"}), two = changed_in(luban, app, {"write", "two", "2\n"});
    auto manager = luban::Outside::manager(luban.home);
    expect(fatal(manager.has_value()));
    const auto ask = [&](std::string_view verb, RunId of, Json with = Json::object()) {
        with["run"] = of;
        return manager->ask(verb, with);
    };
    const auto refused = [](const auto& answer) { return !answer.has_value() && luban::text_of(answer.error()).contains("is taken by nobody now, or another taking of it began since"); };
    const auto met = ask("meet", one), other = ask("meet", two);
    expect(fatal(met.has_value() && other.has_value())) << said(met) << said(other);
    const auto joins  = [&](const Json& theirs) { return Json{{"ours", met->at("ours")}, {"theirs", theirs}, {"settled", {{"ours", Json::array()}, {"theirs", Json::array()}, {"made", Json::array()}}}}; };
    const auto writes = [&](const Json& merged) { return Json{{"ours", met->at("ours")}, {"merged", merged}}; };
    // Not before anything was merged, not what another run did, and not the run's own version unmerged.
    expect(refused(ask("write", one, writes(met->at("theirs")))));
    expect(refused(ask("merge", one, joins(other->at("theirs")))));
    const auto merged = ask("merge", one, joins(met->at("theirs")));
    expect(fatal(merged.has_value())) << said(merged);
    for (const auto& version : {other->at("theirs"), met->at("theirs"), met->at("ours")}) expect(refused(ask("write", one, writes(version))));
    expect(!fs::exists(app / "one") && !fs::exists(app / "two"));
    expect(ask("write", one, writes(merged->at("merged"))).has_value());
    expect(eq(read(app / "one"), std::string{"1\n"}) && !fs::exists(app / "two"));
    // It is written once, and whoever asks again is told what came of it. It is over then, and nothing more is made for it.
    write(app / "one", "worked on since\n");
    expect(ask("write", one, writes(merged->at("merged"))).has_value() && eq(read(app / "one"), std::string{"worked on since\n"}));
    expect(refused(ask("merge", one, joins(met->at("theirs")))));
}};

// A yes for taking one way is none for another: the ways stand beside each other.
UTest Authority__AYesForOneWayOfTakingIsNoneForAnother{"Authority.AYesForOneWayOfTakingIsNoneForAnother", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    const Luban luban;
    const auto  app = luban.here / "app";
    write(app / "file", "original\n");
    const auto of = changed_in(luban, app, {"write", "file", "of the run\n"});
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    write(luban.home.root / "may.toml", "grants = [\"agent:dev=read#runs\"]\n");
    Words as_dev {"run", "--as", "dev", "--"};
    as_dev.append_range(agent("count", {(luban.here.parent_path() / "dev").string()}));
    auto how = luban.how(as_dev);
    how.in = how.out = how.err = stdio::null;
    auto works = process::spawn(how);
    RunId asker = 0;
    expect(fatal(works.has_value() && eventually([&] {
        for (const auto& [id, r] : luban.runs(false))
            if (r.actor.contains("agent:dev")) asker = id;
        return asker != 0;
    })));
    auto manager = luban::Outside::manager(luban.home);
    expect(fatal(manager.has_value()));
    auto ask = in_place_of(*manager, asker);
    const auto plain = ask("bring", of);
    expect(fatal(!plain.has_value() && luban::question_in(plain.error())));
    expect(eq(luban({"allow", std::to_string(*luban::question_in(plain.error()))}).status, 0));
    // What was let is not what would overwrite what the person has; nor the parts, where the asker chooses the way.
    for (const auto& way : {Json{{"theirs", true}, {"ignored", true}}, Json{{"ignored", true}}, Json{{"marks", true}}}) {
        const auto other = ask("bring", of, way);
        expect(!other.has_value() && luban::question_in(other.error())) << way.dump() << said(other);
    }
    expect(eq(read(app / "file"), "original\n") && luban.of(of).outcome == luban::Outcome::undecided);
    const auto again = ask("bring", of);
    expect(again.has_value() && eq(again->value("status", -1), 0) && eq(read(app / "file"), "of the run\n")) << said(again);
    static_cast<void>(luban({"stop", "--now", std::to_string(asker)}));
}};

// What a run changed is taken or dropped, as whoever decides says: another word decides nothing.
UTest Authority__AWordThatIsNoDecisionDropsNothing{"Authority.AWordThatIsNoDecisionDropsNothing", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    const Luban luban;
    const auto  app = luban.here / "app";
    write(app / "file", "original\n");
    const auto of = changed_in(luban, app, {"write", "file", "of the run\n"});
    auto manager = luban::Outside::manager(luban.home);
    expect(fatal(manager.has_value()));
    for (const auto* word : {"none", "kept", ""}) {
        const auto said_to = manager->ask("decide", {{"run", of}, {"outcome", word}});
        expect(!said_to.has_value() && luban::text_of(said_to.error()).contains("is none of them")) << word << ' ' << said(said_to);
    }
    expect(luban.of(of).waits() && luban({"diff", std::to_string(of)}).out.contains("file"));
    const auto dropped = manager->ask("decide", {{"run", of}, {"outcome", "dropped"}});
    expect(dropped.has_value() && luban.of(of).outcome == luban::Outcome::dropped) << said(dropped);
}};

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
    expect(eq(luban({"allow", "2", "--for", "1h"}).status, 0) && luban({"may"}).out.contains("for another"));
    expect(eq(asks(luban, "admin", another).status, 0) && !fs::exists(luban.home.agents() / "dev"));
}};

// What has two sides here an agent that looks after the system sees, and asks before it chooses; one that does not is told of nothing.
UTest Authority__AnAgentAsksBeforeItChoosesASide{"Authority.AnAgentAsksBeforeItChoosesASide", tag{"authority"}, clause{"RUN-TRADEOFF"}, clause{"RUN-ADMIN-MAY"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    const Words chooses {"tradeoff", "set", "xfs.age", "2d"};
    const auto  now = [&] { return Json::parse(luban({"tradeoff", "xfs.age", "--json"}).out, nullptr, false); };
    for (const Words& asked : {Words{"tradeoff"}, chooses}) {
        const auto dev = asks(luban, "dev", asked);
        expect(ne(dev.status, 0) && ne(dev.status, kAsked) && dev.err.contains("is not there for whoever asks")) << dev.out << dev.err;
    }
    const auto sees = asks(luban, "admin", {"tradeoff"});
    expect(eq(sees.status, 0) && sees.out.contains("xfs.age")) << sees.err;
    const auto first = asks(luban, "admin", chooses);
    expect(eq(first.status, kAsked) && eq(now().value("is", std::string{}), "7d")) << first.out << first.err;
    const auto waits = luban({"may"});
    expect(waits.out.contains("have the trade-off xfs.age be 2d, which is 7d")) << waits.out;
    expect(eq(luban({"allow", "1"}).status, 0) && eq(asks(luban, "admin", chooses).status, 0));
    const auto told = now();
    expect(eq(told.value("is", std::string{}), "2d") && told.value("by", std::string{}).starts_with("agent:admin") && luban({"tradeoff", "xfs.age"}).out.contains("agent admin")) << told.dump();
    expect(luban({"events"}).out.contains("the trade-off xfs.age is 2d, by agent:admin")) << luban({"events"}).out;
}};

// Several of them in one request are one question, which says all of them; a yes lets each once, and a no is for each.
UTest Authority__ARunThatWaitsForAnAnswerSaysSo{"Authority.ARunThatWaitsForAnAnswerSaysSo", tag{"authority"}, clause{"RUN-DOING"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "spare"}).status, 0));
    RunId id = 0;
    auto  asks = luban.start({"--as", "admin"}, agent("does", {"tries", "agent", "rm", "--yes", "spare", ";", "await", (luban.here / "never").string()}), id);
    const auto shown = [&](const std::string& run) { return Json::parse(luban({"show", run, "--json"}).out, nullptr, false); };
    const auto number = std::to_string(id);
    expect(fatal(eventually([&] { return shown(number).value("doing", Json::object()).value("is", std::string{}) == "asks"; }, 20s))) << luban({"show", number}).out;
    const auto said = shown(number);
    expect(eq(said["doing"]["question"], 1) && eq(said["doing"]["run"], id) && eq(said["next"][0]["request"], Json({"luban", "show", "question/1"}))) << said.dump();
    const auto text = luban({"show", number}).out;
    expect(text.substr(0, text.find('\n')).contains("It waits for an answer to question 1")) << text;
    // Once it is answered the run is on its own again.
    expect(eq(luban({"deny", "1"}).status, 0) && shown(number)["doing"]["is"] != "asks");
    expect(eq(luban({"stop", number}).status, 0));
}};

UTest Authority__SeveralAreOneQuestion{"Authority.SeveralAreOneQuestion", tag{"authority"}, clause{"RUN-QUESTIONS"}, clause{"RUN-SEVERAL"}, [] {
    const Luban luban;
    const auto  app = luban.here / "app";
    write(app / "file", "original\n");
    std::vector<RunId> ids;
    for (const auto* name : {"one", "two", "three", "four", "five"}) ids.push_back(changed_in(luban, app, {"write", name, "1\n"}));
    const auto drops = [&](std::initializer_list<std::size_t> which, Words more = {}) {
        Words words {"drop", "--yes"};
        for (const auto i : which) words.push_back(std::to_string(ids[i]));
        words.append_range(more);
        return asks(luban, "admin", words);
    };
    const auto is    = [&](std::size_t i) { return luban.of(ids[i]).outcome; };
    const auto first = drops({0, 1, 2}), again = drops({2, 0, 1}, {"--json"});
    const auto all   = questions(luban);
    expect(eq(first.status, kAsked) && first.err.contains("question 1") && eq(again.status, kAsked)) << first.err << again.out;
    expect(fatal(eq(all.size(), 1uz))) << all.dump();
    expect(eq(all[0]["places"].size(), 3uz) && all[0]["what"].get<std::string>().contains("drop 3 runs") && is(0) == luban::Outcome::undecided) << all.dump();
    expect(eq(Json::parse(again.out, nullptr, false).value("question", 0), 1)) << again.out;
    expect(eq(luban({"allow", "1"}).status, 0));
    luban.end("runs");    // the answer is there after the manager went
    // One of them by itself has its part of the answer, and the others have theirs; none has it twice.
    expect(eq(drops({1}).status, 0) && is(1) == luban::Outcome::dropped && is(0) == luban::Outcome::undecided);
    const auto rest = drops({0, 2});
    expect(eq(rest.status, 0) && is(0) == luban::Outcome::dropped && is(2) == luban::Outcome::dropped && std::ranges::none_of(questions(luban), [](const Json& q) { return q["state"] == "waits"; })) << rest.out << rest.err;
    // A no to both is one to each.
    expect(eq(drops({3, 4}).status, kAsked) && eq(luban({"deny", "2"}).status, 0));
    const auto alone = drops({3}), both = drops({4, 3});
    expect(eq(alone.status, 1) && alone.err.contains("was denied: question 2") && eq(both.status, 1) && both.err.contains("was denied: question 2") && is(3) == luban::Outcome::undecided && is(4) == luban::Outcome::undecided) << alone.err << both.err;
    // One that cannot be is no part of a question, and is told by itself.
    expect(eq(luban({"allow", "2"}).status, 0));
    const auto mixed = drops({3, 4}, {"999", "--json"});
    const auto told  = Json::parse(mixed.out, nullptr, false);
    expect(eq(told["done"].size(), 2uz) && eq(told["failed"].size(), 1uz) && eq(told["failed"][0]["run"], 999) && is(3) == luban::Outcome::dropped) << mixed.out << mixed.err;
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

// A yes that lasts is for the same again, also where whoever asks finds programs in one more place by then.
UTest Authority__AYesThatLastsIsForTheSameAgain{"Authority.AYesThatLastsIsForTheSameAgain", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    Words beside {"run", "--beside", "--"};
    beside.append_range(agent("exit", {"0"}));
    expect(eq(asks(luban, "dev", beside).status, kAsked) && eq(luban({"allow", "1", "--always"}).status, 0));
    const auto same = asks(luban, "dev", beside);
    expect(eq(same.status, 0)) << same.err;
    auto places = os::env::search_path();
    places.push_back(luban.here);
    luban.more = {{"PATH", os::env::join_list(places)}};
    const auto later = asks(luban, "dev", beside);
    expect(eq(later.status, 0)) << later.err;
}};

// All that lasts is in one list, whoever let it, and is taken back by the word it has there.
UTest Authority__WhatLastsIsInOneList{"Authority.WhatLastsIsInOneList", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    const Luban luban;
    Works one{luban};
    const auto file    = luban.home.root / "may.toml";
    const auto lasting = [&] { return Json::parse(luban({"may", "--json"}).out, nullptr, false).value("lasting", Json::array()); };
    const auto of      = [&](std::string_view who, std::string_view by) {
        for (const auto& g : lasting())
            if (g["who"].get<std::string>().starts_with(who) && g["by"] == by) return g;
        return Json(nullptr);
    };
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    // What goes with being the admin is there without a word, is no answer's to take back, and says what is.
    const auto admins = of("agent:admin", "luban");
    expect(admins.is_object() && eq(admins["asks_first"][0], "run.beside") && !admins.contains("back") && admins["instead"].get<std::string>().contains("[admin]")) << admins.dump();
    const auto luban_s = luban({"deny", admins.value("word", std::string{"g000000"})});
    expect(ne(luban_s.status, 0) && luban_s.err.contains("luban's own") && luban_s.err.contains("may = \"none\"")) << luban_s.err;
    // One a person wrote, and one that is an answer: when each was used last is known, after another start as well.
    write(file, "# mine\ngrants = [\n  \"agent:dev=reversible@run.pause#runs\",   # only for now\n  \"agent:spare=read#runs\",\n]\n");
    const auto before = Json::parse(luban({"may", "--json"}).out);
    expect(eq(before["given"].size(), 4uz) && eq(before["lasting"].size(), 4uz)) << before.dump();
    expect(!of("agent:dev", "may.toml").contains("used") && eq(asks(luban, "dev", {"pause", one.number()}).status, 0) && of("agent:dev", "may.toml").value("used", 0ll) > 0);
    Words beside {"run", "--beside", "--"};
    beside.append_range(agent("exit", {"0"}));
    expect(eq(asks(luban, "dev", beside).status, kAsked) && eq(luban({"allow", "1"}).status, 0) && of("agent:dev", "answer").is_null()) << "once is not for longer";
    expect(eq(asks(luban, "dev", beside).status, 0) && eq(asks(luban, "dev", beside).status, kAsked) && eq(luban({"allow", "2", "--for", "2h"}).status, 0));
    expect(eq(asks(luban, "dev", beside).status, 0) && of("agent:dev", "answer").value("used", 0ll) > 0);
    expect(eq(luban({"services", "restart", "runs"}).status, 0));
    const auto answer = of("agent:dev", "answer"), written = of("agent:dev", "may.toml");
    expect(eq(answer["word"], "2") && eq(answer["back"], Json({"luban", "deny", "2"})) && answer.value("until", 0ll) > answer.value("used", 0ll) && answer.value("used", 0ll) >= answer.value("since", 0ll)) << answer.dump();
    expect(written.value("used", 0ll) > 0 && eq(written["verbs"], Json({"run.pause"})) && eq(written["places"], Json({"runs"}))) << written.dump();
    const auto told = luban({"may"}).out;
    expect(told.contains("for another") && told.contains(written["word"].get<std::string>()) && told.contains("reversible: run.pause, at runs")) << told;
    // An agent finds its own there, and takes back none of them.
    const auto its = Json::parse(asks(luban, "dev", {"may", "--json"}).out)["lasting"];
    expect(eq(its.size(), 2uz) && std::ranges::all_of(its, [](const Json& g) { return g["who"].get<std::string>().starts_with("agent:dev"); })) << its.dump();
    const auto word = written["word"].get<std::string>();
    expect(ne(asks(luban, "dev", {"deny", word}).status, 0) && of("agent:dev", "may.toml").is_object());
    // Taken back it is gone out of the file, which is otherwise as it was; and what it let is not let any more.
    const auto back = Json::parse(luban({"deny", word, "--json"}).out, nullptr, false);
    expect(eq(back.value("state", std::string{}), "taken back") && eq(read(file), "# mine\ngrants = [\n  \"agent:spare=read#runs\",\n]\n")) << back.dump();
    expect(eq(asks(luban, "dev", {"resume", one.number()}).status, 1) && of("agent:dev", "may.toml").is_null() && ne(luban({"deny", word}).status, 0));
    expect(eq(luban({"deny", "2"}).status, 0) && of("agent:dev", "answer").is_null());
    const auto denied = asks(luban, "dev", beside);
    expect(ne(denied.status, 0) && denied.err.contains("was denied")) << denied.status << denied.err;
    // What a run was started with is there for as long as it runs.
    Words with {"run", "--detach", "--as", "dev", "--may", "read#runs", "--"};
    with.append_range(agent("count", {(luban.here / "other").string()}));
    const auto started = luban(with);
    const auto handed  = of("agent:dev", "whoever started it");
    expect(eq(started.status, 0) && handed.contains("run") && eq(handed["back"][1], "stop")) << started.err << handed.dump();
    const auto runs_on = luban({"deny", handed.value("word", std::string{"g000000"})});
    expect(ne(runs_on.status, 0) && runs_on.err.contains("ends with it")) << runs_on.err;
    if (handed.contains("run")) static_cast<void>(luban({"stop", "--now", std::to_string(handed["run"].get<int>())}));
    expect(of("agent:dev", "whoever started it").is_null());
}};

// Whoever shows a question takes it away when nobody has to look at it any more: its run has ended, or the time it was let for.
UTest Authority__AQuestionThatIsOverIsAnEvent{"Authority.AQuestionThatIsOverIsAnEvent", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    const Luban luban;
    const auto over = [&](int question) {
        return std::ranges::count_if(Json::parse(luban({"events", "--json"}).out)["events"], [&](const Json& e) { return e["kind"] == "question over" && e["place"] == std::format("questions/{}", question); });
    };
    Words beside {"run", "--beside", "--"}, without_a_name {"run", "--agent", "--"};
    beside.append_range(agent("exit", {"0"}));
    without_a_name.append_range(agent("ask", beside));
    expect(eq(luban(without_a_name).status, kAsked) && eventually([&] { return over(1) == 1; }) && questions(luban).empty()) << luban({"events"}).out;
    // One of an agent that has a name stays: it asks again.
    expect(eq(luban({"agent", "new", "dev"}).status, 0) && eq(asks(luban, "dev", beside).status, kAsked));
    expect(eq(over(2), 0) && eq(luban({"allow", "2", "--for", "1s"}).status, 0));
    expect(eventually([&] { return over(2) == 1; }) && luban({"events"}).out.contains("question 2 is over, as the time it was let for has passed")) << luban({"events"}).out;
    // Once, also where another manager looks; and what is asked again then is another question.
    expect(eq(luban({"services", "restart", "runs"}).status, 0) && eq(asks(luban, "dev", beside).status, kAsked));
    std::this_thread::sleep_for(1500ms);
    expect(eq(over(2), 0) && eq(over(3), 0));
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

// What lasts is the owner's to give, or the admin's in the kinds the owner said with an answer; and then it ends by itself.
UTest Authority__TheAdminGivesWhatItWasLeft{"Authority.TheAdminGivesWhatItWasLeft", tag{"authority"}, clause{"RUN-ADMIN-GIVES"}, clause{"RUN-ANSWERS"}, [] {
    const Luban luban;
    for (const auto* name : {"dev", "one", "two", "three"}) expect(eq(luban({"agent", "new", name}).status, 0));
    // It sees the others, and what it changes of them is asked for.
    write(luban.home.root / "may.toml", "grants = [\"agent:dev=read#agents\"]\n");
    const auto tells = [&](std::string to) { return asks(luban, "dev", {"agent", "set", std::move(to), "--tick", "2h"}); };
    const auto shown = [&](std::string id) { return Json::parse(luban({"may", std::move(id), "--json"}).out, nullptr, false); };
    const auto all   = [&] { return Json::parse(luban({"may", "--json"}).out, nullptr, false); };
    const auto first = tells("one");
    expect(eq(first.status, kAsked) && !shown("1").contains("like")) << "the first of its kind is asked and no more" << first.status << first.out << first.err;
    // Nothing was left to it yet: it lets nothing for longer, and the owner is told that it would.
    const auto early = asks(luban, "admin", {"allow", "1", "--for", "1d"});
    expect(eq(early.status, 1) && early.err.contains("the owner is told") && eq(shown("1").value("proposed", 0), 86400)) << early.err;
    expect(luban({"may"}).out.contains("luban allow 1 --for 24h")) << luban({"may"}).out;
    expect(eq(luban({"allow", "1"}).status, 0) && eq(tells("one").status, 0));
    // The second time the answer may be more.
    expect(eq(tells("two").status, kAsked));
    expect(eq(shown("2").value("like", std::string{}), "reversible@agent.set#agents") && luban({"may"}).out.contains("luban allow 2 --admin")) << shown("2").dump();
    expect(ne(asks(luban, "admin", {"allow", "2", "--admin"}).status, 0)) << "that is nobody's to say but the owner's";
    expect(eq(luban({"allow", "2", "--admin"}).status, 0) && eq(all()["gives"].size(), 1uz));
    expect(eq(tells("three").status, kAsked));
    const auto given = asks(luban, "admin", {"allow", "3", "--always"});
    expect(eq(given.status, 0)) << given.err;
    for (int i = 0; i < 2; ++i) expect(eq(tells("three").status, 0)) << i;
    const auto lasting = all()["lasting"];
    const auto its     = std::ranges::find_if(lasting, [](const Json& g) { return g.value("by", std::string{}) == "admin"; });
    expect(fatal(its != lasting.end())) << lasting.dump();
    expect(its->contains("until") && eq(its->value("unused", 0), 7 * 86400)) << "it has an end, and one where it is not used";
    // It takes back what it gave, and nothing of the owner's.
    expect(eq(asks(luban, "admin", {"deny", "3"}).status, 0) && ne(tells("three").status, 0));
    expect(eq(luban({"allow", "3", "--always"}).status, 0) && ne(asks(luban, "admin", {"deny", "3"}).status, 0) && eq(tells("three").status, 0));
    // Never for itself.
    expect(eq(asks(luban, "admin", {"agent", "rm", "--yes", "one"}).status, kAsked) && ne(luban({"allow", "4", "--admin"}).status, 0) && ne(asks(luban, "admin", {"allow", "4"}).status, 0));
    // The kind is taken back by its word.
    const auto word = all()["gives"][0]["word"].get<std::string>();
    expect(eq(luban({"deny", word}).status, 0) && !all().contains("gives"));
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
    // It takes back what it took as it took it.
    const auto undone = asks(luban, "admin", {"take", "--undo", "--yes", std::to_string(first)}, direct);
    expect(eq(undone.status, 0) && !fs::exists(app / "first") && luban.of(first).outcome == luban::Outcome::undecided && questions(luban).empty()) << undone.out << undone.err;
    const Words drops {"drop", "--yes", std::to_string(second)};
    const auto  dropped = asks(luban, "admin", drops, direct);
    expect(eq(dropped.status, kAsked) && luban.of(second).outcome == luban::Outcome::undecided) << dropped.err;
    // A program beside its environment has all a person may: that is asked for as well.
    const auto marks = luban.here / "marks";
    Words      beside {"run", "--beside", "--"};
    beside.append_range(agent("mark", {marks.string()}));
    const auto asked = asks(luban, "admin", beside);
    expect(eq(asked.status, kAsked) && asked.err.contains("beside") && size_of(marks) == 0u) << asked.err;
    expect(eq(luban({"allow", "1"}).status, 0) && eq(asks(luban, "admin", drops, direct).status, 0) && luban.of(second).outcome == luban::Outcome::dropped);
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

// What somebody lets is what they read, all of it, and nothing else that is asked for in its place.
UTest Authority__AnAnswerLetsWhatWasRead{"Authority.AnAnswerLetsWhatWasRead", tag{"authority"}, clause{"RUN-QUESTIONS"}, clause{"RUN-BESIDE"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    const auto starts = [&](Words options, Words program) {
        options.insert(options.begin(), "run");
        options.push_back("--");
        options.append_range(program);
        return asks(luban, "dev", options);
    };
    const auto first = starts({"--beside"}, agent("does", {"variable", "RUN_TEST", ";", "where"}));
    expect(eq(first.status, kAsked) && first.err.contains("does variable RUN_TEST \";\" where") && first.err.contains("may do all that its owner may")) << first.err;
    const auto one = luban({"may", "1"});
    expect(eq(one.status, kAsked) && one.out.contains("network") && one.out.contains("program") && !luban({"may"}).out.contains("network")) << one.out;
    // Nothing in a word moves what stands beside it on whoever's terminal it is read.
    const auto moves = starts({"--beside"}, agent("does", {"write", "x", "a\x1b[2K\rstart true"}));
    expect(moves.err.contains("\\u001b[2K\\r") && !moves.err.contains('\x1b')) << moves.err;
    expect(eq(starts({}, agent("does", {"write", "x", "a\x1b[2K"})).status, 0));
    const auto shown = luban({"show", std::to_string(luban.runs(true).rbegin()->first)});
    expect(shown.out.contains("a\\x1b[2K") && !shown.out.contains('\x1b')) << shown.out;
    // What nobody would read to its end is not asked; what is let anyway is not held to that.
    const auto much = starts({"--beside"}, agent("does", {"write", "x", std::string(6000, 'x')}));
    expect(eq(much.status, 125) && much.err.contains("nobody reads more")) << much.err;
    expect(eq(starts({}, agent("does", {"write", "x", std::string(6000, 'x')})).status, 0));
    // It has the variables of the system it is started in, and not those of whoever asked: one of them can be a program.
    expect(eq(luban({"allow", "1"}).status, 0));
    const auto runs = starts({"--beside"}, agent("does", {"variable", "RUN_TEST", ";", "where"}));
    expect(eq(runs.status, 0) && runs.out.contains("unset")) << runs.out << runs.err;
    expect(starts({}, agent("does", {"variable", "RUN_TEST"})).out.contains("given"));
    // Of its own as well, where that is asked about.
    write(luban.home.root / "may.toml", "cap = \"external\"\n");
    const auto mark = luban.here / "mark";
    expect(eq(starts({}, agent("exit", {"0"})).status, kAsked) && eq(luban({"allow", "3"}).status, 0));
    expect(eq(starts({}, agent("mark", {mark.string()})).status, kAsked) && !fs::exists(mark)) << "that was not what was let";
    expect(eq(starts({}, agent("exit", {"0"})).status, 0));
}};

// What is written down can always be written, whatever a program was told, and what was not written did not happen.
UTest Authority__WhatWasNotWrittenDidNotHappen{"Authority.WhatWasNotWrittenDidNotHappen", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    const Luban luban;
    const auto  app = luban.here / "app";
    write(app / "file", "original\n");
    // Longer than a line shows of it, and cut there between the two bytes of a letter where bytes are counted.
    std::string odd {"a"};
    for (int i = 0; i < 100; ++i) odd += "ä";
    const auto of = changed_in(luban, app, {"write", "file", odd});
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    write(luban.home.root / "may.toml", "grants = [\"agent:dev=read#runs\"]\n");
    Words as_dev {"run", "--as", "dev", "--"};
    as_dev.append_range(agent("count", {(luban.here.parent_path() / "dev").string()}));
    auto how = luban.how(as_dev);
    how.in = how.out = how.err = stdio::null;
    auto works = process::spawn(how);
    RunId asker = 0;
    expect(fatal(works.has_value() && eventually([&] {
        for (const auto& [id, r] : luban.runs(false))
            if (r.actor.contains("agent:dev")) asker = id;
        return asker != 0;
    })));
    const auto bring = [&](Json with = Json::object()) {
        auto manager = luban::Outside::manager(luban.home);
        expect(fatal(manager.has_value()));
        return in_place_of(*manager, asker)("bring", of, std::move(with));
    };
    const auto asked = bring();
    expect(fatal(!asked.has_value() && luban::question_in(asked.error()))) << said(asked);
    luban.end("runs");
    expect(fatal(eq(questions(luban).size(), 1uz))) << "the question is there for the manager that comes after";

    const auto file = luban.home.root / "authority.json", aside = luban.home.root / "authority.aside";
    const auto block = [&] {
        fs::rename(file, aside);
        fs::create_directory(file);
    };
    const auto unblock = [&] {
        fs::remove(file);
        fs::rename(aside, file);
    };
    const auto cannot = [](const auto& answer) {
        return !answer.has_value() && !luban::question_in(answer.error()) && luban::text_of(answer.error()).contains("cannot be written, and nothing is done");
    };
    block();
    for (const auto* word : {"allow", "deny"}) {
        const auto refused = luban({word, "1"});
        expect(ne(refused.status, 0) && refused.err.contains("cannot be written, and nothing is done")) << word << refused.out << refused.err;
    }
    const auto other = bring({{"theirs", true}});
    expect(cannot(other)) << said(other);
    expect(eq(questions(luban).size(), 1uz) && eq(questions(luban)[0].value("state", std::string{}), std::string{"waits"}));
    unblock();
    expect(eq(luban({"allow", "1"}).status, 0));
    // A yes for one time is not used up by a time that cannot be counted.
    block();
    const auto uncounted = bring();
    expect(cannot(uncounted) && eq(read(app / "file"), std::string{"original\n"})) << said(uncounted);
    unblock();
    const auto brought = bring();
    expect(brought.has_value() && eq(read(app / "file"), odd)) << said(brought);
    write(luban.here.parent_path() / "dev.enough", "");
    static_cast<void>(works->wait());
}};

// A definition whoever asks has written is not taken for one the owner knows, by its name or by the question about it.
UTest Authority__TheQuestionSaysWhatABroughtDefinitionGives{"Authority.TheQuestionSaysWhatABroughtDefinitionGives", tag{"authority"}, clause{"RUN-QUESTIONS"}, clause{"RUN-BESIDE"}, [] {
    Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    const std::string wide = "[has]\nconnect = \"all\"\ncopies = [\"~/.netrc\"]\n";
    for (const auto* name : {"mine.toml", "confined.toml", "theirs.toml"}) write(luban.here / name, wide);
    write(luban.home.environments() / "theirs.toml", "[has]\nconnect = [\"example.org\"]\n");
    const auto starts = [&](const std::string& file) {
        Words words {"run", "--beside", "--in", "./" + file, "--"};
        words.append_range(agent("exit", {"0"}));
        return asks(luban, "dev", words);
    };
    for (const auto* name : {"confined.toml", "theirs.toml"}) {
        const auto refused = starts(name);
        expect(ne(refused.status, 0) && ne(refused.status, kAsked) && refused.err.contains("is the name of another environment")) << refused.out << refused.err;
    }
    expect(questions(luban).empty());
    const auto asked = starts("mine.toml");
    expect(fatal(eq(asked.status, kAsked))) << asked.out << asked.err;
    expect(asked.err.contains("in `mine`, held to what that gives it, which whoever asks has written and which, beyond `confined`, connects to all and copies ~/.netrc"))
        << asked.err;
    const auto one = luban({"may", "1"});
    expect(one.out.contains("defined by whoever asks") && one.out.contains("all of it") && one.out.contains("home begins with")) << one.out;
    // Whoever reads Chinese is asked in it, and is told what was chosen as it was written.
    luban.more.emplace_back("LUBAN_LANG", "zh");
    const auto chinese = luban({"may", "1"});
    expect(chinese.out.contains("环境为 `mine`：只能用环境给它的，由请求者自己写，在 `confined` 之外还能连接所有 host，会复制 ~/.netrc")) << chinese.out;
    luban.more.pop_back();
    // What is too long to be read in passing is not listed in the question, which says where it is.
    std::string copies;
    for (int i = 0; i < 12; ++i) copies += std::format("{}\"~/a-file-{}\"", i ? ", " : "", i);
    write(luban.here / "long.toml", "[has]\ncopies = [" + copies + "]\n");
    const auto long_one = starts("long.toml");
    expect(long_one.err.contains("gives more than `confined` (`luban may 2` shows what)")) << long_one.err;
}};

// What nobody stated is no part of what was asked: what is left of the run it is asked for in is another every time.
UTest Authority__AnAnswerHoldsWhateverIsLeft{"Authority.AnAnswerHoldsWhateverIsLeft", tag{"authority"}, clause{"RUN-QUESTIONS"}, clause{"RUN-LIMITS"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    write(luban.home.root / "may.toml", "cap = \"external\"\n");
    const auto starts = [&](Words limits, Words options = {}) {
        Words words {"run"};
        words.append_range(options);
        words.push_back("--");
        words.append_range(agent("exit", {"0"}));
        return asks(luban, "dev", words, limits);
    };
    const auto asked = starts({"--memory", "1G", "--time", "1h"});
    expect(fatal(eq(asked.status, kAsked))) << asked.out << asked.err;
    expect(eq(luban({"allow", "1"}).status, 0));
    const auto let = starts({"--memory", "2G", "--time", "2h"});
    expect(eq(let.status, 0) && questions(luban).empty()) << let.out << let.err;
    // What is stated is asked for.
    expect(eq(starts({"--memory", "1G"}, {"--memory", "100M"}).status, kAsked));
}};

// Of memory and of time a question says which of three it is: so much, what is left of the run it is asked for in, or
// no limit. A yes for one is none for another.
UTest Authority__AYesForALimitedRunIsNoneForAnUnlimitedOne{"Authority.AYesForALimitedRunIsNoneForAnUnlimitedOne", tag{"authority"}, clause{"RUN-QUESTIONS"}, clause{"RUN-LIMITS"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    write(luban.home.root / "may.toml", "cap = \"external\"\n");
    const auto starts = [&](Words limits) {
        Words words {"run", "--"};
        words.append_range(agent("exit", {"0"}));
        return asks(luban, "dev", words, limits);
    };
    const auto limited = starts({"--memory", "1G", "--time", "1h"});
    expect(fatal(eq(limited.status, kAsked))) << limited.out << limited.err;
    expect(limited.err.contains("with what is left of run 1's time and memory")) << limited.err;
    expect(eq(luban({"allow", "1"}).status, 0));
    const auto unlimited = starts({});
    expect(eq(unlimited.status, kAsked) && !unlimited.err.contains("what is left")) << unlimited.out << unlimited.err;
    // Nor is a yes for no limit one for what is left, or one limit's for the other's.
    expect(eq(luban({"allow", "2"}).status, 0));
    const auto one = starts({"--memory", "1G"});
    expect(eq(one.status, kAsked) && one.err.contains("with what is left of run 5's memory")) << one.out << one.err;
}};

// What waits for the owner is what a person can go through: so many questions of one asker, and so much in each.
UTest Authority__SoMuchWaitsForTheOwnerAndNoMore{"Authority.SoMuchWaitsForTheOwnerAndNoMore", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    // More of what it would have than anybody reads, though the question itself is short. Part is brought in a definition
    // and part is said in words: a command line holds less than the whole on some systems, and a definition too.
    std::string copies;
    for (int i = 0; i < 400; ++i) copies += std::format("{}\"~/{}{}\"", i ? ", " : "", std::string(120, 'm'), i);
    write(luban.here / "much.toml", "[has]\ncopies = [" + copies + "]\n");
    Words much {"run", "--beside", "--in", "./much.toml"};
    for (int i = 0; i < 80; ++i) much.append_range(Words{"--hide-secrets-in", std::format("{}{}", std::string(240, 'm'), i)});
    much.push_back("--");
    much.append_range(agent("exit", {"0"}));
    const auto refused = asks(luban, "dev", much);
    expect(ne(refused.status, 0) && ne(refused.status, kAsked) && refused.err.contains("what it would have is said in")) << refused.out << refused.err;
    expect(questions(luban).empty());

    write(luban.home.root / "may.toml", "grants = [\"agent:dev=read#services\"]\n");
    Words as_dev {"run", "--as", "dev", "--"};
    as_dev.append_range(agent("count", {(luban.here.parent_path() / "dev").string()}));
    auto how = luban.how(as_dev);
    how.in = how.out = how.err = stdio::null;
    auto works = process::spawn(how);
    RunId asker = 0;
    expect(fatal(works.has_value() && eventually([&] {
        for (const auto& [id, r] : luban.runs(false))
            if (r.actor.contains("agent:dev")) asker = id;
        return asker != 0;
    })));
    auto manager = luban::Outside::manager(luban.home);
    expect(fatal(manager.has_value()));
    const auto restart = [&](int n) { return manager->ask("service-restart", {{"name", std::format("service-{}", n)}, {"for", asker}}); };
    for (int i = 1; i <= 20; ++i) {
        const auto one = restart(i);
        expect(fatal(!one.has_value() && luban::question_in(one.error()))) << i << ' ' << said(one);
    }
    const auto more = restart(21);
    expect(!more.has_value() && !luban::question_in(more.error()) && luban::text_of(more.error()).contains("20 questions of yours wait already")) << said(more);
    // Asked again it is the same question, and one that is answered makes room.
    const auto same = restart(1);
    expect(!same.has_value() && luban::question_in(same.error())) << said(same);
    expect(eq(questions(luban).size(), 20uz) && eq(luban({"deny", "1"}).status, 0));
    const auto room = restart(21);
    expect(!room.has_value() && luban::question_in(room.error())) << said(room);
    write(luban.here.parent_path() / "dev.enough", "");
    static_cast<void>(works->wait());
}};

// One asker is one run a person started, whatever its programs are called, and one agent that has a name. What an agent
// without a name of its own asked, and what it started, waits no longer than that run goes on: the next one is another.
UTest Authority__OneAskerIsOneRunAPersonStarted{"Authority.OneAskerIsOneRunAPersonStarted", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    const Luban luban;
    // A run of the person's with two programs beneath it that are not called the same, which goes on until it is told.
    struct Top {
        RunId    id { 0 }, git { 0 }, other { 0 };
        fs::path over;
        process  program;
    };
    const auto starts = [&](const std::string& name) {
        // Not in the project: an agent works on a branch of that.
        const auto ready = luban.here.parent_path() / (name + "-ready"), over = luban.here.parent_path() / (name + "-over");
        const auto waits = std::format("alias.waits=!while [ ! -f '{}' ]; do sleep 0.05; done", luban::plain(over.generic_string()));
        Words      steps {"luban", "run", "--detach", "--", "git", "-c", waits, "waits", ";", "luban", "run", "--detach", "--"};
        steps.append_range(agent("does", {"await", over.string()}));
        steps.append_range(Words{";", "say", ready.string(), ";", "await", over.string()});
        RunId id      = 0;
        auto  program = luban.start({"--agent"}, agent("does", steps), id);
        expect(fatal(eventually([&] { return fs::exists(ready); }, 60s)));
        Top out {.id = id, .over = over, .program = std::move(program)};
        for (const auto& [n, r] : luban.runs(true))
            if (r.parent == id) (r.path.contains("git") ? out.git : out.other) = n;
        expect(fatal(out.git != 0 && out.other != 0));
        return out;
    };
    auto first = starts("first"), second = starts("second");
    auto manager = luban::Outside::manager(luban.home);
    expect(fatal(manager.has_value()));
    const auto beside = [&](RunId from, int n) {
        const auto program = agent("exit", {std::to_string(n)});
        return manager->ask("start", {{"path", program.front()}, {"arguments", program}, {"work", luban::plain(luban.here.string())}, {"line", Json::object()}, {"beside", true}, {"for", from}});
    };
    const auto asked = [](const auto& answer) { return !answer.has_value() && luban::question_in(answer.error()).has_value(); };
    for (int n = 1; n <= 20; ++n) {
        const auto one = beside(n <= 15 ? first.git : first.other, n);
        expect(fatal(asked(one))) << n << ' ' << said(one);
    }
    const auto more = beside(first.other, 21);
    expect(!asked(more) && !more.has_value() && luban::text_of(more.error()).contains("20 questions of yours wait already")) << said(more);
    // Another run of the person's asks for itself: it is another agent, whose questions are its own.
    expect(asked(beside(second.git, 1)) && asked(beside(second.git, 30)));
    expect(eq(questions(luban).size(), 22uz));

    // Whoever waits for an answer that nobody waits for any more is told.
    auto how = luban.how({"may", "2", "--wait"});
    how.in = how.out = how.err = stdio::null;
    auto waits = process::spawn(how);
    expect(fatal(waits.has_value()));
    std::this_thread::sleep_for(300ms);
    write(first.over, ".");
    static_cast<void>(first.program.wait());
    const auto told = waits->wait_for(20s);
    expect(told.has_value() && *told && eq((*told)->shell_code(), 1)) << "it waits still";
    if (!told || !*told) waits->kill();
    expect(eventually([&] { return questions(luban).size() == 2; })) << questions(luban).size() << "those of the second";
    write(second.over, ".");
    static_cast<void>(second.program.wait());
    expect(eventually([&] { return questions(luban).empty(); })) << questions(luban).size();

    // An agent that has a name asks again in its next run: what it asked stays, and counts there.
    expect(eq(luban({"agent", "new", "dev"}).status, 0));
    const auto works = [&](const std::string& name) {
        RunId id      = 0;
        auto  program = luban.start({"--as", "dev"}, agent("count", {(luban.here.parent_path() / name).string()}), id);
        return std::pair{id, std::move(program)};
    };
    auto [one, one_program] = works("one");
    for (int n = 100; n < 120; ++n) expect(fatal(asked(beside(one, n)))) << n;
    write(luban.here.parent_path() / "one.enough", "");
    static_cast<void>(one_program.wait());
    expect(ended(luban, one) && eq(questions(luban).size(), 20uz));
    auto [two, two_program] = works("two");
    const auto full = beside(two, 200);
    expect(!full.has_value() && luban::text_of(full.error()).contains("20 questions of yours wait already")) << said(full);
    write(luban.here.parent_path() / "two.enough", "");
    static_cast<void>(two_program.wait());
}};

// What was written to a terminal is for whoever may come to it: a person, the run itself and those above it, and whoever
// has that right; so is what an agent program wrote down. That the one or the other is there is not what it says.
UTest Authority__WhatWasWrittenIsForWhoeverMayComeToIt{"Authority.WhatWasWrittenIsForWhoeverMayComeToIt", tag{"authority"}, clause{"RUN-QUESTIONS"}, clause{"RUN-SESSIONS"}, [] {
    Luban      luban;
    const auto itself = luban.scratch->at / "person", session = itself / ".talker/a.md", typed = luban.here / "typed";
    const auto mark = std::string{"PIN-ON-THE-PERSONS-TERMINAL-4711"}, talked = std::string{"TALKED-OF-WITH-THE-PERSON"};
    luban.lives_in(itself);
    write(session, talked + "\n");
    write(typed, mark + "\n");
    write(luban.home.programs() / "talker.toml", "sessions = \"~/.talker\"\n");
    // What a run wrote is its own to read, and that of those above it.
    Words steps {"luban", "run", "--detach", "--"};
    steps.append_range(agent("does", {"read", typed.string()}));
    Words above {"run", "--"};
    above.append_range(agent("does", steps));
    expect(fatal(eq(luban(above).status, 0)));
    const auto child = luban.runs(true).rbegin()->first;
    expect(fatal(ended(luban, child) && luban.of(child).parent.has_value()));
    auto manager = luban::Outside::manager(luban.home);
    expect(fatal(manager.has_value()));
    for (const auto asker : {child, *luban.of(child).parent}) {
        const auto seen = in_place_of(*manager, asker)("show", child, {{"last", true}});
        expect(seen.has_value() && seen->value("wrote_last", std::string{}).contains(mark)) << said(seen);
    }

    write(luban.home.root / "may.toml", "grants = [\"agent:dev=read#runs\", \"agent:dev=read#agents\", \"agent:lead=external#runs\", \"agent:lead=read#agents\"]\n");
    for (const auto* name : {"dev", "lead"}) expect(fatal(eq(luban({"agent", "new", name}).status, 0)));

    const auto file = luban::plain(session.string());
    expect(asks(luban, "dev", {"sessions"}).out.contains("a.md"));
    const auto kept = asks(luban, "dev", {"sessions", file});
    expect(ne(kept.status, 0) && !kept.out.contains(talked) && !kept.err.contains(talked) && kept.err.contains("come to a run's terminal")) << kept.out << kept.err;
    expect(luban({"sessions", file}).out.contains(talked) && asks(luban, "lead", {"sessions", file}).out.contains(talked));

    Words words {"run", "--detach", "--"};
    words.append_range(agent("does", {"read", typed.string()}));
    expect(fatal(eq(luban(words).status, 0)));
    const auto id = luban.runs(true).rbegin()->first;
    expect(fatal(ended(luban, id)));
    if (!luban.of(id).terminal) skip(luban.of(id).notes.front().what);
    const Words shows {"show", std::to_string(id), "--json"};
    expect(luban(shows).out.contains(mark) && asks(luban, "lead", shows).out.contains(mark));
    for (const auto& how : {shows, Words{"show", std::to_string(id)}}) {
        const auto seen = asks(luban, "dev", how);
        expect(eq(seen.status, 0) && !seen.out.contains(mark) && seen.out.contains("whoever may come to its terminal")) << seen.out << seen.err;
    }
}};

// A person reads what a program could not do, answers, and starts it again: what it asked is there still, the last of it.
UTest Authority__WhatAProgramAskedStaysForItsNextRun{"Authority.WhatAProgramAskedStaysForItsNextRun", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    const Luban luban;
    // One run of the same program, which asks for these; the number of the question each came to, 0 where it was let.
    int runs = 0;
    const auto asks = [&](int first, int last) {
        const auto counter = luban.here.parent_path() / std::format("counter-{}", ++runs);
        RunId      id      = 0;
        auto       program = luban.start({}, agent("count", {counter.string()}), id);
        auto       manager = luban::Outside::manager(luban.home);
        expect(fatal(manager.has_value()));
        std::vector<std::uint32_t> out;
        for (int n = first; n <= last; ++n) {
            const auto what = agent("exit", {std::to_string(n)});
            const auto said = manager->ask("start", {{"path", what.front()}, {"arguments", what}, {"work", luban::plain(luban.here.string())}, {"line", Json::object()}, {"beside", true}, {"for", id}});
            out.push_back(said ? 0 : luban::question_in(said.error()).value_or(9999));
        }
        write(counter.string() + ".enough", "");
        static_cast<void>(program.wait());
        expect(fatal(ended(luban, id)));
        return out;
    };
    const auto first = asks(1, 12);
    expect(eq(first.front(), 1u) && eq(first.back(), 12u) && eq(questions(luban).size(), 12uz));
    expect(eq(asks(3, 3), (std::vector<std::uint32_t>{3})) && eq(questions(luban).size(), 12uz)) << "asked again it is the same";
    expect(eq(luban({"allow", "3"}).status, 0));
    expect(eq(asks(3, 3), (std::vector<std::uint32_t>{0})) && eq(questions(luban).size(), 11uz)) << "it was let, once";
    // Of runs that are over the last twenty stay.
    expect(eq(asks(13, 28).back(), 28u));
    expect(eventually([&] { return questions(luban).size() == 20; })) << questions(luban).size();
    const auto stay = questions(luban) | std::views::transform([](const Json& q) { return q["question"].get<int>(); }) | std::ranges::to<std::set<int>>();
    expect(stay.contains(28) && !stay.contains(1) && eq(*stay.begin(), 9)) << "the first of them go";
}};

// What a run was passed on is its own, and that of those above it: another that is called the same has nothing of it.
UTest Authority__WhatIsPassedOnIsOfThatRun{"Authority.WhatIsPassedOnIsOfThatRun", tag{"authority"}, clause{"RUN-MAY"}, [] {
    const Luban luban;
    Works one{luban};
    const auto over = (luban.here / "over").string();
    Words has {"luban", "run", "--detach", "--may", "reversible@run.*#runs", "--"}, has_not {"luban", "run", "--"}, lets {"luban", "run", "--may", "reversible@run.*#runs", "--"};
    has.append_range(agent("count", {over}));
    for (auto* words : {&has_not, &lets}) words->append_range(agent("ask", {"pause", one.number()}));
    const auto as_admin = [&](Words steps) {
        Words all {"run", "--as", "admin", "--in", "direct", "--"};
        all.append_range(agent("does", std::move(steps)));
        return luban(all);
    };
    Words both = has;
    both.push_back(";");
    both.append_range(has_not);
    const auto said = as_admin(both);
    expect(ne(said.status, 0) && said.err.contains("is not there for whoever asks") && counts(one.counter)) << said.out << said.err;
    expect(eq(as_admin(lets).status, 0) && stays(one.counter));
    write(over + ".enough", "");
}};

// Any program in a run may ask, with whatever words: it is told no more, and nothing is done, than for luban's own.
UTest Authority__WhateverIsAskedIsAnsweredWithinItsRights{"Authority.WhateverIsAskedIsAnsweredWithinItsRights", tag{"authority"}, clause{"RUN-NOT-ITS-HANDS"}, [] {
    const Luban luban;
    const auto  app = luban.here / "app", other = luban.here / "other";
    for (const auto& at : {app, other}) {
        fs::create_directories(at);
        git(at, {"init", "-q"});
        write(at / "file", "original\n");
        git(at, {"add", "."});
        git(at, {"commit", "-q", "-m", "of " + at.filename().string()});
    }
    Words changes {"run", "--branch", "--"};
    changes.append_range(agent("does", {"write", "file", "of the run\n"}));
    auto how = luban.how(changes);
    how.cwd = app;
    expect(fatal(eq(os::process::run(how, os::process::bounds{.hard = 60s}).value().status.shell_code(), 0)));
    const auto run = luban.runs(true).rbegin()->first;
    expect(eq(luban({"agent", "new", "dev"}).status, 0));

    const auto raw = [&](const std::string& name, std::string asked, const std::string& body, Words options = {}) {
        Words all {"run", "--as", name};
        all.append_range(options);
        all.push_back("--");
        all.append_range(agent("raw", {std::move(asked), body}));
        return luban(all);
    };
    const auto marks = (luban.here / "marks").string();
    const auto git_of = [&](const fs::path& at, Words words) {
        Words all {"now", luban::plain(at.string())};
        all.append_range(words);
        return Json{{"run", run}, {"words", all}}.dump();
    };
    // Of git, what taking asks and no more; where the run worked, and nowhere else.
    const auto runs_it = raw("admin", "git", git_of(app, {"-c", "alias.x=!echo x >> " + marks, "x"}));
    expect(!fs::exists(marks) && runs_it.err.contains("asked where a run worked")) << runs_it.out << runs_it.err;
    const auto elsewhere = raw("admin", "git", git_of(other, {"ls-files", "-o", "-z"}));
    expect(elsewhere.err.contains("is no directory on a branch")) << elsewhere.out << elsewhere.err;
    expect(raw("admin", "git", git_of(app, {"diff", "--name-only", "-z", "--no-renames", "--no-ext-diff", "HEAD"})).out.contains("file"));

    // What the person's run changed luban takes, for one that may; the parts of it, with what is written, are nobody's else.
    for (const auto* part : {"meet", "merge", "write"}) {
        const auto said = raw("admin", part, Json{{"run", run}}.dump());
        expect(ne(said.status, 0) && said.out.contains("is taken by luban")) << part << said.out;
        expect(raw("dev", part, Json{{"run", run}}.dump()).out.contains("is not there for whoever asks")) << part;
    }
    expect(raw("admin", "decide", Json{{"run", run}, {"outcome", "taken"}}.dump()).out.contains("is taken by luban") && luban.of(run).outcome == luban::Outcome::undecided);
    expect(raw("dev", "bring", Json{{"run", run}}.dump()).out.contains("is not there for whoever asks") && eq(read(app / "file"), "original\n"));
    const auto takes = asks(luban, "admin", {"take", std::to_string(run)});
    expect(eq(takes.status, 0) && takes.out.contains("taken: 1 file") && eq(read(app / "file"), "of the run\n") && luban.of(run).outcome == luban::Outcome::taken) << takes.out << takes.err;

    // It is decided about once it changes no more: whoever answers has read all of it.
    Words stays {"run", "--detach", "--branch", "--"};
    stays.append_range(agent("count", {(luban.here.parent_path() / "n").string()}));
    auto goes = luban.how(stays);
    goes.cwd  = app;
    expect(fatal(eq(os::process::run(goes, os::process::bounds{.hard = 60s}).value().status.shell_code(), 0)));
    const auto on = luban.runs(true).rbegin()->first;
    expect(fatal(eventually([&] { return luban.of(on).state == luban::State::running; }, 60s))) << "its branch is made first";
    for (const auto& [asked, more] : {std::pair{"bring", Json::object()}, std::pair{"decide", Json{{"outcome", "dropped"}}}}) {
        auto of = more;
        of["run"] = on;
        const auto said = raw("admin", asked, of.dump());
        expect(said.out.contains("is running")) << asked << said.out << said.err;
    }
    expect(eq(luban({"stop", "--now", std::to_string(on)}).status, 0));

    // What is let is also what it comes to: a file whoever asks may write can lead to another directory than it did.
    const auto itself = agent("exit", {"0"});
    const auto own    = luban.here / "own";
    fs::create_directories(own);
    const auto beside = Json{{"path", itself.front()}, {"arguments", itself}, {"work", luban::plain(own.string())}, {"line", {{"in", "branch"}}}, {"beside", true}}.dump();
    expect(raw("dev", "start", beside).out.contains("question 1") && raw("dev", "start", beside).out.contains("question 1"));
    expect(eq(luban({"allow", "1"}).status, 0));
    write(own / ".git", "gitdir: " + luban::plain((other / ".git").string()) + "\n");
    const auto leads = raw("dev", "start", beside);
    expect(ne(leads.status, 0) && leads.out.contains("question 2")) << leads.out;
    fs::remove(own / ".git");
    expect(eq(raw("dev", "start", beside).status, 0));

    // Nobody begins as an agent they do not know of.
    const Json as_admin {{"path", itself.front()}, {"arguments", itself}, {"work", luban::plain(luban.here.string())}, {"line", {{"as", "admin"}}}};
    const auto passes = raw("dev", "start", as_admin.dump(), {"--in", "direct"});
    expect(ne(passes.status, 0) && passes.out.contains("agent admin is not there for whoever asks")) << passes.out;

    // A question that nests deeper than any is none, and the services go on.
    const auto before = luban.service("runs");
    write(luban.here / "deep", "{\"run\":" + std::string(200'000, '[') + std::string(200'000, ']') + "}");
    for (const auto* asked : {"show", "agents", "start"}) {
        const auto deep = raw("dev", asked, "@" + (luban.here / "deep").string(), {"--in", "direct"});
        expect(eq(deep.status, 1) && deep.out.contains("does not read")) << asked << deep.out;
    }
    expect(eq(luban.service("runs"), before));
}};

// Many may wait for one answer, and each has it, however closely it comes.
UTest Authority__EveryoneWhoWaitsHasTheAnswer{"Authority.EveryoneWhoWaitsHasTheAnswer", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    const Luban luban;
    expect(eq(luban({"agent", "new", "spare"}).status, 0));
    for (const int question : {1, 2, 3}) {
        expect(eq(asks(luban, "admin", {"agent", "rm", "--yes", "spare"}).status, kAsked));
        std::vector<int> ended(4, -1);
        {
            std::vector<std::jthread> wait;
            for (std::size_t i = 0; i < ended.size(); ++i) wait.emplace_back([&, i] { ended[i] = luban({"may", std::to_string(question), "--wait"}).status; });
            std::this_thread::sleep_for(std::chrono::milliseconds{40 * question});
            expect(eq(luban({"allow", std::to_string(question)}).status, 0));
        }
        expect(eq(ended, std::vector<int>(4, 0))) << question;
        // It is used, so that the next is another question.
        expect(eq(asks(luban, "admin", {"agent", "rm", "--yes", "spare"}).status, 0) && eq(luban({"agent", "new", "spare"}).status, 0));
    }
}};
