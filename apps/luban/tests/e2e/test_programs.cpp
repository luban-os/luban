// What a program reads of luban (docs/94-for-programs.md): with `--json` standard output has the answer, or why there is none, and
// nothing beside it, whatever the command and however it ends.
import std;
import luban.test;
import luban.home.version;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;

Words split(std::string_view line) { return line | std::views::split(' ') | std::ranges::to<Words>(); }

// Every command there is, as `luban help --json` has it, without `luban`: with the words it cannot do without.
std::vector<std::pair<Words, std::size_t>> commands(const Luban& luban) {
    const auto all = Json::parse(luban({"help", "--json"}).out, nullptr, false);
    expect(fatal(all.is_object() && all["verbs"].size() > 70)) << all.dump().substr(0, 200);
    std::vector<std::pair<Words, std::size_t>> out;
    for (const auto& v : all["verbs"]) {
        auto words = split(v["command"].get<std::string>());
        words.erase(words.begin());
        if (std::ranges::contains(words, "--beside")) continue;    // `run`, once more
        out.emplace_back(std::move(words), std::ranges::count_if(v["arguments"], [](const Json& a) { return a.value("required", false); }));
    }
    return out;
}

std::string plain(const fs::path& at) { return luban::plain(at.string()); }
std::string as_line(const Words& words) { return words | std::views::join_with(' ') | std::ranges::to<std::string>(); }

}  // namespace

UTest Programs__WhateverIsAskedIsAnsweredAsJson{"Programs.WhateverIsAskedIsAnsweredAsJson", tag{"programs"}, clause{"RUN-PROGRAMS"}, [] {
    Luban luban;
    luban.more.emplace_back("PATH", luban.here.string());    // no way to be an administrator, and no program of the person's
    luban.more.emplace_back("LUBAN_LANG", "zh");
    for (const auto& [command, least] : commands(luban)) {
        const auto one = as_line(command);
        // Words that do not read: an option there is none of.
        auto odd = command;
        odd.insert(odd.end(), {"--json", "--no-such-option"});
        const auto no  = luban(odd);
        const auto why = Json::parse(no.out, nullptr, false);
        expect(ne(no.status, 0) && why.is_object() && eq(why.value("code", std::string{}), "invalid-argument") && eq(why["why"].size(), 1uz) && !why["next"].empty()) << one << ": " << no.out << no.err;
        // The first of the words a person of that language would read is in theirs, and here it is not.
        expect(no.out.contains("has no option --no-such-option")) << one << ": " << no.out;
        // A word that is missing.
        if (least != 0) {
            auto few = command;
            few.push_back("--json");
            const auto less = Json::parse(luban(few).out, nullptr, false);
            expect(less.is_object() && eq(less.value("code", std::string{}), "invalid-argument")) << one << ": " << less.dump();
        }
        // What prepares this system for everybody is not tried here.
        if (one == "setup") continue;
        // And words that read, where nothing is what they name: an answer or a refusal, as the whole of what is said. A system may be
        // made under any name, and is where this one has a Linux of luban's own: that is asked for one no system can have.
        auto all = command;
        all.push_back("--json");
        for (std::size_t i = 0; i < least; ++i) all.push_back(one == "new" ? "no/name" : "nothing-here");
        const auto said   = luban(all);
        const auto answer = Json::parse(said.out, nullptr, false);
        expect(answer.is_object() || answer.is_array()) << one << ", " << said.status << ": " << said.out << said.err;
        if (said.status != 0) expect(answer.is_object() && !answer.value("why", Json::array()).empty() && answer.contains("code")) << one << ", " << said.status << ": " << said.out;
    }
}};

// Where something is done, the answer is what it is now: also of a command that has nothing to say to a person.
UTest Programs__WhatIsDoneIsAnsweredAsJson{"Programs.WhatIsDoneIsAnsweredAsJson", tag{"programs"}, clause{"RUN-PROGRAMS"}, [] {
    const Luban luban;
    RunId       id      = 0;
    const auto  counter = luban.here.parent_path() / "counter", given = luban.here / "given";
    auto        program = luban.start({}, agent("count", {counter.string()}), id);
    const auto  run     = std::to_string(id);
    write(luban.here / "how.md", "Look at the clock.\n");
    const Words all[] = {
        {"services", "start"}, {"services"}, {"me"}, {"ps"}, {"show", run}, {"pause", run}, {"resume", run}, {"stop", "--now", run},
        {"agent", "new", "dev"}, {"agent", "set", "dev", "--purpose", "to look"}, {"agent", "history", "dev"}, {"agent", "keys", "dev"}, {"agent", "rekey", "dev"}, {"agent", "fork", "dev", "other"},
        {"agent", "export", "dev", plain(given)}, {"agent", "rm", "--yes", "other"}, {"agent"}, {"show", "agent/dev"},
        {"remember", "to look at the clock"}, {"recall", "clock"}, {"remember", "--useful", "1"}, {"forget", "1"},
        {"skill", "new", "clock", "--description", "The time", "--how", plain(luban.here / "how.md")}, {"skill"}, {"show", "skill/clock"}, {"skill", "rm", "--shared", "clock"},
        {"notify", "it is late"}, {"notices"}, {"events"}, {"sessions"}, {"link"}, {"node"}, {"matter"}, {"task"}, {"relation"}, {"may"}, {"show", "environment/confined"}, {"show", "service/runs"},
        {"setup", "--language", "en"}, {"services", "restart", "runs"}, {"stop", "--all"}};
    for (const auto& words : all) {
        // Before the command, where it is never a word of what is said or of a program.
        auto asked = words;
        asked.insert(asked.begin(), "--json");
        const auto said   = luban(asked);
        const auto answer = Json::parse(said.out, nullptr, false);
        expect(eq(said.status, 0) && !answer.is_discarded() && !(answer.is_object() && answer.contains("code"))) << as_line(words) << ", " << said.status << ": " << said.out << said.err;
    }
}};

