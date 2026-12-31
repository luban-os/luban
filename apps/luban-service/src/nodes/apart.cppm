// luban.service.nodes.apart: the service of the nodes, held to what is its own. What others write, in a letter or beside a work, is read
// by a second program, which finds one directory of this home and the programs of luban, and reaches of the bus what it is let ask:
// where the system's kernel can hold a program so, a mistake in how something is read gives nobody a file or a key. That directory is
// the second one's: this one reads nothing there, and writes nothing.
export module luban.service.nodes.apart;

import std;
import luban.home;
import luban.ipc.service;

export namespace luban {

std::expected<void, std::string> serve_nodes(const Home& home, Over& over);
// The second program. The settings it is to keep to come with its variables, and what holds it: the file is not there for it.
std::expected<void, std::string> serve_nodes_apart(const Home& home, Over& over);
inline constexpr std::string_view kNodesApart = "nodes-apart", kSettings = "LUBAN_NODE_SETTINGS", kHeld = "LUBAN_NODE_HELD";

}  // namespace luban

module :private;

import luban.environment.catalog;
import luban.home.programs;
import luban.ipc.client;
import luban.provision.places;
import luban.service.nodes;
import luban.service.nodes.settings;
import luban.service.nodes.visits;
import luban.subos.core;
import luban.xbus.node;
import mcpplibs.os.env;

