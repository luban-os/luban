// luban.machine: a run whose environment is another kernel's, as its supervisor has it. The program that runs the
// machine (`mvm serve`) is started in the outer environment, which holds it to its image, the loader and the
// directories it shares; the processors' provider beside it, outside of that. The machine's first program is luban
// -init (init/): what it says on the control port goes to the run's door, and back. The run's program is
// started by asking it, with the supervisor's own streams carried over the bus, and whoever starts more beside it asks
// the supervisor, as of a run whose environment is this system's.
//
// A run whose environment has a disk is a Linux with files of its own: one file here (Home::disks) holds an ext4, which one
// machine at a time has. It is given luban's programs, what the disk is prepared with, and, while it runs, the directories
// whoever works in it names.
export module luban.machine;

import std;
export import luban.ipc.client;
export import luban.home;
export import luban.provision.places;
export import luban.run.record;
export import luban.subos.core;

export namespace luban {

class Machine {
public:
    // The machine, started, with nothing asked of its first program yet. What it needs and is not here is said with
    // what brings it. `variables`: those of the run's programs.
    static std::expected<std::unique_ptr<Machine>, Problems> start(const Home& home, Outside& manager, const Record& record,
                                                                   const Places& places, std::vector<std::string> variables,
                                                                   Problems& notes);
    ~Machine();
    subos::Unit unit() const;
    // The run's program is started, with the streams of this one, once the luban inside answers; `runs` is called when it has.
    void run(std::function<void()> runs = {});
    // Asks the program to end; false where there is none to ask.
    bool ask_stop();
    std::expected<void, std::string> pause();    // when it returns, no processor of the machine runs
    std::expected<void, std::string> resume();
    // Once the unit has ended: how the run's program did.
    Ending ending(const std::expected<subos::Exit, subos::Failure>& exit);

private:
    struct State;
    explicit Machine(std::shared_ptr<State> state);
    std::shared_ptr<State> state_;
};

}  // namespace luban

module :private;

import luban.mvm.files;
import luban.machine.door;
import luban.machine.hypervisor;
import luban.ipc.protocol;
import luban.machine.kit;
import luban.home.devices;
import luban.home.programs;
import luban.ipc.terminal;
import luban.ipc.wire;
import luban.provision.zone;
import luban.runner.format;
import luban.subos.core.path;
import luban.xbus.raw;
import mcpplibs.os.channel;
import mcpplibs.os.env;
import mcpplibs.os.file;
import mcpplibs.os.fs;
import mcpplibs.os.ipc;
import mcpplibs.os.process;
import mcpplibs.os.terminal;
import openkal.conn;
import openkal.fs;
import openkal.memory;
import openkal.stream;
import openkal.types;

