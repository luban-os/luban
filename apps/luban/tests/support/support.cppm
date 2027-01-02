// What the cases that run luban for real share: the luban under test with a home of its own, and the agents, which are
// this test program again.
export module luban.test;

import std;
export import luban.ipc.client;
export import luban.home;
export import luban.home.programs;
export import luban.run.record;
export import mcpplibs.mtest;
export import mcpplibs.os.process;
import mcpplibs.os.channel;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import mcpplibs.os.interrupt;
import mcpplibs.os.ipc;
import mcpplibs.os.net;
import mcpplibs.os.terminal;
import mcpplibs.tinyhttps;
import luban.subos.core;
import luban.xbus.handover;
import openkal.conn;
import openkal.datagram;
import openkal.fs;
import openkal.process;
import openkal.stream;
import openkal.terminal;
import openkal.types;

export namespace testing {

using mcpplibs::mtest::child, mcpplibs::mtest::child_command, mcpplibs::mtest::skip;
using mcpplibs::mtest::eq, mcpplibs::mtest::ne, mcpplibs::mtest::expect, mcpplibs::mtest::fatal;
using std::chrono_literals::operator""s, std::chrono_literals::operator""ms;
using luban::Json, luban::Record, luban::RunId, luban::State, luban::How;
namespace os  = mcpplibs::os;
namespace fs  = std::filesystem;
using os::process::process, os::process::spawn_options, os::process::stdio;

bool eventually(const std::function<bool()>& holds, std::chrono::milliseconds most = 15s) {
    for (const auto end = std::chrono::steady_clock::now() + most; !holds(); std::this_thread::sleep_for(10ms))
        if (std::chrono::steady_clock::now() > end) return false;
    return true;
}

std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}
std::uintmax_t size_of(const fs::path& file) {
    std::error_code e;
    const auto n = fs::file_size(file, e);
    return e ? 0 : n;
}
bool counts(const fs::path& counter) {
    const auto from = size_of(counter);
    return eventually([&] { return size_of(counter) > from + 2; });
}
bool stays(const fs::path& counter) {
    const auto from = size_of(counter);
    return !eventually([&] { return size_of(counter) != from; }, 300ms);
}
// Whether it comes to stay: what ends or holds still does so within a moment.
bool comes_to_stay(const fs::path& counter) { return eventually([&] { return stays(counter); }); }

// The `luban` under test: the loader of images, and the image. The loader is the one this program runs on, or the one
// RUN_TEST_LOADER names: a released one, which is one file, or that of an installed luban.
std::vector<std::string> luban_command() {
    const auto* given = std::getenv("MCPP_BIN_LUBAN");
    if (!given) skip("the program is given by `mcpp test`");
    std::vector<std::string> out;
    if (const auto* named = std::getenv("RUN_TEST_LOADER")) out.push_back(luban::plain(named));
    else if (const auto loader = os::env::loader()) out.push_back(luban::plain(loader->string()));
    out.push_back(luban::plain(given));
    return out;
}

// Whether that is one file with every program luban consists of, as a package has it.
bool in_one_file() { return luban_command().back().ends_with(".okb"); }

// The directories of the programs luban consists of: one where they lie beside one another, and one of each package
// where a build keeps them apart. The last has luban-init.
std::vector<fs::path> directories() {
    const auto here = fs::path{luban_command().back()}.parent_path();
    std::error_code none;
    if (in_one_file() || fs::exists(here / "luban-init.oke", none)) return {here};
    return {here, here.parent_path() / "service", here.parent_path() / "agent", here.parent_path() / "init"};
}
std::string programs() { return os::env::join_list(directories()); }

// ── the agents ───────────────────────────────────────────────────────

constexpr std::string_view kEnough = ".enough";

int count(const fs::path& file, const std::function<bool()>& over = [] { return false; }) {
    for (int i = 0; i < 12000 && !over(); ++i) {
        std::ofstream{file, std::ios::app} << '.';
        if (fs::exists(file.string() + std::string{kEnough})) return 0;
        std::this_thread::sleep_for(5ms);
    }
    return over() ? 7 : 3;
}

spawn_options again(std::string_view child, std::vector<std::string> words) {
    auto command = child_command(child, words);
    spawn_options how {.program = luban::plain(command.front()), .args = {command.begin() + 1, command.end()}};
    how.in = how.out = how.err = stdio::null;
    return how;
}

// As a background service does it: a unit of its own, no terminal, nobody waits for it.
bool in_the_background(std::string_view child, std::vector<std::string> words) {
    auto how = again(child, std::move(words));
    how.own_unit = how.no_terminal = true;
    auto started = process::spawn(how);
    if (!started) return false;
    started->detach();
    return true;
}

const child kExit{"exit", [](std::vector<std::string> a) { return std::stoi(a.at(0)); }};
// Ends with the number a file holds, and leaves one beside it.
const child kReturns{"returns", [](std::vector<std::string> a) {
    int status = 99;
    std::ifstream{a.at(0)} >> status;
    std::ofstream{a.at(0) + ".made"} << status;
    return status;
}};
[[gnu::noinline]] int reaches(const volatile int* where) { return *where + 1; }
// It says why on its error output, and fails.
const child kFails{"fails", [](std::vector<std::string> a) { return std::println(std::cerr, "{}", a.at(0)), 1; }};
const child kCrashes{"crashes", [](std::vector<std::string> a) { return a.at(0) == "throws" ? std::stoi("no number") : reaches(nullptr); }};
const child kCount{"count", [](std::vector<std::string> a) { return count(a.at(0)); }};
const child kComputes{"computes", [](std::vector<std::string>) {
    for (const auto until = std::chrono::steady_clock::now() + 60s; std::chrono::steady_clock::now() < until;) {}
    return 3;
}};
// Starts a service in the background, then works itself.
const child kFamily{"family", [](std::vector<std::string> a) { return in_the_background("count", {a.at(1)}) ? count(a.at(0)) : 9; }};
// Starts one after the other, for as long as it lives.
const child kBreed{"breed", [](std::vector<std::string> a) {
    for (int i = 0; i < 4000; ++i) {
        auto how = again("mark", {a.at(0)});
        auto started = process::spawn(how);
        if (started) started->detach();
        std::this_thread::sleep_for(2ms);
    }
    return 3;
}};
const child kMark{"mark", [](std::vector<std::string> a) {
    std::ofstream{a.at(0), std::ios::app} << '.';
    return 0;
}};
// Hears a request to end, and does as asked or does not.
const child kObey{"obey", [](std::vector<std::string> a) { return count(a.at(0), [] { return os::interrupt::requested(); }); }};
const child kDeaf{"deaf", [](std::vector<std::string> a) {
    static_cast<void>(os::interrupt::requested());
    return count(a.at(0));
}};
// Says what it is given: its words, a variable and its input.
const child kTell{"tell", [](std::vector<std::string> a) {
    for (const auto& s : a) std::println("[{}]", s);
    const auto* v = std::getenv("RUN_TEST");
    std::println("{} {}", v ? v : "nothing", std::getenv("LUBAN_OUTSIDE") ? "in a run" : "in none");
    std::string line;
    while (std::getline(std::cin, line)) std::println("<{}>", line);
    std::println(std::cerr, "said");
    return 5;
}};
// Leaves a worker behind in the same unit.
const child kLeave{"leave", [](std::vector<std::string> a) {
    auto how = again("count", {a.at(0)});
    auto started = process::spawn(how);
    if (!started) return 9;
    started->detach();
    return 4;
}};
// Asks the luban it can reach, as any program in a run may, and ends as it ended.
const child kAsk{"ask", [](std::vector<std::string> a) {
    auto command = luban_command();
    spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.args.append_range(a);
    how.in = how.out = how.err = stdio::inherit;
    auto started = process::spawn(how);
    if (!started) return 99;
    const auto ended = started->wait();
    return ended ? ended->shell_code() : 98;
}};
// Asks what no command of luban's would: a verb, and the words of the question as they are given.
const child kRaw{"raw", [](std::vector<std::string> a) {
    auto outside = luban::Outside::of_this_run();
    if (!outside || !*outside) return 99;
    luban::Handles streams;
    for (const auto s : {kal_stdin(), kal_stdout(), kal_stderr()}) streams.push_back(luban::Handle::lent(static_cast<std::intptr_t>(s.h), kal::kind::stream));
    // One that is given in a file may be longer than a command line.
    const auto body = a.at(1).starts_with('@') ? read(a.at(1).substr(1)) : a.at(1);
    auto said = (*outside)->node()->call_with("outside/" + a.at(0), body, std::move(streams), 30s);
    if (!said) return std::println("not answered: {}", said.error().message), 98;
    const auto answer = luban::joined(*said, nullptr);
    std::println("{}", answer ? answer->dump() : luban::text_of(answer.error()));
    return answer ? 0 : 1;
}};
// The same, and works until it is ended.
const child kSend{"send", [](std::vector<std::string> a) {
    std::thread asks {[words = std::vector<std::string>{a.begin() + 1, a.end()}] {
        auto how = again("ask", words);
        if (auto started = process::spawn(how)) static_cast<void>(started->wait());
    }};
    asks.detach();
    return count(a.at(0));
}};

