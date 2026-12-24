// luban.run.explained: what would run and what decided each part of it, told without running it. Whoever sees what is
// there tells it: a person's own luban, and in a run the manager of runs.
export module luban.run.explained;

import std;
export import luban.run.choice;

export namespace luban::run {

// The record the run would have; `as`, the agent it would be; `by`, which source decided a word; and `missing`, what this
// system lacks for it. What is held otherwise than it reads is put among the record's notes.
Json explained(const Request& request, Choice& choice, const Home& home);

}  // namespace luban::run

module :private;

import luban.run.places;
import luban.run.through;
import luban.subos.core;

namespace luban::run {

Json explained(const Request& request, Choice& choice, const Home& home) {
    auto&       r = choice.record;
    const auto& d = choice.from;
    if (!request.path.empty())
        if (auto unknown = not_known_to_start(request.path, home)) r.notes.push_back(std::move(*unknown));
    const auto plan = subos::plan(r.environment, subos::abilities());
    if (plan) r.notes.append_range(notes_of(*plan));
    auto out  = to_json(r);
    out["by"] = {{"in", d.in.by}, {"files", d.files.by}, {"agent", d.agent.by}, {"detached", d.detached.by}};
    if (choice.agent) out["as"] = *choice.agent;
    if (!choice.defined.empty()) out["defined"] = choice.defined;
    if (d.as) out["by"]["as"] = d.as->by;
    if (d.memory) out["by"]["memory"] = d.memory->by;
    if (d.time) out["by"]["time"] = d.time->by;
    if (!plan) out["missing"] = to_json(plan.error());
    return out;
}

}  // namespace luban::run