namespace luban {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;
using namespace std::chrono_literals;

constexpr std::uint64_t    kMemory = 2ull << 30;    // of a machine whose environment states none
constexpr std::uint64_t    kMemoryWithADisk = 8ull << 30;    // the same of one that has a disk, or half of what there is
constexpr std::uint32_t    kProcessors = 4;         // the same, at most
constexpr std::uint64_t    kLittleRoom = 5ull << 30;         // for a disk that grows with what is written
constexpr std::string_view kGivenTag = "given", kBeginTag = "begin", kDiskName = "disk0";
constexpr std::string_view kCommandLine = "console=hvc0 reboot=k panic=-1 quiet";
constexpr std::string_view kShared = "/.shares";    // where the outer environment has what the machine shares
constexpr auto             kBoot = 60s;
// Where a machine gets the least of a Linux, by luban-init, and held in memory: this system has none to share.
constexpr std::string_view kLeastOf[] = {"/bin", "/etc", "/usr"};
constexpr std::uint64_t    kLeastRoom = 64ull << 20;    // of each, at most

// ── what is shared ───────────────────────────────────────────────────

struct Shared {
    std::string at;    // where the machine has it
    std::string tag;
    bool        write { false };
    Handle      directory;
};

kal_dir directory_of(const Handle& handle) { return kal_dir{static_cast<std::uintptr_t>(handle.value())}; }

Handle only_read(const Handle& directory) {
    if (!directory.valid()) return {};
    kal_dir_rights rights {.self_size = sizeof(kal_dir_rights), .flags = kal::fs::dir_read_only.bits};
    kal_dir out {};
    if (kal_fs_dir_attenuate(directory_of(directory), &rights, &out) != kal_ok) return {};
    return Handle(static_cast<std::intptr_t>(out.h), kal::kind::dir);
}

// The places of the environment, each a share, and the parts of them that are only read, each a share over its place;
// in the order they are mounted in. The door is not among them: the machine has a luban of its own. What is only read is
// held so by the environment of the program that runs the machine (`held_there`), or else by its handle: not by both, for a
// program has room for so many that are.
std::expected<std::vector<Shared>, Problems> shares_of(const Record& record, const Places& places, bool held_there) {
    const auto to_read = [&](Handle directory) { return held_there ? std::move(directory) : only_read(directory); };
    std::vector<Shared> out;
    if (record.disk) return out;    // its files are its own
    for (const auto& p : record.environment.places) {
        if (p.from.starts_with("luban:")) continue;
        const auto held = std::ranges::find(places.held, p.at, &Places::Held::at);
        if (held == places.held.end() || !held->directory.valid()) return refused(p.at, "was given no directory");
        const bool written = places.written(p);
        auto whole = written ? beneath(held->directory, ".") : to_read(beneath(held->directory, "."));
        if (!whole.valid()) return refused(p.at, "cannot be shared with the machine: its directory cannot be opened");
        const auto at = in_a_machine(p.at);
        out.push_back({at, {}, written, std::move(whole)});
        if (!written) continue;
        for (const auto& path : p.read_only) {
            auto part = to_read(beneath(held->directory, path));
            if (!part.valid()) return refused(p.at + "/" + path, "has no directory of its own there to hold");
            out.push_back({at + "/" + path, {}, false, std::move(part)});
        }
    }
    std::ranges::stable_sort(out, {}, &Shared::at);
    for (std::size_t i = 0; i < out.size(); ++i) out[i].tag = std::format("p{}", i);
    return out;
}

// ── what the machine starts with ─────────────────────────────────────

// Who the programs are in the machine: its person, as whose its file service shows every file. The number is the machine's own, and
// the same on every system.
constexpr std::string_view kPerson = "1000:1000";

constexpr std::string_view kEverywhere[] = {"TERM", "COLORTERM", "LANG", "LC_ALL", "LC_CTYPE"};

// The person's zone, by a rule: neither the name of one nor the file of this system's is known there.
void say_zone(std::vector<std::string>& variables, std::string_view as) {
    const auto it   = std::ranges::find_if(variables, [](const std::string& v) { return v.starts_with("TZ="); });
    const auto rule = zone_rule(it == variables.end() ? std::string_view{} : std::string_view{*it}.substr(3));
    std::erase_if(variables, [](const std::string& v) { return v.starts_with("TZ="); });
    if (!rule.empty()) variables.push_back(std::format("{}={}", as, rule));
}

// Whether a variable speaks of this system: of its places, by a path it begins with, or of what it is and who is at it.
bool of_this_system(std::string_view name, std::string_view value) {
    constexpr std::string_view kNames[] = {"USER", "LOGNAME", "USERNAME", "USERDOMAIN", "COMPUTERNAME", "HOSTNAME", "SHLVL", "OS", "PATHEXT", "NUMBER_OF_PROCESSORS", "PROMPT", "PS1"};
    constexpr std::string_view kBeginnings[] = {"DYLD_", "XPC_", "__CF", "PROCESSOR_", "LC_"};
    const bool a_drive = value.size() > 2 && value[1] == ':' && (value[2] == '/' || value[2] == '\\');
    return a_drive || value.starts_with('/') || value.starts_with('\\') || std::ranges::contains(kNames, name) || std::ranges::any_of(kBeginnings, [&](auto b) { return name.starts_with(b); });
}

// What a program there is told where this system is no Linux: all it is told here, but for what speaks of this system.
std::vector<std::string> meant_there(const Record& record, const Home& home, std::vector<std::string> variables) {
    std::erase_if(variables, [&](const std::string& v) {
        const auto name = v.substr(0, v.find('=', 1));
        return name != "TZ" && !std::ranges::contains(kEverywhere, name) && !std::ranges::contains(record.keys, name) && of_this_system(name, std::string_view{v}.substr(std::min(v.size(), name.size() + 1)));
    });
    say_zone(variables, "TZ");
    variables.push_back(std::format("PATH={}{}:/usr/local/bin:/usr/bin:/bin", record.tools.empty() ? std::string{} : in_a_machine(record.tools) + ":", kWithinGiven));
    if (!home.person_home.empty()) variables.push_back("HOME=" + in_a_machine(home.person_home));
    return variables;
}

// What a program on a machine's own disk is told: what the terminal and the language of whoever asks are.
std::vector<std::string> meant_everywhere(std::vector<std::string> variables) {
    say_zone(variables, kZone);
    std::erase_if(variables, [](const std::string& v) { const auto name = v.substr(0, v.find('=', 1)); return name != kZone && !std::ranges::contains(kEverywhere, name); });
    return variables;
}

// The file `first` (openkal-linux, src/first.cpp): what is mounted, who the program is, and its words. A path or a
// word with a line's end cannot be said.
std::expected<std::string, Problems> first_of(const Record& record, const Home& home, const std::vector<Shared>& shared,
                                              const std::string& owner, const std::string& cache, bool least) {
    std::string out;
    const auto colon = owner.find(':');
    out += std::format("as {} {}\n", owner.substr(0, colon), owner.substr(colon + 1));
    const auto say = [&](std::string_view key, const std::string& value) -> std::expected<void, Problems> {
        if (value.contains('\n')) return refused(value, "has a line's end in its name, and a machine cannot be told of it");
        out += std::format("{} {}\n", key, value);
        return {};
    };
    // Its root before all that lies in it.
    if (record.disk) out += std::format("disk {} /\nplace {} rw {}\nplace {} ro {}\n", kDiskName, kGivenTag, kGivenWhileItRuns, kBeginTag, kGivenToBegin);
    if (least) {
        for (const auto at : kLeastOf) out += std::format("memory {} {}\n", kLeastRoom, at);
        for (const auto& one : kElsewhere) out += std::format("begins {} {}\n", one.bytes, says_elsewhere(one.system));
    }
    for (const auto& s : shared)
        if (const auto said = say(std::format("place {} {}", s.tag, s.write ? "rw" : "ro"), s.at); !said) return std::unexpected(said.error());
    std::vector<std::pair<std::string_view, std::string>> rest;
    rest.emplace_back("in", record.work.empty() ? std::string{"/"} : in_a_machine(record.work));
    rest.emplace_back("with PATH=/usr/bin:/bin", "");
    const bool system = record.disk || !system_in(record.environment).empty();
    if (!home.person_home.empty() && !system) rest.emplace_back("with", "HOME=" + in_a_machine(home.person_home));
    if (!cache.empty()) rest.emplace_back("with", std::format("{}={}", kLoadersCache, cache));
    for (auto& [key, value] : rest) {
        if (value.empty()) out += std::format("{}\n", key);
        else if (const auto said = say(key, value); !said) return std::unexpected(said.error());
    }
    for (const auto& word : {std::format("{}/{}", system ? kGivenInSystem : kWithinGiven, file_name_of(Part::init)), std::string{kInMachine}, brought_word(record)}) out += std::format("run {}\n", word);
    return out;
}

// A file beside another name of it where that can be, else a copy that can be run where `run`.
bool put(const std::string& from, const fs::path& to, bool run) {
    std::error_code why;
    fs::remove(to, why);
    fs::create_hard_link(from, to, why);
    if (!why) return true;
    if (!os::fs::copy_file(from, to)) return false;
    if (!run) return true;
    const auto text = to.string();
    const auto name = kal::fs::locate(text.data(), text.size());
    if (name.base.h == 0) return false;
    // Where files are not said to be programs (Windows), the machine finds each of them to be one.
    const int e = kal_fs_set_executable_at(name.base, text.data() + name.rest, text.size() - name.rest, 1);
    return e == kal_ok || e == kal_err_not_supported;
}

// What a Linux that is none of this system's has of luban: its programs, their loader, and the name `luban` for a program there, which is the loader
// under another name and a record of what it starts (openkal-image, docs/names.md).
std::expected<void, Problems> give_luban(const Kit& of, const fs::path& to) {
    const auto give = [&](const std::string& from, std::string_view name, bool run) -> std::expected<void, Problems> {
        if (!put(from, to / name, run)) return refused(from, "cannot be given to the machine");
        return {};
    };
    for (const auto part : {Part::luban, Part::service, Part::agent})
        if (auto given = give(file_of(part), fs::path{file_of(part)}.filename().string(), false); !given) return given;
    for (const std::string_view name : {"okrun", "luban"})
        if (auto given = give(of.loader, name, true); !given) return given;
    const auto record = std::format("image {}\n", fs::path{file_of(Part::luban)}.filename().string());
    if (const auto written = write_passing(to / "luban.okrun", record); !written) return refused((to / "luban.okrun").string(), written.error());
    return {};
}

constexpr std::chrono::seconds kLetsGo {3};    // for a disk to be let go of

// The file of an environment's disk, made from the one that has nothing in it where there is none yet; and that no other machine
// has it.
struct Disk {
    os::fs::lock only;
    os::file     file;
};
std::expected<Disk, Problems> disk_of(const Home& home, const Record& record, const Kit& of, Problems& notes) {
    const auto name = record.environment.name;
    const auto file = home.disks() / (name + ".qcow2");
    const auto what = std::format("the disk of `{}`", name);
    std::error_code why;
    fs::create_directories(home.disks(), why);
    Disk out;
    // The machine that had it has ended a moment before its program lets go of it.
    const auto until = std::chrono::steady_clock::now() + kLetsGo;
    auto       lock  = os::fs::lock::acquire(home.disks() / (name + ".lock"), os::fs::lock::kind::exclusive, false);
    for (; !lock && std::chrono::steady_clock::now() < until; lock = os::fs::lock::acquire(home.disks() / (name + ".lock"), os::fs::lock::kind::exclusive, false)) std::this_thread::sleep_for(std::chrono::milliseconds{20});
    if (!lock) return refused(what, std::string{kDiskTaken}, "luban ps");
    out.only = std::move(*lock);
    if (!fs::exists(file, why)) {
        if (auto can = can_begin(of); !can) return std::unexpected(std::move(can.error()));
        const auto empty = read_file(fs::path{of.begins} / kBeginsDisk);
        if (!empty || !*empty) return refused(what, std::format("cannot be made: {}", empty ? "there is none to begin with" : empty.error()));
        if (const auto made = write_file(file, **empty); !made) return refused(what, std::format("cannot be made: {}", made.error()));
    }
    if (const auto space = fs::space(home.disks(), why); !why && space.available < kLittleRoom)
        notes.push_back({what, std::format("grows with what is written in it, and {} MB are free where it is: {}", space.available >> 20, plain(home.disks().string())), {}});
    auto opened = os::file::open(file, {.read = true, .write = true});
    if (!opened) return refused(plain(file.string()), opened.error().message());
    out.file = std::move(*opened);
    return out;
}

// Half of the memory there is, and no more than a Linux makes use of.
std::uint64_t memory_with_a_disk() {
    kal_memory_status is {.self_size = sizeof(kal_memory_status)};
    if (kal_memory_info(&is) != kal_ok || !(is.present & kal::mstatus::total)) return kMemory;
    return std::clamp<std::uint64_t>(is.total_bytes / 2, kMemory, kMemoryWithADisk);
}

std::expected<void, Problems> write_initial(const std::string& loader, const fs::path& archive) {
    std::ifstream in {loader, std::ios::binary};
    const std::string bytes {std::istreambuf_iterator<char>{in}, {}};
    if (bytes.empty()) return refused(loader, "cannot be read");
    const luban::mvm::InitialFile init[] {{"init", std::as_bytes(std::span{bytes}), true}};
    const auto made = luban::mvm::initial_archive(init);
    if (!made) return refused(archive.string(), made.error());
    if (const auto written = write_passing(archive, {reinterpret_cast<const char*>(made->data()), made->size()}); !written)
        return refused(archive.string(), written.error());
    return {};
}

// One program the supervisor has had started in the machine.
struct Program {
    std::uint64_t              number { 0 };
    Handles                    held;          // of whoever asked, let go when all it wrote is there
    std::array<kal_stream, 3>  streams {};
    bool                       terminal { false };
    std::atomic<bool>          over { false };
    // Under the machine's lock.
    bool                       taken { false };    // the machine has started it, or not: its streams are open there
    int                        drained { 0 };
    std::optional<int>         status;
    bool                       done { false };    // there is nothing more to wait for
    bool                       told { false };    // and whoever waits has it
};

}  // namespace

