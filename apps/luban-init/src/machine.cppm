// luban.init.machine: the luban that is a machine's first program (`luban-init machine <what it brings>`). Its way to the luban
// outside is the machine's control port, which carries one connection of the bus. It keeps a bus of its own as well,
// which the programs inside reach and which refuses what cannot be asked from there yet. It starts the programs the
// supervisor asks for, with their streams as streams of the bus and a terminal made here for one who is at a terminal, and
// the machine ends with it. In a machine that has a disk they are programs of a Linux of its own (luban.init.disk).
export module luban.init.machine;

import std;

export namespace luban {

// The first word says what its programs have through it (luban.ipc.protocol). It does not return while the machine is
// to run.
int within(std::vector<std::string> words);

}  // namespace luban

module :private;

import luban.home.programs;
import luban.ipc.client;
import luban.ipc.protocol;
import luban.environment.beginning;
import luban.home;
import luban.init.disk;
import luban.init.system;
import luban.runner.format;
import luban.ipc.wire;
import luban.xbus.router;
import mcpplibs.os.channel;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import mcpplibs.os.ipc;
import mcpplibs.os.process;

namespace luban {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;
using namespace std::chrono_literals;

// ── the way out ──────────────────────────────────────────────────────

void to_port(std::string_view piece) {
    static std::mutex writing;
    const std::scoped_lock held{writing};
    static_cast<void>(write_all(kal_stdout(), framed(piece)));
}

// What a node here says on a connection to `dir/up` goes over the port, and what comes by the port to it.
std::expected<void, std::string> carry_port(const fs::path& dir) {
    auto heard = os::ipc::listener::listen(dir, "up");
    if (!heard) return std::unexpected(heard.error().message());
    static std::mutex                             lock;
    static std::shared_ptr<os::ipc::connection>   present;
    std::thread([at = std::move(*heard)]() mutable {
        for (;;) {
            auto one = at.accept();
            if (!one) return;
            auto connection = std::make_shared<os::ipc::connection>(std::move(*one));
            to_port({});    // what was carried before is gone
            {
                const std::scoped_lock held{lock};
                present = connection;
            }
            std::thread([connection] {
                for (;;) {
                    const auto piece = connection->read();
                    if (!piece || piece->empty()) return;
                    to_port(*piece);
                }
            }).detach();
        }
    }).detach();
    std::thread([] {
        Frames frames;
        std::array<char, 32 * 1024> bytes;
        for (;;) {
            const auto n = kal_stream_read(kal_stdin(), bytes.data(), bytes.size());
            if (n <= 0) {    // nobody holds the other end yet
                std::this_thread::sleep_for(5ms);
                continue;
            }
            frames.feed({bytes.data(), static_cast<std::size_t>(n)});
            while (const auto piece = frames.next()) {
                std::shared_ptr<os::ipc::connection> to;
                {
                    const std::scoped_lock held{lock};
                    to = present;
                }
                if (!to) continue;
                if (piece->empty()) to->shutdown();
                else static_cast<void>(to->write(*piece));
            }
        }
    }).detach();
    return {};
}

// ── the graphics card ────────────────────────────────────────────────

// Vulkan's driver for the machine's card, as the programs here have it: Mesa's `venus`. Where this system's own places are in
// the machine its drivers are too, and every one but this finds no card here, or worse.
std::optional<std::string> card_driver() {
    for (const std::string_view in : {"/etc/vulkan/icd.d", "/usr/local/share/vulkan/icd.d", "/usr/share/vulkan/icd.d"}) {
        std::error_code ignored;
        for (std::filesystem::directory_iterator it {in, ignored}, end; !ignored && it != end; it.increment(ignored))
            if (const auto name = it->path().filename().string(); name.starts_with("virtio_icd") && name.ends_with(".json")) return it->path().string();
    }
    return std::nullopt;
}

// ── the programs ─────────────────────────────────────────────────────

void set_variables(os::process::spawn_options& how, const std::vector<std::string>& variables) {
    how.clear_env = true;
    for (const auto& v : variables)
        if (const auto equals = v.find('=', 1); equals != v.npos) how.env.emplace_back(v.substr(0, equals), v.substr(equals + 1));
}

// The file at a name, where a program with these variables finds one; else the name.
std::string found_by(const std::vector<std::string>& variables, const std::string& name) {
    const auto it = std::ranges::find_if(variables, [](const std::string& v) { return v.starts_with("PATH="); });
    const auto found = it == variables.end() ? std::nullopt : os::env::find_executable(name, it->substr(5));
    return found ? found->string() : name;
}

// ── the least of a Linux ─────────────────────────────────────────────

// Where the system outside is no Linux, the machine is given what one begins with, and it is laid out here: programs, who somebody
// is, and what answers for a program of that system.
std::expected<void, Problems> have_the_least() {
    std::error_code none;
    if (!fs::exists(fs::path{kWithinGiven} / kBeginsBusybox, none)) return {};
    if (auto done = least_in("/", std::string{kWithinGiven}); !done) return done;
    static_cast<void>(user_here(os::env::get("HOME").value_or("")));
    for (const auto& one : kElsewhere) {
        const fs::path file {says_elsewhere(one.system)};
        if (fs::exists(file, none)) continue;
        fs::create_directories(file.parent_path(), none);
        const auto text = std::format("#!/bin/sh\n"
                                      "echo \"luban: $1 is a program for {}, and this run has a Linux of its own\" >&2\n"
                                      "echo \"       with \\`disk = true\\` in its environment that Linux has programs of its own: xlings install <package>\" >&2\n"
                                      "exit {}\n", one.system, kNotStarted);
        if (const auto done = write_file(file, text); !done) return refused(file.string(), done.error());
        if (const auto can = os::fs::set_executable(file, true); !can) return refused(file.string(), can.error().message());
    }
    return {};
}

// Those the supervisor asks for: how each ended is told to whoever waits, also when they ask later.
class Programs {
public:
    // `beside`: what its programs are told besides.
    Programs(std::shared_ptr<xbus::Node> up, std::shared_ptr<xbus::Node> here, fs::path dir, std::vector<std::string> beside)
        : up_(std::move(up)), here_(std::move(here)), dir_(std::move(dir)), beside_(std::move(beside)) {}

