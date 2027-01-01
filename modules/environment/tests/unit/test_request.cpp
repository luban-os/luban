// What a run is asked for: read from a file, and decided by the first source that says it.
import std;
import luban.environment.choice;
import luban.environment.request;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
using namespace std::chrono_literals;

UTest Description__AFileSaysWhatItSays{"Description.AFileSaysWhatItSays", tag{"run"}, clause{"RUN-DESCRIPTION"}, [] {
    const auto asked = read_asked("program = [\"omp\", \"-p\", \"a b\"]\nin = \"agent\"\nfiles = \"branch\"\nas = \"dev\"\ndetached = true\n");
    expect(fatal(asked.has_value()));
    expect(eq(asked->program, (std::vector<std::string>{"omp", "-p", "a b"})));
    expect(eq(*asked->in, "agent"));
    expect(eq(*asked->files, "branch"));
    expect(eq(*asked->as, "dev"));
    expect(*asked->detached && !asked->agent);
    expect(read_asked("").value() == Asked{});
}};

UTest Description__AWordItDoesNotKnowIsRefused{"Description.AWordItDoesNotKnowIsRefused", tag{"run"}, clause{"RUN-DESCRIPTION"}, [] {
    for (const auto& [text, where] : {std::pair{"progam = [\"omp\"]", "progam (line 1)"}, {"in = 3", "in (line 1)"}, {"\nin = \"\"", "in (line 2)"},
                                      {"program = \"omp\"", "program (line 1)"}, {"program = [\"omp\", 1]", "program (line 1)"},
                                      {"agent = \"yes\"", "agent (line 1)"}, {"memory = \"8 G\"", "memory (line 1)"}, {"time = \"2\"", "time (line 1)"},
                                      {"needs = { file = [] }", "needs.file (line 1)"}, {"needs = { files = [{ to = \"~/x\" }] }", "needs.files[1].at (line 1)"}, {"a = [", "line 1"}}) {
        const auto asked = read_asked(text);
        expect(fatal(!asked.has_value())) << text;
        expect(eq(asked.error().front().where, where)) << text << ": " << asked.error().front().what;
    }
    // All of it is said, not the first alone.
    expect(eq(read_asked("in = 3\nas = 4\nis = 5\n").error().size(), 3uz));
}};

UTest Description__WhatAProgramNeedsIsAddedUp{"Description.WhatAProgramNeedsIsAddedUp", tag{"run"}, clause{"RUN-DESCRIPTION"}, [] {
    const auto known = read_asked("agent = true\nmemory = \"8G\"\n[needs]\nfiles = [{ at = \"~/.omp\", write = true }, { at = \"~/notes\" }]\nconnect = [\"models\"]\n");
    const auto mine  = read_asked("time = \"90m\"\nmemory = 1024\n[needs]\nfiles = [{ at = \"~/notes\", write = true, hide = [\"private/\"] }]\nconnect = \"all\"\nvariables = [\"A_KEY\"]\n");
    expect(fatal(known.has_value() && mine.has_value()));
    const auto d = described(std::vector<Source>{{"mine", *mine}, {"known", *known}});
    expect(eq(d.memory->value, 1024u) && eq(d.memory->by, "mine") && eq(d.time->value, 90min));
    expect(fatal(eq(d.needs.places.size(), 2uz)));
    expect(eq(d.needs.places[0].at, "~/notes") && d.needs.places[0].write && eq(d.needs.places[0].hidden, (std::vector<std::string>{"private"})));
    expect(eq(d.needs.places[1].at, "~/.omp") && d.needs.every_host && eq(d.needs.hosts, (std::vector<std::string>{"models"})) && eq(d.needs.variables, (std::vector<std::string>{"A_KEY"})));
}};

UTest Description__TheFirstSourceThatSaysItDecides{"Description.TheFirstSourceThatSaysItDecides", tag{"run"}, clause{"RUN-DESCRIPTION"}, [] {
    const std::vector<Source> sources {
        {"the command line", {.program = {"omp"}, .files = "original"}},
        {"run.toml", {.program = {"other"}, .in = "confined", .files = "branch"}},
        {"programs/omp.toml", {.in = "branch", .agent = true}},
    };
    const auto d = described(sources);
    expect(eq(d.program, (std::vector<std::string>{"omp"})));
    expect(eq(d.in.value, "confined") && eq(d.in.by, "run.toml"));
    expect(eq(d.files.value, "original") && eq(d.files.by, "the command line"));
    expect(d.agent.value && eq(d.agent.by, "programs/omp.toml"));
    expect(!d.detached.value && eq(d.detached.by, "the default"));

    const auto nothing = described({});
    expect(eq(nothing.in.value, "direct") && eq(nothing.files.value, "") && !nothing.agent.value && !nothing.as);
}};

