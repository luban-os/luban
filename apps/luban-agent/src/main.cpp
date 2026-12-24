// luban-agent: the service of the agents.
import std;
import luban.run.agents;
import luban.run.serving;

int main() {
    using namespace luban::run;
    static constexpr Serves all[] = {{"agents", serve_agents}};
    return serve_one_of(all);
}