    // In a system its programs are its user's, who has a home there.
    void in_system(User user) { user_ = std::move(user); }
    // On a disk of the machine's own as well, whose luban is no part of this run.
    void on_a_disk(User user) { user_ = std::move(user), disk_ = true; }

    // `number` is the supervisor's, which names the program's streams by it. A program that does not start is answered
    // `{"not_started", "found"}`.
    Answer start(const Json& with) {
        const auto number = with.value("number", std::uint64_t{0});
        auto       words  = with.value("arguments", std::vector<std::string>{});
        auto       path   = with.value("path", std::string{});
        auto       work   = with.value("work", std::string{});
        if (user_ && work == "/") work = user_->home;    // nothing is meant by the root
        std::vector<std::string> variables;
        {
            const std::scoped_lock held{lock_};
            // The first says what all of them are told; on a disk each says it for itself.
            if (with.contains("variables")) {
                told_ = with["variables"].get<std::vector<std::string>>();
                std::erase_if(told_, [](const std::string& v) { return v.starts_with(std::string{kOutside} + "="); });
                if (disk_) told_.push_back("PATH=" + finds_on_the_disk(*user_));
                else told_.push_back(std::format("{}={}", kOutside, dir_.string()));
                told_.append_range(beside_);
                if (user_) told_ = as_user(*user_, work, std::move(told_));
            }
            variables = told_;
        }
        if (disk_) std::tie(path, words) = on_the_disk(*user_, path, std::move(words));
        else if (!path.contains('/')) path = found_by(variables, path);
        auto one = std::make_shared<One>();
        if (const auto terminal = with.find("terminal"); terminal != with.end())
            return on_a_terminal(number, one, path, words, work, variables, terminal->value("columns", 80), terminal->value("rows", 24));

        auto in = os::channel::stream::pipe(), out = os::channel::stream::pipe(), err = os::channel::stream::pipe();
        if (!in || !out || !err) return refused(path, "no pipes can be made for it");
        os::process::spawn_options how {.program = path, .args = {}};
        if (!words.empty()) how.argv0 = words.front(), how.args = {words.begin() + 1, words.end()};
        how.cwd = work;
        how.in = how.out = how.err = os::process::stdio::null;
        how.in_stream  = &in->first;
        how.out_stream = &out->second;
        how.err_stream = &err->second;
        set_variables(how, variables);
        auto started = os::process::process::spawn(how);
        if (!started) return not_started(started.error());
        one->program = std::move(*started);
        in->first.close();
        out->second.close();
        err->second.close();

        std::vector<xbus::Stream> streams;
        for (const std::string_view which : {"in", "out", "err"}) {
            auto stream = stream_of(number, which);
            if (!stream) {
                one->program.kill();
                return refused(path, std::format("its streams cannot be carried: {}", stream.error()));
            }
            streams.push_back(std::move(*stream));
        }
        std::thread([stream = streams[0], write = std::move(in->second)]() mutable { drain(stream, kal_stream{write.handle()}); }).detach();
        std::vector<std::thread> carrying;
        const auto output = [&](xbus::Stream to, os::channel::stream from) {
            carrying.emplace_back([one, to, from = std::move(from)]() mutable { pour(kal_stream{from.handle()}, to, one->over); });
        };
        output(streams[1], std::move(out->first));
        output(streams[2], std::move(err->first));
        keep(number, one, std::move(carrying));
        return nothing();
    }

