// What a program in a run may ask for without a person's word, by openas's rules.
import std;
import luban.run.may;
import openas;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;

UTest May__AGrantLetsWhatItSays{"May.AGrantLetsWhatItSays", tag{"run"}, clause{"RUN-MAY"}, [] {
    const auto agent = "agent:dev;via=person:me";
    const auto may   = read_may("cap = \"external\"\ngrants = [\"agent:dev=external@run.start\", \"agent:dev=external@connect#github.com\"]\n");
    expect(fatal(may.has_value())) << (may ? "" : may.error().front().where + may.error().front().what);
    expect(eq(may->grants.size(), 2uz));
    expect(!refusal(*may, "run.start", openas::Effect::external, agent, ""));
    expect(!refusal(*may, "connect", openas::Effect::external, agent, "github.com"));
    // One that acts for the agent has what the agent has.
    expect(!refusal(*may, "run.start", openas::Effect::external, "program:make;via=person:me,agent:dev", ""));

    const auto other = refusal(*may, "connect", openas::Effect::external, agent, "example.org");
    expect(fatal(other.has_value()));
    // What it says would let it does.
    const auto from = other->help.find('"') + 1;
    const auto line = other->help.substr(from, other->help.rfind('"') - from);
    const auto more = read_may(std::format("grants = [\"{}\"]", line));
    expect(fatal(more.has_value())) << line;
    expect(!refusal(*more, "connect", openas::Effect::external, agent, "example.org")) << line;
    expect(refusal(*may, "run.stop", openas::Effect::irreversible, "agent:other;via=person:me", "").has_value());
}};

UTest May__AGrantIsForTheOneAPersonStarted{"May.AGrantIsForTheOneAPersonStarted", tag{"run"}, clause{"RUN-MAY"}, [] {
    // An agent does not come by what `dev` may by calling one it starts `dev`.
    const auto nested = "agent:dev;via=person:me,agent:other";
    const auto may    = read_may("grants = [\"agent:dev=external@run.start\"]");
    expect(fatal(may.has_value()));
    const auto no = refusal(*may, "run.start", openas::Effect::external, nested, "");
    expect(fatal(no.has_value()));
    expect(no->help.contains("agent:dev;via=person:me,agent:other=external@run.start")) << no->help;
    const auto all = read_may("grants = [\"person:me=external@run.start\"]");
    expect(fatal(all.has_value()));
    expect(!refusal(*all, "run.start", openas::Effect::external, nested, ""));
}};

UTest May__NothingIsAboveTheCap{"May.NothingIsAboveTheCap", tag{"run"}, clause{"RUN-MAY"}, [] {
    const auto may = read_may("cap = \"reversible\"\ngrants = [\"agent:dev=external@*\"]\n");
    expect(fatal(may.has_value()));
    expect(refusal(*may, "connect", openas::Effect::external, "agent:dev;via=person:me", "github.com")->what.contains("no program may have"));
    expect(!refusal(*may, "run.pause", openas::Effect::reversible, "agent:dev;via=person:me", ""));
    const auto none = read_may("cap = \"none\"\n");
    expect(fatal(none.has_value()));
    expect(refusal(*none, "run.pause", openas::Effect::reversible, "agent:dev", "").has_value());
}};

UTest May__WhatDoesNotReadIsSaid{"May.WhatDoesNotReadIsSaid", tag{"run"}, clause{"RUN-MAY"}, [] {
    const auto wrong = read_may("cap = \"all\"\ngrants = [\"dev may\"]\nmore = 1\n");
    expect(fatal(!wrong.has_value()));
    expect(eq(wrong.error().size(), 3uz)) << wrong.error().front().where;
}};
