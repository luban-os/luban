// A run that goes on by itself has a terminal, which a person comes to and leaves as often as they like. The person's
// own terminal is made here the same way, on the same bus.
import std;
import luban.test.project;
import luban.test.terminal;
import mcpplibs.cliui.testing;
import mcpplibs.os.env;
import mcpplibs.mtest;
import mcpplibs.os.fs;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;

}  // namespace

UTest Terminal__APersonComesToARunAndLeavesIt{"Terminal.APersonComesToARunAndLeavesIt", tag{"terminal"}, clause{"RUN-TERMINAL"}, [] {
    const AtATerminal me;
    const auto id = me.leaves(agent("talks", {}));
    if (!me.of(id).terminal) skip(me.of(id).notes.front().what);
    const Words attach {"attach", std::to_string(id)};
    {
        auto screen = me.at({70, 20}, attach);
        expect(fatal(screen.shows("at a terminal: true"))) << screen.shown();
        screen.types("one\r");
        expect(screen.shows("<one> 70x20")) << screen.shown();
        // Its own key leaves; the run goes on.
        screen.types("\x1c");
        expect(eq(screen.ends(), 0));
    }
    expect(eq(me.of(id).state, State::running));
    {
        // What was written before is there for whoever comes, at another size, and with another terminal's way to tell keys.
        auto screen = me.at({81, 25}, attach);
        expect(screen.shows("<one> 70x20")) << screen.shown();
        screen.types("two\r");
        expect(screen.shows("<two> 81x25")) << screen.shown();
        // Whoever manages the runs is not on the way; the bus is, and the way is taken again.
        me.end("runs");
        screen.types("between\r");
        expect(screen.shows("<between> 81x25") && !screen.is_cut()) << screen.shown();
        me.end("bus");
        expect(screen.is_cut());
        screen.types("three\r");
        expect(screen.shows("<three> 81x25")) << screen.shown();
        screen.types("end\r");
        expect(eq(screen.ends(), 7)) << screen.shown();
    }
    expect(fatal(ended(me, id)));
    expect(eq(me.of(id).ending->status, 7));
    const auto late = me({"attach", std::to_string(id)});
    expect(ne(late.status, 0) && late.err.contains("has ended")) << late.err;
}};

// Its program is one luban knows by its name, whatever is in it.
UTest Terminal__AnAgentThatIsHeldUnaskedIsToldOfOnce{"Terminal.AnAgentThatIsHeldUnaskedIsToldOfOnce", tag{"terminal"}, clause{"RUN-CONFINED"}, [] {
    const AtATerminal me;
    const auto        image = agent("exit", {"0"});
    const auto        named = me.here / "omp.oke";
    fs::copy_file(image.front(), named);
    static_cast<void>(os::fs::set_executable(named, true));
    const auto runs = [&](Words options) {
        options.insert_range(options.begin(), Words{"run"});
        options.append_range(Words{"--", luban::plain(named.string())});
        options.append_range(image | std::views::drop(1));
        auto screen = me.at({160, 40}, options);
        const auto said = screen.all();
        expect(eq(screen.ends(), 0)) << said;
        return said;
    };
    const bool held = luban::Json::parse(me({"run", "--explain", "--json", "--", luban::plain(named.string())}).out).at("environment").at("name") == "confined";
    expect(!runs({"--in", "direct"}).contains("programs/omp.toml"));
    const auto first = runs({});
    expect(eq(first.contains("luban run --in branch -- omp"), held)) << first;
    expect(!runs({}).contains("--in branch"));
}};

UTest Terminal__OneThatEndsUnseenIsTold{"Terminal.OneThatEndsUnseenIsTold", tag{"terminal"}, clause{"RUN-TERMINAL"}, [] {
    const AtATerminal me;
    const auto id = me.leaves(agent("exit", {"3"}));
    expect(fatal(ended(me, id)));
    expect(eq(me.of(id).ending->how, How::returned) && eq(me.of(id).ending->status, 3));
    // One that was started at a terminal has that one.
    RunId here = 0;
    auto works = me.start({}, agent("count", {(me.here / "counter").string()}), here);
    const auto said = me({"attach", std::to_string(here)});
    expect(ne(said.status, 0) && said.err.contains("no terminal to join")) << said.err;
    expect(eq(me({"stop", std::to_string(here)}).status, 0));
}};

