// Runs, for real: this test program plays the agents, and the luban built beside it runs them, each case with a
// home and a manager of its own. The same image is what every system runs.
import std;
import luban.test;
import mcpplibs.mtest;
import mcpplibs.os.channel;
import mcpplibs.os.env;
import mcpplibs.os.fs;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

// As `luban help --json | head -c 1` has it: whoever reads has gone before all of it was written.
UTest Run__OutputThatNobodyReadsIsNoError{"Run.OutputThatNobodyReadsIsNoError", tag{"run"}, clause{"RUN-HELP"}, [] {
    const Luban luban;
    auto pipe = os::channel::stream::pipe();
    expect(fatal(pipe.has_value()));
    pipe->first.close();
    auto how = luban.how({"help", "--json"});
    how.out_stream = &pipe->second;
    const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(done.has_value()));
    expect(eq(done->status.shell_code(), 1) && done->err.empty()) << done->err;
}};

UTest Run__AProgramIsRunAsItIsTyped{"Run.AProgramIsRunAsItIsTyped", tag{"run"}, clause{"RUN-START"}, [] {
    const Luban luban;
    auto words = agent("tell", {"one two", "", "--json"});
    words.insert(words.begin(), {"run", "--"});
    const auto said = luban(words, "first\nsecond\n");
    expect(eq(said.status, 5));
    expect(eq(said.out, "[one two]\n[]\n[--json]\ngiven in a run\n<first>\n<second>\n"));
    expect(eq(said.err, "said\n"));
    // Options end where the program begins.
    auto plain = agent("exit", {"0"});
    plain.insert(plain.begin(), "run");
    expect(eq(luban(plain).status, 0));

    const auto runs = luban.runs(true);
    expect(fatal(eq(runs.size(), 2uz)));
    const auto& r = runs.at(1);
    expect(eq(r.state, State::ended) && eq(r.ending->how, How::returned) && eq(r.ending->status, 5));
    expect(r.started >= r.asked && r.over >= r.started && !r.agent && !r.parent);
    expect(r.actor.starts_with("program:")) << r.actor;
}};

// What is asked of one command is that command's.
UTest Run__HelpIsOfTheCommandThatIsNamed{"Run.HelpIsOfTheCommandThatIsNamed", tag{"run"}, clause{"RUN-HELP"}, [] {
    const Luban luban;
    for (std::vector<std::string> command : {std::vector<std::string>{"diff"}, {"run"}, {"agent", "new"}}) {
        auto named = command;
        named.insert(named.begin(), "help");
        command.push_back("--help");
        const auto said = luban(named);
        expect(eq(said.status, 0) && !said.out.empty() && eq(said.out, luban(command).out)) << said.out << said.err;
    }
}};

// In the person's language: what they chose, else what their system says; and in plain words where nobody is at a terminal.
UTest Run__HelpIsInThePersonsLanguage{"Run.HelpIsInThePersonsLanguage", tag{"run"}, clause{"RUN-HELP"}, [] {
    Luban luban;
    const auto english = luban({"help"});
    expect(eq(english.status, 0) && english.out.contains("Take what a run changed into the project") && !english.out.contains('\x1b')) << english.out;
    luban.more = {{"LUBAN_LANG", ""}, {"LC_ALL", "zh_CN.UTF-8"}};
    expect(luban({"help"}).out.contains("把一次运行的改动取回项目")) << luban({"help"}).out;
    const auto chosen = luban({"setup", "--language", "en"});
    expect(eq(chosen.status, 0) && luban({"help"}).out.contains("Take what a run changed into the project")) << chosen.err;
    expect(eq(luban({"setup", "--language", "auto"}).status, 0) && luban({"help"}).out.contains("把一次运行的改动取回项目"));
    const auto none = luban({"setup", "--language", "tlh"});
    expect(ne(none.status, 0) && none.err.contains("tlh")) << none.err;
    // A category, by its name in either; and a word that is no command names the one that was meant.
    expect(luban({"help", "changes"}).out.contains("luban diff 12") && eq(luban({"help", "changes"}).out, luban({"help", "改动"}).out));
    const auto meant = luban({"undo", "3"});
    expect(ne(meant.status, 0) && meant.err.contains("luban take --undo") && meant.out.empty()) << meant.err;
    // `luban` alone says what waits, and with which command.
    auto changes = agent("does", {"write", "file", "changed\n"});
    changes.insert_range(changes.begin(), std::vector<std::string>{"run", "--branch", "--"});
    expect(!luban({}).out.contains("luban diff")) << luban({}).out;
    expect(eq(luban(changes).status, 0) && luban({}).out.contains("luban diff 1")) << luban({}).out;
    // Of the words of the program that is run none is luban's.
    auto words = agent("tell", {"--help", "--json"});
    words.insert(words.begin(), "run");
    expect(luban(words).out.contains("[--help]")) << luban(words).out;
}};

UTest Run__WhatDoesNotStartIsExplained{"Run.WhatDoesNotStartIsExplained", tag{"run"}, clause{"RUN-REFUSED"}, clause{"RUN-KIND"}, [] {
    const Luban luban;
    const auto none = luban({"run", "no-such-program-anywhere"});
    expect(eq(none.status, 127) && none.err.contains("no-such-program-anywhere")) << none.err;
    const auto gone = luban({"run", (luban.here / "gone").string()});
    expect(eq(gone.status, 127)) << gone.err;

    std::ofstream{luban.here / "notes"} << "some text\n";
    const auto text = luban({"run", (luban.here / "notes").string()});
    expect(eq(text.status, 126) && text.err.contains("notes")) << text.err;
    static_cast<void>(os::fs::set_executable(luban.here / "notes", true));
    const auto marked = luban({"run", (luban.here / "notes").string()});
    expect(eq(marked.status, 126) && marked.err.contains("is text that does not say what reads it") && marked.err.contains("#!/bin/sh")) << marked.err;
    std::string foreign {"MZ"};
    foreign.resize(60, '\0');
    foreign += std::string{"\x40\0\0\0PE\0\0\x64\xaa", 10};
    foreign.resize(512, '\0');
    std::ofstream{luban.here / "tool.bin", std::ios::binary} << foreign;
    static_cast<void>(os::fs::set_executable(luban.here / "tool.bin", true));
    const auto other = luban({"run", (luban.here / "tool.bin").string()});
    expect(ne(other.status, 0)) << other.err;
    if (std::string_view{os::env::system().value_or("")} != "windows")
        expect(eq(other.status, 126) && other.err.contains("a program for Windows (aarch64)") && other.err.contains("no runner is known for it")) << other.err;

    expect(eq(luban({"run", "--agnet", "x"}).status, 125)) << "an option that is none";
    expect(eq(luban({"run"}).status, 125));
    expect(eq(luban({"run", "--as", "nobody", "x"}).status, 125));
    // What was refused after a run was asked for is written down as that.
    for (const auto& r : luban.runs(true) | std::views::values)
        expect(eq(r.ending->how, How::refused) && !r.ending->why.empty()) << luban::to_json(r).dump();
}};

// Asked for as text, it is started with the words it was given or not at all.
UTest Run__WhatIsNoTextIsNotChanged{"Run.WhatIsNoTextIsNotChanged", tag{"run"}, clause{"RUN-START"}, [] {
    if (std::string_view{os::env::system().value_or("")} == "windows") skip("a word of a command is text there");
    const Luban luban;
    auto words = agent("tell", {"a\xff" "b"});
    words.insert(words.begin(), {"run", "--"});
    const auto odd = luban(words);
    expect(ne(odd.status, 0) && odd.out.empty() && odd.err.contains("is no text (UTF-8)")) << odd.err;
    expect(luban.runs(true).empty());
}};

