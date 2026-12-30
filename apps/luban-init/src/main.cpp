// luban-init: the system's side of luban, and nothing else of it. In an environment that gives only what it names, and
// in a machine, it is the first program and starts the run's; for a person it starts the services and sees to them.
import std;
import luban.init.disk;
import luban.init.environment;
import luban.init.services;
import luban.init.within;
import luban.home.programs;
import luban.ipc.protocol;
import mcpplibs.os.env;

int main() {
    auto words = mcpplibs::os::env::arguments();
    if (!words.empty()) words.erase(words.begin());
    if (words.size() == 1 && words[0] == "services") return luban::keep_services();
    if (words.size() == 1 && words[0] == luban::kStay) return luban::stay();
    if (words.size() > 1 && words[0] == luban::kPrepared) return luban::prepared({words.begin() + 1, words.end()});
    if (words.size() > 1 && words[0] == luban::kWithin) return luban::within({words.begin() + 1, words.end()});
    return luban::inside(std::move(words));
}