// Interrupted once more when its program has ended, a run is over: what it changed is found out later.
UTest Terminal__WhoInterruptsDoesNotWaitForALook{"Terminal.WhoInterruptsDoesNotWaitForALook", tag{"terminal"}, clause{"RUN-TERMINAL"}, clause{"RUN-STOP"}, [] {
    AtATerminal me;
    me.where = me.here / "app";
    write(me.where / "file", "original\n");
    Words words {"run", "--branch", "--"};
    words.append_range(agent("talks", {}));
    auto screen = me.at({80, 20}, words);
    expect(fatal(screen.shows("at a terminal: true"))) << screen.shown();
    static_cast<void>(me({"diff", "1"}));    // whoever keeps the versions is there
    {
        const Still keeper{me.service("versions")};
        screen.types("one\r");
        expect(screen.shows("<one>")) << screen.shown();
        screen.types("end\r");
        expect(screen.shows("<end>")) << screen.shown();
        // Typed until it is heard: before the end of its program was seen it is the program that is interrupted.
        bool heard = false;
        for (int i = 0; i < 10 && !heard; ++i) {
            std::this_thread::sleep_for(500ms);
            screen.types("\x03");
            heard = screen.shows("what run 1 changed was not waited for", 2s);
        }
        expect(heard) << screen.shown();
        expect(eq(screen.ends(), 7));
    }
    expect(eventually([&] { return me.of(1).outcome == luban::Outcome::none; })) << "it is found out later";
}};

// The supervisor of a run that is asked for in another is the service's to start, and the terminal is whoever asks':
// where that is of use to the programs at it alone, the supervisor is started there.
UTest Terminal__ARunInARunIsAtItsTerminal{"Terminal.ARunInARunIsAtItsTerminal", tag{"terminal"}, clause{"RUN-TERMINAL"}, clause{"RUN-PARENT"}, [] {
    const AtATerminal me;
    auto words = luban_command();
    words.insert_range(words.begin(), Words{"run", "--"});
    words.append_range(Words{"run", "--"});
    words.append_range(agent("talks", {}));
    auto screen = me.at({70, 20}, words);
    expect(fatal(screen.shows("at a terminal: true"))) << screen.shown();
    screen.types("one\r");
    expect(screen.shows("<one> 70x20")) << screen.shown();
    screen.types("end\r");
    expect(eq(screen.ends(), 7)) << screen.shown();
    expect(fatal(eq(me.runs(true).size(), 2uz)));
    expect(eq(me.of(2).parent, std::optional<RunId>{1}) && eq(me.of(2).ending->how, How::returned) && eq(me.of(2).ending->status, 7));
}};

// It is a run of the luban outside, whatever the variables say by then of where a luban is at home.
UTest Terminal__ARunInARunIsOfTheSameLuban{"Terminal.ARunInARunIsOfTheSameLuban", tag{"terminal"}, clause{"RUN-TERMINAL"}, clause{"RUN-PARENT"}, [] {
    const AtATerminal me;
    auto words = agent("does", {"home", (me.here / "elsewhere").string(), ";", "answered", "run", "--"});
    words.insert_range(words.begin(), Words{"run", "--"});
    words.append_range(agent("talks", {}));
    auto screen = me.at({70, 20}, words);
    expect(fatal(screen.shows("at a terminal: true"))) << screen.shown();
    screen.types("end\r");
    expect(eq(screen.ends(), 2)) << screen.shown();    // the second step ended as the program did, with another status than 0
    expect(fatal(eq(me.runs(true).size(), 2uz)));
    expect(eq(me.of(2).ending->status, 7) && !fs::exists(me.here / "elsewhere"));
}};

// An interrupt that is typed is the program's: what it does then is done, and its run goes on.
UTest Terminal__WhatIsTypedToInterruptIsTheProgramsOwn{"Terminal.WhatIsTypedToInterruptIsTheProgramsOwn", tag{"terminal"}, clause{"RUN-TERMINAL"}, clause{"RUN-STOP"}, [] {
    const AtATerminal me;
    const auto hears = [](Screen& screen) {
        expect(fatal(screen.shows("at a terminal: true"))) << screen.shown();
        screen.types("\x03");
        expect(fatal(screen.shows("interrupted 1 times"))) << screen.shown();
        std::this_thread::sleep_for(1s);
        screen.types("on\r");
        expect(screen.shows("<on>") && !screen.shown().contains("interrupted 2 times")) << screen.shown();
        screen.types("end\r");
        expect(eq(screen.ends(), 7)) << screen.shown();
    };
    auto words = agent("talks", {});
    words.insert_range(words.begin(), Words{"run", "--"});
    auto screen = me.at({70, 20}, words);
    hears(screen);
    // At one of its own as well, where it is typed by whoever comes to it.
    auto other = me.at({70, 20}, {"attach", std::to_string(me.leaves(agent("talks", {})))});
    hears(other);
}};

