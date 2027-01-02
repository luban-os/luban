// luban.service.runs.devices: a device given to a program of a run whose environment names it: the provider of the device is
// started for that program alone, with the program's connection as its input, and ends when that does. It is outside of
// the run: it has the system's driver, and takes what the program says as openhal has it, from somebody who is not trusted.
export module luban.service.runs.devices;

import std;
export import luban.service.runs.authority;
export import luban.service.runs.live_runs;

export namespace luban {

// How many programs of one run have a device at a time.
inline constexpr std::size_t kUsers = 64;

Answer give_device(Board& board, RunId id, const std::string& name, Handles connection);
// Whether devices of this computer may be used at another one of its owner's: a provider's, `for` whom there, as `luban.service.nodes.lending`
// has it. What the owner lets that node do, `let`, is let; else they are asked, once of each kind.
std::expected<void, Problems> may_lend(Board& board, Authority& authority, const Json& with);

}  // namespace luban

module :private;

import luban.environment.choice;
import luban.environment.devices;
import luban.home.devices;
import luban.journal;
import mcpplibs.os.channel;
import mcpplibs.os.process;
import openas;

namespace luban {

namespace os = mcpplibs::os;

Answer give_device(Board& board, RunId id, const std::string& name, Handles connection) {
    std::shared_ptr<std::atomic<std::size_t>> users;
    subos::Environment                        environment;
    subos::Isolation                          boundary {};
    std::vector<std::string>                  desktop;
    std::string                               by;
    const auto* const                         one = device(name);
    if (!one) return refused(name, "is no device luban gives");
    // Its supervisor says where its desktop is before anything starts. One that a manager before this one began is told of a moment later.
    for (const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{10}; std::chrono::steady_clock::now() < until; std::this_thread::sleep_for(std::chrono::milliseconds{5})) {
        const std::scoped_lock held{board.lock};
        if (const auto* r = board.table.find(id); r->state != State::preparing || r->tried) break;
    }
    {
        const std::scoped_lock held{board.lock};
        const auto& r   = *board.table.find(id);
        const auto  as  = given_as(r.environment.devices, name);
        const bool  has = as.has_value();
        environment     = r.environment;
        boundary        = r.boundary;
        desktop         = board.held[id].desktop;
        by              = std::format("run {} ({})", id, r.arguments.empty() ? std::string{} : called(r.arguments.front()));
        users = board.held[id].users;
        if (*users == 0) board.note(luban::journal::Kind::Perm, has ? "device" : "no device", r, {{"device", as.value_or(name)}});
        if (!has) return refused(name, std::format("is not a device run {} has", id), "name it in the environment's `devices`");
        if (connection.size() != 1) return refused(name, "is given over one connection, which did not come");
        if (*users >= kUsers) return refused(name, std::format("is used by {} programs of run {}, which is the most", kUsers, id));
        ++*users;
    }
    const auto done = [&](std::string why) {
        --*users;
        return refused(name, std::move(why));
    };
    // Those in memory are a service's, which has them for as long as the program is there, and counts them.
    if (one->name == kVirtualWindows) {
        auto given = board.ask_service("windows", "give", {{"run", id}, {"confined", boundary == subos::Isolation::agreed ? std::string{} : environment.name}}, std::move(connection));
        --*users;
        return given;
    }
    const auto given_by = providing(name, environment.devices, boundary == subos::Isolation::agreed ? std::string{} : environment.name, board.home.person_home, by);
    if (!given_by) return done(given_by.error().what);
    os::process::spawn_options how {.program = given_by->program, .args = given_by->arguments, .env = given_by->variables};
    if (!given_by->named.empty()) how.argv0 = given_by->named;
    for (const auto& v : desktop)
        if (const auto equals = v.find('=', 1); equals != v.npos && std::ranges::contains(kDesktop, v.substr(0, equals))) how.env.emplace_back(v.substr(0, equals), v.substr(equals + 1));
    const auto given = os::channel::endpoint::adopt(static_cast<std::uintptr_t>(connection.front().release()));
    how.input_channel = &given;
    how.out = how.err = os::process::stdio::null;
    how.env.emplace_back(std::string{kHome}, board.home.root.string());    // luban's own, where the device is another computer's
    how.cwd      = board.home.root;
    how.own_unit = true;
    auto started = os::process::process::spawn(how);
    if (!started) return done(started.error().message());
    std::thread([users, provider = std::move(*started)]() mutable {
        static_cast<void>(provider.wait());
        --*users;
    }).detach();
    return nothing();
}

std::expected<void, Problems> may_lend(Board& board, Authority& authority, const Json& with) {
    const auto node = with.value("node", std::string{}), by = with.value("by", std::string{});
    const auto place = std::format("{}/{}", at::nodes, node);
    for (const auto& name : with.value("devices", std::vector<std::string>{})) {
        const auto* const one = device(name);
        if (!one || one->lends.empty() || name.contains('@')) return refused(name, "is no device that is lent");
        auto what = Wording{}.say("let {} use a device of this computer, {} ({})", {node, std::string{one->name}, std::string{one->is}});
        if (!by.empty()) what.say(", for {}", {by});
        if (!with.value("let", false))
            if (auto may = authority.judge({.verb = verb(one->lends), .place = place, .own = false, .known = true}, {.who = {openas::Kind::program, as_actors_name(node), {}}}, what, std::nullopt); !may) return may;
        luban::journal::append(board.home.journal(), {.kind = luban::journal::Kind::Perm, .ts = {}, .fields = {{"what", "a device is lent"}, {"device", one->name}, {"node", node}, {"for", by}}});
    }
    return {};
}

}  // namespace luban
