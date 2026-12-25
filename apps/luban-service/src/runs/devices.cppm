// luban.service.runs.devices: a device given to a program of a run whose environment names it: the provider of the device is
// started for that program alone, with the program's connection as its input, and ends when that does. It is outside of
// the run: it has the system's driver, and takes what the program says as openhal has it, from somebody who is not trusted.
export module luban.service.runs.devices;

import std;
export import luban.service.runs.live_runs;

export namespace luban {

// How many programs of one run have a device at a time.
inline constexpr std::size_t kUsers = 64;

Answer give_device(Board& board, RunId id, const std::string& device, Handles connection);

}  // namespace luban

module :private;

import luban.environment.devices;
import luban.journal;
import mcpplibs.os.channel;
import mcpplibs.os.process;

namespace luban {

namespace os = mcpplibs::os;

Answer give_device(Board& board, RunId id, const std::string& device, Handles connection) {
    std::shared_ptr<std::atomic<std::size_t>> users;
    {
        const std::scoped_lock held{board.lock};
        const auto& r   = *board.table.find(id);
        const bool  has = std::ranges::contains(r.environment.devices, device);
        users = board.held[id].users;
        if (*users == 0) board.note(luban::journal::Kind::Perm, has ? "device" : "no device", r, {{"device", device}});
        if (!has) return refused(device, std::format("is not a device run {} has", id), "name it in the environment's `devices`");
        if (connection.size() != 1) return refused(device, "is given over one connection, which did not come");
        if (*users >= kUsers) return refused(device, std::format("is used by {} programs of run {}, which is the most", kUsers, id));
        ++*users;
    }
    const auto done = [&](std::string why) {
        --*users;
        return refused(device, std::move(why));
    };
    const auto program = provider_of(device, board.home.person_home);
    if (!program) return done(program.error().what);
    const auto given = os::channel::endpoint::adopt(static_cast<std::uintptr_t>(connection.front().release()));
    os::process::spawn_options how {.program = *program};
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