// What the service does for a run is shown at the terminal of whoever asked there.
UTest Terminal__WhatIsDoneForARunIsShownAtItsTerminal{"Terminal.WhatIsDoneForARunIsShownAtItsTerminal", tag{"terminal"}, clause{"RUN-TERMINAL"}, clause{"RUN-TAKE"}, [] {
    AtATerminal me;
    me.where = me.here / "app";
    write(me.where / "file", "original\n");
    auto within = agent("does", {"write", "file", "changed\n"});
    within.insert_range(within.begin(), Words{"luban", "run", "--branch", "--"});
    within.append_range(Words{";", "luban", "take", "--yes", "2", ";", "read", "file"});
    auto words = agent("does", within);
    words.insert_range(words.begin(), Words{"run", "--"});
    auto screen = me.at({100, 40}, words);
    expect(screen.shows("run 2 changed 1 file") && screen.shows("taken: 1 file") && screen.shows("changed")) << screen.shown();
    expect(eq(screen.ends(), 0) && eq(read(me.where / "file"), "changed\n")) << screen.shown();
}};

// A question is answered by what is typed first: nobody else reads it, also where luban was asked to do it all before.
UTest Terminal__AQuestionInARunIsAnsweredOnce{"Terminal.AQuestionInARunIsAnsweredOnce", tag{"terminal"}, clause{"RUN-TERMINAL"}, clause{"RUN-TAKE"}, [] {
    AtATerminal me;
    me.where = me.here / "app";
    write(me.where / "file", "original\n");
    auto within = agent("does", {"write", "file", "changed\n"});
    within.insert_range(within.begin(), Words{"luban", "run", "--branch", "--"});
    within.append_range(Words{";", "answered", "take", "2"});
    auto words = agent("does", within);
    words.insert_range(words.begin(), Words{"run", "--"});
    auto screen = me.at({100, 40}, words);
    expect(fatal(screen.shows("[y/N]"))) << screen.shown();
    screen.types("y\r");
    expect(screen.shows("taken: 1 file")) << screen.shown();
    expect(eq(screen.ends(), 0) && eq(read(me.where / "file"), "changed\n")) << screen.shown();
}};

// What git says of a run's files is said by one that luban's service starts for the person, with the streams of their terminal.
// At a terminal it is drawn: with signs, and to the width of the window. What goes through a pipe is neither.
UTest Terminal__WhatIsSaidIsDrawnForAPerson{"Terminal.WhatIsSaidIsDrawnForAPerson", tag{"terminal"}, clause{"RUN-HELP"}, [] {
    AtATerminal me;
    {
        auto screen = me.at({60, 40}, {"entr"});
        expect(screen.shows("there is no") && screen.shows("luban enter") && ne(screen.ends(), 0)) << screen.shown();
        expect(screen.shown().contains('\x1b') && !screen.shown().contains("\u2717")) << "a sign of a terminal's, and no plain one" << screen.shown();
    }
    const auto plain = me({"entr"});
    expect(!plain.err.contains('\x1b') && plain.err.contains("\u2717  there is no")) << plain.err;
}};

UTest Terminal__APersonLooksAtWhatARunChangedAndTakesIt{"Terminal.APersonLooksAtWhatARunChangedAndTakesIt", tag{"terminal"}, clause{"RUN-TERMINAL"}, clause{"RUN-TAKE"}, [] {
    AtATerminal me;
    me.where = me.here / "app";
    write(me.where / "file", "original\n");
    write(me.where / "beside", "original\n");
    git(me.where, {"init", "-q"});
    git(me.where, {"add", "."});
    git(me.where, {"commit", "-q", "-m", "first"});
    auto words = agent("does", {"write", "file", "changed\n", ";", "git", "add", "file", ";", "git", "commit", "-q", "-m", "of the run", ";", "write", "beside", "and this\n", ";", "write", "turned\u202eround", "x\n"});
    words.insert_range(words.begin(), Words{"run", "--branch", "--"});
    auto how = me.how(words);
    how.cwd  = me.where;
    const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
    expect(fatal(done.has_value() && eq(done->status.shell_code(), 0))) << (done ? done->err : "it was not started");
    const auto id = std::to_string(me.runs(true).rbegin()->first);
    {
        auto screen = me.at({100, 40}, {"diff", id});
        expect(screen.shows("of the run") && screen.shows("+and this")) << screen.shown();
        expect(eq(screen.ends(), 0)) << screen.shown();
    }
    auto screen = me.at({100, 40}, {"take", id});
    // The run chose the names of its files: none turns around what a person reads before they agree.
    expect(fatal(screen.shows("turned\\u202eround") && screen.shows("[y/N]"))) << screen.shown();
    screen.types("y\r");
    expect(eq(screen.ends(), 0)) << screen.shown();
    expect(eq(read(me.where / "file"), "changed\n") && eq(read(me.where / "beside"), "and this\n"));
    expect(eq(git(me.where, {"log", "--format=%s", "-1"}), "of the run"));
}};

