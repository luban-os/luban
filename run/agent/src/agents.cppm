// luban.run.agents: the agents of this system (luban.agentsys) as a service: it answers what the manager of runs is asked
// about them and hands on, with who asked; it hears what happened, and what agents were let do. It is started when it is
// asked for, and with the others for as long as there is an agent that is always there. It asks the system's services, and
// none of them needs it.
export module luban.run.agents;

import std;
import luban.run.home;
import luban.run.serving;

export namespace luban::run {

std::expected<void, std::string> serve_agents(const Home& home, Over& over);

}  // namespace luban::run

module :private;

import luban.agentsys.agents;
import luban.run.agents_system;
import luban.run.asking;
import luban.run.verbs;
import luban.subos.core;
import luban.xbus.node;

namespace luban::run {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr auto kTick  = 500ms;
constexpr auto kIdle  = 5s;    // without a question, and without an agent that is always there
constexpr auto kGoing = 8s;    // for the last answers

class Service {
public:
    Service(const Home& home, std::shared_ptr<xbus::Node> node)
        : home_(home), node_(std::move(node)), system_(home, node_), agents_(agentsys::Home{.root = home.root, .person = home.person_home}, system_) {}
    void run(Over& over);

private:
    struct Did {
        std::string agent, verb, place;
        bool        own { false };
    };
    void attend(xbus::Call call, std::string_view asked);
    void listen(std::stop_token over);
    void look();
    bool idle() const { return attending_ == 0 && Clock::now().time_since_epoch() - Clock::duration{asked_.load()} > kIdle; }

    Home                        home_;
    std::shared_ptr<xbus::Node> node_;
    Agents_system               system_;
    agentsys::Agents            agents_;
    std::atomic<int>            attending_ { 0 };
    std::atomic<Clock::rep>     asked_ { Clock::now().time_since_epoch().count() };
    std::atomic<bool>           news_ { true };
    std::mutex                  lock_;    // of what follows
    std::vector<Did>            did_;     // since it was looked at last
};

// Each question on a thread of its own: some wait for programs to end.
void Service::attend(xbus::Call call, std::string_view asked) {
    ++attending_;
    asked_ = Clock::now().time_since_epoch().count();
    std::thread([this, call = std::move(call), asked] {
        const auto said = answered(call.body(), [&](const Json& with) -> Answer {
            auto what = with;
            what.erase("asks");
            // What an agent program wrote down, and was told, is as what stands on a terminal.
            if (asked == "sessions" && what.contains("file") && !system_.comes_to_terminals(asker_in(with)))
                return std::unexpected(std::vector<subos::Problem>{{"the session", "is for whoever may come to a run's terminal, as `luban attach` does", "`luban sessions` lists them"}});
            auto answer = agents_.answer(asked, what, asker_in(with));
            if (answer) return std::move(*answer);
            return std::unexpected(answer.error() | std::views::transform([](auto& p) { return subos::Problem{p.where, p.what, p.help}; }) | std::ranges::to<std::vector>());
        });
        answer_call(call, said);
        asked_ = Clock::now().time_since_epoch().count();
        --attending_;
    }).detach();
}

// Waits for what happens, as long as there is somebody to tell.
void Service::listen(std::stop_token over) {
    for (std::uint64_t since = 0; !over.stop_requested();) {
        if (!agents_.stays()) {
            std::this_thread::sleep_for(kTick);
            continue;
        }
        const auto said = node_->call("runs/events", Json{{"wait", true}, {"since", since}}.dump(), 1min);
        const auto seen = said ? answer_of(*said | std::views::join | std::ranges::to<std::string>()) : refused("the manager", said.error().message);
        if (seen) since = seen->value("last", since), news_ = true;
        else std::this_thread::sleep_for(kTick);    // it is not there, or nothing happened
    }
}

void Service::look() {
    std::vector<Did> did;
    {
        const std::scoped_lock held{lock_};
        did = std::exchange(did_, {});
    }
    for (const auto& one : did) agents_.acted(one.agent, one.place.empty() ? one.verb : std::format("{} {}", one.verb, one.place), verb(one.verb).effect, one.own);
    agents_.look(news_.exchange(false));
    // Whether it is started with the others.
    const auto stays = home_.stays("agents");
    std::error_code ignored;
    if (!agents_.stays()) std::filesystem::remove(stays, ignored);
    else if (!std::filesystem::exists(stays, ignored)) static_cast<void>(write_file(stays, ""));
}

void Service::run(Over& over) {
    std::vector<std::string> offered;
    for (const auto asked : agentsys::Agents::asks()) {
        offered.push_back(std::format("agents/{}", asked));
        static_cast<void>(node_->offer(offered.back(), {}, [this, asked](xbus::Call call) { attend(std::move(call), asked); }));
    }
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
    do look(); while (!over.within(kTick) && (agents_.stays() || !idle()));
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

}  // namespace luban::run
