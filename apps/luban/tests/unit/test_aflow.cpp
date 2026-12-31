// What the code of an action flow finds, and the command each of its requests is.
import std;
import luban.authority.verbs;
import luban.cli.aflow;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {
using Words = std::vector<std::string>;
std::string line(std::string_view verb, const Json& args, const Json& options = Json::object()) {
    const auto words = words_of(verb, args, options);
    return words ? *words | std::views::join_with(' ') | std::ranges::to<std::string>() : "- " + words.error();
}
}  // namespace

UTest Flow__ARequestIsACommand{"Flow.ARequestIsACommand", tag{"run"}, clause{"FLOW-CODE"}, [] {
    expect(eq(line("run.list", Json::array(), {{"all", true}}), "ps --all"));
    expect(eq(line("run.stop", {12}, {{"now", false}, {"all", nullptr}}), "stop -- 12"));
    expect(eq(line("run.start", {"make", "-j", 4}, {{"branch", true}, {"hideSecretsIn", {".env", "keys"}}, {"memory", "8G"}}), "run --branch --hide-secrets-in=.env --hide-secrets-in=keys --memory=8G -- make -j 4"));
    expect(eq(line("run.beside", {"ls"}), "run --beside -- ls") && eq(line("agent.new", {"dev"}, {{"purpose", "tests"}}), "agent new --purpose=tests -- dev"));
    // A word that looks like an option is none, and an option that is none of a command's is said by the command.
    expect(eq(line("run.stop", {"--all"}), "stop -- --all"));
    for (const auto& [verb, args, options] : {std::tuple<std::string_view, Json, Json>{"run.stop", {{{"run", 1}}}, Json::object()}, {"run.stop", {true}, Json::object()}, {"run.stop", {1}, {{"now", {{"a", 1}}}}},
                                              {"run.stop", {1}, {{"--now", true}}}, {"run.stop", {1}, {{"no w", true}}}, {"run.stop", {1}, {{"", true}}}, {"no.such", Json::array(), Json::object()}})
        expect(line(verb, args, options).starts_with("- ") || verb == "run.stop") << verb << args.dump() << options.dump() << line(verb, args, options);
    expect(line("run.stop", {1}, {{"no w", true}}).starts_with("- ") && line("run.stop", {true}).starts_with("- ") && line("run.stop", {1}, {{"now", {{"a", 1}}}}).starts_with("- "));
    for (const auto* never : {"node.set", "aflow.run", "run.attach", "system.enter", "agent.admin"}) expect(line(never, Json::array()).starts_with("- ")) << never;
}};

UTest Flow__TheTypesAreThoseOfTheCommands{"Flow.TheTypesAreThoseOfTheCommands", tag{"run"}, clause{"FLOW-CODE"}, [] {
    const auto types = declared_for_flows();
    for (const std::string_view has : {"interface Run {", "start(program: (string | number)[], options?: { branch?: boolean;", "hideSecretsIn?: (string | number)[];", "Promise<Ran>", "Promise<Run[]>", "Promise<Diff>", "declare const args: any"})
        expect(types.contains(has)) << has;
    for (const auto& v : described())
        if (!for_a_flow(verb(v.name))) expect(!types.contains(v.summary)) << v.name;
    // Every other is there, and each is a command that reads.
    for (const auto& v : described())
        if (for_a_flow(verb(v.name))) expect(types.contains(v.summary) && !command_of(v.name).empty()) << v.name;
}};