// Of several runs all is told, and asked about once; the answer is for all of it.
UTest Terminal__APersonIsAskedOnceAboutSeveralRuns{"Terminal.APersonIsAskedOnceAboutSeveralRuns", tag{"terminal"}, clause{"RUN-SEVERAL"}, [] {
    AtATerminal me;
    me.where = me.here / "app";
    write(me.where / "file", "original\n");
    std::vector<std::string> ids;
    for (const auto* name : {"one", "two", "three"}) {
        auto words = agent("does", {"write", name, "1\n"});
        words.insert_range(words.begin(), Words{"run", "--branch", "--"});
        auto how = me.how(words);
        how.cwd  = me.where;
        expect(fatal(os::process::run(how, os::process::bounds{.hard = 60s}).has_value()));
        ids.push_back(std::to_string(me.runs(true).rbegin()->first));
    }
    const auto asked = [&](Words words, std::string_view about, std::string_view answer, std::string_view then = {}) {
        auto screen = me.at({100, 50}, std::move(words));
        expect(fatal(screen.shows(about) && screen.shows("[y/N]"))) << screen.shown();
        screen.types(std::format("{}\r", answer));
        expect(then.empty() || screen.shows(then)) << screen.shown();
        const auto status = screen.ends();
        const auto& all   = screen.all();
        std::size_t questions = 0;
        for (auto at = all.find("[y/N]"); at != all.npos; at = all.find("[y/N]", at + 1)) ++questions;
        expect(eq(questions, 1uz)) << screen.shown();
        return std::pair{status, screen.shown()};
    };
    const auto no = asked({"take", ids[0], ids[1]}, "take all of them?", "n");
    expect(ne(no.first, 0) && !fs::exists(me.where / "one")) << no.second;
    const auto yes = asked({"take", ids[0], ids[1]}, "take all of them?", "y", std::format("luban take --undo {} {}", ids[0], ids[1]));
    expect(eq(yes.first, 0) && fs::exists(me.where / "one") && fs::exists(me.where / "two")) << yes.second;
    const auto back = asked({"take", "--undo", ids[0], ids[1]}, "take all of them back?", "y");
    expect(eq(back.first, 0) && !fs::exists(me.where / "one") && !fs::exists(me.where / "two")) << back.second;
    const auto gone = asked({"drop", ids[0], ids[1], ids[2]}, "drop all of them?", "y");
    expect(eq(gone.first, 0) && me({"ps", "--undecided", "--ids"}).out.empty()) << gone.second;
}};

UTest Terminal__APersonSeesWhatEndsWithAllOfIt{"Terminal.APersonSeesWhatEndsWithAllOfIt", tag{"terminal"}, clause{"RUN-STOP"}, [] {
    AtATerminal me;
    std::vector<std::string> ids;
    for (const auto* counter : {"one", "two"}) {
        auto words = agent("obey", {(me.here / counter).string()});
        words.insert_range(words.begin(), Words{"run", "--detach", "--"});
        expect(fatal(eq(me(words).status, 0)));
    }
    for (const auto& [id, _] : me.runs(false)) ids.push_back(std::to_string(id));
    expect(fatal(eq(ids.size(), 2uz)));
    const auto asked = [&](Words words, std::string_view answer) {
        auto screen = me.at({100, 30}, std::move(words));
        expect(fatal(screen.shows("end all of them, with what they started?") && screen.shows("[y/N]"))) << screen.shown();
        for (const auto& id : ids) expect(screen.shown().contains(std::format("run {}, for ", id))) << screen.shown();
        screen.types(std::format("{}\r", answer));
        return screen.ends();
    };
    expect(ne(asked({"stop", "--all"}, ""), 0) && eq(me.runs(false).size(), 2uz)) << "no word is no";
    expect(eq(asked({"stop", "--all"}, "y"), 0) && me.runs(false).empty());

    // Whoever says so beforehand is not asked, nor about one they name.
    for (const Words& words : {Words{"stop", "--all", "--yes"}, Words{"stop"}}) {
        auto run = agent("obey", {(me.here / "three").string()});
        run.insert_range(run.begin(), Words{"run", "--detach", "--"});
        expect(fatal(eq(me(run).status, 0)));
        auto those = words;
        if (those.size() == 1) those.push_back(std::to_string(me.runs(false).begin()->first));
        auto screen = me.at({100, 30}, those);
        expect(eq(screen.ends(), 0) && !screen.shown().contains("[y/N]") && me.runs(false).empty()) << screen.shown();
    }
}};

