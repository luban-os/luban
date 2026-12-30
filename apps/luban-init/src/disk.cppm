// luban.init.disk: a Linux with a disk of its own, from its inside (luban.machine). The disk begins with nothing in it: it is prepared
// before the first program there starts, and again where luban brings a newer xlings. Its user has a home there, with a luban of
// their own: the one outside, as it is given to the machine.
export module luban.init.disk;

import std;
export import luban.init.system;

export namespace luban {

// Where a program there finds others by their names.
std::string finds_on_the_disk(const User& user);
// A program and its words as they are started: as they are, or, where the disk is not prepared, by `prepared`.
std::pair<std::string, std::vector<std::string>> on_the_disk(const User& user, std::string path, std::vector<std::string> words);
// Prepares the disk, says so to whoever waits, and is then the program its words name; the status is that one's.
int prepared(std::vector<std::string> words);
// The machine's first program: it does nothing, and ends a while after every other has.
int stay();

}  // namespace luban

module :private;

import luban.environment.beginning;
import luban.home;
import luban.ipc.client;
import luban.ipc.protocol;
import mcpplibs.os.channel;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import mcpplibs.os.interrupt;
import mcpplibs.os.process;
import openkal.stream;

namespace luban {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;
using namespace std::chrono_literals;

constexpr auto kNobody = 60s;    // without another program, before the machine ends

// What it is prepared with, as luban's package has it (luban.machine.kit); and in the home of the user what it was prepared with last.
fs::path begins(std::string_view what) { return fs::path{kGivenToBegin} / what; }
fs::path marked(const std::string& home) { return fs::path{home} / ".luban/prepared"; }
std::string text_of(const fs::path& file) {
    auto text = read_file(file);
    return text && *text ? std::move(**text) : std::string{};
}
bool is_prepared(const std::string& home) {
    const auto with = text_of(begins("xlings/.xlings.json"));
    return !with.empty() && text_of(marked(home)) == with;
}

// One program that prepares it: what it writes is for whoever waits, and is no part of what the program they asked for says.
std::expected<void, Problems> does(std::vector<std::string> words, bool shown = true) {
    const auto errors = os::channel::stream::view(kal_stderr().h);
    os::process::spawn_options how {.program = words.front(), .args = {words.begin() + 1, words.end()}};
    how.cwd        = "/";    // whoever waits is in a project, which has no part in it: xlings would install what is asked for in that
    how.in         = os::process::stdio::null;
    how.err        = os::process::stdio::inherit;
    if (shown) how.out_stream = &errors;
    else how.out = os::process::stdio::null;
    auto started = os::process::process::spawn(how);
    if (!started) return refused(words.front(), started.error().message());
    const auto ended = started->wait();
    if (!ended || !ended->success()) return refused(words | std::views::join_with(' ') | std::ranges::to<std::string>(), std::format("ended with {}", ended ? ended->shell_code() : kFailed));
    return {};
}

std::expected<void, Problems> prepare(const std::string& home) {
    std::error_code why;
    const auto made = [&](const fs::path& what) -> std::expected<void, Problems> {
        if (why) return refused(what.string(), std::format("cannot be made: {}", why.message()));
        return {};
    };
    // The programs a script finds on every Linux.
    const fs::path busybox {"/bin/busybox"};
    fs::create_directories("/bin", why);
    fs::create_directories("/usr", why);
    if (const auto done = os::fs::copy_file(begins("busybox"), busybox); !done) return refused(busybox.string(), done.error().message());
    if (const auto can = os::fs::set_executable(busybox, true); !can) return refused(busybox.string(), can.error().message());
    if (auto done = does({busybox.string(), "--install", "-s", "/bin"}); !done) return done;
    if (!fs::exists(fs::symlink_status("/usr/bin", why))) fs::create_symlink("../bin", "/usr/bin", why);
    if (auto done = made("/usr/bin"); !done) return done;
    const fs::path certificates {"/etc/ssl/certs/ca-certificates.crt"};
    fs::create_directories(certificates.parent_path(), why);
    if (const auto done = os::fs::copy_file(begins("ca-certificates.crt"), certificates); !done) return refused(certificates.string(), done.error().message());
    // What packages are laid out in, which nobody has here later.
    if (const auto root = beginning(Home{.root = fs::path{home} / ".luban", .person_home = home}, std::string{kGivenToBegin}); !root) return std::unexpected(root.error());
    // xlings, by which systems are made, and what those that are not started yet need outside of them.
    // How a person goes on in their own shell, which the first of the two ends with, is not for this one.
    if (auto done = does({begins("xlings/bin/xlings").string(), "self", "install"}, false); !done) return done;
    if (auto done = does({home + "/.xlings/bin/xlings", "install", "-y", "busybox", "ca-certificates", "bwrap"}); !done) return done;
    fs::create_directories(marked(home).parent_path(), why);
    if (const auto written = write_file(marked(home), text_of(begins("xlings/.xlings.json"))); !written) return refused(marked(home).string(), written.error());
    return {};
}

// The programs that run here beside this one and those it was started by; the kernel's own have no command line.
std::size_t others() {
    std::error_code none;
    std::set<std::string> known {"1"};
    for (auto one = fs::read_symlink("/proc/self", none).string(); !one.empty() && known.insert(one).second;) {
        // After the program's name, which is in brackets: its state, and who started it.
        const auto stat = text_of(fs::path{"/proc"} / one / "stat");
        const auto rest = stat.substr(std::min(stat.size(), stat.rfind(')') + 4));
        one = rest.substr(0, rest.find(' '));
    }
    std::size_t n = 0;
    for (fs::directory_iterator it {"/proc", none}, end; !none && it != end; it.increment(none)) {
        const auto name = it->path().filename().string();
        if (known.contains(name) || !std::ranges::all_of(name, [](char c) { return c >= '0' && c <= '9'; })) continue;
        std::ifstream line {it->path() / "cmdline", std::ios::binary};
        if (line.peek() != std::char_traits<char>::eof()) ++n;
    }
    return n;
}

}  // namespace