struct Machine::State : std::enable_shared_from_this<Machine::State> {
    RunId                                 id { 0 };
    std::string                           path, work;
    std::vector<std::string>              arguments, variables;
    fs::path                              directory;    // the run's, of the machine
    std::shared_ptr<xbus::Node>           node;         // the supervisor's, at the manager
    std::chrono::steady_clock::time_point began { std::chrono::steady_clock::now() };
    os::file                              log;
    std::optional<subos::Running>         running;
    std::optional<subos::Unit>            unit;
    std::optional<os::process::process>   provider;
    std::unique_ptr<Door>                 door;
    std::unique_ptr<Hypervisor>           hypervisor;
    std::mutex                            telling;    // one piece at a time goes to the guest
    std::optional<Disk>                   disk;
    fs::path                              names;      // of what a machine with a disk is given: a file that is kept with the disk
    std::mutex                            giving;
    std::set<std::string>                 has;        // the names it has been given by now

    std::mutex                                        lock;
    std::condition_variable                           changed;
    bool                                              ready { false }, over { false }, asked { false }, started { false };
    std::map<std::uint64_t, std::shared_ptr<Program>> programs;
    std::uint64_t                                     last { 1 };    // the run's program is the first
    std::optional<Ending>                             ending;
    std::thread                                       driving;
    std::vector<std::string>                          offered;
    bool                                              linked { false };    // it is on a network with others
    std::atomic<int>                                  telling_others { 0 };

    std::string at(std::string_view name) const { return std::format("run/{}/{}", id, name); }
    kal_stream  logged() const { return kal_stream_of(kal_handle{kal::kind::file, log.handle()}); }
    void note(std::string_view line) const { static_cast<void>(write_all(logged(), std::format("luban: {}\n", line))); }