UTest Run__StoppingOneEndsAllItStartedAndNothingElse{"Run.StoppingOneEndsAllItStartedAndNothingElse", tag{"run"}, clause{"RUN-STOP"}, clause{"RUN-LIST"}, [] {
    const Luban luban;
    const auto file = [&](std::string_view name) { return (luban.here / name).string(); };
    RunId one = 0, two = 0;
    auto first  = luban.start({"--agent", "--in", "direct"}, agent("family", {file("one"), file("one-service")}), one);
    auto second = luban.start({"--agent", "--in", "direct"}, agent("family", {file("two"), file("two-service")}), two);
    for (const auto name : {"one", "one-service", "two", "two-service"}) expect(fatal(counts(file(name)))) << name;

    const auto r = luban.of(one);
    expect(r.agent && r.actor.starts_with("agent:")) << r.actor;
    const auto listed = luban.listed(false);
    expect(fatal(eq(listed.size(), 2uz)));
    if (whole(r))
        for (const auto& run : listed) expect(ge(run["use"]["programs"].size(), 2uz)) << "the service is the agent's: " << run.dump();

    expect(eq(luban({"stop", std::to_string(one)}).status, 0));
    expect(eq(luban.of(one).state, State::ended));
    expect(stays(file("one")));
    if (whole(r)) expect(stays(file("one-service")));
    expect(counts(file("two")) && counts(file("two-service"))) << "the other goes on";
    expect(ne(first.wait()->shell_code(), 0));
    expect(eq(luban({"stop", "--now", std::to_string(two)}).status, 0));
    std::ofstream{file("one-service") + std::string{kEnough}} << ".";
    std::ofstream{file("two-service") + std::string{kEnough}} << ".";
}};

// One command about several runs does each by itself: one that cannot be done is told with why, and the others are done.
UTest Run__SeveralAreDoneTogether{"Run.SeveralAreDoneTogether", tag{"run"}, clause{"RUN-SEVERAL"}, clause{"RUN-LIST"}, [] {
    const Luban luban;
    std::array<RunId, 3>     ids {};
    std::vector<process>     programs;
    std::vector<fs::path>    counters;
    std::vector<std::string> numbers;
    for (auto& id : ids) {
        counters.push_back(luban.here / std::format("counter-{}", counters.size()));
        programs.push_back(luban.start({}, agent("count", {counters.back().string()}), id));
        numbers.push_back(std::to_string(id));
    }
    const auto& [a, b, c] = std::tie(numbers[0], numbers[1], numbers[2]);
    expect(eq(luban({"ps", "--ids"}).out, std::format("{}\n{}\n{}\n", a, b, c)) && eq(luban({"ps", "--ids", "--json"}).out, std::format("[{},{},{}]\n", a, b, c)));
    const auto paused = luban({"pause", a, c, a});
    expect(eq(paused.status, 0) && paused.out.contains(std::format("done: {}, {}", a, c)) && stays(counters[0]) && stays(counters[2]) && counts(counters[1])) << paused.out << paused.err;
    // One of them is paused already, and one was never there.
    const auto again = luban({"pause", a, b, "999", "--json"});
    const auto told  = Json::parse(again.out, nullptr, false);
    expect(fatal(eq(again.status, 1) && told.is_object())) << again.out << again.err;
    expect(eq(told["done"].size(), 1uz) && eq(told["done"][0]["run"], ids[1]) && eq(told["failed"].size(), 2uz) && eq(told["failed"][0]["run"], ids[0]) && eq(told["failed"][1]["run"], 999)) << again.out;
    expect(eq(told["code"], "failed") && eq(told["why"].size(), 2uz) && stays(counters[1])) << again.out;
    expect(eq(luban({"resume", a, b, c}).status, 0) && counts(counters[0]) && counts(counters[1]) && counts(counters[2]));
    const auto no = luban({"stop", a, "box"});
    expect(ne(no.status, 0) && counts(counters[0])) << "a system and a run are not one command: " << no.out << no.err;
    const auto stopped = luban({"stop", "--now", a, "999", b});
    expect(eq(stopped.status, 1) && stopped.err.contains("run 999") && stopped.out.contains(std::format("done: {}, {}", a, b)) && comes_to_stay(counters[0]) && comes_to_stay(counters[1]) && counts(counters[2])) << stopped.out << stopped.err;
    expect(eq(luban({"ps", "--ids"}).out, std::format("{}\n", c)) && eq(luban({"ps", "--all", "--ids"}).out, std::format("{}\n{}\n{}\n", a, b, c)));
    expect(eq(luban({"stop", "--now", c}).status, 0) && luban({"ps", "--ids"}).out.empty());
}};

// As if luban were started there: what is named is meant from there, and the words of the program are the program's.
UTest Run__ItBeginsInTheDirectoryThatIsNamed{"Run.ItBeginsInTheDirectoryThatIsNamed", tag{"run"}, clause{"RUN-DIRECTORY"}, [] {
    const Luban luban;
    write(luban.here / "app/file", "original\n");
    write(luban.here / "app/asked.toml", "files = \"branch\"\n");
    const auto says = [&](std::vector<std::string> options) {
        std::vector<std::string> words {"run"};
        words.append_range(options);
        words.push_back("--");
        words.append_range(agent("does", {"write", "made", "1\n"}));
        return luban(words);
    };
    expect(eq(says({"-C", "app"}).status, 0) && fs::exists(luban.here / "app/made") && !fs::exists(luban.here / "made"));
    fs::remove(luban.here / "app/made");
    // The project is the one there, and so is a file that is named.
    const auto branch = says({"--directory=app", "--from", "asked.toml"});
    expect(eq(branch.status, 0) && !fs::exists(luban.here / "app/made") && luban.runs(true).rbegin()->second.waits() && luban.runs(true).rbegin()->second.work.ends_with("/app")) << branch.err;
    const auto nowhere = says({"-C", "nowhere"}), file = says({"-C", "app/file"});
    expect(ne(nowhere.status, 0) && nowhere.err.contains("nowhere is no directory") && ne(file.status, 0) && file.err.contains("is no directory")) << nowhere.err << file.err;
    // `-C` behind the program is its own.
    const auto own = luban({"run", luban_command().back(), "help", "-C"});
    expect(!own.err.contains("is no directory")) << own.err;
}};

UTest Run__OneThatAlwaysStartsAnotherIsStopped{"Run.OneThatAlwaysStartsAnotherIsStopped", tag{"run"}, clause{"RUN-STOP"}, [] {
    const Luban luban;
    const auto marks = luban.here / "marks";
    RunId id = 0;
    auto breeds = luban.start({}, agent("breed", {marks.string()}), id);
    expect(fatal(counts(marks)));
    expect(eq(luban({"stop", std::to_string(id)}).status, 0));
    expect(comes_to_stay(marks));
    expect(eq(luban.of(id).state, State::ended));
}};

UTest Run__ARequestIsHeardAndOneThatIsNotIsNotWaitedForForEver{"Run.ARequestIsHeardAndOneThatIsNotIsNotWaitedForForEver", tag{"run"}, clause{"RUN-STOP"}, [] {
    const Luban luban;
    RunId obeys = 0, deaf = 0;
    auto first  = luban.start({}, agent("obey", {(luban.here / "obeys").string()}), obeys);
    auto second = luban.start({}, agent("deaf", {(luban.here / "deaf").string()}), deaf);
    expect(fatal(counts(luban.here / "obeys") && counts(luban.here / "deaf")));
    expect(eq(luban({"stop", std::to_string(obeys)}).status, 0));
    const auto r = luban.of(obeys);
    // Where a program hears of a request it ends as it will; elsewhere it is ended.
    if (r.ending->how == How::returned) expect(eq(r.ending->status, 7) && eq(first.wait()->shell_code(), 7));
    else expect(eq(r.ending->how, How::terminated));

    const auto from = std::chrono::steady_clock::now();
    expect(eq(luban({"stop", std::to_string(deaf)}).status, 0));
    expect(std::chrono::steady_clock::now() - from < 12s);
    expect(eq(luban.of(deaf).ending->how, How::terminated) && stays(luban.here / "deaf"));
}};

