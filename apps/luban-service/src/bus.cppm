// luban.service.bus: the bus (openbus) as a service. Whoever has this home meets here, by names. Each run has a door of its
// own, by which its programs reach what is offered to that run and nothing else; who comes through one is known by the
// door, and by nothing it says. What is said passes through and is not read.
export module luban.service.bus;

import std;
import luban.home;
import luban.ipc.service;

export namespace luban {

std::expected<void, std::string> serve_bus(const Home& home, Over& over);

}  // namespace luban

module :private;

import luban.ipc.client;
import luban.run.record;
import luban.xbus.node;
import luban.xbus.router;

namespace luban {

using namespace std::chrono_literals;

namespace {

// Of the one that reads what strangers write: it answers what is asked of this node, and asks for what it needs by these names.
const xbus::Permissions kNodesMay {.offer = {"nodes/**"},
                                   .call  = {"runs/hello", "runs/node-who", "runs/node-card", "runs/node-sign", "runs/node-open", "runs/node-domain", "nodes/node-address", "agents/hello", "agents/came", "agents/related", "init/start"},
                                   .open = {}, .subscribe = {}, .publish = {}};

}  // namespace

std::expected<void, std::string> serve_bus(const Home& home, Over& over) {
    xbus::Router router {{.root = xbus::host_root(), .listen = {name_in(home.bus()), stream_in(home.bus())}, .permissions = xbus::Permissions::all(), .log = {}}};
    if (const auto heard = router.listen(); !heard) return std::unexpected(heard.error());
    std::atomic<bool> stop {false};
    std::thread routing {[&] { router.run(stop); }};
    {
        std::mutex      lock;
        std::set<RunId> doors;    // whoever manages the runs after another opens them again
        bool            nodes = false;
        auto node = xbus::Node::connect({.name = "luban-bus", .router = name_in(home.bus()), .patient = true});
        const auto offer = [&](std::string_view verb, std::function<Answer(RunId, bool)> answer) {
            static_cast<void>((*node)->offer(std::format("doors/{}", verb), {}, [answer = std::move(answer)](xbus::Call call) {
                answer_call(call, answered(call.body(), [&](const Json& with) { return answer(with.value("run", RunId{0}), with.value("nodes", false)); }));
            }));
        };
        offer("open", [&](RunId id, bool of_the_nodes) -> Answer {
            const std::scoped_lock held{lock};
            if (of_the_nodes) {
                if (std::exchange(nodes, true)) return nothing();
                if (const auto open = router.listen(name_in(home.node() / "door"), "", kNodesMay); !open) return nodes = false, refused("the nodes", std::format("have no door: {}", open.error()));
                return nothing();
            }
            if (doors.contains(id)) return nothing();
            const auto place = std::format("run/{}", id);
            if (const auto open = router.listen(name_in(home.door(id)), place, xbus::Permissions::under(std::format("{}/{}", xbus::host_root(), place))); !open)
                return refused(std::format("run {}", id), std::format("has no door: {}", open.error()));
            doors.insert(id);
            return nothing();
        });
        offer("close", [&](RunId id, bool of_the_nodes) -> Answer {
            const std::scoped_lock held{lock};
            if (of_the_nodes) {
                if (std::exchange(nodes, false)) router.forget(name_in(home.node() / "door"));
                return nothing();
            }
            if (doors.erase(id) != 0) router.forget(name_in(home.door(id)));
            return nothing();
        });
        offer("hello", [](RunId, bool) -> Answer { return nothing(); });
        while (!over.within(1h)) {}
        (*node)->close();
    }
    stop = true;
    routing.join();
    return {};
}

}  // namespace luban
