// What a run is asked for: read from a file, and decided by the first source that says it.
import std;
import luban.run.description;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;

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
    for (const auto& [text, said] : {std::pair{"progam = [\"omp\"]", "`progam`"}, {"in = 3", "`in`"}, {"in = \"\"", "`in`"},
                                     {"program = \"omp\"", "`program`"}, {"program = [\"omp\", 1]", "`program`"},
                                     {"agent = \"yes\"", "`agent`"}, {"a = [", "line 1"}}) {
        const auto asked = read_asked(text);
        expect(fatal(!asked.has_value())) << text;
        expect(asked.error().contains(said)) << text << ": " << asked.error();
    }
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