UTest Run__PausedProgramsStandStill{"Run.PausedProgramsStandStill", tag{"run"}, clause{"RUN-PAUSE"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter", service = luban.here / "service";
    RunId id = 0;
    auto works = luban.start({}, agent("family", {counter.string(), service.string()}), id);
    expect(fatal(counts(counter) && counts(service)));
    const bool kept = whole(luban.of(id));
    expect(eq(luban({"pause", std::to_string(id)}).status, 0));
    expect(eq(luban.of(id).state, State::paused));
    expect(stays(counter));
    if (kept) expect(stays(service));
    expect(ne(luban({"pause", std::to_string(id)}).status, 0)) << "it is paused already, and that is said";
    expect(eq(luban({"resume", std::to_string(id)}).status, 0));
    expect(eq(luban.of(id).state, State::running) && counts(counter));
    expect(eq(luban({"pause", std::to_string(id)}).status, 0));
    expect(eq(luban({"stop", std::to_string(id)}).status, 0)) << "one that is paused is stopped as it is";
    expect(eq(luban.of(id).state, State::ended));
    std::ofstream{service.string() + std::string{kEnough}} << ".";
}};

UTest Run__WhatItDoesIsSaidFirst{"Run.WhatItDoesIsSaidFirst", tag{"run"}, clause{"RUN-DOING"}, [] {
    const Luban luban;
    const auto first = [&](RunId id) { return lines(luban({"show", std::to_string(id)}).out).front(); };
    const auto doing = [&](RunId id) { return Json::parse(luban({"show", std::to_string(id), "--json"}).out, nullptr, false).value("doing", Json::object()).value("is", std::string{}); };
    RunId busy = 0, quiet = 0;
    auto  computes = luban.start({}, agent("computes", {}), busy);
    auto  waits    = luban.start({}, agent("does", {"await", (luban.here / "never").string()}), quiet);
    const bool counted = Json::parse(luban({"show", std::to_string(busy), "--json"}).out).value("use", Json::object()).contains("processor");
    expect(eventually([&] { return doing(quiet) == "quiet"; })) << luban({"show", std::to_string(quiet)}).out;
    if (counted) expect(doing(busy) == "computes" && first(busy).contains("computes, on ")) << first(busy);
    expect(eq(luban({"pause", std::to_string(busy)}).status, 0) && eq(doing(busy), "paused") && first(busy).contains("is paused"));
    for (const auto id : {busy, quiet}) expect(eq(luban({"stop", std::to_string(id)}).status, 0) && doing(id).empty());
}};

UTest Run__HowAProgramCrashedIsSaid{"Run.HowAProgramCrashedIsSaid", tag{"run"}, clause{"RUN-REPORT"}, [] {
    if (!keeps_reports()) skip("what runs these programs keeps no word of how one ended");
    if (reports_kept() == Reports::innermost) skip("before okrun 0.10.15 the innermost function alone is known here, where return addresses are signed");
    const Luban luban;
    const auto  shown = [&](std::string_view how) {
        auto words = agent("crashes", {std::string{how}});
        words.insert_range(words.begin(), std::vector<std::string>{"run", "--"});
        const auto done = luban(words);
        expect(done.status >= 128) << done.status;
        const auto id = luban.runs(true).rbegin()->first;
        Json reports;
        expect(eventually([&] { return !(reports = Json::parse(luban({"show", std::to_string(id), "--json"}).out, nullptr, false).value("reports", Json::array())).empty(); }));
        return std::pair{reports, luban({"show", std::to_string(id)}).out};
    };
    const auto names = [](const Json& reports) { return reports.at(0).value("frames", Json::array()) | std::views::transform([](const Json& f) { return f.value("function", std::string{}); }) | std::ranges::to<std::vector>(); };
    const auto [fault, told] = shown("reaches");
    expect(eq(fault.at(0).value("why", std::string{}), "absent") && names(fault).front().ends_with("reaches") && eq(names(fault).back(), "main")) << fault.dump();
    expect(lines(told).front().contains("it reached for memory that is not there") && told.contains("stack ")) << told;
    const auto [thrown, said] = shown("throws");
    expect(eq(thrown.at(0).value("why", std::string{}), "exception") && eq(names(thrown).back(), "main")) << thrown.dump();
    expect(lines(said).front().contains("an exception was thrown there that nothing caught")) << said;

    // The same again is known to be that, and what somebody learnt of it is said where it comes again; whoever looks after the system is told which it is.
    expect(told.contains("A pointer that it uses there is null.") && !told.contains("in the same way before"));
    const auto problem = fault.at(0).value("problem", std::string{});
    expect(problem.starts_with("problem-") && eq(luban({"remember", "ask whether there is one", "--about", problem}).status, 0)) << problem;
    const auto [again, more] = shown("reaches");
    expect(eq(again.at(0).value("problem", std::string{}), problem) && more.contains("It ended in the same way before, in run 1.") && more.contains("Learnt of it: ask whether there is one")) << more;
    const auto events = Json::parse(luban({"events", "--json"}).out, nullptr, false);
    expect(std::ranges::count_if(events.is_array() ? events : events.value("events", Json::array()), [&](const Json& e) { return e.value("problem", std::string{}) == problem; }) == 2) << events.dump();

    // All of them are problems: one that came twice is one, and that its command went well since is said.
    const auto all = Json::parse(luban({"debug", "--json"}).out, nullptr, false);
    expect(fatal(all.is_array() && all.size() == 2)) << all.dump();
    expect(eq(all.at(0).value("problem", std::string{}), problem) && all.at(0)["runs"] == Json({3, 1}) && eq(all.at(0).value("times", 0), 2) && all.at(1)["runs"] == Json({2}) && !all.at(0).contains("well")) << all.dump();
    const auto listed = luban({"debug"}).out, one = luban({"debug", problem}).out, run = luban({"debug", "1"}).out;
    expect(listed.contains(problem) && listed.contains("3, 1")) << listed;
    expect(one.contains("Learnt of it: ask whether there is one") && one.contains("3, 1") && one.contains(".oke+0x")) << one;
    expect(run.contains("reached for") && run.contains(".oke+0x") && run.contains(problem) && run.contains("the computer then")) << run;
    expect(ne(luban({"debug", "problem-none"}).status, 0) && ne(luban({"debug", "what"}).status, 0));

    // Of one in the background the end of what it wrote is there as well, whether it crashed or not: nobody else saw it.
    auto words = agent("fails", {"the port is in use"});
    words.insert_range(words.begin(), std::vector<std::string>{"run", "--detach", "--"});
    const auto begun = luban(words);
    const auto id    = static_cast<RunId>(std::stoull(begun.out));
    expect(ended(luban, id) && eventually([&] { return luban({"debug", std::to_string(id)}).out.contains("the port is in use"); })) << luban({"debug", std::to_string(id)}).out;
}};