    // What the luban in the machine is asked. A machine that is gone is not waited for: the bus reaches it through this
    // program and does not know yet.
    std::expected<Json, std::string> ask(std::string_view name, const Json& with, std::chrono::milliseconds most = 30s) {
        using Said = std::expected<std::vector<std::string>, xbus::CallError>;
        const auto came = std::make_shared<std::optional<Said>>();
        std::thread([self = shared_from_this(), came, path = at(name), body = with.dump(-1, ' ', false, Json::error_handler_t::replace), most] {
            auto answer = self->node->call(path, body, most);
            const std::scoped_lock held{self->lock};
            came->emplace(std::move(answer));
            self->changed.notify_all();
        }).detach();
        std::optional<Said> said;
        {
            std::unique_lock held{lock};
            changed.wait(held, [&] { return over || came->has_value(); });
            said = std::move(*came);
        }
        if (!said) return std::unexpected("the machine has ended");
        return answer_in(*said);
    }
    static std::expected<Json, std::string> answer_in(const std::expected<std::vector<std::string>, xbus::CallError>& said) {
        if (!said) return std::unexpected(said.error().message);
        const auto answer = answer_of(*said | std::views::join | std::ranges::to<std::string>());
        if (!answer) return std::unexpected(std::format("{} {}", answer.error().front().where, answer.error().front().what));
        return *answer;
    }

    std::shared_ptr<Program> program(std::uint64_t number) {
        const std::scoped_lock held{lock};
        const auto it = programs.find(number);
        return it == programs.end() ? nullptr : it->second;
    }

    // ── the streams ──

    // One the luban in the machine has opened for a program.
    void carried(xbus::Stream stream) {
        const auto with = read_json(stream.body());
        const auto one  = with.is_object() ? program(with.value("number", std::uint64_t{0})) : nullptr;
        if (!one) return stream.close();
        const auto which = with.value("which", std::string{});
        const auto drained = [this, one] {
            const std::scoped_lock held{lock};
            ++one->drained;
            changed.notify_all();
        };
        if (which == "in") {
            // Not before the machine has it: a stream that ended while it was being opened would be refused there.
            {
                std::unique_lock held{lock};
                changed.wait(held, [&] { return one->taken || over; });
            }
            type(one->streams[0], stream, one->over, !one->terminal);
        } else if (which == "terminal") {
            std::thread([self = shared_from_this(), one, stream] { type(one->streams[0], stream, one->over, false); }).detach();
            drain(stream, one->streams[1]);
            drained();
        } else {
            drain(stream, one->streams[which == "err" ? 2 : 1]);
            drained();
        }
    }

    // What the machine asks for while it runs, asked of the manager as any program of the run may.
    std::expected<kal_handle, std::string> given(const Asked& asked) const { return asked.host.empty() ? provided("gpu") : connection(asked); }

    // A connection to a host.
    std::expected<kal_handle, std::string> connection(const Asked& to) const {
        auto       said = node->call_with(at("outside/connect"), Json{{"host", to.host}, {"port", to.port}, {"tunnel", true}}.dump(-1, ' ', false, Json::error_handler_t::replace), {}, 60s);
        Handles    brought;
        const auto answer = said ? joined(*said, &brought) : Answer{refused("the luban outside", said.error().message)};
        if (answer && !brought.empty()) {
            const auto kind = brought.front().kind();
            return kal_handle{kind, static_cast<std::uintptr_t>(brought.front().release())};
        }
        const auto why = answer ? std::string{"the connection did not come"} : std::format("{} {}", answer.error().front().where, answer.error().front().what);
        note(std::format("not connected to {}:{}: {}", to.host, to.port, why));
        return std::unexpected(why);
    }

    // Told to those it is on a network with, by the manager, as many at a time as a network has room for: more are lost, as there.
    void sends(Datagram one) {
        constexpr int kAtOnce = 16;
        if (++telling_others > kAtOnce) return void(--telling_others);
        std::thread([self = shared_from_this(), one = std::move(one)] {
            static_cast<void>(self->node->call(self->at("outside/datagram"), Json{{"from", one.from_port}, {"to", one.to}, {"port", one.port}, {"bytes", in_letters(one.bytes)}}.dump(), 5s));
            --self->telling_others;
        }).detach();
    }

    // A connection to a provider of a device, which luban outside starts for the machine, or for one program of it, alone.
    std::expected<kal_handle, std::string> provided(std::string_view device) const {
        // The second end is the machine's program's, which is confined: not every system gives such a one the first (openkal-windows, docs/design.md).
        kal_conn mine {}, theirs {};
        if (kal_conn_pair(kal::conn::messages_with_handles.bits, &theirs, &mine) != kal_ok) return std::unexpected("no connection can be made");
        Handles with;
        with.emplace_back(static_cast<std::intptr_t>(theirs.h), kal::kind::conn);
        auto       said   = node->call_with(at("outside/device"), Json{{"device", device}}.dump(), std::move(with), 30s);
        const auto answer = said ? joined(*said, nullptr) : Answer{refused("the luban outside", said.error().message)};
        if (answer) return kal_handle{kal::kind::conn, mine.h};
        kal_close(kal_handle{kal::kind::conn, mine.h});
        return std::unexpected(std::format("{} {}", answer.error().front().where, answer.error().front().what));
    }

    // A directory of this system's for a machine that has a disk. Its name there is the directory's own, and the same whenever it is
    // given: what is kept of it there is kept by that name.
    Answer give(const std::string& directory) {
        if (!disk) return refused("the machine", "has the directories it began with, and no other");
        const std::scoped_lock held{giving};
        const auto text = read_file(names);
        auto       all  = text && *text ? read_json(**text) : Json::object();
        if (!all.is_object()) all = Json::object();
        auto name = all.value(directory, std::string{});
        if (name.empty()) {
            const auto called = fs::path{directory}.filename().string();
            const auto plainly = called.empty() || called.starts_with('.') || called.contains(':') ? std::string{"files"} : called;
            name = plainly;
            for (int n = 2; std::ranges::any_of(all, [&](const Json& used) { return used == name; }); ++n) name = std::format("{}-{}", plainly, n);
            all[directory] = name;
            if (const auto written = write_file(names, all.dump(1)); !written) return refused(names.string(), written.error());
        }
        if (!has.contains(name)) {
            const auto handle = open_directory(directory);
            if (!handle.valid()) return refused(directory, "is no directory that can be given to the machine");
            if (const auto given = hypervisor->give(std::string{kGivenTag}, name, kal_handle{kal::kind::dir, static_cast<std::uintptr_t>(handle.value())}); !given)
                return refused(directory, std::format("was not given to the machine: {}", given.error()));
            has.insert(name);
        }
        return Json{{"at", std::format("{}/{}", kGivenWhileItRuns, name)}};
    }