// What is asked for daily, looked at as a person has it: what there is to say is longer than any window. Where $LUBAN_PICTURES names a
// directory, what was looked at is drawn there. A command stays whole, to be copied, as a word does, and is none of what is wrong where
// it is wider than the window.
UTest Terminal__WhatIsSaidKeepsToTheWindow{"Terminal.WhatIsSaidKeepsToTheWindow", tag{"terminal"}, clause{"RUN-LAYOUT"}, [] {
    namespace looks = mcpplibs::cliui::testing;
    const auto  many = std::views::repeat(std::string{"many words "}, 24) | std::views::join | std::ranges::to<std::string>();
    AtATerminal me;
    me.where = me.here / "app";
    const Project app {me.where};
    works(me, app.at, {"write", "src/lines", many, ";", "write", "src/one/directory/in/another/a-long-name.txt", many, ";", "remove", "src/other"});
    static_cast<void>(me.leaves(agent("talks", {many})));
    Words fails {"run", "--"}, dev {"agent", "new", "dev", "--purpose", many, "--in", "direct", "--"};
    fails.append_range(agent("exit", {"3"})), dev.append_range(agent("exit", {"0"}));
    static_cast<void>(me(fails));
    expect(fatal(eq(me(dev).status, 0)));

    const auto pictures = mcpplibs::os::env::get("LUBAN_PICTURES");
    const auto look     = [&](const Words& words, std::uint16_t columns) {
        auto screen = me.at({columns, 60}, words);
        looks::Terminal seen {columns, 60};
        seen.wrote(screen.all());
        const auto name = std::format("luban{}{}", words.empty() ? "" : " ", words | std::views::join_with(' ') | std::ranges::to<std::string>());
        auto wrong = seen.faults();
        std::erase_if(wrong, [](const looks::Fault& f) {
            const auto from = f.text.find_first_not_of(' ');
            const bool one  = from != std::string::npos && !std::string_view{f.text}.substr(from).contains(' ');
            return f.what == looks::Fault::What::broken && (one || f.text.contains(" luban "));
        });
        expect(wrong.empty()) << name << "in" << columns << "columns:" << looks::line_of(wrong) << seen.text();
        if (pictures) {
            auto file = std::format("{}-{}-{}.svg", name, columns, me.reads);
            std::ranges::replace(file, ' ', '-'), std::ranges::replace(file, '/', '-');
            write(fs::path{*pictures} / file, looks::svg(seen, std::format("{}  [{}]", name, columns)));
        }
        return seen.text();
    };
    // Of a list, the rows until the first that is empty.
    const auto rows = [](std::string_view text) {
        text.remove_prefix(std::min(text.find_first_not_of('\n'), text.size()));
        return std::ranges::count(text.substr(0, text.find("\n\n")), '\n') + (text.contains("\n\n") ? 1 : 0);
    };
    for (const auto columns : {40, 80, 120}) {
        for (const auto& [words, things] : std::initializer_list<std::pair<Words, std::ptrdiff_t>>{{{"ps"}, 1}, {{"ps", "--all"}, 3}, {{"agent"}, 2}})
            expect(eq(rows(look(words, static_cast<std::uint16_t>(columns))), things + 1)) << words.front() << "in" << columns << "columns: a row for each, and one of names";
        for (const Words& words : {Words{}, {"show", "1"}, {"show", "2"}, {"diff", "1", "--names"}, {"me"}, {"may"}, {"services"}, {"ls"}, {"take", "99"}, {"nothing"}, {"run", "--explain", "--", "nothing"}, {"run", "--help"}, {"help"}})
            look(words, static_cast<std::uint16_t>(columns));
    }
    me.reads = "zh";
    for (const auto columns : {40, 80})
        for (const Words& words : {Words{}, {"help"}, {"help", "runs"}, {"help", "--all"}, {"run", "--help"}, {"ps"}, {"ps", "--all"}, {"show", "1"}, {"show", "2"}, {"diff", "1", "--names"}, {"me"}, {"may"},
                                   {"agent"}, {"services"}, {"ls"}, {"take", "99"}, {"nothing"}, {"run", "--explain", "--", "nothing"}})
            look(words, static_cast<std::uint16_t>(columns));
}};
