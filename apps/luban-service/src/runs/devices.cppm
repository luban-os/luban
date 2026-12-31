// luban.service.runs.devices: a device given to a program of a run whose environment names it: the provider of the device is
// started for that program alone, with the program's connection as its input, and ends when that does. It is outside of
// the run: it has the system's driver, and takes what the program says as openhal has it, from somebody who is not trusted.
export module luban.service.runs.devices;

import std;
export import luban.service.runs.live_runs;

export namespace luban {

// How many programs of one run have a device at a time.
inline constexpr std::size_t kUsers = 64;

Answer give_device(Board& board, RunId id, const std::string& name, Handles connection);

}  // namespace luban

module :private;

import luban.home.programs;
import luban.environment.devices;
import luban.home.devices;
import luban.journal;
import mcpplibs.os.channel;
import mcpplibs.os.process;

namespace luban {

namespace os = mcpplibs::os;

Answer give_device(Board& board, RunId id, const std::string& name, Handles connection) {
    std::shared_ptr<std::atomic<std::size_t>> users;
    subos::Environment                        environment;
    subos::Isolation                          boundary {};
    std::vector<std::string>                  desktop;
    const auto* const                         one = device(name);
    if (!one) return refused(name, "is no device luban gives");
    // Its supervisor says that it has begun, and where its desktop is, right after its program was started, which may ask before.
    for (const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{10}; std::chrono::steady_clock::now() < until; std::this_thread::sleep_for(std::chrono::milliseconds{5})) {
        const std::scoped_lock held{board.lock};
        if (board.table.find(id)->state != State::preparing) break;
    }
    {
        const std::scoped_lock held{board.lock};
        const auto& r   = *board.table.find(id);
        const bool  has = std::ranges::contains(r.environment.devices, name);
        environment     = r.environment;
        boundary        = r.boundary;
        desktop         = board.held[id].desktop;
        users = board.held[id].users;
        if (*users == 0) board.note(luban::journal::Kind::Perm, has ? "device" : "no device", r, {{"device", name}});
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
    const auto program = provider_of(name, board.home.person_home);
    if (!program) return done(program.error().what);
    os::process::spawn_options how {.program = *program};
    if (*program == in_one_file()) how.argv0 = one->provider;
    if (const auto parts = parts_of(*one, environment.devices); !parts.empty()) how.args.push_back("--parts=" + parts);
    // Windows are told whose they are, and have their screen from its provider.
    if (one->name == kWindows) {
        if (boundary != subos::Isolation::agreed) how.args.push_back("--confined=" + environment.name);
        if (const auto screen = provider_of("display", board.home.person_home)) how.env.emplace_back("OPENHAL_DISPLAY", *screen);
        else return done(screen.error().what);
    }
    for (const auto& v : desktop)
        if (const auto equals = v.find('=', 1); equals != v.npos && std::ranges::contains(kDesktop, v.substr(0, equals))) how.env.emplace_back(v.substr(0, equals), v.substr(equals + 1));
    const auto given = os::channel::endpoint::adopt(static_cast<std::uintptr_t>(connection.front().release()));
    how.input_channel = &given;
    how.out = how.err = os::process::stdio::null;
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

}  // namespace luban