    // Its status, once it has ended; nothing while it has not, after a while, so that whoever waits asks again.
    Answer wait(std::uint64_t number) {
        std::unique_lock held{lock_};
        const auto it = all_.find(number);
        if (it == all_.end()) return refused("the program", "is not one that was started here");
        const auto one = it->second;
        changed_.wait_for(held, 20s, [&] { return one->status.has_value(); });
        if (!one->status) return Json::object();
        return Json{{"status", *one->status}};
    }

    Answer stop(std::uint64_t number) {
        const auto one = found(number);
        if (!one) return refused("the program", "is not one that was started here");
        if (!one->terminal.empty()) static_cast<void>(here_->call(one->terminal + "/control", R"({"op":"close"})", 2s));
        else if (!one->over) one->program.terminate();
        return nothing();
    }

    Answer resize(std::uint64_t number, int columns, int rows) {
        const auto one = found(number);
        if (!one || one->terminal.empty()) return refused("the program", "has no terminal of its own here");
        static_cast<void>(here_->call(one->terminal + "/control", Json{{"op", "resize"}, {"cols", columns}, {"rows", rows}}.dump(), 2s));
        return nothing();
    }

private:
    struct One {
        os::process::process program;     // its maker's, where it is on a terminal made for it
        std::string          terminal;    // where that is offered inside; empty: it has pipes
        std::atomic<bool>    over { false };
        std::optional<int>   status;
    };

    static Answer not_started(const os::error& why) {
        return Json{{"not_started", why.message()}, {"found", why.code != os::errc::not_found}};
    }

    std::expected<xbus::Stream, std::string> stream_of(std::uint64_t number, std::string_view which) {
        auto stream = up_->open(std::string{kMachineStream}, Json{{"number", number}, {"which", which}}.dump(), {}, 30s);
        if (!stream) return std::unexpected(stream.error().message);
        return std::move(*stream);
    }

