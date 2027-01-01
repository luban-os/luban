// luban-service: the services of the system, each a process of its own: the bus, the runs with who may do what, the
// versions of files, the network, this node among others, what plugins find, and the windows of runs that have them in memory.
import std;
import luban.service.bus;
import luban.service.runs.manager;
import luban.service.network;
import luban.service.nodes.apart;
import luban.service.plugins;
import luban.ipc.service;
import luban.service.versions;
import luban.service.windows;

int main() {
    using namespace luban;
    static constexpr Serves all[] = {{"bus", serve_bus}, {"runs", manage}, {"versions", keep_versions}, {"network", serve_network}, {"windows", serve_windows}, {"nodes", serve_nodes}, {"plugins", serve_plugins},
                                     {kNodesApart, serve_nodes_apart, false}};
    return serve_one_of(all);
}
