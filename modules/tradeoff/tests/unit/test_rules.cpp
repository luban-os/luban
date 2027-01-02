// Trade-offs that are chosen by themselves, where a person said so.
import std;
import luban.tradeoff.rules;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {

constexpr std::string_view kTwo = R"(# for the office
[[rule]]
name  = "large builds"
on    = "run.started"
if    = { "run.command" = "make*", "run.environment" = "work" }
set   = { "xfs.spare" = "on" }
until = "run.ended"

# the disk is small
[[rule]]
name = "little room"
on   = ["disk"]
if   = { "disk.free" = "< 10%", for = "1m" }
set  = { "xfs.size" = "1G", "xfs.spare" = "off" }
)";

Facts run(std::string command, std::string environment) { return {{"run.command", {.word = std::move(command)}}, {"run.environment", {.word = std::move(environment)}}}; }
Facts disk(std::uint64_t free) { return {{"disk.free", {.number = free, .of = 1000}}}; }
std::string changed(std::string_view text, std::string_view what, std::string_view to) { return std::string{text}.replace(text.find(what), what.size(), to); }

}  // namespace

UTest Rules__OneAboutRunsHoldsUntilTheyEnd{"Rules.OneAboutRunsHoldsUntilTheyEnd", tag{"run"}, clause{"RUN-RULES"}, [] {
    const auto rules = read_rules(kTwo).value();
    auto now = after(rules, {}, {.what = kRunStarted, .run = 1, .facts = run("make -j8", "branch"), .now = 1000});
    expect(chosen_by(rules, now).empty()) << "another environment";
    now = after(rules, now, {.what = kRunStarted, .run = 2, .facts = run("make -j8", "work"), .now = 2000});
    expect(chosen_by(rules, now).at("xfs.spare") == std::pair<std::string, std::string>{"on", "large builds"});
    // Two of them at once: it holds until the last has ended, and no longer.
    now = after(rules, now, {.what = kRunStarted, .run = 3, .facts = run("make test", "work"), .now = 3000});
    now = after(rules, now, {.what = kRunEnded, .run = 2, .now = 4000});
    expect(chosen_by(rules, now).contains("xfs.spare"));
    now = after(rules, now, {.what = kRunEnded, .run = 1, .now = 4500});
    now = after(rules, now, {.what = kRunEnded, .run = 3, .now = 5000});
    expect(chosen_by(rules, now).empty());
    // The same again is the same.
    expect(read_standings(to_json(now)) == now);
}};

UTest Rules__OneAboutTheComputerHoldsAsLongAsItIsSo{"Rules.OneAboutTheComputerHoldsAsLongAsItIsSo", tag{"run"}, clause{"RUN-RULES"}, [] {
    const auto   rules = read_rules(kTwo).value();
    std::int64_t time  = 1'000'000;
    Standings    now;
    const auto   at = [&](std::uint64_t free, std::int64_t later) { return now = after(rules, now, {.what = kDisk, .facts = disk(free), .now = time += later}), chosen_by(rules, now).contains("xfs.size"); };
    expect(!at(50, 0) && !at(50, 59'000) && at(50, 1000)) << "for a minute";
    // It stays for a while as it is, also where what it needs comes and goes.
    expect(at(500, 1000) && at(500, 28'000) && !at(500, 1000));
    expect(!at(50, 1000) && !at(500, 30'000) && !at(50, 1000)) << "the minute begins anew";
    // One that goes back and forth is let go, and said to be.
    for (int i = 0; i < 20; ++i) at(i % 2 == 0 ? 50 : 500, 60'000), at(i % 2 == 0 ? 50 : 500, 60'000);
    expect(now.at("little room").off && chosen_by(rules, now).empty());
    // Of two that choose the same the later one counts.
    now = after(rules, {}, {.what = kRunStarted, .run = 2, .facts = run("make", "work"), .now = time});
    now = after(rules, now, {.what = kDisk, .facts = disk(1), .now = time});
    now = after(rules, now, {.what = kDisk, .facts = disk(1), .now = time + 60'000});
    expect(chosen_by(rules, now).at("xfs.spare").first == "off");
}};

UTest Rules__WhatDoesNotReadIsSaid{"Rules.WhatDoesNotReadIsSaid", tag{"run"}, clause{"RUN-RULES"}, [] {
    expect(read_rules("").value().empty());
    for (const auto& [what, to] : {std::pair<std::string_view, std::string_view>{R"("run.started")", R"("run.begun")"}, {R"("run.started")", R"(["run.started", "disk"])"}, {"until = \"run.ended\"", ""}, {R"("xfs.spare" = "on")", R"("xfs.spare" = "loud")"},
                                   {R"("xfs.spare" = "on")", R"("gpu.color" = "red")"}, {"\"make*\"", "\"> 3\""}, {"\"run.environment\"", "\"run.weather\""}, {R"("< 10%")", R"("10%")"}, {R"("< 10%")", R"("< ten")"}, {"little room", "large builds"},
                                   {R"(["disk"])", R"(["disk"])" "\nuntil = \"run.ended\""}, {R"("disk.free")", R"("run.command")"}, {"set  = {", "sets = {"}})
        expect(!read_rules(changed(kTwo, what, to))) << what << to;
}};

UTest Rules__OneIsWrittenAndTakenOutAgain{"Rules.OneIsWrittenAndTakenOutAgain", tag{"run"}, clause{"RUN-RULES"}, [] {
    const Rule  more {.name = "memory for \"all\"", .on = {std::string{kMemory}}, .needs = {{Condition::Is::less, "memory.free", "8 GiB"}}, .lasting = std::chrono::seconds{90}, .sets = {{"xfs.age", "1d"}}, .until = {}};
    const auto  text = with_rule(kTwo, more).value();
    const auto  read = read_rules(text).value();
    expect(text.starts_with(kTwo) && read.size() == 3 && read[2].name == more.name && read[2].lasting == more.lasting && line_of(read[2].needs[0]) == "memory.free < 8 GiB") << text;
    expect(is_so(read[2], {{"memory.free", {.number = (8ull << 30) - 1}}}) && !is_so(read[2], {{"memory.free", {.number = 8ull << 30}}}) && !is_so(read[2], {}));
    expect(!with_rule(kTwo, {.name = "large builds", .on = {"memory"}, .sets = {{"xfs.age", "1d"}}}) && !with_rule(kTwo, {.name = "x", .on = {"memory"}, .sets = {{"xfs.age", "soon"}}}));
    // The rest is as the person wrote it, what they say above each as well.
    expect(eq(without_rule(text, more.name).value(), std::string{kTwo}));
    const auto one = without_rule(kTwo, "large builds").value();
    expect(one.starts_with("# the disk is small\n[[rule]]\nname = \"little room\"") && read_rules(one).value().size() == 1) << one;
    expect(without_rule(one, "little room").value().empty() && !without_rule(one, "none"));
}};
