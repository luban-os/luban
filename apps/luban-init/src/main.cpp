// luban-init: the system's side of luban, and nothing else of it. In an environment that gives only what it names, and
// in a machine, it is the first program and starts the run's; for a person it starts the services and sees to them.
import std;
import luban.run.inside;
import luban.run.keeper;
import mcpplibs.os.env;

int main() {
    auto words = mcpplibs::os::env::arguments();
    if (!words.empty()) words.erase(words.begin());
    if (words.size() == 1 && words[0] == "services") return luban::run::keep_services();
    return luban::run::inside(std::move(words));
}