UTest Run__TheManagerMayEndAtAnyTime{"Run.TheManagerMayEndAtAnyTime", tag{"run"}, clause{"RUN-SERVICES"}, clause{"RUN-ENDING"}, [] {
    const Luban luban;
    const auto a = luban.here / "a", b = luban.here / "b";
    RunId one = 0, two = 0;
    auto first  = luban.start({}, agent("count", {a.string()}), one);
    auto second = luban.start({"--agent", "--in", "direct"}, agent("count", {b.string()}), two);
    const auto before = luban.end("runs");
    expect(counts(a) && counts(b)) << "nothing of it is the runs'";
    // The first ends while there is no manager, or while luban-init starts one: its status is not lost.
    std::ofstream{a.string() + std::string{kEnough}} << ".";
    expect(eq(first.wait()->shell_code(), 0));
    expect(fatal(ended(luban, one)));
    expect(eq(luban.of(one).ending->how, How::returned) && eq(luban.of(one).ending->status, 0));
    // The other is held again by whoever manages now.
    expect(eventually([&] { return luban.of(two).state == State::running; }));
    expect(ne(luban.service("runs"), before) && ne(luban.service("runs"), std::uint64_t{0})) << "it was started again";
    expect(eq(luban({"pause", std::to_string(two)}).status, 0) && stays(b));
    expect(eq(luban({"stop", std::to_string(two)}).status, 0) && stays(b));
    expect(eq(luban.of(two).state, State::ended));
}};

UTest Run__ARunWithoutItsSupervisorIsStillStopped{"Run.ARunWithoutItsSupervisorIsStillStopped", tag{"run"}, clause{"RUN-SUPERVISOR"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {counter.string()}), id);
    expect(fatal(counts(counter)));
    const bool kept = whole(luban.of(id));
    kill(works);
    if (kept) {
        expect(counts(counter)) << "the run goes on";
        expect(eq(luban.of(id).state, State::running));
        expect(eq(luban({"stop", std::to_string(id)}).status, 0));
        expect(stays(counter));
        expect(eq(luban.of(id).ending->how, How::not_known)) << "whoever waited for the program is gone";
    } else {
        // Nothing else had a hand on it: this is said, and it is not taken for ended while it may run.
        const auto stopped = luban({"stop", std::to_string(id)});
        expect(ne(stopped.status, 0) || stays(counter)) << stopped.err;
        std::ofstream{counter.string() + std::string{kEnough}} << ".";
        expect(comes_to_stay(counter));
    }
}};

UTest Run__BothMayBeGoneAndNothingIsClaimed{"Run.BothMayBeGoneAndNothingIsClaimed", tag{"run"}, clause{"RUN-LOST"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {counter.string()}), id);
    expect(fatal(counts(counter)));
    luban.end_services();
    kill(works);
    expect(counts(counter));
    // Whoever manages now has only the reference: it says that a program runs, or that this cannot be told, once a supervisor
    // had its 5 seconds to come back.
    const bool told = eventually([&] { return luban.listed(false).size() == 1; });
    expect(fatal(told));
    std::this_thread::sleep_for(7s);
    const auto r = luban.of(id);
    expect(r.state == State::running || r.state == State::lost) << luban::name_of(r.state);
    std::ofstream{counter.string() + std::string{kEnough}} << ".";
    expect(comes_to_stay(counter));
    if (r.state == State::running) expect(ended(luban, id) && eq(luban.of(id).ending->how, How::not_known));
}};

UTest Run__ARunAskedForInARunIsBeneathIt{"Run.ARunAskedForInARunIsBeneathIt", tag{"run"}, clause{"RUN-PARENT"}, [] {
    const Luban luban;
    // The one inside has the streams of whoever asked for it, and its status comes back through both.
    auto words = agent("tell", {"inside"});
    words.insert(words.begin(), {"run", "--agent", "--in", "direct", "--"});
    auto outer = agent("ask", words);
    outer.insert(outer.begin(), {"run", "--agent", "--in", "direct", "--"});
    const auto said = luban(outer, "to the inner one\n");
    expect(eq(said.status, 5)) << said.err;
    expect(eq(said.out, "[inside]\ngiven in a run\n<to the inner one>\n"));
    const auto done = luban.runs(true);
    expect(fatal(eq(done.size(), 2uz)));
    expect(eq(done.at(2).parent.value_or(0), 1ull) && eq(done.at(2).ending->status, 5));
    expect(done.at(2).actor.contains("agent:") && done.at(2).actor.contains("via=") && done.at(2).actor.contains(done.at(1).actor.substr(0, done.at(1).actor.find(';'))))
        << done.at(2).actor << " is for " << done.at(1).actor;

    // Stopping the one that asked stops what it asked for, and nothing new is started meanwhile.
    const auto parent = luban.here / "parent", child = luban.here / "child";
    auto below = agent("count", {child.string()});
    below.insert(below.begin(), {parent.string(), "run", "--"});
    RunId id = 0;
    auto works = luban.start({"--agent", "--in", "direct"}, agent("send", below), id);
    expect(fatal(counts(parent) && counts(child)));
    const auto now = luban.runs(false);
    expect(fatal(eq(now.size(), 2uz)));
    expect(eq(now.rbegin()->second.parent.value_or(0), id));
    const auto table = luban({"ps"}).out;
    expect(table.contains(std::format("\n  {} ", now.rbegin()->first))) << "beneath the one that asked:\n" << table;
    expect(eq(luban({"pause", std::to_string(id)}).status, 0));
    expect(stays(parent) && stays(child));
    expect(eq(luban({"resume", std::to_string(id)}).status, 0) && counts(child));
    expect(eq(luban({"stop", std::to_string(id)}).status, 0));
    expect(stays(parent) && stays(child));
    expect(luban.runs(false).empty());
}};

// A run that is in the environment of another has its places, and what it writes there stays as it stays for that one: it cannot be for a
// moment only, and is not started as though it were.
UTest Run__ForAMomentIsNotAskedInAnothersEnvironment{"Run.ForAMomentIsNotAskedInAnothersEnvironment", tag{"run"}, clause{"RUN-DROP"}, clause{"RUN-PARENT"}, [] {
    const Luban luban;
    auto words = agent("tell", {"inside"});
    words.insert(words.begin(), {"run", "--temp", "--"});
    auto outer = agent("ask", words);
    outer.insert(outer.begin(), {"run", "--"});
    const auto said = luban(outer, "x\n");
    expect(said.status != 0 && said.err.contains("temp") && said.err.contains("is in the environment of run 1") && said.err.contains("--in confined") && !said.out.contains("[inside]")) << said.out << said.err;
    expect(eq(luban.runs(true).size(), 1uz));
}};

UTest Run__NobodyPassesForAnother{"Run.NobodyPassesForAnother", tag{"run"}, clause{"RUN-IDENTITY"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    RunId other = 0;
    auto works = luban.start({"--agent", "--in", "direct"}, agent("count", {counter.string()}), other);
    expect(fatal(counts(counter)));
    // From inside a run only that run and those beneath it are there, whatever number is said.
    for (const auto verb : {"stop", "pause", "show"}) {
        auto words = agent("ask", {verb, std::to_string(other)});
        words.insert(words.begin(), {"run", "--"});
        const auto said = luban(words);
        expect(ne(said.status, 0)) << verb;
        expect(said.err.contains("is not there for whoever asks")) << said.err;
    }
    auto words = agent("ask", {"ps", "--json"});
    words.insert(words.begin(), {"run", "--"});
    const auto seen = Json::parse(luban(words).out, nullptr, false);
    expect(fatal(seen.is_array() && eq(seen.size(), 1uz))) << seen.dump();
    expect(ne(seen[0]["run"].get<RunId>(), other));
    expect(counts(counter) && eq(luban.of(other).state, State::running));

    // At the bus itself a name of one run's reaches nothing of another's or of the person's.
    auto node = luban::xbus::Node::connect({.name = "impostor", .router = luban::name_in(luban.home.door(other)), .telemetry = false});
    expect(fatal(node.has_value())) << (node ? "" : node.error());
    expect((*node)->call("outside/hello", "{}").has_value());
    const auto root = (*node)->root();
    const auto host = root.substr(0, root.find("/run/"));
    for (const auto& path : {host + "/runs/list", host + "/runs/stop", host + std::format("/run/{}/outside/list", other + 1), host + std::format("/supervisor/{}", other)})
        expect(!(*node)->call(path, std::format("{{\"run\": {}}}", other)).has_value()) << path;
}};