    // ── the programs ──

    // Has it started in the machine. A program that did not start is `{"not_started", "found"}`.
    std::expected<Json, std::string> start_in(const std::shared_ptr<Program>& one, Json with) {
        with["number"] = one->number;
        for (const auto* name : {"path", "work"})
            if (const auto said = with.find(name); said != with.end() && said->is_string()) *said = in_a_machine(said->get<std::string>());
        {
            const std::scoped_lock held{lock};
            programs.insert_or_assign(one->number, one);
        }
        const auto said = ask(kWithinStart, with);
        const std::scoped_lock held{lock};
        one->taken = true;
        changed.notify_all();
        return said;
    }

    // Until it has ended and all it wrote is here, or the machine has ended.
    void follow(const std::shared_ptr<Program>& one) {
        std::optional<int> status;
        for (;;) {
            const auto told = ask(kWithinWait, {{"number", one->number}});
            if (told && told->contains("status")) {
                status = (*told)["status"].get<int>();
                break;
            }
            std::unique_lock held{lock};
            if (over) break;
            if (!told) changed.wait_for(held, 50ms);
        }
        {
            std::unique_lock held{lock};
            // What it wrote is on its way: whoever reads it may take their time, unless the run is to end.
            std::optional<std::chrono::steady_clock::time_point> until;
            while (status && one->drained < (one->terminal ? 1 : 2)) {
                if ((asked || over) && !until) until = std::chrono::steady_clock::now() + 5s;
                if (until && std::chrono::steady_clock::now() > *until) break;
                changed.wait_for(held, 50ms);
            }
        }
        one->over = true;
        const std::scoped_lock held{lock};
        one->held.clear();
        one->status = status;
        one->done = true;
        changed.notify_all();
    }

    static std::optional<std::pair<std::uint16_t, std::uint16_t>> size_here() {
        const auto size = os::terminal::size();
        if (!size) return std::nullopt;
        return std::pair{static_cast<std::uint16_t>(size->columns), static_cast<std::uint16_t>(size->rows)};
    }

    // The run's program: started once the luban inside answers, and the machine ends with it.
    void drive(const std::function<void()>& runs) {
        {
            std::unique_lock held{lock};
            changed.wait_for(held, kBoot, [&] { return ready || over || asked; });
            if (!ready) {
                if (!asked && !over) ending = Ending{How::not_known, 0, {{"the machine", "its first program did not answer", saying()}}};
                held.unlock();
                return finish();
            }
        }
        note(std::format("first program after {} ms", std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count()));
        auto one = std::make_shared<Program>();
        one->number   = 1;
        one->streams  = {kal_stdin(), kal_stdout(), kal_stderr()};
        one->terminal = os::terminal::interactive(os::terminal::stream::in) && os::terminal::interactive(os::terminal::stream::out);
        Json with {{"path", path}, {"arguments", arguments}, {"work", work}, {"variables", variables}};
        std::optional<Passing> passing;
        auto size = one->terminal ? size_here() : std::nullopt;
        if (one->terminal) {
            with["terminal"] = {{"columns", size ? size->first : 80}, {"rows", size ? size->second : 24}};
            if (auto begun = Passing::begin()) passing.emplace(std::move(*begun));
        }
        const auto said = start_in(one, std::move(with));
        if (!said || said->contains("not_started")) {
            passing.reset();
            const std::scoped_lock held{lock};
            if (!said) ending = Ending{How::not_known, 0, {{"the program", said.error(), saying()}}};
            else {
                const bool found = said->value("found", true);
                ending = Ending{How::refused, found ? kNotStarted : kNotFound, {{path, said->value("not_started", std::string{}), {}}}};
            }
        } else {
            bool stop = false;
            {
                const std::scoped_lock held{lock};
                started = true;
                stop = asked;
                changed.notify_all();
            }
            if (runs) runs();
            if (stop) static_cast<void>(ask(kWithinStop, {{"number", 1}}));
            std::thread resizing;
            if (one->terminal)
                resizing = std::thread([this, one, size]() mutable {
                    while (!one->over) {
                        std::this_thread::sleep_for(100ms);
                        if (const auto now = size_here(); now && now != size) {
                            size = now;
                            static_cast<void>(ask(kWithinResize, {{"number", 1}, {"columns", now->first}, {"rows", now->second}}, 2s));
                        }
                    }
                });
            follow(one);
            if (resizing.joinable()) resizing.join();
            passing.reset();
            std::unique_lock held{lock};
            if (one->status) ending = Ending{How::returned, *one->status, {}};
            changed.wait_for(held, kInsideEnds, [&] { return over || beside(&Program::done); });
        }
        finish();
        std::unique_lock held{lock};
        changed.wait_for(held, kInsideTold, [&] { return beside(&Program::told); });
    }

    // Whether this is so of every program but the first.
    bool beside(bool Program::* is) const {
        return std::ranges::all_of(programs | std::views::values, [&](const auto& one) { return one->number == 1 || (*one).*is; });
    }

    std::string saying() const { return std::format("{} says more", (directory / "log").string()); }
    // What its program wrote last, for whoever is told that there is no machine; empty where it wrote nothing.
    std::string wrote_last() const {
        constexpr std::size_t kMost = 400;
        const auto log = read_file(directory / "log");
        if (!log || !*log) return {};
        std::string_view text {**log};
        text = text.substr(0, text.find_last_not_of(" \r\n") + 1);
        return std::string{text.substr(text.size() - std::min(text.size(), kMost))};
    }

    // The machine is turned off, by its first program or else from here.
    void finish() {
        bool gone = false;
        {
            const std::scoped_lock held{lock};
            gone = over;
        }
        if (!gone) {
            const bool told = node->call(at(kWithinEnd), "{}", 2s).has_value();
            // What was written there is on its way to the disk.
            std::unique_lock held{lock};
            if (!told || !changed.wait_for(held, disk ? kOntoADisk : 10s, [&] { return over; })) {
                held.unlock();
                static_cast<void>(unit->stop());
            }
        }
    }

    // ── what is offered ──

    void offer_call(std::string_view name, std::function<Answer(const Json&, Handles)> answer, std::function<void(const Json&)> then = {}) {
        offered.push_back(at(name));
        static_cast<void>(node->offer(offered.back(), {}, [self = shared_from_this(), answer = std::move(answer), then = std::move(then)](xbus::Call call) {
            std::thread([self, answer, then, call = std::move(call)] {
                auto streams = call.take_handles();
                answer_call(call, answered(call.body(), [&](const Json& with) { return answer(with, std::move(streams)); }));
                if (const auto with = read_json(call.body()); then && with.is_object()) then(with);
            }).detach();
        }));
    }