    // The maker of terminals is a program of this system's: it starts an image only through the loader.
    Answer on_a_terminal(std::uint64_t number, const std::shared_ptr<One>& one, const std::string& path, const std::vector<std::string>& words,
                         const std::string& work, const std::vector<std::string>& variables, int columns, int rows) {
        one->terminal = std::format("terminal/{}", number);
        os::process::spawn_options how {.program = std::format("{}/{}", user_ ? kGivenInSystem : kWithinGiven, kWithinTerminal),
                                        .args    = {"--bus", (dir_ / "luban.sock").string(), "--as", one->terminal, "--size", std::format("{}x{}", columns, rows)}};
        if (!work.empty()) how.args.append_range(std::vector<std::string>{"--cwd", work});
        how.args.push_back("--");
        if (const auto loader = os::env::loader(); loader && kind_of(path).value_or(Kind{}).form == Form::image) {
            how.args.push_back(loader->string());
            how.args.append_range(started_from(words.empty() ? path : words.front(), path));
        } else how.args.push_back(path);
        if (!words.empty()) how.args.append_range(words | std::views::drop(1));
        how.cwd = work;
        how.in  = os::process::stdio::null;
        set_variables(how, variables);
        auto started = os::process::process::spawn(how);
        if (!started) return refused(path, std::format("no terminal can be made for it: {}", started.error().message()));
        std::string said;
        for (const auto until = std::chrono::steady_clock::now() + 15s; !said.ends_with("ready\n");) {
            const auto piece = started->read_output_for(200ms);
            if (piece && *piece && !(*piece)->empty()) said += **piece;
            else if (!piece || *piece || std::chrono::steady_clock::now() > until) {
                started->kill();
                const auto why = started->read_error().value_or(std::string{});
                return Json{{"not_started", why.empty() ? std::string{"no terminal was made for it"} : why.substr(0, why.find('\n'))}, {"found", true}};
            }
        }
        one->program = std::move(*started);
        auto inner = here_->open(one->terminal, {}, {}, 10s);
        auto outer = stream_of(number, "terminal");
        if (!inner || !outer) {
            one->program.kill();
            return refused(path, "its terminal cannot be carried");
        }
        std::thread([from = *outer, to = *inner] { carry(from, to); }).detach();
        std::vector<std::thread> carrying;
        carrying.emplace_back([from = *inner, to = *outer] { carry(from, to); });
        keep(number, one, std::move(carrying));
        return nothing();
    }

    // Its status is told once what it wrote is on its way.
    void keep(std::uint64_t number, const std::shared_ptr<One>& one, std::vector<std::thread> carrying) {
        {
            const std::scoped_lock held{lock_};
            all_.insert_or_assign(number, one);
        }
        std::thread([this, one, carrying = std::move(carrying)]() mutable {
            const auto ended = one->program.wait();
            one->over = true;
            for (auto& thread : carrying) thread.join();
            const std::scoped_lock held{lock_};
            one->status = ended ? ended->shell_code() : kFailed;
            changed_.notify_all();
        }).detach();
    }

    std::shared_ptr<One> found(std::uint64_t number) {
        const std::scoped_lock held{lock_};
        const auto it = all_.find(number);
        return it == all_.end() ? nullptr : it->second;
    }
    std::shared_ptr<xbus::Node>                   up_, here_;
    fs::path                                      dir_;
    std::optional<User>                           user_;
    bool                                          disk_ { false };
    std::vector<std::string>                      beside_;
    std::mutex                                    lock_;
    std::condition_variable                       changed_;
    std::vector<std::string>                      told_;
    std::map<std::uint64_t, std::shared_ptr<One>> all_;
};

void offer(xbus::Node& node, std::string_view name, std::function<Answer(const Json&)> answer) {
    static_cast<void>(node.offer(std::string{name}, {}, [answer = std::move(answer)](xbus::Call call) {
        std::thread([answer, call = std::move(call)] { answer_call(call, answered(call.body(), answer)); }).detach();
    }));
}

// The luban of the programs inside: it says who it is, and refuses the rest with why.
void refuse_inside(xbus::Node& node) {
    offer(node, "outside/hello", [](const Json&) -> Answer { return Json{{"protocol", kProtocol}}; });
    for (const std::string_view verb : {"start", "list", "show", "pause", "resume", "stop", "wait", "changes", "texts", "meet", "merge", "write",
                                        "decide", "git", "connect", "started", "not-started"})
        offer(node, std::format("outside/{}", verb), [verb](const Json&) -> Answer {
            return refused("a run in a machine", verb == "start" ? std::string{"starts no further run yet"} : std::format("cannot ask for `{}` from inside yet", verb),
                           "ask from outside it");
        });
}

}  // namespace