UTest Programs__WhatLubanIsAndWhatItCanDoHere{"Programs.WhatLubanIsAndWhatItCanDoHere", tag{"programs"}, clause{"RUN-PROGRAMS"}, [] {
    const Luban luban;
    const auto is = Json::parse(luban({"--version", "--json"}).out, nullptr, false);
    expect(eq(is, Json({{"client", "luban"}, {"version", luban::kVersion}, {"interface", luban::kInterface}}))) << is.dump();
    const auto said = luban({"setup", "--check", "--json"});
    const auto can  = Json::parse(said.out, nullptr, false).value("abilities", Json::array());
    expect(eq(can.size(), 7uz) && eq(can[0]["name"], "names") && eq(can[6]["name"], "systems")) << said.out;
    for (const auto& c : can) expect(!c["what"].get<std::string>().empty() && (c["there"].get<bool>() ? !c.contains("missing") : !c.value("missing", std::string{}).empty())) << c.dump();
    expect(eq(can[1]["name"], "confined") && eq(said.status == 0, can[1]["there"].get<bool>())) << said.status;
    expect(eq(can[1]["holds"].size(), 3uz)) << can[1].dump();
}};

// A run that goes on by itself is one answer as well, whether it began or not.
UTest Programs__ARunIsOneAnswer{"Programs.ARunIsOneAnswer", tag{"programs"}, clause{"RUN-PROGRAMS"}, [] {
    const Luban luban;
    Words goes_on {"run", "--json", "--detach", "--"};
    goes_on.append_range(agent("exit", {"0"}));
    const auto began = Json::parse(luban(goes_on).out, nullptr, false);
    expect(began.is_object() && began.value("run", 0) == 1) << began.dump();
    const auto not_begun = luban({"run", "--json", "--detach", "--", "no-such-program-anywhere"});
    const auto why       = Json::parse(not_begun.out, nullptr, false);
    expect(eq(not_begun.status, 127) && why.is_object() && !why["why"].empty()) << not_begun.out << not_begun.err;
    // One that waits for it has the program's output, and an answer only where there was no program.
    write(luban.here / "no-program", "neither\n");
    for (const auto& name : {luban.here / "not-there", luban.here / "no-program"}) {
        const auto none = luban({"run", "--json", "--", plain(name)});
        const auto said = Json::parse(none.out, nullptr, false);
        expect(ne(none.status, 0) && said.is_object() && eq(said.value("code", std::string{}), "failed")) << none.status << none.out << none.err;
    }
    Words says {"--json", "run", "--"};
    says.append_range(agent("does", {"write", "file", "text"}));
    expect(eq(luban(says).status, 0) && luban(says).out.empty()) << luban(says).out;
}};

// The shell asks at every press of a key: what is said is on the disk, and no service is started to say it.
UTest Programs__AShellIsToldWhatMayStandThere{"Programs.AShellIsToldWhatMayStandThere", tag{"programs"}, clause{"RUN-COMPLETES"}, [] {
    Luban luban;
    const auto first = [&](Words words) {
        words.insert(words.begin(), "__complete");
        const auto r = luban(words);
        expect(eq(r.status, 0)) << r.err;
        Words out;
        for (const auto line : r.out | std::views::split('\n'))
            if (const std::string_view l {line}; !l.empty()) out.emplace_back(l.substr(0, l.find('\t')));
        return out;
    };
    expect(std::ranges::contains(first({"ru"}), "run") && !std::ranges::contains(first({"ru"}), "ps"));
    expect(std::ranges::contains(first({"setup", "--comp"}), "--completion"));
    expect(std::ranges::contains(first({"run", "--in", ""}), "confined"));
    // As PowerShell on Windows says an empty word.
    expect(eq(first({"run", "--in", R"("")"}), first({"run", "--in", ""})));
    expect(fs::is_empty(luban.home.root)) << "something was started, or written";
    const auto counter = luban.here / "counter";
    auto       program = agent("count", {counter.string()});
    program.insert(program.begin(), {"run", "--detach", "--"});
    expect(fatal(eq(luban(program).status, 0) && counts(counter)));
    expect(std::ranges::contains(first({"stop", ""}), "1"));
    std::ofstream{counter.string() + std::string{kEnough}} << ".";
    expect(fatal(ended(luban, 1)));
    expect(!std::ranges::contains(first({"stop", ""}), "1") && std::ranges::contains(first({"show", ""}), "1")) << "what is over is looked at, and not ended again";
    for (const auto shell : {"bash", "zsh", "fish", "powershell"}) expect(luban({"setup", "--completion", shell}).out.contains("luban __complete")) << shell;
    expect(ne(luban({"setup", "--completion", "ksh"}).status, 0));
}};