namespace luban {

namespace {

using namespace std::chrono_literals;

constexpr auto kLooks = 500ms;    // for settings that are others
constexpr auto kGoing = 5s;

std::string line_of(const Problems& p) { return p.empty() ? std::string{"nobody says why"} : std::format("{}: {}", p.front().where, p.front().what); }

// What it finds: its own directory, and luban's programs with what loads them.
struct Around {
    subos::Environment environment;
    Places             places;
};
std::expected<Around, std::string> around(const Home& home) {
    Around     out {.environment = {.name = "nodes", .network = subos::Network::all, .isolation = subos::Isolation::kernel, .life = subos::Life::agent}, .places = {}};
    const auto add = [&](const std::string& at, bool write) -> bool {
        if (std::ranges::contains(out.environment.places, at, &subos::Place::at)) return true;
        auto directory = open_directory(at);
        if (!directory.valid()) return false;
        out.environment.places.push_back({.at = at, .from = "host:" + at, .write = write});
        out.places.held.push_back({at, std::move(directory), {}});
        return true;
    };
    std::error_code ignored;
    if (const auto door = home.node() / "door"; std::filesystem::is_symlink(door, ignored)) std::filesystem::remove(door, ignored);
    std::filesystem::create_directories(home.node() / "door", ignored);
    if (!add(plain(home.node().string()), true)) return std::unexpected(std::format("{} cannot be opened", home.node().string()));
    for (const auto& file : files_of(Part::service))
        if (const auto at = plain(std::filesystem::path{file}.parent_path().string()); !add(at, false)) return std::unexpected(std::format("{} cannot be opened", at));
    if (const auto cache = loaders_cache(home.person_home); !cache.empty()) add(cache, false);
    return out;
}

}  // namespace

std::expected<void, std::string> serve_nodes(const Home& home, Over& over) {
    const auto text     = read_file(home.node_settings()).value_or(std::nullopt);
    const auto settings = node_settings(home);
    if (!settings) return std::unexpected(line_of(settings.error()));
    // It is there with the others while it has to do with others.
    const auto stays = home.stays("nodes");
    std::error_code ignored;
    if (settings->on) static_cast<void>(write_passing(stays, ""));
    else std::filesystem::remove(stays, ignored);
    // Other settings are for another program, which luban-init starts.
    std::atomic<bool> others {false};
    std::jthread looks {[&](std::stop_token stop) {
        for (; !stop.stop_requested(); rest(stop, kLooks))
            if (read_file(home.node_settings()).value_or(std::nullopt) != text) return others = true, over.say();
    }};
    auto found = around(home);
    if (!found) return std::unexpected(found.error());
    // Its own name on the bus, opened again on each bus there is.
    std::shared_ptr<xbus::Node> node;
    std::atomic<int>            met {0};
    auto way = xbus::Node::connect({.name = "luban-nodes-door", .router = name_in(home.bus()), .patient = true, .welcomed = [&met] { ++met; }});
    if (!way) return std::unexpected(way.error());
    node = std::move(*way);
    // Another node is had to do with where a person said so, and not else.
    const auto visits = settings->on ? std::make_unique<Visits>(home, node, settings->lets, settings->own) : nullptr;
    const auto open = [&]() -> std::expected<void, std::string> {
        const auto said = node->call("doors/open", Json{{"nodes", true}}.dump(), 5s);
        const auto is   = said ? answer_of(*said | std::views::join | std::ranges::to<std::string>()) : refused("the bus", said.error().message);
        if (!is) return std::unexpected(line_of(is.error()));
        return {};
    };
    int opened = met;
    if (const auto door = open(); !door) return std::unexpected(std::format("it has no way to the others of luban's: {}", door.error()));
    Problems notes;
    // Where luban holds nothing unless it is asked to, what is held has a loopback of its own, and nobody would come in by this one's.
    const bool by_itself_held = !std::ranges::contains(known().not_by_itself, system_here());
    auto running = by_itself_held ? open_in(found->environment, found->places, notes) : std::unexpected(Problems{});
    if (!running) {
        // Here nothing holds it: that is written down, and said where this node is shown.
        found->environment.finds     = subos::Finds::all;
        found->environment.isolation = subos::Isolation::agreed;
        running = open_in(found->environment, found->places, notes);
    }
    if (!running) return std::unexpected(line_of(running.error()));
    std::vector<std::string> variables {std::format("{}={}", kHome, plain(home.root.string())),
                                        std::format("{}={}", kHeld, running->running.plan().boundary == subos::Isolation::kernel && running->elsewhere.empty() ? "kernel" : "agreed")};
    if (text) variables.push_back(std::format("{}={}", kSettings, *text));
    for (const auto* name : {"HOME", "USERPROFILE", "SystemRoot", "TEMP", "TMPDIR"})
        if (const auto value = mcpplibs::os::env::get(name)) variables.push_back(std::format("{}={}", name, *value));
    if (const auto cache = loaders_cache(home.person_home); !cache.empty()) variables.push_back(std::format("{}={}", kLoadersCache, cache));
    const auto command = command_of(Part::service, {std::string{kNodesApart}});
    auto unit = running->running.start({.path = command.front(), .arguments = command, .variables = std::move(variables), .work = plain(home.node().string())});
    if (!unit) return std::unexpected(std::format("it cannot be started apart: {}", unit.error().what));
    // It reads the same input as this one, and ends when that does. Of other settings it knows nothing, and is told.
    bool       by_itself = false, well = false;
    const auto ended = [&](std::chrono::nanoseconds most) {
        const auto is = unit->wait(most);
        if (is && *is) well = (*is)->how == subos::Exit::How::returned && (*is)->status == 0;
        return !is || is->has_value();
    };
    while (!over.within(0ms) && !(by_itself = ended(200ms)))
        if (const int now = met; now != opened && open()) opened = now;
    if (!by_itself && others) static_cast<void>(node->call(kIsOver, "{}", 1s));
    if (!by_itself && !ended(kGoing)) running->running.close();
    static_cast<void>(node->call("doors/close", Json{{"nodes", true}}.dump(), 2s));
    node->close();
    // Where it has to do with nobody else it ends when nobody asks any more, and this one with it.
    if (by_itself && (settings->on || !well)) return std::unexpected("the one that reads what others write ended by itself");
    return {};
}

std::expected<void, std::string> serve_nodes_apart(const Home& home, Over& over) {
    return serve_the_nodes(home, over, mcpplibs::os::env::get(kSettings), mcpplibs::os::env::get(kHeld).value_or(""));
}

}  // namespace luban
