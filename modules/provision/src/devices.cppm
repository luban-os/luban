// luban.provision.devices: the way to a device the environment names, for the programs in it: a name in a directory of the
// run's own. Each program that connects there has a provider of its own at the other end, which whoever runs the
// environment starts (openhal, chapter 11); what it says to that is not read here.
export module luban.provision.devices;

import std;
export import luban.ipc.client;

export namespace luban {

// What becomes of a connection a program made; it says why where it is given nothing.
using Give = std::function<std::expected<void, std::string>(Handle connection)>;
// Listens at a name for `device`, as openhal has a program find it (`local:<path>`), in this directory; else in the `/tmp` a run of
// that kind has of its own. What serves it goes with this program.
std::expected<std::string, std::string> hear_device(std::string_view device, Give give, std::string in = "/tmp");

}  // namespace luban

module :private;

import openkal.conn;
import openkal.fs;
import openkal.types;

namespace luban {

std::expected<std::string, std::string> hear_device(std::string_view device, Give give, std::string in) {
    // The C library is not asked: it knows the first sixteen directories a program was given, and this one was given each that the
    // environment names.
    auto       name = std::format(".luban-{}", device);
    std::ranges::replace(name, '=', '-');
    const auto at   = kal::fs::locate(in.data(), in.size());
    const auto rest = at.rest >= in.size() ? std::string_view{"."} : std::string_view{in}.substr(at.rest);
    kal_dir    directory {};
    if (at.base.h == 0 || kal_fs_open_dir(at.base, rest.data(), rest.size(), &directory) != kal_ok)
        return std::unexpected("there is no directory of the run's own for its name");
    const auto   place = kal::conn::at(directory, name.data(), name.size());
    kal_listener listener {};
    const int    heard = kal_conn_listen(kal::conn::messages_with_handles.bits, &place, &listener);
    kal::fs::close(directory);
    if (heard != kal_ok) return std::unexpected(std::format("nothing can listen at {}/{}", in, name));
    std::thread([listener, give = std::move(give), called = std::string{device}] {
        kal_conn one {};
        while (kal_conn_accept(listener, &one) == kal_ok)
            std::thread([&give, &called, one] {
                if (const auto given = give(Handle(static_cast<std::intptr_t>(one.h), kal::kind::conn)); !given)
                    std::println(std::cerr, "luban: no {} is given here: {}", called, given.error());
            }).detach();
    }).detach();
    return std::format("local:{}/{}", in, name);
}

}  // namespace luban
