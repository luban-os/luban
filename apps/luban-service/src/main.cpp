// luban-service: the services of the system, each a process of its own: the bus, the runs with who may do what, the
// versions of files and the network.
import std;
import luban.run.bus;
import luban.run.manager;
import luban.run.network;
import luban.run.serving;
import luban.run.versions;

int main() {
    using namespace luban::run;
    static constexpr Serves all[] = {{"bus", serve_bus}, {"runs", manage}, {"versions", keep_versions}, {"network", serve_network}};
    return serve_one_of(all);
}
