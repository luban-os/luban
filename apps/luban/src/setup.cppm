// luban.cli.setup: what this system lets luban do, what an administrator lets it do once, and all of it undone.
export module luban.cli.setup;

import std;

export namespace luban {

// What can be done here, a line each, and for a program all of it with what is missing; false where a run has no names of its own, or
// nothing holds it to them.
bool say_abilities();
// The loader of this image prepares its system, where that asks an administrator for it, and says where nothing has to be done.
int prepare_for_runs();
// What can be done now, as a program finds it that starts now.
int say_them_anew();
// What luban keeps of this person's and what was prepared are gone; luban itself stays, a package or a directory. A person is
// told what cannot be had again, and asked, unless `agreed`.
int undo(bool agreed);

}  // namespace luban

module :private;

import luban.cli.output;
import luban.cli.shared_linux;
import luban.home;
import luban.home.finding;
import luban.home.programs;
import luban.ipc.client;
import luban.machine.kit;
import luban.provision.places;
import luban.run.record;
import luban.run.shown;
import luban.subos.core;
import luban.systems;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import mcpplibs.os.process;

namespace luban {

using namespace mcpplibs;

namespace {

struct Can {
    std::string_view name, what;
    bool             yes;
    std::string_view otherwise, missing;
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
    if (!loader) return tell_why(otherwise, {{"the loader of this program", "is not known", {}}}), kFailed;
    constexpr int kNotAdministrator = 77, kNotKnown = 2;
    const auto by = plain(loader->string());
    const auto tried = os::process::run({.program = by, .args = {word}}, os::process::bounds{.hard = std::chrono::minutes{1}});
    if (!tried) return tell_why(otherwise, {{by, tried.error().message(), {}}}), kFailed;
    const int status = tried->status.shell_code();
    if (status == kNotKnown) return tell_why(otherwise, {{by, std::format("does not know {}: a newer one does", word), "xlings install okrun"}}), kFailed;
    if (status != kNotAdministrator) {
        put(a_program_reads() ? Stream::Err : Stream::Out, tried->out), put(Stream::Err, tried->err);
        if (status != 0 && a_program_reads()) tell_why(otherwise, {{by, std::format("returned {} to {}", status, word), {}}});
        return status;
    }
    const auto sudo = os::env::find_executable("sudo");
    if (!sudo || a_program_reads()) return tell_why("this is an administrator's to do", {{"run as one", std::format("{} {}", by, word), {}}}), kFailed;
    tell("{}", why);
    hand_over();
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
    // A boundary is of these three, each held by the kernel; at which name a directory is found is none of it.
    const std::pair<std::string_view, bool> parts[] {{"files", a.confines}, {"programs", a.holds_off_programs}, {"network", a.own_network}};
    const bool confined = std::ranges::all_of(parts, &std::pair<std::string_view, bool>::second);
    const auto not_held = parts | std::views::filter([](const auto& p) { return !p.second; }) | std::views::keys | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>();
    const auto lacks    = std::format("the system lets no program of luban's hold another off from: {}", not_held);
    const Can all[] = {
        {"names", "a branch is found at the project's own path", a.names, "a run works on it at another path", "the system lets no program of luban's show a directory at another name"},
        {"confined", "a run has nothing but what it is given", confined, a.roots ? "a system's programs find its files, and nothing holds them to that; a run that asks to be held is refused" : "a run that asks for it is refused; agents work on a branch", lacks},
        {"images", "images are started like the system's own programs", a.images, "luban run starts them", "the system does not know an image as a program"},
        {"kept", "all that a run starts stays with it", a.kept_units, "a program that makes itself a background service leaves it", "the system gives luban no group that a program cannot leave"},
        {"pauses", "a run can be paused", a.pauses, {}, "the system gives luban no group that can be paused"},
        {"memory", "a run is held to its memory", a.memory != subos::Held::no, {}, "the system gives luban no group with a limit"}};
    if (a_program_reads()) {
        Json abilities = Json::array();
        const auto add = [&](const Can& c, std::string_view brings) {
            Json one {{"name", c.name}, {"what", c.what}, {"there", c.yes}};
            if (c.name == "confined") for (const auto& [part, held] : parts) one["holds"][part] = held;
            if (!c.yes) {
                one["missing"] = c.missing;
                if (!c.otherwise.empty()) one["otherwise"] = c.otherwise;
                if (!brings.empty()) one["brings"] = brings | std::views::split(' ') | std::ranges::to<std::vector<std::string>>();
            }
            abilities.push_back(std::move(one));
        };
        // The first two are what an administrator lets luban do once, where that is a Linux.
        const std::string_view once = !confined && on_a_linux() && !in_an_application() ? "luban setup" : "";
        for (const auto& c : all) add(c, &c < all + 2 ? once : "");
        const auto home = Home::of_this_person();
        const auto can  = !systems_are_elsewhere() ? Systems::can_be_made().transform_error([](const subos::Problem& p) { return Problems{p}; })
                          : home                   ? can_have_them(*home) : std::unexpected(Problems{{"luban's directory", home.error(), {}}});
        const auto why  = can ? std::string{} : std::format("{} {}", can.error().front().where, can.error().front().what);
        const auto help = can ? std::string_view{} : std::string_view{can.error().front().help};
        add({"systems", "systems are made and worked in", can.has_value(), "luban new and luban run in a system are refused", why}, !systems_are_elsewhere() ? once : help.starts_with("luban ") || help.starts_with("xlings ") ? help : "");
        return give({{"abilities", std::move(abilities)}}), confined;
    }
    for (const auto& c : all) answered(c.yes, std::format("{}{}{}", c.what, c.yes || c.otherwise.empty() ? "" : ": ", c.yes ? "" : c.otherwise));
    return confined;
}

int say_them_anew() { return at_this_terminal(command_of(Part::luban, !a_program_reads() ? std::vector<std::string>{"setup", "--check"} : std::vector<std::string>{"setup", "--check", each_step_is_read() ? "--steps" : "--json"})); }

int prepare_for_runs() {
    // An administrator is asked where the kernel lets no program of luban's hold another, and for nothing else.
    if (const auto a = subos::abilities(); in_an_application() || (a.confines && a.holds_off_programs && a.own_network)) return a_program_reads() ? 0 : (static_cast<void>(say_abilities()), 0);
    const int status = ask_the_loader("--prepare", "An administrator does this once: it installs the program that starts others with the names luban gives them, "
                                                   "and a rule that lets it. Nothing else of the system changes.", "nothing was prepared");
    if (status == 0 && !a_program_reads()) static_cast<void>(say_them_anew());
    return status;
}

int undo(bool agreed) {
    if (Outside::of_this_run()) return tell_why("nothing was done", {{"this", "is asked in a run", "ask it outside of every run"}}), kFailed;
    const auto home = Home::of_this_person();
    if (!home) return tell_why("nothing was done", {{"luban's directory", home.error(), {}}}), kFailed;
    const auto at = plain(home->root.string());
    std::error_code none;
    if (std::filesystem::exists(home->root, none)) {
        const auto lost = held_by(*home);
        if (!lost) return tell_why("nothing was done", lost.error()), kFailed;
        tell("{} is removed{}", at, lost->empty() ? "; nothing in it is yours alone" : ", and with it:");
        for (const auto& one : *lost) tell("{}", one);
        if (!agreed) {
            const auto word = agreed_here("Nothing of it can be had again. Remove it?");
            Problems why;
            if (a_program_reads()) why = *lost | std::views::transform([&](const auto& one) { return subos::Problem{at, "is removed with " + one, {}}; }) | std::ranges::to<std::vector>();
            why.push_back({"this", "is for a person to agree to, and there is none at this terminal", "--yes"});
            if (!word) return tell_why("nothing was done", why), kFailed;
            if (!*word) return not_agreed();
        }
        if (!leaves(*home)) return tell_why("nothing was removed", {{"luban's services", "did not end", "luban services"}}), kFailed;
        if (const auto gone = forget_all(*home); !gone) return tell_why("not all of it was removed", {{at, gone.error(), {}}}), kFailed;
    }
    const int status = in_an_application() ? 0 : ask_the_loader("--unprepare", "An administrator takes back what was installed once: the program that starts others, and its rule.", "what an administrator prepared is still there");
    if (status == 0 && a_program_reads()) return give({{"removed", at}});
    if (status == 0) tell("What is left is luban itself: xlings remove luban, or the directory it was unpacked into");
    return status;
}

}  // namespace luban
