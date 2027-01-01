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
    r.arguments = {"the-program"}, r.again = {"the-program", "--the-again"};
    r.may = {"the-grant"}, r.beside = 5, r.shares = 4, r.visits = "the-other-node";
    r.hide_secrets_in = {"the-marked"}, r.copies = {"~/the-copy"}, r.keys = {"THE_KEY"}, r.proxy = "the-proxy", r.root = true, r.disk = true, r.ahead = 40 * 86400, r.tools = "/the-tools";
    r.outside     = true;
    r.host        = *host_at("common"), r.host[Of_host::run] = *read_of_it(Of_host::run, std::vector<std::string>{"the-command"}), r.host.by = "the-word-of-the-host";
    r.flow        = Flow_of_a_run{"the-flow", {"reversible@the.bound"}};
    r.away        = Moved{.node = "the-node", .called = "the-study", .run = 70, .way = "the-way", .settled = true}, r.came = Moved{.node = "the-node", .called = "the-lap", .run = 71, .way = "", .settled = true};
    r.linked      = On_a_link{"the-link", "the-name-there", "the-address"};
    r.environment = {.name = "the-name", .kernel = subos::Kernel::own_linux,
                     .places = {{.at = "/the-place", .from = "host:/the-source", .write = true, .hidden = {"the-hidden"}, .read_only = {"the-read-only"}}},
                     .tools = {"the-tool"}, .devices = {"the-device"}, .network = subos::Network::named, .hosts = {"the.host"},
                     .isolation = subos::Isolation::kernel, .limits = {2048, 3, std::chrono::seconds{45}},
                     .changes = subos::Changes::keep, .life = subos::Life::agent};

    // Each of these is every field there is: one more does not build here until it is said whether it gives a run
    // something, and then it is shown.
    const auto& [name, kernel, finds, places, tools, devices, network, hosts, isolation, limits, changes, life] = r.environment;
    const auto& [at, from, write, hidden, read_only] = r.environment.places.front();
    const auto& [memory, processors, time] = r.environment.limits;
    [[maybe_unused]] const auto& [id, parent, actor, once, beside, on_the_host, visits, may, stopped, agent, path, arguments, through, work, files, hide_secrets_in, detached, terminal,
                                  environment, boundary, notes, branches, generation, shares, copies, keys, proxy, root, disk, ahead, linked, tools_at, elsewhere, still, outside, host, flow, outcome, undo, going, uncounted, state, before, tried, reference, belonging,
                                  asked, started, over, ending, term, next, given, again, own_words, resume, sessions, saved, lies_down, before_this, since, away, came, owed, wakes, known_as, session] = r;

    const nlohmann::json told {{"by", {{"in", "the-source-of-in"}}}, {"defined", "whoever asks"}};
    std::string shown;
    for (const auto& row : shown_rows(r, told))
        for (const auto& cell : row) shown += cell + "\n";
    for (const std::string_view one : {"/at/the-program", "/at/the-runner", "--the-again", "/the-start", "the-files", "a new one", "the-grant", "run 5", "run 4", "the-other-node", "the-marked", "~/the-copy",
                                       "THE_KEY", "/the-tools", "the-name", "defined by whoever asks", "a Linux of its own, whose root it is", "on a disk that others", "40 days ahead of this computer's", "/the-place  read and written", "/the-source",
                                       "without the-hidden", "only read: the-read-only", "the-tool", "the-device", "the.host, through the-proxy alone", "2.0K", "45 s", "take effect at once",
                                       "as long as its agent", "the-link: the others there find it as the-name-there and the-address", "nothing else", "what came from outside of this system", "let notify, open, run: the-command; asked for clipboard, ports", "the-word-of-the-host", "the-flow", "reversible@the.bound", "the-study, as run 70 there", "the-lap, as run 71 there"})
        expect(shown.contains(one)) << one << " is not shown in:\n" << shown;
    expect(shown.contains("processors\n3\n")) << shown;
}};

// What it finds and what holds it are two things, and both are said.
UTest Shown__WhatHoldsItIsSaid{"Shown.WhatHoldsItIsSaid", tag{"run"}, clause{"RUN-RECORD"}, [] {
    const auto said = [](subos::Finds finds, subos::Isolation boundary) {
        Record r;
        r.environment.finds = finds, r.boundary = boundary;
        std::string out;
        for (const auto& row : shown_rows(r, Json::object())) out += row.back() + "\n";
        return out;
    };
    const auto held = said(subos::Finds::given, subos::Isolation::kernel), told = said(subos::Finds::given, subos::Isolation::agreed), open = said(subos::Finds::all, subos::Isolation::agreed);
    expect(held.contains("nothing\n") && !held.contains("nothing holds it")) << held;
    expect(told.contains("nothing, by agreement: nothing holds it to that")) << told;
    expect(open.contains("all its owner finds: nothing holds it")) << open;
}};

// A command on the host is told as what it is.
UTest Shown__ACommandOnTheHostIsSaidToBeOne{"Shown.ACommandOnTheHostIsSaidToBeOne", tag{"run"}, clause{"RUN-RECORD"}, [] {
    Record r;
    r.beside = 7, r.on_the_host = true;
    std::string out;
    for (const auto& row : shown_rows(r, Json::object())) out += row.back() + "\n";
    expect(out.contains("run 7, for which it is done on the host")) << out;
}};

// A system is made of many directories, and is one thing.
UTest Shown__ASystemIsOneThing{"Shown.ASystemIsOneThing", tag{"run"}, clause{"RUN-SYSTEM"}, [] {
    Record r;
    r.environment.places = {{.at = "/work", .from = "host:/work", .write = true}, {.at = "/", .from = "system:box", .write = true}, {.at = "/usr", .from = "system:box/usr"},
                            {.at = "/packages/subos", .from = "empty:/packages/subos"}, {.at = "/tmp", .from = "own:tmp", .write = true}, {.at = "/run/luban/door", .from = "luban:door"}};
    r.environment.changes = subos::Changes::keep;
    r.boundary            = subos::Isolation::kernel;
    r.generation          = 7;
    const auto finds = [&] {
        std::string out;
        for (const auto& row : shown_rows(r, Json::object())) out += row.back() + "\n";
        return out;
    };
    const auto kept = finds();
    expect(kept.contains("the system box, generation 7 of its packages, read and written\n/work  read and written\n/tmp  read and written: the run's own\nnothing else\n")) << kept;
    r.environment.changes = subos::Changes::discard;
    expect(finds().contains("the system box, generation 7 of its packages, what is written goes with the run\n"));
}};
