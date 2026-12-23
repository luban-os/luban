// luban.run.bus: the bus (openbus) as a service. Whoever has this home meets here, by names. Each run has a door of its
// own, by which its programs reach what is offered to that run and nothing else; who comes through one is known by the
// door, and by nothing it says. What is said passes through and is not read.
export module luban.run.bus;

import std;
import luban.run.home;
import luban.run.serving;

export namespace luban::run {

std::expected<void, std::string> serve_bus(const Home& home, Over& over);

}  // namespace luban::run

module :private;

import luban.run.asking;
import luban.run.record;
import luban.xbus.node;
import luban.xbus.router;

namespace luban::run {

using namespace std::chrono_literals;

std::expected<void, std::string> serve_bus(const Home& home, Over& over) {
    xbus::Router router {{.root = xbus::host_root(), .listen = {name_in(home.bus()), stream_in(home.bus())}, .log = {},
                          .allow = [](const xbus::PeerInfo& peer, std::string_view, std::string_view path) {
                              return peer.scope.empty() || (path.starts_with(peer.scope) && path.substr(peer.scope.size()).starts_with('/'));
                          }}};
    if (const auto heard = router.listen(); !heard) return std::unexpected(heard.error());
    std::atomic<bool> stop {false};
    std::thread routing {[&] { router.run(stop); }};
    {
        std::mutex      lock;
        std::set<RunId> doors;    // whoever manages the runs after another opens them again
        auto node = xbus::Node::connect({.name = "luban-bus", .router = name_in(home.bus()), .patient = true});
        const auto offer = [&](std::string_view verb, std::function<Answer(RunId)> answer) {
            static_cast<void>((*node)->offer(std::format("doors/{}", verb), {}, [answer = std::move(answer)](xbus::Call call) {
                answer_call(call, answered(call.body(), [&](const Json& with) { return answer(with.value("run", RunId{0})); }));
            }));
        };
        offer("open", [&](RunId id) -> Answer {
            const std::scoped_lock held{lock};
            if (doors.contains(id)) return nothing();
            if (const auto open = router.listen(name_in(home.door(id)), std::format("run/{}", id)); !open)
                return refused(std::format("run {}", id), std::format("has no door: {}", open.error()));
            doors.insert(id);
            return nothing();
        });
        offer("close", [&](RunId id) -> Answer {
            const std::scoped_lock held{lock};
            if (doors.erase(id) != 0) router.forget(name_in(home.door(id)));
            return nothing();
        });
        offer("hello", [](RunId) -> Answer { return nothing(); });
        while (!over.within(1h)) {}
        (*node)->close();
    }
    stop = true;
    routing.join();
    return {};
}

}  // namespace luban::run
