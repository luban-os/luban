// luban.provision.explained: what would run and what decided each part of it, told without running it. Whoever sees what is
// there tells it: a person's own luban, and in a run the manager of runs.
export module luban.provision.explained;

import std;
export import luban.environment.choice;

export namespace luban {

// The record the run would have; `as`, the agent it would be; `by`, which source decided a word; and `missing`, what this
// system lacks for it. What is held otherwise than it reads is put among the record's notes.
Json explained(const Request& request, Choice& choice, const Home& home);

}  // namespace luban

module :private;

import luban.provision.places;
import luban.environment.launch;
import luban.subos.core;

namespace luban {

Json explained(const Request& request, Choice& choice, const Home& home) {
    auto&       r = choice.record;
    const auto& d = choice.from;
    if (!request.path.empty())
        if (auto unknown = not_known_to_start(request.path, home)) r.notes.push_back(std::move(*unknown));
    const auto plan = planned(r.environment);
    if (plan) r.notes.append_range(notes_of(*plan));
    // Of a start each directory that is so is named; which they are is not known yet.
    if (plan && !plan->view && !r.environment.places.empty())
        r.notes.push_back({"places", "are where they lie: this system shows a directory at no other name than its own, and openkal's programs alone find it at another", {}});
    auto out  = to_json(r);
    out["by"] = {{"in", d.in.by}, {"files", d.files.by}, {"agent", d.agent.by}, {"detached", d.detached.by}};
    if (choice.agent) out["as"] = *choice.agent;
    if (!choice.defined.empty()) out["defined"] = choice.defined;
    if (d.as) out["by"]["as"] = d.as->by;
    // A limit nobody stated is what is left of the run this is asked for in.
    const auto limit = [&](const char* name, const auto& said, bool derived) {
        if (said) out["by"][name] = said->by;
        else if (!derived && !choice.defined.empty()) out["by"][name] = "the definition";
    };
    limit("memory", d.memory, choice.derived_memory);
    limit("time", d.time, choice.derived_time);
    if (!plan) out["missing"] = to_json(plan.error());
    return out;
}

}  // namespace luban
