// luban-service: one of luban's services, by its name in the table (luban.run.services), each a process of its own. It
// ends when nothing asks for it any more, or when whoever started it closes its input or is gone.
import std;
import luban.run.bus;
import luban.run.home;
import luban.run.manager;
import luban.run.network;
import luban.run.serving;
import luban.run.versions;
import luban.journal;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import openkal.stream;
import openkal.types;

int main() {
    using namespace luban::run;
    using Serve = std::expected<void, std::string> (*)(const Home&, Over&);
    static constexpr std::pair<std::string_view, Serve> all[] = {{"bus", serve_bus}, {"runs", manage}, {"versions", keep_versions}, {"network", serve_network}};
    const auto words = mcpplibs::os::env::arguments();
    const auto home  = Home::of_this_person();
    const auto one   = std::ranges::find(all, words.size() == 2 ? std::string_view{words[1]} : std::string_view{}, &std::pair<std::string_view, Serve>::first);
    if (one == std::end(all) || !home) {
        std::println(std::cerr, "luban-service: {}", home ? "is started by luban-init, with the name of a service" : home.error());
        return 2;
    }
    auto& over = *new Over;    // of a thread that goes with the program
    std::thread([&over] {
        char nothing[64];
        while (kal_stream_read(kal_stdin(), nothing, sizeof nothing) > 0) {}
        over.say();
    }).detach();
    // One at a time: another may still put away what it had.
    std::error_code ignored;
    std::filesystem::create_directories(home->bus(), ignored);
    const auto file = home->bus() / std::format("{}.lock", one->first);
    using mcpplibs::os::fs::lock;
    auto alone = lock::acquire(file, lock::kind::exclusive, false);
    for (const auto until = std::chrono::steady_clock::now() + std::chrono::minutes{1}; !alone && std::chrono::steady_clock::now() < until;) {
        if (over.within(std::chrono::milliseconds{20})) return 0;
        alone = lock::acquire(file, lock::kind::exclusive, false);
    }
    const auto served = alone ? one->second(*home, over) : std::unexpected(std::format("another one has {}", file.string()));
    if (!served)
        luban::journal::append(home->journal(), {.kind = luban::journal::Kind::Ops, .ts = {},
                                                 .fields = {{"service", one->first}, {"what", "did not serve"}, {"why", served.error()}}});
    return served ? 0 : 1;
}