    void offer_stream(std::string_view name, void (State::*serve)(xbus::Stream)) {
        offered.push_back(at(name));
        static_cast<void>(node->offer_stream(offered.back(), {}, [self = shared_from_this(), serve](xbus::Stream stream) {
            std::thread([self, serve, stream = std::move(stream)]() mutable { ((*self).*serve)(std::move(stream)); }).detach();
        }));
    }

    // What the machine asks of the supervisor, and what `luban run --in` and whoever else asks of it.
    void offer() {
        offer_call(kMachineReady, [this](const Json&, Handles) -> Answer {
            const std::scoped_lock held{lock};
            ready = true;
            changed.notify_all();
            return nothing();
        });
        offer_stream(kMachineStream, &State::carried);
        offer_call(kInsideStart, [this](const Json& with, Handles streams) -> Answer {
            if (streams.size() != 3) return refused("the program", "was given no streams");
            auto one = std::make_shared<Program>();
            {
                std::unique_lock held{lock};
                changed.wait_for(held, 20s, [&] { return started || over; });    // the machine may be starting
                if (!started || over) return refused("the run", "has no program that others are started beside");
                one->number = ++last;
            }
            for (std::size_t i = 0; i < 3; ++i) one->streams[i] = kal_stream{static_cast<std::uintptr_t>(streams[i].value())};
            one->held     = std::move(streams);
            one->terminal = with.contains("terminal");
            const auto path = with.value("path", std::string{});
            auto       what = with;
            if (disk) what["variables"] = meant_everywhere(with.value("variables", std::vector<std::string>{}));
            else what.erase("variables");    // what the first was told holds for all of them
            const auto said = start_in(one, std::move(what));
            if (!said || said->contains("not_started")) {
                const std::scoped_lock held{lock};
                programs.erase(one->number);
                return refused(path, said ? said->value("not_started", std::string{}) : said.error());
            }
            std::thread([self = shared_from_this(), one] { self->follow(one); }).detach();
            return Json{{"number", one->number}};
        });
        offer_call(kInsideWait, [this](const Json& with, Handles) -> Answer {
            const auto one = program(with.value("number", std::uint64_t{0}));
            if (!one) return refused("the program", "is not one that was started here");
            std::unique_lock held{lock};
            changed.wait_for(held, 20s, [&] { return one->done; });
            if (!one->done) return Json::object();
            if (!one->status) return Json{{"went", true}};
            return Json{{"status", *one->status}};
        }, [this](const Json& with) {
            const std::scoped_lock held{lock};
            const auto it = programs.find(with.value("number", std::uint64_t{0}));
            if (it == programs.end() || !it->second->done) return;
            it->second->told = true;
            changed.notify_all();
        });
        offer_call(kInsideGive, [this](const Json& with, Handles) -> Answer {
            {
                std::unique_lock held{lock};
                changed.wait_for(held, 60s, [&] { return started || over; });
                if (!started || over) return refused("the machine", "has not started");
            }
            return give(with.value("directory", std::string{}));
        });
        offer_call(kInsideAsk, [this](const Json& with, Handles) -> Answer {
            const auto said = ask(kWithinStop, {{"number", with.value("number", std::uint64_t{1})}});
            if (!said) return refused("the program", said.error());
            return nothing();
        });
        if (linked) {
            offer_call(kMachineOpen, [this](const Json& with, Handles brought) -> Answer {
                if (brought.size() != 1) return refused("the machine", "was given no connection");
                const auto took = hypervisor->open(with.value("from", std::string{}), with.value("port", std::uint16_t{0}), kal_handle{brought.front().kind(), static_cast<std::uintptr_t>(brought.front().value())});
                if (!took) return refused("the machine", std::format("takes no connection at port {}: {}", with.value("port", 0u), took.error()));
                return nothing();
            });
            offer_call(kMachineDatagram, [this](const Json& with, Handles) -> Answer {
                hypervisor->datagram(with.value("from", std::string{}), with.value("from_port", std::uint16_t{0}), with.value("port", std::uint16_t{0}), from_letters(with.value("bytes", std::string{})));
                return nothing();
            });
        }
        offer_call(kInsideResize, [this](const Json& with, Handles) -> Answer {
            const auto said = ask(kWithinResize, with, 2s);
            if (!said) return refused("the program", said.error());
            return nothing();
        });
    }
};

Machine::Machine(std::shared_ptr<State> state) : state_(std::move(state)) {}

