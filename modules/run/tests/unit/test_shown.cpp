// What a person is shown of a run has all that its environment gives it and all that was given to it: whoever adds a
// field that gives something finds it here, and shows it.
import std;
import nlohmann.json;
import luban.run.shown;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
namespace subos = luban::subos;

UTest Shown__AllThatARunIsGivenIsShown{"Shown.AllThatARunIsGivenIsShown", tag{"run"}, clause{"RUN-QUESTIONS"}, [] {
    Record r;
    r.id = 7;
    r.path = "/at/the-program", r.work = "/the-start", r.files = "the-files", r.agent = true;
    r.through = {{.name = "the-runner", .command = {"/at/the-runner"}}};
    r.may = {"the-grant"}, r.beside = 5, r.shares = 4;
    r.hide_secrets_in = {"the-marked"}, r.copies = {"~/the-copy"}, r.keys = {"THE_KEY"}, r.tools = "/the-tools";
    r.environment = {.name = "the-name", .kernel = subos::Kernel::own_linux,
                     .places = {{.at = "/the-place", .from = "host:/the-source", .write = true, .hidden = {"the-hidden"}, .read_only = {"the-read-only"}}},
                     .tools = {"the-tool"}, .devices = {"the-device"}, .network = subos::Network::named, .hosts = {"the.host"},
                     .isolation = subos::Isolation::kernel, .limits = {2048, 3, std::chrono::seconds{45}},
                     .changes = subos::Changes::keep, .life = subos::Life::agent};

    // Each of these is every field there is: one more does not build here until it is said whether it gives a run
    // something, and then it is shown.
    const auto& [name, kernel, places, tools, devices, network, hosts, isolation, limits, changes, life] = r.environment;
    const auto& [at, from, write, hidden, read_only] = r.environment.places.front();
    const auto& [memory, processors, time] = r.environment.limits;
    [[maybe_unused]] const auto& [id, parent, actor, once, beside, may, stopped, agent, path, arguments, through, work, files, hide_secrets_in, detached, terminal,
                                  environment, notes, branches, shares, copies, keys, tools_at, elsewhere, still, outcome, undo, going, state, before, tried, reference, belonging,
                                  asked, started, over, ending] = r;

    const nlohmann::json told {{"by", {{"in", "the-source-of-in"}}}, {"defined", "whoever asks"}};
    std::string shown;
    for (const auto& row : shown_rows(r, told))
        for (const auto& cell : row) shown += cell + "\n";
    for (const std::string_view one : {"/at/the-program", "/at/the-runner", "/the-start", "the-files", "a new one", "the-grant", "run 5", "run 4", "the-marked", "~/the-copy",
                                       "THE_KEY", "/the-tools", "the-name", "defined by whoever asks", "a Linux of its own", "/the-place  read and written", "/the-source",
                                       "without the-hidden", "only read: the-read-only", "the-tool", "the-device", "the.host", "2.0K", "45 s", "take effect at once",
                                       "as long as its agent", "nothing else"})
        expect(shown.contains(one)) << one << " is not shown in:\n" << shown;
    expect(shown.contains("processors\n3\n")) << shown;
}};
