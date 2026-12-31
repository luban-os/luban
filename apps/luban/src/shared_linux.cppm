// luban.cli.shared_linux: the Linux that a person's systems are in where this system is none. It is a run in an environment that has
// a disk (`environments/linux.toml`), one for all of them: whoever comes first starts it, others start their programs beside
// its first one, and it ends a while after the last of them. What is of systems is done by the luban there, which is this
// one as it is, with this program's streams and its terminal; the project here is given to it.
export module luban.cli.shared_linux;

import std;
import luban.home;
import luban.run.record;

export namespace luban {

// Whether a person's systems are in one: this system is no Linux, or $LUBAN_SYSTEMS is `machine`.
bool systems_are_elsewhere();
// Whether one can be had, and what is missing.
std::expected<void, Problems> can_have_them(const Home& home);

// A word of a command that names a file of this system's, by its place among them.
using Files = std::vector<std::size_t>;
// What a command is done for: that Linux as it runs now, the systems there are, or the first of them.
enum class Needs : std::uint8_t { it_runs, systems, nothing };
// The status of luban's command `words` there; nothing where there is not what it needs: it is answered as well here.
std::optional<int> in_their_linux(const Home& home, std::vector<std::string> words, Needs needs, bool json, const Files& files = {});

// `luban run --in <environment> -- <program>` where that environment has a disk: beside whoever is there. Nothing where it has none.
std::optional<int> run_on_its_disk(const Home& home, const std::string& environment, std::vector<std::string> program, bool json);
// Ends such a machine by the name of its environment; nothing where none runs.
std::optional<int> stop_on_its_disk(const Home& home, const std::string& environment, bool now, bool json);

}  // namespace luban

module :private;

import luban.cli.beside;
import luban.cli.output;
import luban.environment.choice;
import luban.environment.definition;
import luban.environment.project;
import luban.ipc.client;
import luban.ipc.protocol;
import luban.home.programs;
import luban.machine.kit;
import luban.subos.core.path;
import luban.systems.settled;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;
import mcpplibs.os.terminal;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

constexpr std::string_view kEnvironment = "linux";
constexpr std::string_view kWritten = R"(# The Linux that the systems of `luban new` are in, where this system is none. Its files are on one disk, ~/.luban/disks/linux.qcow2,
# which takes the room of what was written on it. `luban run --in linux -- sh` starts a program in it.
like = "machine"

[has]
kernel  = "linux"
disk    = true
connect = "all"

# [bounds]
# memory     = "8G"    # half of this computer's and no more than this, where nothing is said
# processors = 4
)";

// The definition of an environment, where it has a disk.
std::expected<bool, Problems> has_a_disk(const Home& home, const std::string& environment) {
    const auto text = read_file(definition_file(home, environment));
    if (!text) return refused(plain(definition_file(home, environment).string()), text.error());
    if (!*text) return false;
    const auto definition = read_definition(**text, environment);
    if (!definition) return std::unexpected(definition.error());
    return definition->disk;
}

// The machine that has the disk of this environment now.
std::expected<std::optional<Record>, Problems> there_is(Outside& manager, const std::string& environment) {
    const auto all = manager.ask("list", {{"all", false}});
    if (!all) return std::unexpected(all.error());
    for (const auto& one : *all)
        if (auto r = read_record(one); r && r->disk && r->active() && r->environment.name == environment) return std::move(*r);
    return std::nullopt;
}

// It, started where nobody has: of two that find none one has the disk, and the other finds that one then.
std::expected<Record, Problems> meet(const Home& home, Outside& manager, const std::string& environment) {
    constexpr auto kPatience = 120s;
    std::optional<RunId> own;
    bool told = false;
    for (const auto until = std::chrono::steady_clock::now() + kPatience; std::chrono::steady_clock::now() < until; std::this_thread::sleep_for(20ms)) {
        if (os::interrupt::requested()) return refused(environment, "was not waited for");
        auto one = there_is(manager, environment);
        if (!one) return std::unexpected(std::move(one.error()));
        if (*one && (*one)->state != State::preparing) return std::move(**one);
        if (*one) continue;
        if (own) {
            const auto shown = manager.ask("show", {{"run", *own}, {"last", true}});
            const auto r     = shown ? read_record(*shown) : std::unexpected(std::string{});
            if (r && r->active()) continue;
            own.reset();
            const auto why = r && r->ending ? r->ending->why : Problems{};
            // Another has the disk, and is not to be seen yet or ends just now.
            if (why.empty() || why.front().what != kDiskTaken)
                return std::unexpected(why.empty() ? Problems{{std::format("the machine `{}`", environment), "ended as it began", {}}} : why);
            continue;
        }
        if (constexpr std::string_view says = "the Linux of your systems starts"; !std::exchange(told, true)) {
            if (each_step_is_read()) noted(says);
            else if (os::terminal::interactive(os::terminal::stream::err)) aside("{}", says);
        }
        const auto first = std::format("{}/{}", kGivenInSystem, file_name_of(Part::init));
        Request asked {.path = first, .arguments = {first, std::string{kStay}}, .work = "/", .finds = {}, .person = persons_name(), .line = {}, .file = {}, .environment = {}};
        asked.line.in       = environment;
        asked.line.detached = true;
        auto with = to_json(asked);
        with["variables"] = os::env::variables();
        const auto started = manager.ask("start", with);
        if (!started) return std::unexpected(started.error());
        own = started->at("run").get<RunId>();
    }
    return refused(std::format("the machine `{}`", environment), "did not begin in time", "luban ps");
}

