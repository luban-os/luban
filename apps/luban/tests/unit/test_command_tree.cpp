// The commands are declared once: what a person reads, what a program reads and what a command line may hold.
import std;
import luban.run.record;
import luban.cli.command_tree;
import luban.authority.verbs;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
using Words = std::vector<std::string>;

namespace {

Typed read(Words words) { return read_line(words).value_or(Typed{}); }
std::string wrong(Words words) {
    const auto read = read_line(words);
    return read ? "it reads" : read.error().what;
}

}  // namespace

UTest Tree__AProgramsWordsAreItsOwn{"Tree.AProgramsWordsAreItsOwn", tag{"run"}, clause{"RUN-HELP"}, [] {
    const auto run = read({"run", "--memory=8G", "--as", "dev", "omp", "--json", "--branch"});
    expect(eq(run.words, Words{"omp", "--json", "--branch"}) && eq(run.value("--memory").value_or(""), "8G") && !run.json() && run.has("--as"));
    const auto agent = read({"agent", "new", "dev", "--purpose", "to help", "--", "omp", "--model", "x"});
    expect(eq(agent.command, "agent new") && eq(agent.words, Words{"dev", "omp", "--model", "x"}) && eq(agent.value("--purpose").value_or(""), "to help"));
    // One that has no program takes its options anywhere.
    const auto take = read({"take", "12", "--yes", "--json"});
    expect(eq(take.words, Words{"12"}) && take.has("--yes") && take.json());
    expect(read({"remember", "stop", "it", "first", "--about", "run.stop", "--about", "runs"}).words.size() == 3);
}};

UTest Tree__WhatDoesNotReadIsSaid{"Tree.WhatDoesNotReadIsSaid", tag{"run"}, clause{"RUN-HELP"}, [] {
    expect(wrong({"run", "--agnet", "x"}).contains("--agent")) << wrong({"run", "--agnet", "x"});
    expect(wrong({"agent", "nwe", "x"}).contains("new")) << wrong({"agent", "nwe", "x"});
    // A word that is no command names those that may be meant: what others call it, and what is spelled like it.
    const auto meant = [](std::string word) { return read_line(Words{std::move(word)}).error().near; };
    expect(eq(meant("list").front(), std::string{"ls"}) && eq(meant("entr"), Words{"enter"}) && eq(meant("undo").front(), std::string{"take --undo"}) && meant("zzzzzz").empty());
    for (const auto& [other, ours] : tree().synonyms) expect(!is_command(other) && read_line(ours | std::views::split(' ') | std::ranges::to<Words>()).error_or(Misread{}).near.empty()) << other << ours;
    expect(wrong({"allow"}).contains("a word more") && wrong({"show", "1", "2"}).contains("`2`"));
    expect(wrong({"take", "1", "--yes=no"}).contains("no value") && wrong({"run", "--memory"}).contains("needs a value"));
    expect(!is_command("bus") && !is_command("agent new") && is_command("agent"));
}};

UTest Tree__EveryVerbIsDescribed{"Tree.EveryVerbIsDescribed", tag{"run"}, clause{"RUN-HELP"}, [] {
    list_with({"move", "aflow"});
    const auto all = description();
    list_with({});
    std::map<std::string, Json> verbs;
    for (const auto& v : all["verbs"]) {
        expect(verbs.emplace(v["name"].get<std::string>(), v).second) << v["name"].dump() << "is one command's";
        // The command it names is one, with these words.
        const auto command = v["command"].get<std::string>().substr(std::string_view{"luban "}.size());
        Words words = command | std::views::split(' ') | std::ranges::to<Words>();
        for (const auto& a : v["arguments"]) words.push_back(a.value("required", false) ? "x" : "y");
        expect(read_line(words).has_value()) << command << wrong(words);
    }
    for (const auto& v : kVerbs)
        expect(verbs.contains(std::string{v.name}) || v.name == "connect" || v.name == "device.use" || v.name == "system.change" || v.name == "host.run" || v.name.ends_with(".lend")) << v.name << "has no command";
    expect(eq(verbs["run.stop"]["effect"].get<std::string>(), "irreversible") && verbs["may.allow"].value("owner", false) && !verbs["run.stop"].value("owner", false));
    // A run beside the one that asks is a verb of its own, and a word of `run`.
    expect(eq(verbs["run.beside"]["command"].get<std::string>(), "luban run --beside") && eq(verbs["run.beside"]["effect"].get<std::string>(), "external"));
    // What a person reads is the same.
    for (const auto& [name, v] : verbs) expect(eq(v["summary"].get<std::string>(), std::string{verb(name).does}) && (v.contains("category") || name == "run.beside")) << name;
}};