std::expected<std::unique_ptr<Machine>, Problems> Machine::start(const Home& home, Outside& manager, const Record& record, const Places& places,
                                                                std::vector<std::string> variables, Problems& notes) {
    auto state = std::make_shared<State>();
    state->id        = record.id;
    state->linked    = record.linked.has_value();
    std::tie(state->path, state->arguments) = [&] {
        auto [path, arguments] = started_through(record.through, record.path, record.arguments);
        return std::tuple{std::move(path), std::move(arguments)};
    }();
    state->work      = record.work;
    state->node      = manager.node();
    state->directory = home.run(record.id) / "machine";

    // A run that was asked for in another names no program of this system's for its supervisor to start.
    auto found = kit(record.parent ? std::vector<std::string>{} : variables, home.person_home);
    if (!found) return std::unexpected(std::move(found.error()));
    const auto& of = *found;
    if (record.disk) {
        if (auto can = can_begin(of); !can) return std::unexpected(std::move(can.error()));
        auto disk = disk_of(home, record, of, notes);
        if (!disk) return std::unexpected(std::move(disk.error()));
        state->disk.emplace(std::move(*disk));
        state->names = home.disks() / (record.environment.name + ".given.json");
    }
    if (of.terminal.empty()) notes.push_back({"terminal", "openhal-terminal, as one file that needs no other, is not here, so programs in the machine have no terminal of their own", {}});

    auto layers = planned(record.environment);
    if (!layers) return std::unexpected(std::move(layers.error()));
    if (!layers->machine) return refused("kernel", "is this system's own");
    notes.append_range(notes_of(*layers));

    auto shared = shares_of(record, places, layers->machine->outer.finds == subos::Finds::given);
    if (!shared) return std::unexpected(std::move(shared.error()));
    const std::string owner {kPerson};
    // What the loader keeps, here and as the run's programs are told of it: the loader there keeps it at the same place.
    std::string cache, cache_there;
    const auto  told = std::ranges::find_if(variables, [](const std::string& v) { return v.starts_with(std::string{kLoadersCache} + "="); });
    if (of.of_a_linux && told != variables.end()) {
        cache_there = told->substr(kLoadersCache.size() + 1);
        if (std::ranges::contains(*shared, cache_there, &Shared::at)) cache = loaders_cache(home.person_home);
        else cache_there.clear();
    }

    // What the machine starts with: the loader as its first program, and in a share of its own what that one starts.
    const auto first = state->directory / "first";
    std::error_code why;
    fs::create_directories(first, why);
    if (why) return refused(first.string(), "cannot be made");
    // Where this system is no Linux, neither its programs nor its directories are of any use there.
    const bool other = !of.of_a_linux && !record.disk && system_in(record.environment).empty();
    // One whose tools are its root has nothing else, there as here.
    const bool least = other && std::ranges::none_of(*shared, [](const Shared& s) { return std::ranges::contains(kLeastOf, s.at); });
    const auto text = first_of(record, home, *shared, record.root ? "0:0" : owner, cache_there, least);
    if (!text) return std::unexpected(text.error());
    if (const auto written = write_passing(first / "first", *text); !written) return refused(first.string(), written.error());
    if (!put(of.image, first / file_name_of(Part::init), false)) return refused(of.image, "cannot be given to the machine");
    if (!of.terminal.empty() && !put(of.terminal, first / kWithinTerminal, true)) return refused(of.terminal, "cannot be given to the machine");
    if (record.disk || other)
        if (auto given = give_luban(of, first); !given) return std::unexpected(std::move(given.error()));
    if (least)
        for (const auto name : {kBeginsBusybox, kBeginsCertificates})
            if (const auto from = fs::path{of.begins} / name; !put(from.string(), first / name, false)) return refused(plain(from.string()), "cannot be given to the machine");
    if (const auto written = write_initial(of.loader, state->directory / "initrd"); !written) return std::unexpected(written.error());

    auto log = os::file::open(state->directory / "log", {.read = false, .write = true, .create = true, .truncate = true, .append = true});
    if (!log) return refused((state->directory / "log").string(), log.error().message());
    state->log = std::move(*log);
    const auto kernel = os::file::open(of.kernel);
    if (!kernel) return refused(of.kernel, kernel.error().message());
    const auto initrd = os::file::open(state->directory / "initrd");
    if (!initrd) return refused((state->directory / "initrd").string(), initrd.error().message());

    // The program that runs the machine, held to what it needs: what it shares is at names of its own there, so that no
    // place lies within another, or within where the program itself is.
    auto outer = layers->machine->outer;
    outer.places.clear();
    outer.devices.clear();
    outer.tools.clear();
    outer.hosts.clear();
    std::vector<subos::Given> given;
    std::vector<Handle> lent;
    const auto program_directory = fs::path{of.mvm}.parent_path().string();
    if (outer.finds == subos::Finds::given) {
        const auto add = [&](const std::string& at, const std::string& from, bool write, Handle directory) {
            if (!directory.valid() || std::ranges::contains(outer.places, at, &subos::Place::at)) return;
            outer.places.push_back({.at = at, .from = "host:" + from, .write = write});
            given.push_back({at, directory_of(directory)});
            lent.push_back(std::move(directory));
        };
        for (std::size_t i = 0; i < shared->size(); ++i) {
            const auto& s = (*shared)[i];
            add(std::format("{}/{}", kShared, i), s.at, s.write, beneath(s.directory, "."));
        }
        add(std::format("{}/first", kShared), first.string(), false, only_read(open_directory(first.string())));
        if (record.disk) add(std::format("{}/{}", kShared, kBeginTag), of.begins, false, only_read(open_directory(of.begins)));
        std::vector<std::string> own {program_directory, fs::path{of.loader}.parent_path().string()};
        if (!cache.empty()) own.push_back(cache);
        // One that is no image needs what programs of this system need.
        if (!of.mvm_is_an_image) own.append_range(std::vector<std::string>{"/usr", "/lib", "/lib64", "/bin", "/etc"});
        for (const auto& at : own) add(at, at, false, only_read(open_directory(at)));
    }
    auto plan = planned(outer);
    if (!plan) return std::unexpected(std::move(plan.error()));
    plan->elsewhere_accepted = true;
    auto running = subos::Running::open(std::move(*plan), std::move(given));
    if (!running) return std::unexpected(std::move(running.error()));
    state->running.emplace(std::move(*running));

    // The processors' provider, outside of it, and the connection it is told over: the second end is the confined program's, as in `provided`.
    kal_conn provider_end {}, providers {};
    if (kal_conn_pair(kal::conn::messages_with_handles.bits, &provider_end, &providers) != kal_ok) return refused("a machine", "no connection can be made");
    {
        auto theirs = os::channel::endpoint::adopt(provider_end.h);
        const auto out = os::channel::stream::view(state->logged().h);
        os::process::spawn_options how {.program = of.provider, .args = {}};
        how.input_channel  = &theirs;
        how.out_stream     = &out;
        how.err_stream     = &out;
        how.bound_lifetime = true;
        auto started = os::process::process::spawn(how);
        if (!started) {
            kal_close(kal_handle{kal::kind::conn, providers.h});
            return refused(of.provider, started.error().message());
        }
        state->provider.emplace(std::move(*started));
    }

    kal_conn mine {}, theirs {};
    if (kal_conn_pair(kal::conn::messages_with_handles.bits, &mine, &theirs) != kal_ok) {
        kal_close(kal_handle{kal::kind::conn, providers.h});
        return refused("a machine", "no connection can be made");
    }
    // An image is started by its path as any program is: the loader of this one runs it (openkal-image).
    subos::Program program {.path = of.mvm, .arguments = {of.mvm == in_one_file() ? "mvm" : of.mvm, "serve"}, .variables = {}, .work = program_directory};
    if (!cache.empty()) program.variables.push_back(std::format("{}={}", kLoadersCache, cache));
    const kal_spawn_streams streams {kal_stream_of(kal_handle{kal::kind::conn, theirs.h}), state->logged(), state->logged()};
    auto unit = state->running->start(program, streams);
    kal_close(kal_handle{kal::kind::conn, theirs.h});
    if (!unit) {
        kal_close(kal_handle{kal::kind::conn, mine.h});
        kal_close(kal_handle{kal::kind::conn, providers.h});
        return refused(of.mvm, unit.error().what);
    }
    state->unit.emplace(std::move(*unit));

    // The door and the hypervisor tell each other: the door is there first, and hears nothing before the machine is.
    state->door = std::make_unique<Door>(home.door(record.id), [s = state.get()](std::string piece) {
        const std::scoped_lock held{s->telling};
        static_cast<void>(s->hypervisor->tell(piece));
    });
    state->hypervisor = std::make_unique<Hypervisor>(
        mine.h, [s = state.get()](std::string_view bytes) { static_cast<void>(write_all(s->logged(), bytes)); },
        [s = state.get()](std::string_view bytes) { s->door->hear(bytes); },
        [s = state.get()] {
            const std::scoped_lock held{s->lock};
            s->over = true;
            s->changed.notify_all();
        },
        [s = std::weak_ptr{state}](const Asked& asked) -> std::expected<kal_handle, std::string> {
            const auto here = s.lock();
            return here ? here->given(asked) : std::unexpected(std::string{"the run has ended"});
        },
        [s = std::weak_ptr{state}](Datagram one) {
            if (const auto here = s.lock()) here->sends(std::move(one));
        });

    state->variables = record.disk ? meant_everywhere(std::move(variables)) : of.of_a_linux ? std::move(variables) : meant_there(record, home, std::move(variables));
    // Which driver of this system's the person has Vulkan use is no word about the machine's.
    std::erase_if(state->variables, [](const std::string& v) { return v.starts_with("VK_DRIVER_FILES=") || v.starts_with("VK_ICD_FILENAMES="); });
    state->offer();

    Machinery made_of {.kernel = kal_handle{kal::kind::file, kernel->handle()}, .files = kal_handle{kal::kind::file, initrd->handle()},
                       .processors = kal_handle{kal::kind::conn, providers.h}};
    const auto root = only_read(open_directory(first.string()));
    made_of.shares.push_back({"first", false, kal_handle{kal::kind::dir, static_cast<std::uintptr_t>(root.value())}});
    for (const auto& s : *shared) made_of.shares.push_back({s.tag, s.write, kal_handle{kal::kind::dir, static_cast<std::uintptr_t>(s.directory.value())}});
    const auto begins = record.disk ? only_read(open_directory(of.begins)) : Handle{};
    if (record.disk) {
        made_of.shares.push_back({.tag = std::string{kGivenTag}, .write = true, .several = true});
        made_of.shares.push_back({std::string{kBeginTag}, false, kal_handle{kal::kind::dir, static_cast<std::uintptr_t>(begins.value())}});
        made_of.disk = kal_handle{kal::kind::file, state->disk->file.handle()};
    }
    const auto memory = record.environment.limits.memory_bytes.value_or(record.disk ? memory_with_a_disk() : kMemory);
    made_of.memory = (memory + (2u << 20) - 1) & ~std::uint64_t{(2u << 20) - 1};
    made_of.cpus = record.environment.limits.processors.value_or(std::clamp(std::thread::hardware_concurrency(), 1u, kProcessors));
    made_of.command_line = kCommandLine;
    made_of.ahead = record.ahead;
    made_of.owner = owner;
    made_of.network = record.environment.network != subos::Network::none || record.linked;
    made_of.joined  = record.linked.has_value();
    std::expected<void, std::string> made;
    std::vector<kal_handle> given_away;
    for (const auto* one : by_provider(record.environment.devices)) {
        const auto provider = state->provided(one->name);
        if (!provider) made = std::unexpected(provider.error());
        else given_away.push_back(*provider), (one->provider == "openhal-gpu" ? made_of.card : one->provider == "openhal-display" ? made_of.display : made_of.sound) = *provider;
    }
    if (made) made = state->hypervisor->start(made_of);
    for (const auto& one : given_away) kal_close(one);
    kal_close(kal_handle{kal::kind::conn, providers.h});
    fs::remove(state->directory / "initrd", why);
    auto machine = std::unique_ptr<Machine>(new Machine(state));
    if (!made) {
        static_cast<void>(state->unit->stop());
        static_cast<void>(state->unit->wait());
        const auto last = state->wrote_last();
        return refused("a machine", last.empty() ? std::format("cannot be made: {}", made.error()) : std::format("cannot be made: {}, and wrote: {}", made.error(), last), state->saying());
    }
    notes.push_back({"machine", "the run is in a machine, which ends when its supervisor does", {}});
    return machine;
}

