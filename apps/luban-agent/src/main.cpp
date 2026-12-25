// luban-agent: the service of the agents.
import std;
import luban.agent.agents;
import luban.ipc.service;

int main() {
    using namespace luban;
    static constexpr Serves all[] = {{"agents", serve_agents}};
    return serve_one_of(all);
}