// Asks the luban it can reach for the same thing so many times at once: `at-once <n> <words>`; as many as did not end
// well is its status.
const child kAtOnce{"at-once", [](std::vector<std::string> a) {
    auto command = luban_command();
    spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.args.append_range(a | std::views::drop(1));
    how.in = stdio::null;
    how.out = how.err = stdio::inherit;
    std::vector<process> all;
    for (int i = std::stoi(a.at(0)); i > 0; --i)
        if (auto started = process::spawn(how)) all.push_back(std::move(*started));
    int failed = std::stoi(a.at(0)) - static_cast<int>(all.size());
    for (auto& one : all)
        if (const auto ended = one.wait(); !ended || !ended->success()) ++failed;
    return failed;
}};

// What is written down beneath these programs of one that did not return: nothing before okrun 0.10.14; and before 0.10.15 the innermost
// function alone where an image signs the addresses it returns to, as on AArch64: with the signature in them they are places of no program. A
// later one is held to the whole, whatever it writes.
enum class Reports : std::uint8_t { none, innermost, whole };
Reports reports_kept() {
    static const Reports kept = [] {
        const auto at = fs::temp_directory_path() / std::format("luban-keeps-{}", std::random_device{}());
        fs::create_directories(at);
        auto how = again("crashes", {"reaches"});
        how.env.emplace_back("KAL_REPORTS", at.string());
        if (auto one = process::spawn(how)) static_cast<void>(one->wait());
        std::error_code ignored;
        std::string     text;
        for (const auto& file : fs::directory_iterator(at, ignored)) text += read(file.path());
        fs::remove_all(at, ignored);
        if (text.empty()) return Reports::none;
        bool is_signed = false;
        for (const auto line : text | std::views::split('\n')) {
            const std::string_view one{line};
            const auto             from = one.find(" 0x");
            std::uint64_t          place = 0;
            if (from != one.npos && one.contains("#")) std::from_chars(one.data() + from + 3, one.data() + one.size(), place, 16);
            is_signed |= place >> 48 != 0;
        }
        const auto loader = os::env::loader();
        std::string said;
        if (is_signed && loader)
            if (auto asked = os::process::run(spawn_options{.program = loader->string(), .args = {"--version"}}, os::process::bounds{.hard = 60s})) said = std::move(asked->out);
        std::array<unsigned, 3> version {};    // `okrun 0.10.14`
        for (std::string_view left = said; auto& part : version) {
            left.remove_prefix(std::min(left.find_first_of("0123456789"), left.size()));
            left.remove_prefix(static_cast<std::size_t>(std::from_chars(left.data(), left.data() + left.size(), part).ptr - left.data()));
        }
        return is_signed && version < std::array{0u, 10u, 15u} ? Reports::innermost : Reports::whole;
    }();
    return kept;
}
bool keeps_reports() { return reports_kept() != Reports::none; }

// This test program as one of them: the image itself, which is started as any program is.
std::vector<std::string> agent(std::string_view name, std::vector<std::string> words) {
    auto command = child_command(name, words);
    if (os::env::loader()) command.erase(command.begin());
    command.front() = luban::plain(command.front());
    return command;
}

// ── projects ─────────────────────────────────────────────────────────

// A program that is ended from outside leaves the directories of its cases, hundreds of megabytes each. Those of more than a day ago go.
void remove_what_was_left(const fs::path& within) {
    std::error_code ignored;
    for (fs::directory_iterator at{within, ignored}, end; !ignored && at != end; at.increment(ignored)) {
        const auto name = at->path().filename().string();
        if (name.size() != 22 || !name.starts_with("luban-") || name.find_first_not_of("0123456789abcdef", 6) != name.npos) continue;
        std::error_code no;
        if (const auto made = fs::last_write_time(at->path(), no); !no && fs::file_time_type::clock::now() - made > std::chrono::hours{24}) fs::remove_all(at->path(), no);
    }
}

// A directory that goes with the case, in no repository: the one a test runner gives may lie in this one, and a project
// begins at the first repository above.
struct Scratch {
    fs::path at {fs::path{luban::plain(fs::canonical(fs::temp_directory_path()).string())}
                 / std::format("luban-{:08x}{:08x}", std::random_device{}(), std::random_device{}())};
    Scratch() {
        static const bool once = (remove_what_was_left(at.parent_path()), true);
        static_cast<void>(once);
        fs::create_directories(at);
    }
    Scratch(const Scratch&) = delete;
    ~Scratch() {
        std::error_code ignored;
        fs::remove_all(at, ignored);
    }
};

// git as these cases use it: with the settings of nobody.
const std::vector<std::pair<std::string, std::string>>& of_nobody() {
    static const std::vector<std::pair<std::string, std::string>> all {
        {"GIT_AUTHOR_NAME", "a"}, {"GIT_AUTHOR_EMAIL", "a@example.org"}, {"GIT_COMMITTER_NAME", "a"}, {"GIT_COMMITTER_EMAIL", "a@example.org"},
        {"GIT_CONFIG_NOSYSTEM", "1"}, {"GIT_CONFIG_GLOBAL", (fs::temp_directory_path() / "no-settings-of-luban").string()},
        // Nothing it does goes on behind the cases, which look at every file.
        {"GIT_CONFIG_COUNT", "4"}, {"GIT_CONFIG_KEY_0", "init.defaultBranch"}, {"GIT_CONFIG_VALUE_0", "main"},
        {"GIT_CONFIG_KEY_1", "protocol.file.allow"}, {"GIT_CONFIG_VALUE_1", "always"},
        {"GIT_CONFIG_KEY_2", "maintenance.auto"}, {"GIT_CONFIG_VALUE_2", "false"}, {"GIT_CONFIG_KEY_3", "gc.auto"}, {"GIT_CONFIG_VALUE_3", "0"}};
    return all;
}

