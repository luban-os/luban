// luban.init.within: a program in an environment that is made for it alone, of directories of this system: it finds those, by the names
// they are given, and nothing else of this system. By this the packages of a system are laid out where the system will find them
// (luban.systems.making).
export module luban.init.within;

import std;

export namespace luban {

// The first word says what it finds, `{"places": [{"at", "here", "write"}], "sets": {<variable>: <value>}, "passes": [<variable>], "work"}`,
// where `passes` are those of this program's variables it has as well; the others are the program and its arguments. It has this one's
// streams, and this one ends as it ended.
int within(std::vector<std::string> words);

}  // namespace luban

module :private;

import luban.home;
import luban.home.terms;
import luban.provision.places;
import luban.subos.core;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;

namespace luban {

int within(std::vector<std::string> words) {
    const auto lost = [](const Problems& why) { return say("nothing was started", why), kNotStarted; };
    const auto asked = words.size() < 2 ? Json{} : read_json(words.front());
    if (!asked.is_object()) return lost({{"what it is to find", "is not said", {}}});
    subos::Environment environment {.name = "making", .network = subos::Network::all, .isolation = subos::Isolation::agreed, .changes = subos::Changes::keep};
    Places places;
    for (const auto& p : asked.value("places", Json::array())) {
        const auto at = p.value("at", std::string{}), here = p.value("here", std::string{});
        auto directory = open_directory(here);
        if (!directory.valid()) return lost({{here, "cannot be opened", {}}});
        environment.places.push_back({.at = at, .from = "host:" + here, .write = p.value("write", false)});
        places.held.push_back({at, std::move(directory), {}});
    }
    Problems notes;
    auto opened = open_in(environment, places, notes);
    if (!opened) return lost(opened.error());
    if (!opened->elsewhere.empty()) return lost({{opened->elsewhere.front(), "is found at this name by none of this system's programs", {}}});
    words.erase(words.begin());
    std::vector<std::string> variables;
    for (const auto& [name, value] : asked.value("sets", Json::object()).get<Json::object_t>())
        if (value.is_string()) variables.push_back(std::format("{}={}", name, value.get<std::string>()));
    for (const auto& name : asked.value("passes", std::vector<std::string>{}))
        if (const auto value = mcpplibs::os::env::get(name); value && !value->empty()) variables.push_back(std::format("{}={}", name, *value));
    auto unit = opened->running.start({.path = words.front(), .arguments = words, .variables = std::move(variables), .work = asked.value("work", std::string{"/"})});
    if (!unit) return lost({{words.front(), unit.error().what, {}}});
    const std::stop_callback ends {mcpplibs::os::interrupt::token(), [&] { static_cast<void>(unit->ask_stop()); }};
    const auto ended = unit->wait();
    if (!ended) return kFailed;
    return ended->how == subos::Exit::How::returned ? ended->status : 128 + ended->status;
}

}  // namespace luban
