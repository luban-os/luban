// luban.cli.visit: another node of the owner's, as this program reaches it: the bus of the two (luban.service.nodes.visits), for as long as
// this is there.
export module luban.cli.visit;

import std;
export import luban.ipc.client;

export namespace luban {

// What is offered to a visit there, by its name on that bus.
std::string there(std::string_view name);

class Visit {
public:
    static std::expected<Visit, Problems> to(Outside& outside, const std::string& name);
    xbus::Node& node() { return *node_; }
    // The two buses meet a moment after the way is there.
    Answer ask(std::string_view what, const Json& body, std::chrono::milliseconds most);
    // Whether whoever is there can be asked; a network that fell silent tells nobody, so one that did not answer is not reached either.
    bool reached() const { return !silent_ && node_->connected(); }

private:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::seconds kSoon {10};
    Visit(std::string name, std::shared_ptr<xbus::Node> node) : name_(std::move(name)), node_(std::move(node)) {}
    std::string                 name_;
    std::shared_ptr<xbus::Node> node_;
    Clock::time_point           until_ { Clock::now() + kSoon };
    bool                        silent_ { false };
};

}  // namespace luban

module :private;

import openbus;

namespace luban {

using namespace std::chrono_literals;

std::string there(std::string_view name) { return std::format("host/visit/at/{}", name); }

std::expected<Visit, Problems> Visit::to(Outside& outside, const std::string& name) {
    const auto way = outside.ask("node-reach", {{"node", name}});
    if (!way) return std::unexpected(way.error());
    auto made = xbus::Node::connect({.name = "luban", .router = name_in(way->value("at", std::string{})), .telemetry = false});
    if (!made) return std::unexpected(Problems{{"the way there", made.error(), {}}});
    return Visit{name, std::move(*made)};
}

Answer Visit::ask(std::string_view what, const Json& body, std::chrono::milliseconds most) {
    for (;; std::this_thread::sleep_for(5ms)) {
        auto said = node_->call_with(there(what), body.dump(-1, ' ', false, Json::error_handler_t::replace), {}, most);
        if (said) return joined(*said, nullptr);
        if (said.error().code == openbus::ErrorCode::not_found && Clock::now() <= until_) continue;
        silent_ = true;
        return refused(std::format("the way to {}", name_), std::format("ended: {}", said.error().message));
    }
}

}  // namespace luban
