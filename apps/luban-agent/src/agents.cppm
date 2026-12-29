// luban.agent.agents: the agents of this system (luban.agentsys) as a service: it answers what the manager of runs is asked
// about them and hands on, with who asked; it hears what happened, and what agents were let do. It is started when it is
// asked for, and with the others for as long as there is an agent that is always there. It asks the system's services, and
// none of them needs it.
export module luban.agent.agents;

import std;
import luban.home;
import luban.ipc.service;

export namespace luban {

std::expected<void, std::string> serve_agents(const Home& home, Over& over);

}  // namespace luban

module :private;

import luban.agentsys.agents;
import luban.agent.network;
import luban.agent.standbys;
import luban.agent.system;
import luban.ipc.client;
import luban.authority.verbs;
import luban.subos.core;
import luban.xbus.node;

namespace luban {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr auto kTick  = 500ms;
constexpr auto kIdle  = 5s;    // without a question, and without an agent that is always there
constexpr auto kGoing = 8s;    // for the last answers
constexpr auto kFirst = 6s;    // for another node to say whether an agent went on there

class Service {
public:
    Service(const Home& home, std::shared_ptr<xbus::Node> node)
        : home_(home), node_(std::move(node)), system_(home, node_), network_(home, node_), standbys_(home, system_), agents_(agentsys::Home{.root = home.root, .person = home.person_home}, system_, &network_) {
        system_.keeps_back([this](std::string_view agent) { return standbys_.kept_back(agent); });
    }
    void run(Over& over);

private:
    struct Did {
        std::string agent, verb, place;
        bool        own { false };
    };
    void attend(xbus::Call call, std::string_view asked);
    void answers(xbus::Call call, std::function<Answer(const Json&)> answer);
    void listen(std::stop_token over);
    void look();
    bool stay() const { return agents_.stays() || standbys_.any(); }
    bool idle() const { return attending_ == 0 && Clock::now().time_since_epoch() - Clock::duration{asked_.load()} > kIdle; }