UTest Description__TheFilesAreTheEnvironmentsUnlessTheyAreNamed{"Description.TheFilesAreTheEnvironmentsUnlessTheyAreNamed", tag{"run"}, clause{"RUN-DESCRIPTION"}, [] {
    const auto of = [](Asked line, Asked known) {
        const auto d = described(std::vector<Source>{{"line", std::move(line)}, {"known", std::move(known)}});
        return std::format("{} by {}, {} by {}", d.in.value, d.in.by, d.files.value.empty() ? "its own" : d.files.value, d.files.by);
    };
    expect(eq(of({.files = "branch"}, {}), "branch by line, branch by line"));
    expect(eq(of({.files = "original"}, {}), "direct by line, original by line"));
    expect(eq(of({.agent = true}, {}), "branch by the default for an agent, its own by the default for an agent"));
    expect(eq(of({.files = "original", .agent = true}, {}), "direct by line, original by line"));
    // Who names an environment does not want another's files with it.
    expect(eq(of({.in = "direct"}, {.in = "branch", .files = "branch"}), "direct by line, its own by line"));
    expect(eq(of({.files = "branch"}, {.in = "direct", .files = "original"}), "direct by known, branch by line"));
    expect(eq(of({}, {.in = "confined"}), "confined by known, its own by known"));
}};

UTest Description__ANameIsAnAgents{"Description.ANameIsAnAgents", tag{"run"}, clause{"RUN-IDENTITY"}, [] {
    const auto named = described(std::vector<Source>{{"a", {.as = "dev"}}, {"b", {.agent = false}}});
    expect(named.agent.value && eq(named.agent.by, "a") && eq(named.as->value, "dev"));
    // Asked for none, a later source's name is none either.
    const auto none = described(std::vector<Source>{{"a", {.agent = false}}, {"b", {.as = "dev"}}});
    expect(!none.agent.value && !none.as);
    const auto fresh = described(std::vector<Source>{{"a", {.agent = true}}, {"b", {.as = "dev"}}});
    expect(fresh.agent.value && !fresh.as);
}};

UTest Description__ARequestThatIsTooLongIsRefused{"Description.ARequestThatIsTooLongIsRefused", tag{"run"}, clause{"RUN-DESCRIPTION"}, [] {
    const auto refused = [](const Request& r) {
        const auto read = read_request(to_json(r));
        return read ? std::string{} : read.error();
    };
    Request r;
    r.arguments.assign(kMostListed, "a");
    expect(eq(refused(r), std::string{}));
    r.arguments.emplace_back("a");
    expect(refused(r).contains("`arguments` lists 1001 entries")) << refused(r);
    r.arguments.clear();
    r.through = {{.name = "one", .command = std::vector<std::string>(1001, "a")}};
    expect(refused(r).contains("`through.command`")) << refused(r);
    r.through.clear();
    r.environment = Text{"wide.toml", std::string(kLongestText + 1, 'x')};
    expect(refused(r).contains("`wide.toml` is 65537 bytes")) << refused(r);
}};

// What an agent program was asked to begin with is said once: where it goes on, it is started with the rest.
UTest Description__WhatIsSaidOnceIsNotSaidAgain{"Description.WhatIsSaidOnceIsNotSaidAgain", tag{"run"}, clause{"RUN-MOVE"}, clause{"RUN-SLEEP"}, [] {
    using Words = std::vector<std::string>;
    for (const auto& [all, rest] : {std::pair{Words{"omp"}, Words{"omp"}}, {{"omp", "fix it"}, {"omp"}}, {{"omp", "--model", "small", "fix it"}, {"omp", "--model", "small"}},
                                    {{"omp", "--approval-mode=yolo", "fix it", "all"}, {"omp", "--approval-mode=yolo"}}, {{"omp", "-c", "--thinking"}, {"omp", "-c", "--thinking"}}})
        expect(without_what_is_said_once(all) == rest) << rest.size();
}};
