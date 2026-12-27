// What luban knows of systems, tools, hosts and programs is data: it reads, and every word of it is one that is
// understood where it is used.
import std;
import luban.environment.catalog;
import luban.environment.contents;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

UTest Known__TheDataReads{"Known.TheDataReads", tag{"run"}, clause{"RUN-KNOWN"}, [] {
    for (const auto& p : problems_of_known()) expect(false) << p.where << p.what << p.help;
    const auto& all = known();
    expect(!all.system.empty() && !all.tools.empty() && !all.apart.empty() && !all.copies.empty());
    for (const auto* list : {&all.system, &all.tools, &all.apart, &all.own, &all.copies})
        for (const auto& name : *list) expect(name == "~" || name.starts_with("~/") || name.starts_with('/')) << name;
    expect(std::ranges::contains(all.own, "~"));
    // Neither a home of an environment nor what tools keep their passwords in.
    for (const auto& [name, those] : all.only)
        for (const auto& one : those) expect(one != "home" && one != "tmp" && one != "root" && one != "run") << name << one;
    for (const auto* settings : {"~/.m2", "~/.gradle", "~/.nuget", "~/.npm", "~/.cargo", "~/.docker", "~/.config"})
        for (const auto* list : {&all.tools, &all.apart}) expect(!std::ranges::contains(*list, settings)) << settings;
    // A file that holds a key is a program's to ask for, and nobody's by default.
    for (const auto& file : all.copies) expect(!file.contains("credential") && !file.contains(".ssh")) << file;
}};

UTest Known__AProgramThatIsKnownNeedsWhatThereIs{"Known.AProgramThatIsKnownNeedsWhatThereIs", tag{"run"}, clause{"RUN-KNOWN"}, [] {
    expect(fatal(std::ranges::contains(known_programs(), "omp")));
    for (const auto& name : known_programs()) {
        const auto asked = known_of(name);
        expect(fatal(asked.has_value())) << name;
        // One that starts other programs is known for what it needs, and is no agent.
        const bool runs = std::ranges::contains(known().runners, name, &Runner::name);
        expect(runs ? !asked->agent && !asked->in : asked->agent == true && asked->in == "confined") << name;
        expect(!asked->needs.places.empty()) << name << "keeps its settings somewhere";
        for (const auto& p : asked->needs.places) expect(p.at.starts_with("~/") && !p.at.contains(".ssh")) << name << p.at;
        for (const auto& h : asked->needs.hosts) expect(h.contains('.') || known().hosts.contains(h)) << name << h;
        expect(!asked->needs.every_host) << name;
    }
    // The words by which one goes on with its last session, so that an agent of it can sleep.
    for (const auto* name : {"omp", "codex", "gemini", "claude"}) expect(!known_of(name)->again.empty()) << name;
    expect(!known_of("ls") && !known_of(""));
}};

UTest Known__EveryRunnerLeadsToAProgramOfASystem{"Known.EveryRunnerLeadsToAProgramOfASystem", tag{"run"}, clause{"RUN-KNOWN"}, clause{"RUN-RUNNER"}, [] {
    const auto& all = known().runners;
    expect(fatal(!all.empty()));
    for (const auto& r : all) {
        expect(!r.runs.empty() && !r.on.empty() && r.program.empty() != r.kernel.empty() && r.package.starts_with("xim:")) << r.name;
        for (const auto& f : r.runs) expect(f.contains('-') && f != r.on) << r.name << f;
    }
    expect(eq(way("windows-x86_64", "linux-x86_64", all, [](const Runner&) { return true; })->front().name, "wine"));
}};
