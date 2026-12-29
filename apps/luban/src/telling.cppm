// luban.cli.telling: what the commands of the systems have in common: how what goes on is told, and trying whether a system works.
export module luban.cli.telling;

import std;
export import luban.systems;

export namespace luban {

// What is told while something is done: a line for each step, and in one line beneath it how far that is, for whoever looks on.
class Telling {
public:
    explicit Telling(bool json);
    ~Telling() { clear(); }
    Telling(const Telling&) = delete;
    void operator()(const Progress& p);

private:
    void clear();
    bool                                  json_, live_, begun_ { false };
    std::chrono::steady_clock::time_point last_ {};
};

// Whether something runs in it, as every run does: with nothing else, and what it writes goes with it.
std::expected<void, Problems> tried(const Home& home, const std::string& name);

}  // namespace luban

module :private;

import luban.home.programs;
import luban.ipc.client;
import mcpplibs.os.process;
import mcpplibs.os.terminal;

namespace luban {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

Telling::Telling(bool json) : json_(json), live_(!json && os::terminal::interactive(os::terminal::stream::err) && os::terminal::sequences(os::terminal::stream::err)) {}

void Telling::operator()(const Progress& p) {
    if (json_) return;
    if (p.kind == Progress::Kind::detail) {
        const auto now = std::chrono::steady_clock::now();
        if (!live_ || now - last_ < std::chrono::milliseconds{100}) return;
        last_ = now;
        const auto width = os::terminal::size(os::terminal::stream::err).value_or(os::terminal::dimensions{80, 24}).columns;
        const auto part  = p.part >= 0 ? std::format("{:3.0f}%  ", p.part * 100) : std::string{};
        std::print(std::cerr, "\r\x1b[K    {}{}", part, in_short(legible(p.text), width > 20 ? width - 12 : 8));
        std::cerr.flush();
        begun_ = true;
        return;
    }
    clear();
    std::println(std::cerr, "{}{}", p.kind == Progress::Kind::note ? "note: " : "  ", legible(p.text));
}

void Telling::clear() {
    if (std::exchange(begun_, false)) std::print(std::cerr, "\r\x1b[K"), std::cerr.flush();
}

std::expected<void, Problems> tried(const Home& home, const std::string& name) {
    const auto no   = [&](std::string why) { return std::unexpected(Problems{{std::format("a run in {}", name), std::move(why), {}}}); };
    const auto file = home.systems() / std::format("trial-of-{}.toml", name);
    // Whose systems an older luban made has none of this one's yet.
    std::error_code none;
    fs::create_directories(home.systems(), none);
    if (const auto done = write_file(file, std::format("[has]\nbase = \"{}\"\n[keeps]\nchanges = \"discard\"\n", name)); !done) return no(done.error());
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
        if (!line.empty() && !line.starts_with("luban: nothing was started")) said += std::format("{}{}", said.empty() ? ": " : "; ", legible(line));
    }
    return no(std::format("ended with {}{}", ended->status.shell_code(), said));
}

}  // namespace luban
