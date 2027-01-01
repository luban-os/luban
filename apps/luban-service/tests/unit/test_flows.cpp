// What an action flow's code asked for, held against what is asked in its name.
import std;
import luban.service.runs.admission;
import luban.service.runs.flows;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

UTest Flows__WhatIsAskedOfARunIsWhatTheCodeSaid{"Flows.WhatIsAskedOfARunIsWhatTheCodeSaid", tag{"flow"}, clause{"FLOW-ASKED"}, [] {
    const auto said = [](const Json& options) { return Json{{"args", {12}}, {"options", options}}; };
    const Json none = Json::object();
    for (const auto* asked : {"pause", "resume", "sleep", "wake", "renew", "stop", "bring", "decide"}) {
        expect(is_said_of_a_run(said(none), asked, 12, none)) << asked;
        expect(!is_said_of_a_run(said(none), asked, 120, none) && !is_said_of_a_run(said(none), asked, 1, none)) << asked << "another run";
        expect(!is_said_of_a_run(said({{"other", true}}), asked, 12, none)) << asked << "what the code said beside is not done";
        const Json both {{"args", {12, 13}}};
        expect(is_said_of_a_run(both, asked, 12, none) && is_said_of_a_run(both, asked, 13, none) && !is_said_of_a_run(both, asked, 14, none)) << asked << "each of several";
        expect(!is_said_of_a_run({{"args", {12, "box"}}}, asked, 12, none) && !is_said_of_a_run({{"args", Json::array()}}, asked, 12, none)) << asked;
    }
    expect(is_said_of_a_run(said({{"now", true}}), "stop", 12, {{"grace", 0}}) && !is_said_of_a_run(said(none), "stop", 12, {{"grace", 0}}) && !is_said_of_a_run(said({{"now", true}}), "stop", 12, none));
    expect(!is_said_of_a_run(said(none), "wake", 12, {{"arguments", {"sh"}}})) << "with other words than it had";
    expect(is_said_of_a_run(said({{"theirs", true}, {"yes", true}}), "bring", 12, {{"theirs", true}, {"json", true}}));
    expect(!is_said_of_a_run(said({{"theirs", true}}), "bring", 12, {{"mine", true}}) && !is_said_of_a_run(said(none), "bring", 12, {{"undo", true}}));
    for (const auto* never : {"windows", "attach", "git", "meet", "write"}) expect(!is_said_of_a_run(said(none), never, 12, none)) << never;
}};

UTest Flows__WhatIsAskedOfASystemIsWhatTheCodeSaid{"Flows.WhatIsAskedOfASystemIsWhatTheCodeSaid", tag{"flow"}, clause{"FLOW-ASKED"}, [] {
    using Words = std::vector<std::string>;
    const Json said {{"args", {"box"}}, {"options", {{"to", 3}}}};
    expect(is_said_of_a_system(said, Words{"rollback", "--to", "3", "box"}) && is_said_of_a_system(said, Words{"rollback", "--json", "--to", "3", "box"}));
    for (const Words& other : {Words{"rollback", "--to", "2", "box"}, Words{"rollback", "box"}, Words{"rollback", "--to", "3", "box-prod"}, Words{"rollback", "--to", "3"}, Words{}})
        expect(!is_said_of_a_system(said, other)) << Json(other).dump();
}};

UTest Flows__WhatIsStartedIsWhatTheCodeSaid{"Flows.WhatIsStartedIsWhatTheCodeSaid", tag{"flow"}, clause{"FLOW-ASKED"}, [] {
    const Home home {std::filesystem::temp_directory_path() / "luban-of-nobody"};
    Record     asks;
    // It finds the project's branch at another path than the project's own.
    asks.elsewhere = {{"/work", "/versions/run-3/files"}};
    // A name no computer has a program of: which one is found by it is not to matter here.
    const Json said {{"args", {"nobodys", "-j", 4}}, {"options", {{"branch", true}, {"memory", "1G"}}}, {"work", "/work"}};
    Request    is {.path = "/usr/bin/nobodys", .arguments = {"nobodys", "-j", "4"}, .through = {}, .work = "/work", .finds = {}, .person = {}, .line = {}, .file = {}, .environment = {}};
    is.line.files  = "branch";
    is.line.memory = 1ull << 30;
    expect(is_said_of_a_start(is, said, home, asks));
    // Another program under the same words, another place, other words, more memory, or with what they may passed on.
    const auto but = [&](auto&& change) {
        auto other = is;
        change(other);
        return is_said_of_a_start(other, said, home, asks);
    };
    expect(!but([](Request& r) { r.path = "/work/own/cc"; }) && !but([](Request& r) { r.work = "/work/below"; }) && !but([](Request& r) { r.arguments.back() = "40"; }));
    expect(!but([](Request& r) { r.line.memory = 2ull << 30; }) && !but([](Request& r) { r.may = {"external@run.beside"}; }) && !but([](Request& r) { r.beside = true; }));
    auto passed = said;
    passed["options"]["may"] = "external@run.beside";
    auto passes = is;
    passes.may  = {"external@run.beside"};
    expect(!is_said_of_a_start(passes, passed, home, asks)) << "whose program it is, is not known where it has variables of theirs";
    expect(!but([](Request& r) { r.again = {"nobodys", "all"}; }) && !but([](Request& r) { r.otherwise = "direct"; }));
    expect(!but([](Request& r) { r.through = {{{"/work/own/loader"}}}; })) << "what starts it is what starts it here";
    // By its place, which is the same file by either name of its directory.
    auto       by_place = said;
    by_place["args"][0] = "./tools/make";
    auto here = is;
    here.arguments.front() = "./tools/make";
    here.path = "/work/tools/make";
    expect(is_said_of_a_start(here, by_place, home, asks));
    here.path = "/work/tools/other/make";
    expect(!is_said_of_a_start(here, by_place, home, asks));
}};