int within(std::vector<std::string> words) {
    const auto brought = brought_in(words.empty() ? "" : words.front());
    const auto is      = [&](std::string_view word) { return std::ranges::contains(brought, word); };
    const bool system = is(kSystemWord), disk = is(kDiskWord);
    const fs::path dir {kWithinDirectory};
    std::error_code ignored;
    fs::create_directories(dir, ignored);
    const auto lost = [](std::string_view why) {
        std::println(std::cerr, "luban: {}", why);
        return kFailed;
    };
    if (!disk && !system)
        if (const auto done = have_the_least(); !done) return lost(std::format("{} {}", done.error().front().where, done.error().front().what));
    if (const auto carried = carry_port(dir); !carried) return lost(std::format("there is no way out of this machine: {}", carried.error()));

    // Kept until this program has gone.
    static xbus::Router router {{.root = "host/machine", .listen = {{"unix", (dir / "luban.sock").string()}, name_in(dir)}, .permissions = xbus::Permissions::all()}};
    if (const auto heard = router.listen(); !heard) return lost(std::format("nothing can listen here: {}", heard.error()));
    static std::atomic<bool> stop {false};
    std::thread([] { router.run(stop); }).detach();

    const auto here = xbus::Node::connect({.name = "luban", .router = name_in(dir), .telemetry = false, .patient = true});
    const auto up   = xbus::Node::connect({.name = "luban", .router = xbus::Address{"unix", (dir / "up").string()}, .telemetry = false, .patient = true});
    if (!here || !up) return lost("there is no bus here");
    for (const auto until = std::chrono::steady_clock::now() + 20s; !(*here)->connected() || !(*up)->connected(); std::this_thread::sleep_for(1ms))
        if (std::chrono::steady_clock::now() > until) return lost("the bus does not answer");
    refuse_inside(**here);

    std::vector<std::string> beside;
    if (is("gpu")) {
        if (const auto driver = card_driver()) beside.push_back("VK_DRIVER_FILES=" + *driver);
        else std::println(std::cerr, "luban: nothing here has Vulkan's driver for a machine's graphics card (Debian and Ubuntu: mesa-vulkan-drivers)");
    }
    static Programs programs {*up, *here, dir, std::move(beside)};
    if (system) {
        programs.in_system(user_here());
        static_cast<void>(hear_changes([](std::vector<std::string>, Handles, bool) {
            return Changed{13, "the packages of a system are changed from outside of a machine", "exit, and xlings install in a run of it that has no `kernel`"};
        }));
    }
    if (disk) programs.on_a_disk(user_here());
    offer(**up, kWithinStart, [](const Json& with) { return programs.start(with); });
    offer(**up, kWithinWait, [](const Json& with) { return programs.wait(with.value("number", std::uint64_t{0})); });
    offer(**up, kWithinStop, [](const Json& with) { return programs.stop(with.value("number", std::uint64_t{0})); });
    offer(**up, kWithinResize, [](const Json& with) { return programs.resize(with.value("number", std::uint64_t{0}), with.value("columns", 80), with.value("rows", 24)); });
    static_cast<void>((*up)->offer(std::string{kWithinEnd}, {}, [](xbus::Call call) {
        answer_call(call, nothing());
        std::thread([] {
            std::this_thread::sleep_for(20ms);
            std::_Exit(0);
        }).detach();
    }));
    if (const auto told = (*up)->call(std::string{kMachineReady}, "{}", 60s); !told)
        return lost(std::format("the luban outside does not answer: {}", told.error().message));
    for (;;) std::this_thread::sleep_for(1h);
}

}  // namespace luban