UTest Run__AnAgentThatHasANameDoesOneThingAtATime{"Run.AnAgentThatHasANameDoesOneThingAtATime", tag{"run"}, clause{"RUN-IDENTITY"}, [] {
    const Luban luban;
    const auto counter = (luban.here / "counter").string();
    auto words = agent("exit", {"0"});
    words.insert(words.begin(), {"run", "--as", "dev", "--"});
    const auto unknown = luban(words);
    expect(eq(unknown.status, 125) && unknown.err.contains("luban agent new dev")) << unknown.err;
    expect(eq(luban({"agent", "new", "dev"}).status, 0) && luban({"agent"}).out.contains("\ndev "));
    expect(ne(luban({"agent", "new", "dev"}).status, 0) && ne(luban({"agent", "new", "a/b"}).status, 0));
    RunId id = 0;
    auto works = luban.start({"--as", "dev"}, agent("count", {counter}), id);
    expect(luban.of(id).agent && luban.of(id).actor.starts_with("agent:dev")) << luban.of(id).actor;
    const auto busy = luban(words);
    expect(eq(busy.status, 125) && busy.err.contains(std::format("run {}", id))) << busy.err;
    expect(eq(luban({"stop", "--now", std::to_string(id)}).status, 0));
    expect(eq(luban(words).status, 0)) << "it is free again";
    expect(ne(luban({"agent", "rm", "dev"}).status, 0)) << "nobody was asked, and nobody said yes";
    expect(eq(luban({"agent", "rm", "dev", "--yes"}).status, 0) && !luban({"agent"}).out.contains("\ndev "));
}};

UTest Run__ARunGoesOnWithWhatItStarted{"Run.ARunGoesOnWithWhatItStarted", tag{"run"}, clause{"RUN-LEFT"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    auto words = agent("leave", {counter.string()});
    words.insert(words.begin(), {"run", "--"});
    const auto said = luban(words);
    expect(eq(said.status, 4)) << "the program's status, at once: " << said.err;
    const auto r = luban.of(1);
    if (r.state == State::ended) {
        // Nothing could keep it: it was ended, and this was said.
        expect(said.err.contains("was ended")) << said.err;
        expect(comes_to_stay(counter));
        return;
    }
    expect(said.err.contains("luban stop 1")) << said.err;
    expect(eq(r.state, State::running) && eq(r.ending->status, 4) && counts(counter));
    expect(eq(luban({"stop", "1"}).status, 0) && stays(counter));
    expect(eq(luban.of(1).state, State::ended) && eq(luban.of(1).ending->status, 4)) << "how its program ended stays known";
}};

UTest Run__ADetachedRunGoesOnByItself{"Run.ADetachedRunGoesOnByItself", tag{"run"}, clause{"RUN-DETACHED"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    auto words = agent("count", {counter.string()});
    words.insert(words.begin(), {"run", "--detach", "--"});
    const auto said = luban(words);
    expect(eq(said.status, 0) && eq(said.out, "1\n")) << said.err;
    expect(fatal(counts(counter)));
    expect(luban.of(1).detached && eq(luban.of(1).state, State::running));
    std::ofstream{counter.string() + std::string{kEnough}} << ".";
    expect(ended(luban, 1) && eq(luban.of(1).ending->status, 0));
}};

// Whoever starts it is told at once: a script that goes on does not take for running what is not.
UTest Run__WhatGoesOnByItselfHasStartedOrIsSaidNotTo{"Run.WhatGoesOnByItselfHasStartedOrIsSaidNotTo", tag{"run"}, clause{"RUN-DETACHED"}, [] {
    const Luban luban;
    const auto  notes = (luban.here / "notes").string();
    write(notes, "no program\n");
    const auto said = luban({"run", "--detach", "--", notes});
    expect(eq(said.status, 126) && eq(said.out, "1\n") && said.err.contains("notes")) << said.status << said.out << said.err;
    expect(eq(luban.of(1).state, State::ended) && eq(luban.of(1).ending->how, How::refused));
    auto words = agent("exit", {"3"});
    words.insert(words.begin(), {"run", "--detach", "--"});
    expect(eq(luban(words).status, 0) && ended(luban, 2) && eq(luban.of(2).ending->status, 3)) << "how it ends later is its own";
}};

// Nobody was there when it failed: what it said is there for whoever asks why, as text, and without the keys in it.
UTest Run__WhatItWroteLastIsThereAfterIt{"Run.WhatItWroteLastIsThereAfterIt", tag{"run"}, clause{"RUN-DETACHED"}, [] {
    const Luban luban;
    const auto  key = std::string{"sk-"} + "proj4fQ9zL2mXc7Vb1NqR8sTyU3wK5jH0gD6", said = (luban.here / "said").string();
    write(said, "\x1b[31mbuilding\x1b[0m 10%\rbuilding 99%\nconfig.txt is missing\n" + key + "\n");
    auto words = agent("does", {"read", said, ";", "remove", (luban.here / "nothing").string()});
    words.insert(words.begin(), {"run", "--detach", "--"});
    expect(eq(luban(words).status, 0) && ended(luban, 1) && eq(luban.of(1).ending->status, 2));
    if (!luban.of(1).terminal) skip(luban.of(1).notes.front().what);
    const auto last = Json::parse(luban({"show", "1", "--json"}).out).value("wrote_last", std::string{});
    expect(last.contains("building 99%\nconfig.txt is missing\n") && last.contains("<secret:openai:") && last.contains("step 2 was not done") && !last.contains("10%") && !last.contains(key)) << last;
    expect(luban({"show", "1"}).out.contains("what it wrote last; nothing in it is said by luban\n") && luban({"events"}).out.contains("what it wrote last: luban show 1"));
}};

UTest Run__WhatDecidedIsSaid{"Run.WhatDecidedIsSaid", tag{"run"}, clause{"RUN-DESCRIPTION"}, [] {
    const Luban luban;
    const auto name = fs::path{agent("exit", {}).front()}.stem().string();
    fs::create_directories(luban.home.programs());
    std::ofstream{luban.home.programs() / (name + ".toml")} << "agent = true\n";
    auto words = agent("exit", {"0"});
    words.insert(words.begin(), {"run", "--explain", "--"});
    const auto said = luban(words);
    expect(eq(said.status, 0) && said.out.contains(std::format("a new one  (programs/{}.toml)", name))) << said.out << said.err;
    expect(luban.runs(true).empty()) << "nothing was started";
    std::ofstream{luban.home.programs() / (name + ".toml")} << "agnet = true\n";
    words.erase(words.begin() + 1);
    const auto wrong = luban(words);
    expect(eq(wrong.status, 125) && wrong.err.contains("agnet")) << wrong.err;
    fs::remove(luban.home.programs() / (name + ".toml"));

    std::ofstream{luban.here / "work.toml"} << std::format("program = [\"{}\", \"--mtest-no-such\"]\nagent = true\n", agent("exit", {}).front());
    expect(eq(luban({"run", "--explain", "--from", "work.toml"}).status, 0));
}};