// A person reads what luban says here, in English where nothing else is said, whoever started the cases: a coding agent is given plain text at a terminal too, and
// says by these that it is one.
constexpr std::string_view kSaysAgent[] = {"AI_AGENT", "CLAUDE_CODE_CHILD_SESSION", "CODEX_SANDBOX_NETWORK_DISABLED", "CURSOR_AGENT", "GEMINI_CLI"};
void read_by_a_person(std::vector<std::pair<std::string, std::optional<std::string>>>& env, const std::string& language = "en") {
    env.emplace_back("LUBAN_LANG", language);
    for (const auto name : kSaysAgent) env.emplace_back(name, std::nullopt);
}

struct Answer {
    int         status { -1 };
    std::string out, err;
};

Answer program(const std::string& name, const fs::path& at, std::vector<std::string> words, bool as_nobody = true) {
    spawn_options how {.program = name, .args = std::move(words)};
    how.cwd = at;
    if (as_nobody)
        for (const auto& [n, v] : of_nobody()) how.env.emplace_back(n, v);
    auto done = os::process::run(how, os::process::bounds{.hard = 60s});
    if (!done) return {-1, {}, done.error().message()};
    return {done->status.shell_code(), done->out, done->err};
}

// What the volume a directory is on can do, by the positions of openkal's: of a directory that is none, nothing.
kal_uintptr volume_says(const fs::path& at) {
    const auto name  = luban::plain(at.string());
    const auto where = kal::fs::locate(name.data(), name.size());
    kal_dir d {};
    if (where.base.h == 0 || kal_fs_open_dir(where.base, name.data() + where.rest, name.size() - where.rest, &d) != kal_ok) return 0;
    const auto says = kal_fs_props(d);
    kal::fs::close(d);
    return says;
}

// Ends one program, by its number, as nobody asks to be ended; what it started goes on, also where units are one within
// another and its own holds theirs.
void end_abruptly(const std::string& number) {
    const auto here = fs::temp_directory_path();
    if (os::env::system().value_or("") == "windows") static_cast<void>(program("taskkill", here, {"/F", "/PID", number}, false));
    else static_cast<void>(program("kill", here, {"-9", number}, false));
}
void kill(process& program) { end_abruptly(std::to_string(program.id())); }

// One program stands still for as long as this is there, as one that is stuck: what it is asked for is not answered.
class Still {
public:
    explicit Still(std::uint64_t number) : number_(std::to_string(number)) {
        expect(fatal(ne(number, std::uint64_t{0}))) << "none of that name runs";    // to `kill`, 0 is every program of a group
        const auto said = turn("-STOP", "NtSuspendProcess");
        expect(fatal(eq(said.status, 0))) << said.out << said.err;
    }
    ~Still() { static_cast<void>(turn("-CONT", "NtResumeProcess")); }
    Still(const Still&) = delete;

private:
    // Windows has a call for it and no program.
    Answer turn(const char* signal, const char* call) const {
        const auto here = fs::temp_directory_path();
        if (os::env::system().value_or("") != "windows") return program("kill", here, {signal, number_}, false);
        return program("powershell", here, {"-NoProfile", "-NonInteractive", "-Command",
                                            std::format("$q = [char]34; $of = Add-Type -PassThru -Name Still -MemberDefinition ('[DllImport(' + $q + 'ntdll.dll' + $q + ')] "
                                                        "public static extern int {0}(IntPtr program);'); exit $of::{0}((Get-Process -Id {1}).Handle)", call, number_)}, false);
    }
    std::string number_;
};

// What git says there; the case ends when git does not do it.
std::string git(const fs::path& at, std::vector<std::string> words) {
    std::string said;
    for (const auto& w : words) said += " " + w;
    if (!os::env::find_executable("git")) skip("git is not on the path");
    auto done = program("git", at, std::move(words));
    expect(fatal(eq(done.status, 0))) << "git" << said << ": " << done.err;
    if (done.out.ends_with('\n')) done.out.pop_back();
    return done.out;
}

void write(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}

// Everything beneath a directory, with its contents and when it was last changed.
std::map<std::string, std::string> shape(const fs::path& top) {
    std::map<std::string, std::string> out;
    for (fs::recursive_directory_iterator it {top}, end; it != end; ++it) {
        const auto name = luban::plain(it->path().lexically_relative(top).generic_string());
        if (it->is_symlink()) out[name] = "-> " + fs::read_symlink(it->path()).string();
        else if (it->is_directory()) out[name] = "directory";
        else out[name] = std::format("{} {}", it->last_write_time().time_since_epoch().count(), read(it->path()));
    }
    return out;
}

// Which names differ, for whoever reads why a case failed.
std::string differs(const std::map<std::string, std::string>& a, const std::map<std::string, std::string>& b) {
    std::string out;
    for (const auto* side : {&a, &b})
        for (const auto& [name, was] : *side)
            if (const auto it = (side == &a ? b : a).find(name); it == (side == &a ? b : a).end() || it->second != was)
                if (!out.contains(name + "\n")) out += name + "\n";
    return out;
}

