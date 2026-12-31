// luban.service.runs.systems: what a run asks for of the systems of whose computer this is: one is made, looked at, changed or removed
// outside of every run, by this luban once more, with the streams of whoever asked. Here is said who may, and what is started then.
//
// Whoever the owner starts does it as the owner, but for what is held to what it was given: that is given no system by asking, and neither
// is an agent. For those the owner is asked. In the system a run is in it does what the owner lets do there.
export module luban.service.runs.systems;

import std;
export import luban.service.runs.admission;

export namespace luban {

// The words of `luban` that do it, once it was let; else why not, or the question that waits. `asked` is `system-new` and its like, or
// `packages`.
std::expected<std::vector<std::string>, Problems> system_asked(const Board& board, Authority& authority, std::string_view asked, const Json& with, From from);

}  // namespace luban

module :private;

import luban.sha.sha256;
import luban.ipc.protocol;
import openas;

namespace luban {

namespace {

std::string joined(const std::vector<std::string>& words) { return words | std::views::join_with(' ') | std::ranges::to<std::string>(); }

struct Asker {
    Whoever       by;
    bool          agent { false };    // or somebody one started
    bool          held { false };     // to what it was given
    std::string   in;                 // the system it is in
    bool          stays { false };    // what it writes there does
};

Asker asker_of(const Board& board, RunId run) {
    Asker out {.by = whoever(board, run), .in = {}};
    out.agent = out.by.who.kind == openas::Kind::agent || std::ranges::any_of(out.by.who.via, [](const auto& one) { return one.starts_with("agent:"); });
    const std::scoped_lock held{board.lock};
    if (const auto* r = board.table.find(run)) {
        out.held  = r->environment.finds == subos::Finds::given;
        out.in    = system_in(r->environment);
        out.stays = r->environment.changes == subos::Changes::keep;
    }
    return out;
}

}  // namespace

std::expected<std::vector<std::string>, Problems> system_asked(const Board& board, Authority& authority, std::string_view asked, const Json& with, From from) {
    if (!from) return refused("a system", "is changed by whoever is in no run themselves");
    const auto words = with.value("words", std::vector<std::string>{});
    const auto is    = asker_of(board, *from);
    if (asked == "packages") {
        if (is.in.empty()) return refused("the packages", "of a system are changed by a run that is in it");
        // What such a run writes goes with it, and a package would stay.
        if (!is.stays) return refused("the packages", std::format("of the system {} are changed for good, and what this run changes goes with it", is.in), std::format("luban run {} -- xlings ...", is.in));
        // It is in that system, so it knows of it.
        const Act act {.verb = verb("system.change"), .place = std::format("{}/{}", at::systems, is.in), .own = !is.agent, .known = true};
        if (const auto yes = authority.judge(act, is.by, std::format("xlings {} in the system {}", joined(words), is.in), from); !yes) return std::unexpected(yes.error());
        std::vector<std::string> program {"__packages", is.in};
        if (with.value("tty", false)) program.emplace_back(kAtATerminal);
        program.append_range(words);
        return program;
    }
    const auto& does   = *verb_of(asked);
    const auto  name   = with.value("name", std::string{});
    const bool  looks  = does.effect == openas::Effect::read;
    const bool  within = !name.empty() && name == is.in;
    Act act {.verb = does, .place = name.empty() ? std::string{at::systems} : std::format("{}/{}", at::systems, name),
             .own = (!is.agent && !is.held) || (within && (looks || !is.agent)), .known = !looks || within};
    // What comes from outside is let as it is said, and not another thing for the same system.
    if (does.effect == openas::Effect::external) act.place += "/" + sha256::hex(joined(words)).substr(0, 16);
    if (const auto yes = authority.judge(act, is.by, std::format("luban {}", joined(words)), from, {}, [&](const Json& said) { return is_said_of_a_system(said, words); }); !yes) return std::unexpected(yes.error());
    std::vector<std::string> program {"__systems", std::string{does.name}, name, act.own ? "program" : "let"};
    program.append_range(words);
    return program;
}

}  // namespace luban
