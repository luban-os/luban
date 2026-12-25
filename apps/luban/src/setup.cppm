// luban.cli.setup: what this system lets luban do, what an administrator lets it do once, and all of it undone.
export module luban.cli.setup;

import std;

export namespace luban {

// What can be done here, a line each; false where a run has no names of its own.
bool say_abilities();
// The loader of this image prepares its system, where that asks an administrator for it, and says where nothing has to be done.
int prepare_for_runs();
// What luban keeps of this person's and what was prepared are gone; luban itself stays, a package or a directory. A person is
// told what cannot be had again, and asked, unless `agreed`.
int undo(bool agreed);

}  // namespace luban

module :private;

import luban.cli.output;
import luban.home;
import luban.home.programs;
import luban.ipc.client;
import luban.provision.places;
import luban.run.record;
import luban.run.shown;
import luban.subos.core;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import mcpplibs.os.process;

namespace luban {

using namespace mcpplibs;

namespace {

struct Can {
    std::string_view what;
    bool             yes;
    std::string_view otherwise;
};

int at_this_terminal(std::vector<std::string> words) {
    os::process::spawn_options how {.program = words.front(), .args = {words.begin() + 1, words.end()}};
    how.in = how.out = how.err = os::process::stdio::inherit;
    auto       started = os::process::process::spawn(how);
    const auto ended   = started ? started->wait() : std::unexpected(started.error());
    return ended ? ended->shell_code() : kFailed;
}

// Asks the loader of this image: `--prepare` or `--unprepare`. Whoever is no administrator learns first whether one is needed,
// and is told `why` then. `otherwise`: what is said where it is not done.
int ask_the_loader(const std::string& word, std::string_view why, std::string_view otherwise) {
    const auto loader = os::env::loader();
    if (!loader) return say(otherwise, {{"the loader of this program", "is not known", {}}}), kFailed;
    constexpr int kNotAdministrator = 77, kNotKnown = 2;
    const auto by = plain(loader->string());
    const auto tried = os::process::run({.program = by, .args = {word}}, os::process::bounds{.hard = std::chrono::minutes{1}});
    if (!tried) return say(otherwise, {{by, tried.error().message(), {}}}), kFailed;
    const int status = tried->status.shell_code();
    if (status == kNotKnown) return say(otherwise, {{by, std::format("does not know {}: a newer one does", word), "xlings install okrun"}}), kFailed;
    if (status != kNotAdministrator) return std::print("{}", tried->out), std::print(std::cerr, "{}", tried->err), status;
    const auto sudo = os::env::find_executable("sudo");
    if (!sudo) return say("this is an administrator's to do", {{"run as one", std::format("{} {}", by, word), {}}}), kFailed;
    std::println("{}", why);
    std::fflush(nullptr);
    return at_this_terminal({plain(sudo->string()), by, word});
}

std::string joined(const std::vector<std::string>& words) { return words | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>(); }

// What nobody has but luban, in words; or why it cannot be taken away now.
std::expected<std::vector<std::string>, Problems> held_by(const Home& home) {
    auto outside = Outside::manager(home);
    if (!outside) return std::unexpected(outside.error());
    const auto all = outside->ask("list", {{"all", true}});
    if (!all) return std::unexpected(all.error());
    std::vector<std::string> active, waiting, agents, written, out;
    for (const auto& one : *all)
        if (const auto r = read_record(one)) {
            if (r->active()) active.push_back(std::to_string(r->id));
            else if (r->waits()) waiting.push_back(std::to_string(r->id));
        }
    if (!active.empty()) return refused(std::format("run {}", joined(active)), "still runs", "luban stop --all");
    if (!waiting.empty()) out.push_back(std::format("what run {} changed, which nobody has taken", joined(waiting)));
    const auto names = [](const std::filesystem::path& in) {
        std::vector<std::string> found;
        std::error_code          none;
        for (std::filesystem::directory_iterator it {in, none}, end; !none && it != end; it.increment(none)) found.push_back(plain(it->path().stem().string()));
        std::ranges::sort(found);
        return found;
    };
    if (agents = names(home.agents()); !agents.empty()) out.push_back(std::format("what your agents know, and their homes: {}", joined(agents)));
    for (const auto& in : {home.environments(), home.programs(), home.runners(), home.skills()})
        for (const auto& name : names(in)) written.push_back(plain(in.filename().string()) + "/" + name);
    if (!written.empty()) out.push_back(std::format("what you wrote for it: {}", joined(written)));
    return out;
}

// Its services end, and with them the last who writes there.
bool leaves(const Home& home) {
    if (auto node = xbus::Node::connect({.name = "luban", .router = name_in(home.bus()), .telemetry = false})) static_cast<void>((*node)->call("init/leave", "{}", std::chrono::seconds{5}));
    for (const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{20}; std::chrono::steady_clock::now() < until; std::this_thread::sleep_for(std::chrono::milliseconds{20}))
        if (os::fs::lock::acquire(home.held(), os::fs::lock::kind::exclusive, false)) return true;
    return false;
}

}  // namespace

bool say_abilities() {
    const auto a = subos::abilities();
    const bool confined = a.names && a.confines && a.holds_off_programs && a.own_network;
    const Can all[] = {
        {"a branch is found at the project's own path", a.names, "a run works on it at another path"},
        {"a run has nothing but what it is given", confined, "a run that asks for it is refused; agents work on a branch"},
        {"images are started like the system's own programs", a.images, "luban run starts them"},
        {"all that a run starts stays with it", a.kept_units, "a program that makes itself a background service leaves it"},
        {"a run can be paused", a.pauses, {}},
        {"a run is held to its memory", a.memory != subos::Held::no, {}}};
    for (const auto& c : all) std::println("{}  {}{}{}", c.yes ? "yes" : "no ", c.what, c.yes || c.otherwise.empty() ? "" : ": ", c.yes ? "" : c.otherwise);
    return a.names;
}

int prepare_for_runs() {
    if (subos::abilities().names) return static_cast<void>(say_abilities()), 0;
    const int status = ask_the_loader("--prepare", "An administrator does this once: it installs the program that starts others with the names luban gives them, "
                                                   "and a rule that lets it. Nothing else of the system changes.", "nothing was prepared");
    // What can be done is found by a program that starts now.
    if (status == 0) static_cast<void>(at_this_terminal(command_of(Part::luban, {"setup", "--check"})));
    return status;
}

int undo(bool agreed) {
    if (Outside::of_this_run()) return say("nothing was done", {{"this", "is asked in a run", "ask it outside of every run"}}), kFailed;
    const auto home = Home::of_this_person();
    if (!home) return say("nothing was done", {{"luban's directory", home.error(), {}}}), kFailed;
    const auto at = plain(home->root.string());
    std::error_code none;
    if (std::filesystem::exists(home->root, none)) {
        const auto lost = held_by(*home);
        if (!lost) return say("nothing was done", lost.error()), kFailed;
        std::println("{} is removed{}", at, lost->empty() ? "; nothing in it is yours alone" : ", and with it:");
        for (const auto& one : *lost) std::println("  {}", one);
        std::fflush(nullptr);
        if (!agreed) {
            const auto word = agreed_here("Nothing of it can be had again. Remove it?");
            if (!word) return say("nothing was done", {{"this", "is for a person to agree to, and there is none at this terminal", "--yes"}}), kFailed;
            if (!*word) return kNo;
        }
        if (!leaves(*home)) return say("nothing was removed", {{"luban's services", "did not end", "luban services"}}), kFailed;
        if (const auto gone = forget_all(*home); !gone) return say("not all of it was removed", {{at, gone.error(), {}}}), kFailed;
    }
    const int status = ask_the_loader("--unprepare", "An administrator takes back what was installed once: the program that starts others, and its rule.", "what an administrator prepared is still there");
    if (status == 0) std::println("What is left is luban itself: xlings remove luban, or the directory it was unpacked into");
    return status;
}

}  // namespace luban