// The name a directory of this system's has there.
std::expected<std::string, Problems> given(Outside& manager, RunId machine, const std::string& directory) {
    auto said = manager.node()->call_with(std::format("run/{}/{}", machine, kInsideGive), Json{{"directory", directory}}.dump(-1, ' ', false, Json::error_handler_t::replace), {}, 90s);
    if (!said) return refused(std::format("run {}", machine), said.error().message);
    const auto answer = joined(*said, nullptr);
    if (!answer) return std::unexpected(answer.error());
    return answer->value("at", std::string{});
}

// The project this is asked in, or the directory where it is in none; nothing where no work is done: the person's home, the root.
struct Here {
    std::string top, rest;
};
std::optional<Here> here(const Home& home) {
    std::error_code none;
    const auto at = plain(std::filesystem::current_path(none).string());
    const auto project = project_of(at, home);
    if (!project || project->directories.empty()) return std::nullopt;
    const auto& top = project->directories.front();
    return Here{top, std::string{subos::below(at, top).value_or("")}};
}

// A program there, beside its first.
int start_there(const Home& home, const std::string& environment, std::vector<std::string> words, const Files& files, bool json) {
    const auto not_done = [&](const Problems& why) { return refuse("nothing was started", why, json) == kAsked ? kAsked : kFailed; };
    auto manager = Outside::manager(home);
    if (!manager) return not_done(manager.error());
    const auto machine = meet(home, *manager, environment);
    if (!machine) return not_done(machine.error());
    std::string work = "/";
    if (const auto is = here(home)) {
        const auto at = given(*manager, machine->id, is->top);
        if (!at) return not_done(at.error());
        work = is->rest.empty() ? *at : std::format("{}/{}", *at, is->rest);
    }
    for (const auto which : files) {
        if (which >= words.size()) continue;
        std::error_code none;
        auto       file = std::filesystem::absolute(words[which], none).lexically_normal();
        // A directory is written with a slash at its end.
        const std::string_view slash = file.has_filename() ? "" : "/";
        if (!slash.empty()) file = file.parent_path();
        const auto at = given(*manager, machine->id, plain(file.parent_path().string()));
        if (!at) return not_done(at.error());
        words[which] = std::format("{}/{}{}", *at, file.filename().string(), slash);
    }
    return start_beside(*manager, *machine, {{"path", words.front()}, {"arguments", words}, {"work", work}, {"variables", os::env::variables()}}, json);
}

}  // namespace

bool systems_are_elsewhere() {
    static const bool so = !on_a_linux() || os::env::get("LUBAN_SYSTEMS") == "machine";
    return so;
}

std::expected<void, Problems> can_have_them(const Home& home) {
    const auto of = kit(os::env::variables(), home.person_home);
    if (!of) return std::unexpected(of.error());
    return can_begin(*of);
}

std::optional<int> in_their_linux(const Home& home, std::vector<std::string> words, Needs needs, bool json, const Files& files) {
    const std::string environment {kEnvironment};
    std::error_code none;
    if (needs == Needs::it_runs) {
        auto manager = Outside::manager(home);
        const auto machine = manager ? there_is(*manager, environment) : std::unexpected(manager.error());
        if (!machine || !*machine) return std::nullopt;
    }
    if (needs != Needs::nothing && !std::filesystem::exists(home.disks() / (environment + ".qcow2"), none)) return std::nullopt;
    const auto file = definition_file(home, environment);
    if (!std::filesystem::exists(file, none)) {
        std::filesystem::create_directories(file.parent_path(), none);
        if (const auto written = write_file(file, kWritten); !written) return refuse("nothing was started", {{plain(file.string()), written.error(), {}}}, json), kFailed;
    }
    const auto disk = has_a_disk(home, environment);
    if (!disk) return refuse("nothing was started", disk.error(), json), kFailed;
    if (!*disk) return refuse("nothing was started", {{plain(file.string()), "has no disk, and your systems are in that Linux", "disk = true in [has], or another name for that environment"}}, json), kFailed;
    const std::vector<std::string> luban {"env", std::format("{}={}", kThere, environment), std::format("{}/luban", kGivenInSystem)};
    auto at = files;
    for (auto& one : at) one += luban.size();
    words.insert_range(words.begin(), luban);
    return start_there(home, environment, std::move(words), at, json);
}

std::optional<int> run_on_its_disk(const Home& home, const std::string& environment, std::vector<std::string> program, bool json) {
    const auto disk = has_a_disk(home, environment);
    if (!disk || !*disk) return std::nullopt;    // what does not read is said where the run is chosen
    return start_there(home, environment, std::move(program), {}, json);
}

std::optional<int> stop_on_its_disk(const Home& home, const std::string& environment, bool now, bool json) {
    auto manager = Outside::manager(home);
    if (!manager) return std::nullopt;
    const auto machine = there_is(*manager, environment);
    if (!machine || !*machine) return std::nullopt;
    Json with {{"run", (*machine)->id}};
    if (now) with["grace"] = 0;
    if (const auto done = manager->ask("stop", with, {}, nullptr, 3min); !done) return refuse("not everything has ended", done.error(), json);
    if (json) give({{"stopped", 1}});
    else did("the Linux `{}` has ended", environment);
    return 0;
}

}  // namespace luban
