// luban-init: the system's side of luban. In an environment that gives only what it names, and in a machine, it is the
// first program and starts the run's. `luban-init service manager`, `versions` or `network` is one of the services of
// the person whose home this is: each a process of its own, started where it is asked for and there while it is needed.
import std;
import luban.run.home;
import luban.run.inside;
import luban.run.manager;
import luban.run.network;
import luban.run.versions;
import mcpplibs.os.env;

namespace {

using namespace luban::run;

int service(std::string_view name) {
    struct Service { std::string_view name; std::expected<void, std::string> (*serve)(const Home&); };
    static constexpr Service all[] = {{"manager", manage}, {"versions", keep_versions}, {"network", serve_network}};
    const auto one  = std::ranges::find(all, name, &Service::name);
    const auto home = Home::of_this_person();
    if (one == std::end(all) || !home) return 1;
    const auto served = one->serve(*home);
    if (!served) std::println(std::cerr, "luban: {}: {}", name, served.error());
    return served ? 0 : 1;
}

}  // namespace

int main() {
    auto words = mcpplibs::os::env::arguments();
    if (!words.empty()) words.erase(words.begin());
    if (words.size() == 2 && words[0] == "service") return service(words[1]);
    return inside(std::move(words));
}
