// luban.run.use: what a run uses now, as whoever has a hand on its unit reads it.
export module luban.run.use;

import std;
import luban.run.record;
import luban.subos.core;

export namespace luban::run {

// `programs`: the names and numbers of those in it; `listed`: whether these are all it can be told of;
// `memory` in bytes and `processor` in milliseconds, where they are measured.
Json use_json(const subos::Unit& unit);

}  // namespace luban::run

module :private;

namespace luban::run {

Json use_json(const subos::Unit& unit) {
    Json out = Json::object();
    if (const auto members = unit.members()) {
        Json programs = Json::array();
        for (const auto& m : members->programs) {
            Json one {{"id", m.id}};
            if (m.name) one["name"] = *m.name;
            programs.push_back(std::move(one));
        }
        out["programs"] = std::move(programs);
        out["listed"]   = members->listed;
    }
    if (const auto usage = unit.usage()) {
        out["memory"] = usage->memory_bytes;
        if (usage->processor) out["processor"] = std::chrono::duration_cast<std::chrono::milliseconds>(*usage->processor).count();
    }
    return out;
}

}  // namespace luban::run
