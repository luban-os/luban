// luban.cli.telling: what the commands of the systems have in common: how what goes on is told, and trying whether a system works.
export module luban.cli.telling;

import std;
export import luban.systems;

export namespace luban {

// What is told while something is done: a line for each step, and in one line beneath it how far that is, for whoever looks on; or all
// of it for a program that reads each step.
class Telling {
public:
    Telling();
    ~Telling() { clear(); }
    Telling(const Telling&) = delete;
    void operator()(const Progress& p);

private:
    void clear();
    bool                                  silent_, live_, begun_ { false }, stepped_ { false };    // the first: a program wants nothing but the answer
    std::chrono::steady_clock::time_point last_ {};
};

// Whether something runs in it, as every run does: with nothing else, and what it writes goes with it.
std::expected<void, Problems> tried(const Home& home, const std::string& name);

}  // namespace luban

module :private;

import luban.home.programs;
import luban.provision.places;
import luban.ipc.client;
import luban.cli.output;
import mcpplibs.os.process;
import openkal.fs;

namespace luban {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

Telling::Telling() : silent_(a_program_reads() && !each_step_is_read()), live_(each_step_is_read() || (!silent_ && a_person_looks_on())) {}

void Telling::operator()(const Progress& p) {
    if (silent_) return;
    if (p.held_up && !live_) return noted(p.text);
    // For a program every share is of a step: what is told before the first one is that itself.
    if (p.kind == Progress::Kind::detail && (stepped_ || !each_step_is_read())) {
        const auto now = std::chrono::steady_clock::now();
        if (!live_ || now - last_ < std::chrono::milliseconds{100}) return;
        last_ = now;
        waits(p.text, p.part, p.counted);
        begun_ = true;
        return;
    }
    clear();
    if (p.kind == Progress::Kind::note) return noted(p.text);
    stepped_ = true;
    step(p.text);
}

void Telling::clear() {
    if (std::exchange(begun_, false)) waited();
}

std::expected<void, Problems> tried(const Home& home, const std::string& name) {
    const auto no   = [&](std::string why) { return std::unexpected(Problems{{std::format("a run in {}", name), std::move(why), {}}}); };
    const auto file = home.systems() / std::format("trial-of-{}.toml", name);
    // Whose systems an older luban made has none of this one's yet.
    std::error_code none;
    fs::create_directories(home.systems(), none);
    // Without a trace. Where nothing is kept apart it is tried in the system as it is, and what is asked writes nothing.
    const auto             at   = open_directory(plain(home.systems().string()));
    const std::string_view kept = at.valid() && kal::fs::has(kal_dir{static_cast<std::uintptr_t>(at.value())}, kal::fs::apart) ? "[keeps]\nchanges = \"discard\"\n" : "";
    if (const auto done = write_file(file, std::format("like = \"system\"\n[has]\nbase = \"{}\"\n{}", name, kept)); !done) return no(done.error());
    const auto command = command_of(Part::luban, {"run", "--in", file.string(), "--", "/bin/sh", "-c", "test -r /etc/passwd && test -d /usr/bin"});
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.cwd = home.root;
    how.env = {{std::string{kOutside}, std::nullopt}};
    const auto ended = os::process::run(how, os::process::bounds{.hard = std::chrono::minutes{2}});
    fs::remove(file, none);
    if (!ended) return no(ended.error().message());
    if (ended->timed_out) return no("did not end");
    if (ended->status.success()) return {};
    // What luban says of a run that did not begin is its reasons, beneath a line that says so.
    std::string said;
    for (const auto part : ended->err | std::views::split('\n')) {
        std::string_view line {part};
        line.remove_prefix(std::min(line.find_first_not_of(' '), line.size()));
        if (!line.empty() && !line.contains("nothing was started")) said += std::format("{}{}", said.empty() ? ": " : "; ", legible(line));
    }
    return no(std::format("ended with {}{}", ended->status.shell_code(), said));
}

}  // namespace luban