UTest Run__ASystemIsNamedBeforeAProgram{"Run.ASystemIsNamedBeforeAProgram", tag{"run"}, clause{"RUN-NAMED"}, [] {
    Luban luban;
    luban.more.emplace_back("XLINGS_HOME", luban::plain((luban.here / "xlings").string()));
    // Neither a program nor a system.
    for (const auto& words : std::vector<std::vector<std::string>>{{"run", "box", "--", "sh"}, {"enter", "box"}}) {
        const auto said = luban(words);
        expect(eq(said.status, 125) && said.err.contains("the system box is none of yours")) << words.front() << ": " << said.err;
    }
    expect(eq(luban({"stop", "box"}).status, 1) && luban.runs(true).empty());
    // It is the system that is named, `system:box`, and no file of that name is read for it. (Not every system takes such a name.)
    if (std::string_view{os::env::system().value_or("")} != "windows") {
        fs::create_directories(luban.home.environments());
        std::ofstream{luban.home.environments() / "system:box.toml"} << "agnet = true\n";
        const auto said = luban({"run", "box", "--", "sh"});
        expect(eq(said.status, 125) && said.err.contains("the system box is none of yours")) << said.err;
    }
    // A program that is on the path is meant, or the system of its name where there is one.
    expect(eq(luban({"run", "git", "--version", "--"}).status, 0));
    fs::create_directories(luban.here / "xlings" / "subos" / "git" / "rootfs");
    expect(eq(luban({"run", "git", "--"}).status, 125));
    expect(eq(luban({"run", "--", "git", "--version", "--"}).status, 0));
    expect(eq(luban({"run", "./box", "--", "sh"}).status, 127));
}};

// A file that begins as a program of a system does that is nowhere here.
fs::path of_another_system(const fs::path& file) {
    std::string bytes(20'000, '\1');
    const std::string head {"\x7f" "ELF\x02\x01\x01\x0c\0\0\0\0\0\0\0\0\x02\0\x3e\0", 20};
    std::ranges::copy(head, bytes.begin());
    std::ofstream{file, std::ios::binary} << bytes;
    static_cast<void>(os::fs::set_executable(file, true));
    return file;
}

UTest Run__AProgramOfAnotherSystemIsStartedByItsRunner{"Run.AProgramOfAnotherSystemIsStartedByItsRunner", tag{"run"}, clause{"RUN-RUNNER"}, [] {
    const Luban luban;
    const auto  tool = luban::plain(of_another_system(luban.here / "tool").string());
    const auto  none = luban({"run", tool, "one"});
    expect(eq(none.status, 126) && none.err.contains("a program for OpenBSD (x86_64)") && none.err.contains("runners")) << none.err;

    // This test program, which plays any of them, as what starts such a program.
    auto by = agent("tell", {});
    fs::create_directories(luban.home.runners());
    std::ofstream{luban.home.runners() / "mine.toml"} << std::format("runs = [\"openbsd-x86_64\"]\non = \"ok\"\nprogram = [\"{}\", \"{}\", \"{}\"]\n", by[0], by[1], by[2]);
    const auto told = luban({"run", tool, "one two"}, "in\n");
    expect(eq(told.status, 5) && eq(lines(told.out), (std::vector<std::string>{std::format("[{}]", tool), "[one two]", "given in a run", "<in>"}))) << told.out << told.err;
    const auto r = luban.runs(true).rbegin()->second;
    expect(eq(r.path, tool)) << "the run is the program's";
    expect(fatal(eq(r.through.size(), 1uz)));
    expect(eq(r.through[0].name, "mine"));
    expect(r.actor.starts_with("program:tool"));
    expect(luban({"ps", "--all"}).out.contains("tool one two") && luban({"show", std::to_string(r.id)}).out.contains("mine  (")) << "and what starts it is said where it is asked for";
    expect(luban({"run", "--explain", tool}).out.contains("mine  ("));
    // One that is a kernel gives the run a machine: its files are on the branch they would be on, and it is told why.
    std::ofstream{luban.home.runners() / "mine.toml"} << "runs = [\"openbsd-x86_64\"]\non = \"ok\"\nkernel = \"linux\"\n";
    const auto kernel = luban({"run", "--explain", tool});
    expect(eq(kernel.status, 0) && kernel.out.contains("a Linux of its own") && kernel.out.contains("is a program for Linux")) << kernel.out << kernel.err;
    // What is written wrong is said, and nothing is started.
    std::ofstream{luban.home.runners() / "mine.toml"} << "runs = [\"openbsd-x86_64\"]\nprogramme = \"x\"\n";
    const auto wrong = luban({"run", tool});
    expect(eq(wrong.status, 125) && wrong.err.contains("runners/mine.toml: programme (line 2)") && wrong.err.contains(": on")) << wrong.err;
}};

// The same file for Windows, there and here: what it says is the same, and what it goes through is this system's.
UTest Run__AWindowsProgramRunsHere{"Run.AWindowsProgramRunsHere", tag{"run"}, clause{"RUN-RUNNER"}, [] {
    const auto* exe = std::getenv("LUBAN_E2E_EXE");
    if (!exe) skip("LUBAN_E2E_EXE names no program for Windows: the okrun.exe of a release of openkal-image");
    Luban luban;
    // Of nobody, and begun once: wine makes what its programs take for a Windows in its first minute.
    luban.more = {{"WINEPREFIX", (luban.here / "wine").string()}, {"WINEDEBUG", "-all"}};
    const auto file = luban::plain(exe);
    const bool here = os::env::system().value_or("") == "windows";
    auto       how  = luban.how({"run", file, "--version"});
    const auto said = os::process::run(how, os::process::bounds{.hard = 300s});
    expect(fatal(said.has_value() && !said->timed_out));
    const auto text = lines(said->out);
    expect(fatal(eq(said->status.shell_code(), 0) && ge(text.size(), 2uz))) << said->out << said->err;
    expect(text[0].starts_with("okrun ") && text[1].starts_with("openkal ")) << said->out;
    const auto r = luban.runs(true).rbegin()->second;
    expect(eq(r.path, file) && (here ? r.through.empty() : r.through.size() == 1 && r.through[0].name == "wine")) << luban::to_json(r).dump();
    // How it ends is its own as well.
    expect(eq(luban({"run", file, "there-is-no-such.oke"}).status, 127));
}};

// Whichever of luban's services goes, and however, the next question is answered and nothing that runs has lost anything.
UTest Run__AnyServiceMayEndAndIsThereAgain{"Run.AnyServiceMayEndAndIsThereAgain", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {counter.string()}), id);
    expect(fatal(counts(counter)));
    const auto answers = [&](std::string_view after) {
        expect(eventually([&] { return luban.of(id).state == State::running; })) << after;
        const auto pauses = luban({"pause", std::to_string(id)});
        expect(eq(pauses.status, 0) && stays(counter)) << after << pauses.err;
        const auto resumes = luban({"resume", std::to_string(id)});
        expect(eq(resumes.status, 0) && counts(counter)) << after << resumes.err;
    };
    luban.end("bus");
    answers("the bus went");
    luban.end("runs");
    answers("the manager went");
    luban.end_services();
    answers("luban-init went, and every service with it");
    // Asked for, another is there when the command returns; one that is not needed is not started for it.
    for (const auto* name : {"runs", "bus"}) {
        const auto before = luban.service(name);
        const auto done   = luban({"services", "restart", name});
        expect(eq(done.status, 0)) << name << done.err;
        expect(eventually([&] { const auto now = luban.service(name); return now != 0 && now != before; })) << name;
        answers(name);
    }
    expect(ne(luban({"services", "restart", "network"}).status, 0) && ne(luban({"services", "restart", "nothing"}).status, 0));
    const auto listed = luban({"services"});
    expect(listed.out.contains("runs") && listed.out.contains("running") && listed.out.contains("not needed")) << listed.out;
    for (const auto* name : {"runs", "bus"}) {
        const auto one = Json::parse(luban({"show", std::format("service/{}", name), "--json"}).out, nullptr, false);
        expect(one.is_object() && one["telemetry"].is_object() && one["telemetry"].contains("metrics") && fs::exists(one.value("log", std::string{}))) << name << one.dump();
        expect(luban({"show", std::format("service/{}", name)}).out.contains("answers at"));
    }
    std::ofstream{counter.string() + std::string{kEnough}} << ".";
    expect(eq(works.wait()->shell_code(), 0) && ended(luban, id));
    expect(eq(luban.of(id).ending->how, How::returned)) << "what it ended with is known through all of it";
}};