std::string finds_on_the_disk(const User& user) {
    return std::format("{0}/.xlings/subos/current/bin:{0}/.xlings/bin:{1}:/usr/local/bin:/usr/bin:/bin", user.home, kGivenInSystem);
}

std::pair<std::string, std::vector<std::string>> on_the_disk(const User& user, std::string path, std::vector<std::string> words) {
    // It is found as a shell there would.
    if (!path.contains('/'))
        if (const auto found = os::env::find_executable(path, finds_on_the_disk(user))) path = found->string();
    const bool stays = words.size() == 2 && words.back() == kStay;
    if (stays || is_prepared(user.home)) return {std::move(path), std::move(words)};
    const auto own = std::format("{}/luban-init.oke", kGivenInSystem);
    if (words.empty()) words.push_back(path);
    words.insert_range(words.begin(), std::vector<std::string>{own, std::string{kPrepared}, path});
    return {own, std::move(words)};
}

int prepared(std::vector<std::string> words) {
    const auto home = os::env::get("HOME").value_or("");
    const auto lost = [](std::string_view what, const Problems& why) { return say(what, why), kFailed; };
    if (home.empty() || words.size() < 2) return lost("nothing was started", {{"the disk", "has no home for this user", {}}});
    {
        // Of two that come at once the second finds it done.
        std::error_code none;
        fs::create_directories(marked(home).parent_path(), none);
        const auto only = os::fs::lock::acquire(marked(home).string() + ".lock", os::fs::lock::kind::exclusive, true);
        if (!only) return lost("nothing was started", {{marked(home).string(), only.error().message(), {}}});
        if (!is_prepared(home)) {
            std::println(std::cerr, "luban: the Linux of your systems is prepared; this is done once");
            if (const auto done = prepare(home); !done) return lost("the Linux of your systems is not prepared", done.error());
        }
    }
    os::process::spawn_options how {.program = words[0], .args = {words.begin() + 2, words.end()}};
    how.argv0 = words[1];
    how.in = how.out = how.err = os::process::stdio::inherit;
    // The terminal's requests reach both; this program waits for what the other makes of them.
    static_cast<void>(os::interrupt::requested());
    auto started = os::process::process::spawn(how);
    if (!started) return say("nothing was started", {{words[0], started.error().message(), {}}}), started.error().code == os::errc::not_found ? kNotFound : kNotStarted;
    const std::stop_callback ask {os::interrupt::token(), [&] { started->terminate(); }};
    const auto ended = started->wait();
    return ended ? ended->shell_code() : kFailed;
}

int stay() {
    const auto asked = os::interrupt::token();
    for (auto since = std::chrono::steady_clock::now(); !asked.stop_requested() && std::chrono::steady_clock::now() - since < kNobody;) {
        if (others() != 0) since = std::chrono::steady_clock::now();
        for (int k = 0; k < 20 && !asked.stop_requested(); ++k) std::this_thread::sleep_for(100ms);
    }
    return 0;
}

}  // namespace luban