Machine::~Machine() {
    auto& s = *state_;
    if (s.driving.joinable()) s.driving.join();
    for (const auto& name : s.offered) s.node->withdraw(name);
    if (s.hypervisor) s.hypervisor->close();
    s.door.reset();
    if (s.provider) s.provider->kill();
    std::error_code ignored;
    fs::remove_all(s.directory / "first", ignored);
}

subos::Unit Machine::unit() const { return *state_->unit; }

void Machine::run(std::function<void()> runs) {
    state_->driving = std::thread([s = state_, runs = std::move(runs)] { s->drive(runs); });
}

bool Machine::ask_stop() {
    auto& s = *state_;
    {
        const std::scoped_lock held{s.lock};
        s.asked = true;
        s.changed.notify_all();
        if (!s.started || s.over) return false;
    }
    return s.ask(kWithinStop, {{"number", 1}}, 2s).has_value();
}

std::expected<void, std::string> Machine::pause() { return state_->hypervisor->pause(); }
std::expected<void, std::string> Machine::resume() { return state_->hypervisor->resume(); }

Ending Machine::ending(const std::expected<subos::Exit, subos::Failure>& exit) {
    auto& s = *state_;
    if (s.driving.joinable()) s.driving.join();
    const std::scoped_lock held{s.lock};
    if (s.ending && s.ending->how != How::not_known) return *s.ending;
    if (exit && exit->how == subos::Exit::How::memory) return {How::memory, exit->status, {}};
    if (exit && exit->how == subos::Exit::How::time) return {How::time, exit->status, {}};
    if (s.asked) return {How::terminated, 0, {}};
    if (s.ending) return *s.ending;
    const auto why = s.hypervisor->reason();
    return {How::not_known, 0, {{"the machine", std::format("ended before its program did{}{}", why.empty() ? "" : ": ", why), s.saying()}}};
}

}  // namespace luban