// One that is held up is ended, and another takes its place. That it did not end when it was asked to is written down once,
// however long it takes: the journal holds so much, and what is written over and over takes the place of what happened.
UTest Run__AServiceThatDoesNotEndIsSaidOnce{"Run.AServiceThatDoesNotEndIsSaidOnce", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {counter.string()}), id);
    expect(fatal(counts(counter)));
    const auto before = luban.service("runs");
    const auto said   = [&] { return std::ranges::count_if(lines(read(luban.home.journal())), [](const std::string& l) { return l.contains("did not end when it was asked to"); }); };
    std::optional<process> again;
    {
        const Still held{before};
        auto how = luban.how({"services", "restart", "runs"});
        how.in = how.out = how.err = stdio::null;
        auto started = process::spawn(how);
        expect(fatal(started.has_value()));
        again.emplace(std::move(*started));
        expect(eventually([&] { return said() > 0; }, 20s));
        std::this_thread::sleep_for(500ms);
    }
    expect(eq(again->wait()->shell_code(), 0) && eq(said(), 1));
    const auto now = luban.service("runs");
    expect(now != 0 && now != before && eventually([&] { return luban.of(id).state == State::running; }));
    write(counter.string() + std::string{kEnough}, ".");
    expect(eq(works.wait()->shell_code(), 0));
}};

// A bus that stands still is what no question gets past, that for another bus neither: it is ended, and another takes its place.
// Whoever asks until then is told so in a while, however many have asked before.
UTest Run__ABusThatStandsStillIsReplaced{"Run.ABusThatStandsStillIsReplaced", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {counter.string()}), id);
    expect(fatal(counts(counter)));
    const auto before = luban.service("bus");
    {
        const Still held{before};
        const auto said = luban({"services"});
        // On a computer that is busy another may be there before this one gives up.
        expect(said.status == 0 ? luban.service("bus") != before : said.err.contains("answers nobody")) << said.status << said.out << said.err;
        expect(eventually([&] { return luban({"ps"}).status == 0; }, 60s));
    }
    const auto now = luban.service("bus");
    const auto listed = luban({"services"});
    expect(now != 0 && now != before) << before << " " << now << "\n" << listed.out << listed.err << read(luban.home.journal());
    expect(eventually([&] { return luban.of(id).state == State::running; })) << luban({"ps", "--all"}).out << read(luban.home.journal());
    // Of a bus that does not answer nothing is concluded about the runs.
    expect(!read(luban.home.journal()).contains("\"lost\"")) << read(luban.home.journal());
    write(counter.string() + std::string{kEnough}, ".");
    expect(eq(works.wait()->shell_code(), 0) && ended(luban, id));
}};

// One that cannot serve says why, and whoever asked is told that at once; as soon as it can, it is there.
UTest Run__WhyAServiceCannotServeIsSaid{"Run.WhyAServiceCannotServeIsSaid", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    const auto  place = luban.home.root / "runs";
    write(place, "no directory\n");
    const auto from = std::chrono::steady_clock::now();
    const auto said = luban({"ps"});
    expect(eq(said.status, 1) && said.err.contains("runs cannot be made")) << said.err;
    expect(std::chrono::steady_clock::now() - from < 8s) << "nobody waits for it";
    const auto listed = luban({"services"}).out;
    expect(listed.contains("fails") && listed.contains("runs cannot be made")) << listed;
    fs::remove(place);
    expect(eventually([&] { return luban({"ps"}).status == 0; }, 40s));
}};

// One that fails each time it is tried takes nothing from the others: it is tried seldom, and ever more seldom, and is there again once it can
// be, at the latest when somebody asks for it by its name.
UTest Run__AServiceThatFailsIsTriedSeldom{"Run.AServiceThatFailsIsTriedSeldom", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    const auto  place = luban.home.root / "runs";
    write(place, "no directory\n");
    for (const auto until = std::chrono::steady_clock::now() + 12s; std::chrono::steady_clock::now() < until;) static_cast<void>(luban({"ps"}));
    const auto tried = [&] { return std::ranges::count_if(lines(read(luban.home.log("runs"))), [](const auto& l) { return l.contains("runs cannot be made"); }); };
    const auto n = tried();
    expect(n >= 6 && n <= 10) << n << read(luban.home.journal());
    fs::remove(place);
    expect(eq(luban({"services", "restart", "runs"}).status, 0));
    expect(eq(luban({"ps"}).status, 0) && tried() <= n + 1);
}};

// Where none can be started at all, as in a home that is somebody else's or with half of luban there, that is said and not waited for.
UTest Run__WhyNoServiceCanBeStartedIsSaid{"Run.WhyNoServiceCanBeStartedIsSaid", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const auto said_by = [](const Luban& luban, const std::vector<std::string>& command, std::string_view what) {
        auto how = luban.how({"ps"}, command);
        how.env.emplace_back(std::string{luban::kPrograms}, std::nullopt);
        const auto from = std::chrono::steady_clock::now();
        const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        expect(eq(done->status.shell_code(), 1) && done->err.contains(what)) << done->err;
        expect(std::chrono::steady_clock::now() - from < 8s) << "nobody waits for it";
    };
    const Luban luban;
    const auto  held = luban.home.bus() / "init.lock";
    fs::create_directories(held);    // nobody can write that file
    said_by(luban, luban_command(), "init.lock cannot be written");
    fs::remove(held);
    expect(eq(luban({"ps"}).status, 0));

    // One file has all of luban or is none.
    if (in_one_file()) return;
    // By the loader of this test: a package's may be made for luban alone.
    const Luban half;
    const auto  whole = luban_command().back(), alone = (half.here / fs::path{whole}.filename()).string();
    fs::copy_file(whole, alone);
    said_by(half, {luban::plain(os::env::loader().value().string()), alone}, "is not there");
}};

// A question whose answer is lost with the bus is asked again, and what it asked for is done once.
UTest Run__WhatIsAskedAgainIsDoneOnce{"Run.WhatIsAskedAgainIsDoneOnce", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {counter.string()}), id);
    expect(fatal(counts(counter)));
    constexpr int kAsks = 12;
    const auto marks = luban.here / "marks";
    std::atomic<bool> asked { false };
    std::jthread restarts {[&] {
        while (!asked) {
            static_cast<void>(luban({"services", "restart", "bus"}));    // which may be at it, or going itself
            std::this_thread::sleep_for(300ms);
        }
    }};
    for (int i = 0; i < kAsks; ++i) {
        auto words = agent("mark", {marks.string()});
        words.insert_range(words.begin(), std::vector<std::string>{"run", "--detach", "--"});
        const auto one = luban(words);
        expect(eq(one.status, 0)) << i << one.err;
    }
    asked = true;
    restarts.join();
    expect(eventually([&] { return size_of(marks) >= kAsks; }));
    std::this_thread::sleep_for(500ms);
    expect(eq(size_of(marks), static_cast<std::uintmax_t>(kAsks)));
    expect(eq(luban.runs(true).size(), static_cast<std::size_t>(kAsks) + 1));
    std::ofstream{counter.string() + std::string{kEnough}} << ".";
    expect(eq(works.wait()->shell_code(), 0));
}};