// The first line a proxy answers a wish for a tunnel to `host` with; and what came back of `text` where it is one.
// By no proxy: to the host itself, as any program connects; at the port it is said with, or 443.
std::string sent_to(const std::string& host, const std::string& text) {
    mcpplibs::tinyhttps::Socket way;
    std::uint16_t port = 443;
    const auto    colon = host.find(':');
    if (colon != host.npos) std::from_chars(host.data() + colon + 1, host.data() + host.size(), port);
    if (!way.connect(host.substr(0, colon).c_str(), port, 20'000)) return "not reached";
    for (std::size_t at = 0; at < text.size();) {
        const int n = way.write(text.data() + at, static_cast<int>(text.size() - at));
        if (n <= 0) return "nothing went";
        at += static_cast<std::size_t>(n);
    }
    std::string back;
    std::array<char, 65536> piece;
    while (back.size() < text.size() && way.wait_readable(20'000)) {
        const int n = way.read(piece.data(), static_cast<int>(piece.size()));
        if (n <= 0) break;
        back.append(piece.data(), static_cast<std::size_t>(n));
    }
    return back;
}

std::expected<os::ipc::connection, std::string> tunnel_through(const std::string& proxy, const std::string& host) {
    const auto colon = proxy.rfind(':');
    std::uint16_t port = 0;
    if (colon != proxy.npos) std::from_chars(proxy.data() + colon + 1, proxy.data() + proxy.size(), port);
    auto way = os::net::connect_loopback(port);
    if (!way) return std::unexpected("no proxy answers");
    static_cast<void>(way->write(std::format("CONNECT {0}:443 HTTP/1.1\r\nHost: {0}:443\r\n\r\n", host)));
    std::string said;
    while (!said.contains("\r\n\r\n")) {
        const auto piece = way->read_for(20s);
        if (!piece || !*piece || (*piece)->empty()) return std::unexpected(said.empty() ? "nothing came" : said.substr(0, said.find("\r\n")));
        said += **piece;
    }
    if (const auto first = said.substr(0, said.find("\r\n")); !first.contains(" 200 ")) return std::unexpected(first);
    return std::move(*way);
}

std::string sent_through(const std::string& proxy, const std::string& host, const std::string& text) {
    if (proxy.empty()) return sent_to(host, text);
    auto way = tunnel_through(proxy, host);
    if (!way) return way.error();
    static_cast<void>(way->write(text));
    std::string back;
    while (back.size() < text.size()) {
        const auto piece = way->read_for(20s);
        if (!piece || !*piece || (*piece)->empty()) break;
        back += **piece;
    }
    return back;
}

// A proxy as a person may have one: it notes whom it is asked for, and sends back what it is sent.
class Upstream {
public:
    // Where a host's port is really: `git.test:9418` a port of this computer's. Every other host says what it is told, and one whose
    // name begins with `silent.` nothing.
    using Routes = std::map<std::string, std::uint16_t>;
    explicit Upstream(Routes routes = {}) : listener_(os::net::loopback_listener::listen().value()), routes_(std::move(routes)) {
        accepting_ = std::thread([this] {
            while (auto one = listener_.accept()) {
                std::thread([this, c = std::make_shared<os::ipc::connection>(std::move(*one))] {
                    std::string head;
                    while (!head.contains("\r\n\r\n")) {
                        const auto piece = c->read();
                        if (!piece || piece->empty()) return;
                        head += *piece;
                    }
                    {
                        const std::scoped_lock held{lock_};
                        asked_.push_back(head.substr(0, head.find(" HTTP")));
                    }
                    static_cast<void>(c->write("HTTP/1.1 200 yes\r\n\r\n"));
                    const auto first = head.find(' ') + 1;
                    if (const auto to = routes_.find(head.substr(first, head.find(' ', first) - first)); to != routes_.end()) return joined(c, to->second);
                    const bool silent = head.contains(" silent.");
                    while (true) {
                        const auto piece = c->read();
                        if (!piece || piece->empty() || (!silent && !c->write(*piece))) return;
                    }
                }).detach();
            }
        });
        accepting_.detach();
    }
    std::string at() const { return std::format("http://127.0.0.1:{}", listener_.port()); }
    std::vector<std::string> asked() {
        const std::scoped_lock held{lock_};
        return asked_;
    }

private:
    static void joined(std::shared_ptr<os::ipc::connection> one, std::uint16_t port) {
        auto made = os::net::connect_loopback(port);
        if (!made) return;
        const auto other = std::make_shared<os::ipc::connection>(std::move(*made));
        const auto pass  = [](os::ipc::connection& from, os::ipc::connection& to) {
            for (auto piece = from.read(); piece && !piece->empty() && to.write(*piece);) piece = from.read();
            to.shutdown_write();
        };
        std::thread back{[=] { pass(*other, *one); }};
        pass(*one, *other);
        back.join();
    }

    os::net::loopback_listener listener_;
    Routes                     routes_;
    std::thread                accepting_;
    std::mutex                 lock_;
    std::vector<std::string>   asked_;
};

// A luban as the person who has this home starts it there, with the streams of whoever starts this:
// `person <home> <directory> <language> [<NAME>=<value>...] <words>`.
const child kPerson{"person", [](std::vector<std::string> a) {
    std::error_code why;
    fs::current_path(a.at(1), why);
    auto command = luban_command();
    spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    const auto variable = [](const std::string& word) { return word.find('=') != 0 && word.find('=') == word.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ_"); };
    const auto words    = std::find_if_not(a.begin() + 3, a.end(), variable);
    how.args.append_range(std::ranges::subrange(words, a.end()));
    static_cast<void>(os::interrupt::requested());    // what is typed to interrupt is not for this one
    // Their terminal obeys sequences where it is asked to, on a system that has to ask.
    if (kal_uintptr mode = 0; kal_terminal_get_mode(kal_stdout(), &mode) == kal_ok)
        static_cast<void>(kal_terminal_set_mode(kal_stdout(), mode & ~kal::terminal::sequences.bits));
    // What their terminal is called is said by it, and not by the one the cases were started at.
    how.env = {{"LUBAN_HOME", a.at(0)}, {"LUBAN_OUTSIDE", std::nullopt}, {std::string{luban::kPrograms}, programs()}, {"TERM", "xterm-256color"}, {"NO_COLOR", std::nullopt}};
    read_by_a_person(how.env, a.at(2));
    for (auto it = a.begin() + 3; it != words; ++it) how.env.emplace_back(it->substr(0, it->find('=')), it->substr(it->find('=') + 1));
    how.in = how.out = how.err = stdio::inherit;
    auto started = process::spawn(how);
    if (why || !started) return 99;
    const auto ended = started->wait();
    return ended ? ended->shell_code() : 98;
}};
// Says each line it is told, and how large its terminal is then; `red` in that colour as well, and `end` ends it. Each time it
// is interrupted it says how often it was, and goes on.
const child kTalks{"talks", [](std::vector<std::string>) {
    std::thread([asked = static_cast<const volatile unsigned*>(kal_process_stop_requested()), known = 0u]() mutable {
        for (;; std::this_thread::sleep_for(20ms))
            if (const auto now = *asked; std::exchange(known, now) != now) std::println("interrupted {} times", now), std::fflush(nullptr);
    }).detach();
    std::println("at a terminal: {}", os::terminal::interactive(os::terminal::stream::in) && os::terminal::interactive(os::terminal::stream::out));
    for (std::string line; std::getline(std::cin, line);) {
        if (line.ends_with('\r')) line.pop_back();
        const auto size = os::terminal::size().value_or(os::terminal::dimensions{});
        std::println("<{}> {}x{}", line, size.columns, size.rows);
        if (line == "red") std::println("\x1b[31mred\x1b[0m");
        if (line == "end") return 7;
    }
    return 8;
}};

// The body of an agent that is always there: it writes down each line it is told, and when it began.
// `fails` in the file beside ends it at once.
const child kResident{"resident", [](std::vector<std::string> a) {
    const fs::path said {a.at(0)};
    std::ofstream{said, std::ios::app} << (a.size() > 1 ? a.at(1) : "began") << "\n";
    if (fs::exists(said.string() + ".fails")) return 3;
    for (std::string line; std::getline(std::cin, line);) {
        while (line.ends_with('\r')) line.pop_back();
        std::ofstream{said, std::ios::app} << line << "\n";
        if (line.contains("end yourself")) return 0;
    }
    return 8;
}};

// Counts in a file, one line `<number> <term>` after another, and goes on where the one before it was: it saves its number
// itself (openbus 13). By files beside: `fails`, it cannot go on from what is there; `busy`, it does not save now; `dies`, it is
// gone once it has.
const child kOnward{"onward", [](std::vector<std::string> a) {
    namespace xbus = luban::xbus;
    const fs::path log {a.at(0)};
    const auto way  = os::env::get("LUBAN_OUTSIDE");
    auto       node = way ? xbus::Node::connect({.name = "onward", .router = luban::name_in(*way), .patient = true}) : std::unexpected(std::string{});
    if (!node) return 9;
    std::mutex lock;
    int  number = 0;
    std::uint64_t term = 1;
    bool acts = true;
    if (const auto from = xbus::handed_over()) {
        if (fs::exists(log.string() + ".fails")) return 4;
        acts   = false;
        number = std::stoi(read(*from / "number"));
    }
    // The bus may end between what it was asked and its answer: `<log>.ends-<what>` says which program that is.
    const auto loses_the_bus = [&](std::string_view what) {
        const fs::path says {std::format("{}.ends-{}", log.string(), what)};
        const auto number = read(says);
        if (number.empty()) return;
        fs::remove(says);
        end_abruptly(number);
        std::this_thread::sleep_for(200ms);
    };
    const auto offered = xbus::offer_handover(**node, {.writes = "onward-1", .reads = {"onward-1"},
        .save = [&](const fs::path& into, xbus::Moment) -> std::expected<void, std::string> {
            const std::scoped_lock held{lock};
            if (fs::exists(log.string() + ".busy")) return std::unexpected("it is in the middle of something");
            acts = false;
            std::ofstream{into / "number"} << number;
            loses_the_bus("save");
            if (fs::exists(log.string() + ".dies")) std::thread([] { std::this_thread::sleep_for(20ms); std::_Exit(5); }).detach();
            return {};
        },
        .resume = [&] { const std::scoped_lock held{lock}; acts = true; },
        .begin  = [&](std::uint64_t is) {
            { const std::scoped_lock held{lock}; acts = true, term = is; }
            loses_the_bus("begin");
        }});
    if (!offered) return 8;
    for (int i = 0; i < 24000 && !os::interrupt::requested(); ++i) {
        {
            const std::scoped_lock held{lock};
            if (acts) std::ofstream{log, std::ios::app} << std::format("{} {}\n", ++number, term);
            if (acts && fs::exists(log.string() + std::string{kEnough})) return 0;
        }
        std::this_thread::sleep_for(5ms);
    }
    return 3;
}};

// Writes down each time how it was started, and how it was told to end; and works until then.
const child kSession{"session", [](std::vector<std::string> a) {
    // With the variable a case looks for, where it was given one.
    const auto given = os::env::get("SAYS");
    std::ofstream{a.at(0), std::ios::app} << (a.size() > 1 ? a.at(1) : "anew") << (given ? " " + *given : "") << '\n';
    while (!os::interrupt::requested()) {
        if (fs::exists(a.at(0) + std::string{kEnough})) return 0;
        std::this_thread::sleep_for(5ms);
    }
    std::ofstream{a.at(0), std::ios::app} << "ends\n";
    return 0;
}};

// As an agent program does: what it does is written down as a session, beneath the directory of all of them, and says of which directory
// it is; it begins a new one, or goes on with that of a file. A line for each thing it did, with the next number, and the last of them in
// `said` where it works. It ends with a file `enough` there.
const child kOfAgents{"works-on", [](std::vector<std::string> a) {
    std::error_code none;
    const auto      cwd = luban::plain(fs::current_path(none).string());
    const fs::path  all = fs::path{os::env::get("HOME").value_or(os::env::get("USERPROFILE").value_or(""))} / ".talks/sessions";
    fs::path        session;
    int             number = 0;
    for (std::size_t i = 0; i + 1 < a.size(); ++i)
        if (a[i] == "--restore") session = a[i + 1];
    const auto anew = session.empty();
    if (anew) {
        auto of = cwd;
        for (auto& c : of) if (c == '/' || c == ':') c = '-';
        session = all / of / std::format("{:08x}.jsonl", std::random_device{}());
        fs::create_directories(session.parent_path(), none);
        write(session, std::format("{{\"type\":\"session\",\"cwd\":{}}}\n", Json(cwd).dump()));
    }
    for (const auto line : read(session) | std::views::split('\n'))
        if (const auto one = Json::parse(std::string_view{line}, nullptr, false); one.is_object()) number = one.value("n", number);
    if (!anew && number == 0) return 6;
    for (int i = 0; i < 6000 && !os::interrupt::requested(); ++i, std::this_thread::sleep_for(20ms)) {
        if (fs::exists("enough", none)) return 0;
        std::ofstream{session, std::ios::app} << std::format("{{\"n\":{},\"words\":{}}}\n", ++number, a.size());
        std::ofstream{"said"} << number << "\n";
    }
    return 3;
}};

// Does one thing after another where it is started, a `;` between them: `write <file> <text>`, `add <file> <text>`,
// `zero <file>` (adds a byte that is no text's), `copy <file> <to>`, `without <file> <word>` (its lines that have it are gone), `remove <file>`, `read <file>`, `list <directory>`, `where`, `at-home <file> [<text>]` (beneath `HOME`: read, or written), `git <words>`, `luban <words>`,
// `answered <words>` (luban, with the input of whoever answers it), `home <directory>` (luban's, to those that come after), `say <file>` (makes it),
// `await <file>`, `variable <name>`, `sends <host> <text>` (through the proxy it is told of), `holds <host> <n>` (keeps so
// many ways there, and says how many it was given), `knocks <n>` (asks it for so
// many hosts that are not named, and says how many were refused), `serves <file>` (one that
// connects to the port it writes there is answered), `asks <port>` (at the loopback), `tries <words>` (luban, whatever it
// answers), `xlings <words>` (as xlings in a system asks for a change of it; says how that ended), `enter <directory>`, `link <directory> <name>`, `swaps <name> <link> <words>` (the two change places again and
// again while luban is asked these words, and asked, `@` in them being the number of this run), `set <name> <value>` (for those that come after), `walks <mark> <directories>` (says the
// first line of each file beneath them, through links as well, and leaves a file `mark-<mark>` in each directory it can write).
// The status is 0, or the number of the step that was not done.
const child kDoes{"does", [](std::vector<std::string> a) {
    int number = 0;
    std::optional<std::string> home;
    std::vector<std::pair<std::string, std::string>> set;
    std::vector<os::ipc::connection> ways;
    const auto starts = [&](std::vector<std::string> command, std::ranges::input_range auto&& words, stdio input) {
        spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
        how.args.append_range(words);
        if (home) how.env.emplace_back(luban::kHome, *home);
        for (const auto& [name, value] : set) how.env.emplace_back(name, value);
        how.in  = input;
        how.out = how.err = stdio::inherit;
        auto started = process::spawn(how);
        return started && started->wait().transform([](const auto& s) { return s.success(); }).value_or(false);
    };
    for (auto from = a.begin(); from != a.end();) {
        const auto to = std::find(from, a.end(), ";");
        std::vector<std::string> step {from, to};
        from = to == a.end() ? to : to + 1;
        ++number;
        const auto what = step.at(0);
        const auto word = [&](std::size_t i) { return i < step.size() ? step[i] : std::string{}; };
        bool done = true;
        if (what == "write" || what == "add") {
            std::error_code ignored;
            if (fs::path{word(1)}.has_parent_path()) fs::create_directories(fs::path{word(1)}.parent_path(), ignored);
            std::ofstream{word(1), what == "add" ? std::ios::binary | std::ios::app : std::ios::binary} << word(2);
        } else if (what == "zero") std::ofstream{word(1), std::ios::binary | std::ios::app}.put('\0');
        else if (what == "copy") std::ofstream{word(2), std::ios::binary} << read(word(1));
        else if (what == "without") {
            std::string left;
            for (const auto part : std::views::split(read(word(1)), '\n'))
                if (const std::string_view line{part}; !line.empty() && !line.contains(word(2))) left += std::format("{}\n", line);
            std::ofstream{word(1), std::ios::binary} << left;
        } else if (what == "remove") done = fs::remove_all(word(1)) > 0;
        else if (what == "read") {    // what it is refused is as little to be had as what is not there
            std::error_code why;
            std::print("{}", fs::exists(word(1), why) && std::ifstream{word(1)} ? read(word(1)) : "nothing\n");
        }
        else if (what == "list") {
            std::vector<std::string> names;
            std::error_code why;
            for (fs::directory_iterator it {word(1), why}, end; !why && it != end; it.increment(why)) names.push_back(it->path().filename().string());
            std::ranges::sort(names);
            for (const auto& n : names) std::println("{}", n);
        } else if (what == "deep") {    // so many directories, each in the one before it: deeper than a name says
            const auto here = std::string{luban::plain(fs::current_path().string())};
            const auto at   = kal::fs::locate(here.data(), here.size());
            const auto rest = at.rest < here.size() ? std::string_view{here}.substr(at.rest) : std::string_view{"."};
            kal_dir    in {}, next {};
            done = kal_fs_open_dir(at.base, rest.data(), rest.size(), &in) == kal_ok;
            for (int i = 0; done && i < std::stoi(word(1)); ++i) {
                done = kal_fs_mkdir(in, "d", 1) == kal_ok && kal_fs_open_dir(in, "d", 1, &next) == kal_ok;
                kal::fs::close(std::exchange(in, next));
            }
            kal::fs::close(in);
        } else if (what == "at-home") {    // a file beneath the home the program is told of: read, or with these words written
            const auto file = fs::path{os::env::get("HOME").value_or(os::env::get("USERPROFILE").value_or("nowhere"))} / word(1);
            std::error_code why;
            if (step.size() > 2) std::ofstream{file, std::ios::binary} << word(2);
            else std::print("{}", fs::exists(file, why) && std::ifstream{file} ? read(file) : "nothing\n");
        } else if (what == "where") std::println("{}", luban::plain(fs::current_path().string()));
        else if (what == "say") std::ofstream{word(1)} << ".";
        else if (what == "date") std::println("{}", std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()));
        else if (what == "variable") std::println("{}", os::env::get(word(1)).value_or("unset"));
        else if (what == "sends-many") std::println("{}", sent_through(os::env::get("https_proxy").value_or(""), word(1), std::string(std::stoul(word(2)), 'm')));
        else if (what == "sends") std::println("{}", sent_through(os::env::get("https_proxy").value_or(""), word(1), word(2)));
        else if (what == "holds") {
            for (int i = std::stoi(word(2)); i > 0; --i)
                if (auto one = tunnel_through(os::env::get("https_proxy").value_or(""), word(1))) ways.push_back(std::move(*one));
            std::println("{}", ways.size());
        } else if (what == "knocks") {
            int refused = 0;
            for (int i = std::stoi(word(1)); i > 0; --i) refused += sent_through(os::env::get("https_proxy").value_or(""), std::format("{}.test", i), "x").contains(" 403 ");
            std::println("{}", refused);
        } else if (what == "serves") {
            auto at = os::net::loopback_listener::listen();
            done = at.has_value();
            if (done) std::ofstream{word(1)} << at->port();
            if (auto one = done ? at->accept() : std::unexpected(os::error{})) static_cast<void>(one->write("served"));
            else done = false;
        } else if (what == "echoes") {
            // Takes so many connections at port 4430 of every address it has, once the file says so, and tells who each is from.
            kal_endpoint all {};
            all.addr_len = 4, all.port = 4430;
            const auto at = kal::conn::listen(kal::conn::stream, kal::conn::at(all));
            done = at.e == kal_ok;
            if (done) std::ofstream{word(1)} << "there";
            for (int i = done ? std::stoi(word(2)) : 0; i > 0; --i) {
                const auto one = kal::conn::accept(at.l);
                if (one.e != kal_ok) break;
                const auto from = kal::conn::peer(one.c).ep;
                std::println("{}.{}.{}.{}", from.addr[0], from.addr[1], from.addr[2], from.addr[3]);
                std::fflush(nullptr);
                std::array<char, 4096> piece;
                for (kal_intptr n = 0; (n = kal_stream_read(kal::conn::stream_of(one.c), piece.data(), piece.size())) > 0;)
                    if (kal_stream_write(kal::conn::stream_of(one.c), piece.data(), static_cast<std::size_t>(n)) != n) break;
                kal::conn::close(one.c);
            }
        } else if (what == "hears" || what == "tells") {
            // A datagram at port 7412: one that comes, from anybody; or one to the address that is said.
            kal_endpoint at {};
            at.addr_len = 4, at.port = 7412;
            const auto mine = what == "hears" ? kal::datagram::open(at) : kal::datagram::open();
            done = mine.e == kal_ok;
            if (what == "tells") {
                const char* from = step.at(1).data();
                for (auto& n : std::span{at.addr}.first<4>()) from = std::from_chars(from, step[1].data() + step[1].size(), n).ptr + 1;
                std::println("{}", done && kal::datagram::send_to(mine.d, step.at(2).data(), step[2].size(), at) == static_cast<kal_intptr>(step[2].size()) ? "told" : "not told");
            } else if (done) {
                std::ofstream{word(1)} << "there";
                std::array<char, 64> bytes;
                const auto came = kal::datagram::recv_from(mine.d, bytes.data(), bytes.size());
                std::println("{} from {}.{}.{}.{}", std::string_view{bytes.data(), static_cast<std::size_t>(std::max<kal_intptr>(came.n, 0))}, came.from.addr[0], came.from.addr[1], came.from.addr[2], came.from.addr[3]);
            }
        } else if (what == "asks") {
            std::uint16_t port = 0;
            const auto text = word(1);
            std::from_chars(text.data(), text.data() + text.size(), port);
            auto one = os::net::connect_loopback(port);
            std::println("{}", one ? one->read().value_or("") : "nobody");
        }
        else if (what == "begins") {    // luban, which goes on beside the next steps once it has said something
            const auto command = luban_command();
            spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
            how.args.append_range(step | std::views::drop(1));
            how.out = stdio::pipe;
            auto one = process::spawn(how);
            done = one.has_value() && one->read_output_for(30s).has_value();
            if (one) static_cast<void>(new process(std::move(*one)));    // it ends with the run
        }
        else if (what == "await") done = eventually([&] { return fs::exists(word(1)); }, 60s);
        else if (what == "home") home = word(1);
        else if (what == "link") {
            std::error_code why;
            fs::create_directory_symlink(word(1), word(2), why);
            done = !why;
        } else if (what == "enter") {
            std::error_code ignored;
            fs::current_path(word(1), ignored);
        } else if (what == "set") set.emplace_back(word(1), word(2));
        else if (what == "walks") {
            const auto look = [&](this auto&& self, const fs::path& at, int depth) -> void {
                std::error_code why;
                std::vector<fs::path> names;
                for (fs::directory_iterator it {at, why}, end; !why && it != end; it.increment(why)) names.push_back(it->path());
                std::ofstream{at / ("mark-" + word(1))} << ".";
                for (const auto& one : names) {
                    if (fs::is_directory(one, why)) {
                        if (depth < 7) self(one, depth + 1);
                    } else if (std::string line; !one.filename().string().starts_with("mark-") && std::getline(std::ifstream{one, std::ios::binary}, line) && line.starts_with("w:"))
                        std::println("{} {}", word(1), line);
                }
            };
            for (const auto& at : step | std::views::drop(2)) look(at, 0);
        } else if (what == "git" || what == "luban" || what == "tries" || what == "answered") {
            done = starts(what == "git" ? std::vector<std::string>{"git"} : luban_command(), step | std::views::drop(1), what == "answered" ? stdio::inherit : stdio::null) || what == "tries";
        } else if (what == "xlings") {
            auto peer = os::channel::endpoint::connect("/run/xlings", "broker");
            const auto in = os::channel::stream::standard(0), out = os::channel::stream::standard(1), err = os::channel::stream::standard(2);
            const os::channel::stream* const streams[] = {&in, &out, &err};
            std::fflush(nullptr);
            // As the system's xlings asks: at a terminal it says so, and holds it raw until it is answered.
            const bool at_a_terminal = os::terminal::interactive(os::terminal::stream::in);
            if (!peer || !peer->send(Json{{"op", "run"}, {"argv", step | std::views::drop(1) | std::ranges::to<std::vector>()}, {"tty", at_a_terminal}}.dump(), {}, streams)) return number;
            std::optional<os::terminal::raw_mode> raw;
            if (at_a_terminal)
                if (auto entered = os::terminal::raw_mode::enter({.pass_output = true})) raw.emplace(std::move(*entered));
            const auto said = peer->receive();
            raw.reset();
            const auto json = said ? luban::read_json(said->bytes) : Json{};
            std::println("ended with {} {}", json.value("exit", -1), json.value("error", std::string{}));
        } else if (what == "swaps") {
            const auto this_run = fs::path{os::env::get("LUBAN_OUTSIDE").value_or("")}.parent_path().filename().string();
            const std::jthread other {[name = word(1), link = word(2)](std::stop_token ends) {
                std::error_code ignored;
                while (!ends.stop_requested())
                    for (const auto& [a, b] : {std::pair{name, name + ".aside"}, {link, name}, {name, link}, {name + ".aside", name}}) fs::rename(a, b, ignored);
            }};
            auto words = step | std::views::drop(3) | std::ranges::to<std::vector>();
            std::ranges::replace(words, "@", this_run);
            for (int i = 0; i < 60; ++i) static_cast<void>(starts(luban_command(), words, stdio::null));
        } else done = false;
        std::fflush(nullptr);
        if (!done) return std::println(std::cerr, "step {} was not done: {}", number, what), number;
    }
    return 0;
}};

// ── a home, and the luban of it ──────────────────────────────────────

struct Said {
    int         status { -1 };
    std::string out, err;
};

class Luban {
public:
    std::shared_ptr<const Scratch> scratch {std::make_shared<Scratch>()};
    luban::Home home {scratch->at / "home"};
    fs::path  here {scratch->at / "work"};    // where its commands are given

    Luban() {
        fs::create_directories(home.root);
        fs::create_directories(here);
    }
    ~Luban() {
        for (const auto& [id, r] : runs(false)) static_cast<void>((*this)({"stop", "--now", std::to_string(id)}));
        // Whatever a case did: what luban made there is what `setup --remove` takes away. A file may be the case's own.
        std::error_code none;
        for (const auto& one : fs::directory_iterator{home.root, none})
            if (const auto name = one.path().filename().string(); one.is_directory(none) || name.ends_with(".json"))
                expect(std::ranges::contains(luban::kInHome, name)) << name << "is no name of luban's";
    }

    spawn_options how(std::vector<std::string> words, std::vector<std::string> command = luban_command()) const {
        spawn_options o {.program = command.front(), .args = {command.begin() + 1, command.end()}};
        o.args.append_range(words);
        o.cwd = here;
        o.env = {{"LUBAN_HOME", home.root.string()}, {"LUBAN_OUTSIDE", std::nullopt}, {"LUBAN_SYSTEMS", std::nullopt}, {"RUN_TEST", "given"}, {std::string{luban::kPrograms}, programs()}};
        for (const auto& [name, value] : of_nobody()) o.env.emplace_back(name, value);
        read_by_a_person(o.env);
        for (const auto& [name, value] : more) o.env.emplace_back(name, value);
        return o;
    }
    // The first that needs a Linux of luban's own, on a system that is none, fetches it: that takes as long as the network does.
    Said operator()(std::vector<std::string> words, std::string_view input = {}) const {
        auto done = os::process::run(how(std::move(words)), os::process::bounds{.hard = 240s}, input);
        expect(fatal(done.has_value())) << (done ? "" : done.error().message());
        expect(fatal(!done->timed_out)) << "it did not end: " << done->out << done->err << how_it_stands();
        return {done->status.shell_code(), done->out, done->err};
    }
    // What is written down of its runs and what its services said last, for a case that waited for it in vain: from the files, for
    // luban itself may be what does not answer.
    std::string how_it_stands() const {
        std::string out;
        const auto  end_of = [](const std::string& text) { return text.substr(text.size() - std::min(text.size(), 3000uz)); };
        std::error_code none;
        for (fs::directory_iterator it {home.runs(), none}, end; !none && it != end; it.increment(none)) {
            const auto record = Json::parse(read(it->path() / "run.json"), nullptr, false);
            if (record.is_object()) out += std::format("\nrun {}: {}, ending {}", it->path().filename().string(), record.value("state", ""), read(it->path() / "ending.json"));
        }
        for (fs::directory_iterator it {home.root / "log", none}, end; !none && it != end; it.increment(none)) out += std::format("\n--- {}\n{}", it->path().filename().string(), end_of(read(it->path())));
        return out + "\n--- journal\n" + end_of(read(home.journal()));
    }
    // `luban run` in the background; its number once it is known.
    process start(std::vector<std::string> options, std::vector<std::string> program, RunId& id, const fs::path& at = {}) const {
        const auto before = runs(true);
        std::vector<std::string> words {"run"};
        words.append_range(options);
        words.push_back("--");
        words.append_range(program);
        auto o = how(std::move(words));
        o.in = o.out = o.err = stdio::null;
        o.own_unit = true;
        if (!at.empty()) o.cwd = at;
        auto started = process::spawn(o);
        expect(fatal(started.has_value())) << (started ? "" : started.error().message());
        const bool known = eventually([&] {
            for (const auto& [n, r] : runs(true))
                if (!before.contains(n) && r.state == State::running && !r.parent) id = n;
            return id != 0;
        }, 60s);    // a run is prepared as long as its branch takes to make
        expect(fatal(known)) << "no run was seen: " << (*this)({"ps", "--all"}).out << read(home.journal());
        return std::move(*started);
    }
    Json listed(bool all) const {
        const auto said = all ? (*this)({"ps", "--all", "--json"}) : (*this)({"ps", "--json"});
        auto json = Json::parse(said.out, nullptr, false);
        expect(fatal(json.is_array())) << said.out << said.err;
        return json;
    }
    std::map<RunId, Record> runs(bool all) const {
        std::map<RunId, Record> out;
        for (const auto& one : listed(all)) {
            const auto r = luban::read_record(one);
            expect(fatal(r.has_value())) << one.dump() << (r ? "" : r.error());
            if (r) out.emplace(r->id, *r);
        }
        return out;
    }
    Record of(RunId id) const {
        const auto all = runs(true);
        expect(fatal(all.contains(id))) << id;
        return all.at(id);
    }
    // The number of the program that is one of luban's services, as luban-init tells it; 0 where none runs.
    std::uint64_t service(std::string_view name) const {
        const auto said = (*this)({"services", "--json"});
        const auto all  = Json::parse(said.out, nullptr, false);
        for (const auto& one : all.is_array() ? all : Json::array())
            if (one.value("name", std::string{}) == name && one.value("running", false)) return one.value("program", std::uint64_t{0});
        return 0;
    }
    // Ends it as nobody asks to be ended.
    std::uint64_t end(std::string_view name) const {
        const auto number = service(name);
        expect(fatal(ne(number, std::uint64_t{0}))) << name;
        end_abruptly(std::to_string(number));
        return number;
    }
    // Ends luban-init itself, and with it every service.
    void end_services() const {
        const auto text = read(home.bus() / "init");
        expect(fatal(!text.empty()));
        end_abruptly(text);
    }

    // Its commands are given by a person whose home directory is that one.
    void lives_in(const fs::path& itself) {
        fs::create_directories(itself);
        more = {{"HOME", itself.string()}, {"USERPROFILE", itself.string()}, {"XLINGS_HOME", ""}};
        // The loader's cache is found by the home directory where nothing else says where it is.
        if (const auto cache = luban::loaders_cache(luban::plain(os::env::get("HOME").value_or(""))); !cache.empty()) more.emplace_back(luban::kLoadersCache, cache);
    }

    std::vector<std::pair<std::string, std::string>> more;
};

bool ended(const Luban& luban, RunId id) { return eventually([&] { return luban.of(id).state == State::ended; }); }
bool whole(const Record& r) { return r.belonging != "grouped"; }

std::vector<std::string> lines(const std::string& text) {
    return text | std::views::split('\n') | std::views::transform([](auto part) { return std::string{std::string_view{part}}; })
         | std::views::filter([](const auto& l) { return !l.empty(); }) | std::ranges::to<std::vector<std::string>>();
}

// A Linux of the run's own.
constexpr std::string_view kOnALinux = "[has]\nkernel = \"linux\"\n";

// Where nothing can make a machine here, what is missing; where something else fails, the case does. It is asked in a home
// that is no case's: the programs that serve one have the variables of whoever came first.
void have_machines() {
    static const std::string without = []() -> std::string {
        const Luban me;
        write(me.home.environments() / "machine-here.toml", kOnALinux);
        auto words = agent("exit", {"0"});
        words.insert(words.begin(), {"run", "--in", "machine-here", "--"});
        auto how = me.how(words);
        how.cwd = me.here;
        const auto done = os::process::run(how, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        if (done->status.success()) return {};
        for (const std::string_view missing : {"has no Linux kernel", "needs mvm", "needs a processors' provider", "needs a loader", "cannot be given the loader", "cannot be made", "/dev/kvm"})
            for (const auto& line : lines(done->err))
                if (line.contains(missing)) return line;
        expect(fatal(false)) << "a machine does not run here: " << done->err;
        return done->err;
    }();
    if (without.empty()) return;
    if (std::getenv("LUBAN_E2E_MACHINE")) expect(fatal(false)) << without;
    else skip(without);
}

// What luban can do here, as it says itself: the loader it is started by may be another than that of this program. It is asked once, in a home
// that is no case's.
struct Can {
    bool names { false }, held { false }, images { false }, memory { false };    // `held`: to what it is given
    bool apart { false };                                                       // what is written to a directory can stay beside it
};
const Can& can() {
    static const Can known = [] {
        const Luban me;
        const auto  said = me({"setup", "--check", "--json"});
        const auto  all  = Json::parse(said.out, nullptr, false);
        expect(fatal(all.is_object() && all.contains("abilities"))) << said.out << said.err;
        const auto there = [&](std::string_view name) { return std::ranges::any_of(all["abilities"], [&](const Json& a) { return a.value("name", std::string{}) == name && a.value("there", false); }); };
        return Can{.names = there("names"), .held = there("confined"), .images = there("images"), .memory = there("memory"), .apart = (volume_says(me.home.root) & kal::fs::apart.bits) != 0};
    }();
    return known;
}

// Whether this system starts a file whose first line says what reads it.
bool starts_scripts() {
    static const bool does = [] {
        const Scratch here;
        write(here.at / "script", "#!/bin/sh\nexit 3\n");
        static_cast<void>(os::fs::set_executable(here.at / "script", true));
        const auto ended = os::process::run({.program = (here.at / "script").string()}, os::process::bounds{.hard = 30s});
        return ended && ended->status.shell_code() == 3;
    }();
    return does;
}
// A step of a held program's that makes a link, where the system lets it make none.
bool no_link(const std::string& said) { return said.contains("was not done: link"); }

// What a case is about: that a program finds what is given and nothing else, as in a system, or that it is held to that as well.
enum class About { finding, holding };

// A person with a home of their own, for the cases of runs that have nothing but what is named: skipped where that cannot be had.
struct Person : Luban {
    fs::path itself  = scratch->at / "person";
    fs::path project = here / "app";
    bool     held { false };       // whether a program is held to what it finds
    bool     by_name { false };    // whether it finds each directory at the name it was given under, and not only where that lies

    explicit Person(About about = About::holding) {
        held    = can().held;
        by_name = can().names;
        if (!held && about == About::holding) skip("nothing here holds a program to what it is given");
        if (!held && !by_name) skip("nothing here gives a program a root of its own");
        write(itself / "notes/one", "a note\n");
        write(itself / ".ssh/id", "a key\n");
        write(itself / ".gitconfig", "[user]\n\tname = me\n");
        write(project / "file", "original\n");
        lives_in(itself);
    }
    // An environment the person has written.
    void defines(std::string_view name, std::string_view text) const { write(home.environments() / std::format("{}.toml", name), text); }

    // An agent that does these steps in the project, and what it said.
    Said does(std::vector<std::string> options, std::vector<std::string> steps, const fs::path& at = {}) const {
        auto words = agent("does", std::move(steps));
        options.insert(options.begin(), "run");
        options.push_back("--");
        words.insert_range(words.begin(), options);
        auto o = how(words);
        o.cwd = at.empty() ? project : at;
        const auto done = os::process::run(o, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value()));
        return {done->status.shell_code(), done->out, done->err};
    }
    // An agent's own beside a login that is written, and what is only read in a project.
    void needs_parts() const {
        if (!luban::subos::holds_parts()) skip("a directory that is written is held here with all that is in it");
    }
    // The git of this computer may be one that only starts another, which lies outside of what a run is given.
    void needs_git() const {
        if (does({"--in", "confined"}, {"git", "--version"}).status != 0) skip("the git here does not run in a system's own directories");
    }
    RunId last() const { return runs(true).rbegin()->first; }
};

}  // namespace testing
