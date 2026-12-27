// luban.home.services: luban's services, as data. Each is a program of its own on the bus. luban-init starts them by this
// table, sees to them and ends them, and knows nothing of what they do; none of them knows who started it.
export module luban.home.services;

import std;
export import luban.home.programs;

export namespace luban {

enum class When : std::uint8_t {
    first,    // before the others, and there for as long as one of them is
    with,     // as soon as the first answers
    asked     // when it is asked for; and with the others for as long as it says that it stays (Home::stays)
};

struct Service {
    std::string_view name;
    std::string_view path;      // what it answers at begins with it: `<path>/hello`, and what it is for
    std::string_view called;    // where something is said of it
    When             when;
    Part             part { Part::service };    // the program it is, which is given its name
};

// One that fails is started again, but for those started when asked for: they are asked for again.
inline constexpr Service kServices[] = {
    {"bus", "doors", "the bus", When::first},
    {"runs", "runs", "the manager of runs", When::with},
    {"versions", "versions", "the versions of files", When::asked},
    {"network", "network", "the network", When::asked},
    {"windows", "windows", "the windows in memory", When::asked},
    {"nodes", "nodes", "this node among others", When::asked},
    {"plugins", "plugins", "what plugins find", When::asked},
    {"agents", "agents", "the agents", When::asked, Part::agent},
};

const Service* service(std::string_view name);

}  // namespace luban

module :private;

namespace luban {

const Service* service(std::string_view name) {
    const auto one = std::ranges::find(kServices, name, &Service::name);
    return one == std::end(kServices) ? nullptr : one;
}

}  // namespace luban