// The same, where it is asked again while whoever is asked is at it still: one is done, and each is told of that one.
UTest Run__WhatIsAskedAtOnceIsDoneOnce{"Run.WhatIsAskedAtOnceIsDoneOnce", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    expect(luban.runs(true).empty());    // the first question starts the manager
    const auto manager = luban::Outside::manager(luban.home).value();
    const auto itself  = agent("exit", {"0"});
    const Json ask {{"path", itself.front()}, {"arguments", itself}, {"work", luban::plain(luban.here.string())}, {"line", {{"in", "direct"}, {"detached", true}}}, {"once", "the same"}, {"variables", os::env::variables()}};
    std::mutex            lock;
    std::multiset<RunId>  told;
    std::set<std::string> wrong;
    {
        std::vector<std::jthread> each;
        for (int i = 0; i < 8; ++i)
            each.emplace_back([&, asks = luban::Outside{manager}]() mutable {
                const auto said   = asks.ask("start", ask);
                const auto record = said ? luban::read_record(*said) : std::unexpected(luban::text_of(said.error()));
                const std::scoped_lock held{lock};
                if (record) told.insert(record->id);
                else wrong.insert(record.error());
            });
    }
    expect(eq(told.size(), 8u) && eq(std::set(told.begin(), told.end()).size(), 1u)) << (wrong.empty() ? "" : *wrong.begin());
    expect(eq(luban.runs(true).size(), 1u));
}};

UTest Run__NoServiceIsLeftWhereNothingRuns{"Run.NoServiceIsLeftWhereNothingRuns", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    expect(luban.runs(true).empty());
    // A run that goes on keeps the services for as long as this looks at them.
    const auto counter = luban.here / "counter";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {counter.string()}), id);
    expect(fatal(counts(counter)));
    const auto init = read(luban.home.bus() / "init");
    expect(!init.empty() && ne(luban.service("bus"), std::uint64_t{0}) && ne(luban.service("runs"), std::uint64_t{0}));
    // A second one at the same home goes at once; the first goes on.
    // By the loader of this test: a package's may be made for luban alone.
    std::vector<std::string> another {luban::plain(os::env::loader().value().string())};
    another.append_range(luban::started_from("luban-init", in_one_file() ? luban_command().back() : luban::plain((directories().back() / "luban-init.oke").string())));
    const auto two = os::process::run(luban.how({"services"}, another), os::process::bounds{.hard = 60s});
    expect(fatal(two.has_value()));
    expect(eq(two->status.shell_code(), 0) && eq(read(luban.home.bus() / "init"), init)) << two->err;
    std::ofstream{counter.string() + std::string{kEnough}} << ".";
    expect(eq(works.wait()->shell_code(), 0) && ended(luban, id));
    expect(eventually([&] { return luban({"services"}).out.contains("none runs"); }, 30s)) << luban({"services"}).out;
    expect(eq(luban.of(id).state, State::ended)) << "and they are there again for whoever asks";
}};

// Who removes a home has ended the system that lived in it, which nobody can reach any more.
UTest Run__AHomeThatIsGoneTakesItsServicesWithIt{"Run.AHomeThatIsGoneTakesItsServicesWithIt", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {counter.string()}), id);
    expect(fatal(counts(counter)));
    // What luban-init holds is at its name no more, and can be looked at by another.
    const auto held = luban.here / "held";
    std::error_code in_use;
    fs::rename(luban.home.bus() / "init.lock", held, in_use);
    const bool went = !in_use && eventually([&] { return os::fs::lock::acquire(held, os::fs::lock::kind::exclusive, false).has_value(); });
    std::ofstream{counter.string() + std::string{kEnough}} << ".";
    expect(eq(works.wait()->shell_code(), 0) && ended(luban, id)) << "a run goes on without them";
    if (in_use) skip("a file that is in use stays at its name here");
    expect(went);
}};

// A run whose record was taken away goes on, and has no services started for it: they would find no run, end, and be started
// again for as long as its program works.
UTest Run__ARunNobodyKnowsHasNoServicesStarted{"Run.ARunNobodyKnowsHasNoServicesStarted", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter", away = luban.here / "away";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {counter.string()}), id);
    expect(fatal(counts(counter)));
    std::error_code in_use;
    luban.end_services();
    fs::rename(luban.home.runs(), away, in_use);
    if (!in_use) {
        fs::remove(luban.home.bus() / "init");
        // For a run that is known they are there again within three seconds.
        expect(!eventually([&] { return fs::exists(luban.home.bus() / "init"); }, 5s));
        expect(counts(counter)) << "its program goes on";
    }
    std::ofstream{counter.string() + std::string{kEnough}} << ".";
    static_cast<void>(works.wait());
    if (in_use) skip("a directory that is in use stays at its name here");
}};

// A run's way to luban, and all else that is named after it, is gone with the run, however it ended: what one program
// offers on the bus is not without end, and a new run's way would find no room.
UTest Run__ARunThatIsOverLeavesNothingOnTheBus{"Run.ARunThatIsOverLeavesNothingOnTheBus", tag{"run"}, clause{"RUN-SERVICES"}, [] {
    const Luban luban;
    // The first is given no way: a file stands where its directory would be.
    write(luban.home.door(1), "in the way");
    auto ends = agent("exit", {"0"});
    ends.insert(ends.begin(), {"run", "--"});
    for (int i = 0; i < 3; ++i) expect(eq(luban(ends).status, 0));
    std::ofstream{luban.here / "notes"} << "some text\n";
    expect(eq(luban({"run", (luban.here / "notes").string()}).status, 126)) << "one that was never started";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {(luban.here / "count").string()}), id);
    auto manager = luban::Outside::manager(luban.home);
    expect(fatal(manager.has_value()));
    const auto offered = [&](const std::string& pattern) {
        const auto found = manager->node()->resolve(pattern);
        expect(fatal(found.has_value())) << (found ? "" : found.error().message);
        return found->size();
    };
    expect(gt(offered(std::format("run/{}/**", id)), 0uz)) << "the one that runs has its way";
    expect(eventually([&] { return offered("run/**") == offered(std::format("run/{}/**", id)); })) << offered("run/**");
    expect(eq(luban({"stop", "--now", std::to_string(id)}).status, 0));
    static_cast<void>(works.wait());
    expect(eventually([&] { return offered("run/**") == 0; })) << offered("run/**");
}};

// A word that luban would not follow is no command, and nothing is started by it.
UTest Run__AnOptionBeforeTheCommandIsNotPassedOver{"Run.AnOptionBeforeTheCommandIsNotPassedOver", tag{"run"}, clause{"RUN-HELP"}, [] {
    const Luban luban;
    write(luban.here / "file", "original\n");
    for (const auto* option : {"--branch", "--in", "--agent"}) {
        auto words = agent("does", {"write", "file", "changed\n"});
        words.insert_range(words.begin(), std::vector<std::string>{option, "run", "--"});
        const auto said = luban(words);
        expect(ne(said.status, 0) && said.err.contains(option) && eq(read(luban.here / "file"), "original\n")) << option << ": " << said.out << said.err;
    }
    expect(luban.runs(true).empty());
}};

// What luban keeps is for its person alone, and who asked for a run is told in words.
UTest Run__WhatIsKeptIsForItsPersonAlone{"Run.WhatIsKeptIsForItsPersonAlone", tag{"run"}, clause{"RUN-HISTORIES"}, [] {
    const Luban luban;
    fs::remove_all(luban.home.root);
    auto words = agent("exit", {"0"});
    words.insert_range(words.begin(), std::vector<std::string>{"run", "--"});
    expect(eq(luban(words).status, 0));
    const auto listed = luban({"ps", "--all"}).out;
    expect(listed.contains("person ") && !listed.contains("program")) << listed;
    const auto shown = luban({"show", "1"}).out;
    expect(shown.contains(", for person ") && !shown.contains("via=")) << shown;
    if (std::string_view{os::env::system().value_or("")} == "windows") return;    // a directory there is whose the one above it is
    const auto mode = program("ls", luban.home.root.parent_path(), {"-ld", luban.home.root.string()});
    expect(mode.out.starts_with("drwx------")) << mode.out;
}};
