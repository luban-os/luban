// luban.cli.became: what became of a system is an event for whoever looks after this computer or shows it (docs/11-agents.md): one is made,
// goes on another generation, is removed, or was to be and is not. The command that did it tells it, where luban's services run.
//
// Where the systems are in a Linux of their own, the luban there does it and cannot tell it: what a program in a run says of a system is not
// believed. It ends with a status that says what became of it, and the one here, which started it, tells.
export module luban.cli.became;

import std;
import luban.home;
import luban.run.record;

export namespace luban {

enum class Became : std::uint8_t { nothing, made, changed, removed, failed };

// What a command did: `upgrade` of the system `box`; a name that is not known is empty.
struct Done {
    std::string command, system;
    Became      became { Became::nothing };
    Problems    why {};    // of one that failed
};
// The status the command ends with, once it is told.
int told(const Home& home, const Done& done, int status);
// The same of one that was done in their Linux, by the status it ended with there.
int told_from_there(const Home& home, Done done, int status);

}  // namespace luban

module :private;

import luban.authority.may;
import luban.cli.output;
import luban.home.services;
import luban.ipc.client;
import luban.run.events;

namespace luban {

namespace {

constexpr int kThatBecame = 64, kNotWell = 8;    // and which, and that the command failed: no status of luban's own, nor of a shell

}  // namespace

int told(const Home& home, const Done& done, int status) {
    if (done.became == Became::nothing) return status;
    if (for_a_person_outside()) return kThatBecame + std::to_underlying(done.became) + (status == 0 ? 0 : kNotWell);
    // Services that do not run have nobody to tell, and none are started for this.
    const auto node = xbus::Node::connect({.name = "luban", .router = name_in(home.bus()), .telemetry = false});
    if (!node || !is_there(**node, "runs")) return status;
    auto manager = Outside::manager(home);
    if (!manager) return status;
    const auto system = done.system.empty() ? std::string{"a system"} : std::format("the system {}", done.system);
    const auto [kind, what] = [&] -> std::pair<std::string_view, std::string> {
        switch (done.became) {
            case Became::made: return {"system made", std::format("{} is made: luban status {}", system, done.system)};
            case Became::changed: return {"system changed", std::format("{} is on another generation: luban history {}", system, done.system)};
            case Became::removed: return {"system removed", std::format("{} is removed", system)};
            default: return {"system failed", std::format("luban {} of {} failed{}", done.command, system, done.why.empty() ? "" : ": " + line_of(done.why.front()))};
        }
    }();
    static_cast<void>(manager->ask("happened", to_json(Event{.weight = Weight::later, .kind = std::string{kind}, .place = done.system.empty() ? std::string{at::systems} : std::format("{}/{}", at::systems, done.system), .what = what}), {}, nullptr, std::chrono::seconds{3}));
    return status;
}

int told_from_there(const Home& home, Done done, int status) {
    const int which = (status - kThatBecame) % kNotWell;
    if (status <= kThatBecame || status >= kThatBecame + 2 * kNotWell || which == 0 || which > std::to_underlying(Became::failed)) return status;
    done.became = static_cast<Became>(which);
    return told(home, done, status > kThatBecame + kNotWell ? kNo : 0);
}

}  // namespace luban