    Home                        home_;
    std::shared_ptr<xbus::Node> node_;
    Agents_system               system_;
    Agents_network              network_;
    Standbys                    standbys_;
    agentsys::Agents            agents_;
    std::atomic<int>            attending_ { 0 };
    std::atomic<Clock::rep>     asked_ { Clock::now().time_since_epoch().count() };
    std::atomic<bool>           news_ { true };
    std::mutex                  lock_;    // of what follows
    std::vector<Did>            did_;     // since it was looked at last
};

// Each question on a thread of its own: some wait for programs to end.
void Service::answers(xbus::Call call, std::function<Answer(const Json&)> answer) {
    ++attending_;
    asked_ = Clock::now().time_since_epoch().count();
    std::thread([this, call = std::move(call), answer = std::move(answer)] {
        answer_call(call, answered(call.body(), answer));
        asked_ = Clock::now().time_since_epoch().count();
        --attending_;
    }).detach();
}

void Service::attend(xbus::Call call, std::string_view asked) {
    answers(std::move(call), [this, asked](const Json& with) -> Answer {
        auto what = with;
        what.erase("asks");
        // What an agent program wrote down, and was told, is as what stands on a terminal.
        if (asked == "sessions" && what.contains("file") && !system_.comes_to_terminals(asker_in(with)))
            return std::unexpected(std::vector<subos::Problem>{{"the session", "is for whoever may come to a run's terminal, as `luban attach` does", "`luban sessions` lists them"}});
        // The first time after a start it is asked first whether an agent went on elsewhere: whoever starts one waits for that.
        if (asked == "as") static_cast<void>(standbys_.kept_back(what.value("name", std::string{}), kFirst));
        const auto name   = what.value("name", std::string{});
        const bool goes   = asked == "agent-remove";
        const auto told   = goes ? standbys_.leaves(name) : std::string{};
        auto       answer = agents_.answer(asked, what, asker_in(with));
        if (goes) standbys_.left(name, answer.has_value());
        if (answer && !told.empty()) (*answer)["notes"] = to_json(Problems{{std::format("agent {}", name), std::format("could go on at {}, which is told now that it is no more, or when it is reached", told), {}}});
        if (answer && asked == "agents") {
            const auto adds = [&](auto& one) { if (auto is = standbys_.stands(one.value("name", std::string{})); one.contains("standby") || is.contains("over") || is.contains("alone")) one["there"] = std::move(is); };
            if (!answer->is_array()) adds(*answer);
            else for (auto& one : *answer) adds(one);
        }
        if (answer) return std::move(*answer);
        return std::unexpected(answer.error() | std::views::transform([](auto& p) { return subos::Problem{p.where, p.what, p.help}; }) | std::ranges::to<std::vector>());
    });
}

// Waits for what happens, as long as there is somebody to tell.
void Service::listen(std::stop_token over) {
    for (std::uint64_t since = 0; !over.stop_requested();) {
        if (!agents_.stays()) {
            rest(over, kTick);
            continue;
        }
        const auto said = node_->call("runs/events", Json{{"wait", true}, {"since", since}}.dump(), 1min);
        const auto seen = said ? answer_of(*said | std::views::join | std::ranges::to<std::string>()) : refused("the manager", said.error().message);
        if (seen) since = seen->value("last", since), news_ = true;
        else rest(over, kTick);    // it is not there, or nothing happened
    }
}

void Service::look() {
    std::vector<Did> did;
    {
        const std::scoped_lock held{lock_};
        did = std::exchange(did_, {});
    }
    for (const auto& one : did) agents_.acted(one.agent, one.place.empty() ? one.verb : std::format("{} {}", one.verb, one.place), verb(one.verb).effect, one.own);
    standbys_.look();
    agents_.look(news_.exchange(false));
    // Whether it is started with the others.
    const auto stays = home_.stays("agents");
    std::error_code ignored;
    if (!stay()) std::filesystem::remove(stays, ignored);
    else if (!std::filesystem::exists(stays, ignored)) static_cast<void>(write_passing(stays, ""));
}

void Service::run(Over& over) {
    std::vector<std::string> offered;
    for (const auto asked : agentsys::Agents::asks()) {
        offered.push_back(std::format("agents/{}", asked));
        static_cast<void>(node_->offer(offered.back(), {}, [this, asked](xbus::Call call) { attend(std::move(call), asked); }));
    }
    // By the service of the nodes, of what comes: that something was said to one of them, and whether they have to do with somebody.
    const auto told = [&](std::string_view asked, std::function<Answer(const Json&)> answer) {
        offered.push_back(std::format("agents/{}", asked));
        static_cast<void>(node_->offer(offered.back(), {}, [this, answer = std::move(answer)](xbus::Call call) { answers(std::move(call), answer); }));
    };
    told("came", [this](const Json& with) -> Answer { return agents_.came(message_in(with)), nothing(); });
    told("standby", [this](const Json& with) { return standbys_.said(with); });
    told("related", [this](const Json& with) -> Answer { return Json{{"related", agents_.related(with.value("whom", std::string{}))}}; });
    node_->subscribe(std::string{kActs}, [this](const xbus::Message& message) {
        const auto said = read_json(message.body);
        if (!said.is_object() || !is_verb(said.value("verb", std::string{}))) return;
        const std::scoped_lock held{lock_};
        did_.push_back({said.value("agent", std::string{}), said.value("verb", std::string{}), said.value("place", std::string{}), said.value("own", false)});
    });
    // Last: who hears this may ask for the rest.
    offered.push_back("agents/hello");
    static_cast<void>(node_->offer(offered.back(), {}, [](xbus::Call call) { answer_call(call, Json{{"protocol", kProtocol}}); }));
    std::jthread listening {[this](std::stop_token stop) { listen(stop); }};
    do look(); while (!over.within(kTick) && (stay() || !idle()));
    listening.request_stop();
    for (const auto& name : offered | std::views::reverse) node_->withdraw(name);
    std::this_thread::sleep_for(50ms);
    for (const auto until = Clock::now() + kGoing; attending_ > 0 && Clock::now() < until;) std::this_thread::sleep_for(5ms);
    node_->close();    // and with it what is waited for
}

}  // namespace

std::expected<void, std::string> serve_agents(const Home& home, Over& over) {
    auto node = xbus::Node::connect({.name = "luban-agents", .router = name_in(home.bus()), .patient = true});
    if (!node) return std::unexpected(node.error());
    auto& service = *new Service(home, std::move(*node));    // of threads that go with the program
    service.run(over);
    return {};
}

}  // namespace luban
