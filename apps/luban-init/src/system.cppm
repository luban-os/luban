// luban.init.system: what a program finds in a system of the person's beside its files. Who somebody is there: they are the same user
// of the kernel as outside; what that user is called, where they are at home and which shell is theirs, the system itself says. And
// the way its xlings has to whoever may change it: what it is made of is only read there.
export module luban.init.system;

import std;
export import luban.ipc.client;

export namespace luban {

struct User {
    std::string name, home, shell;
};
// This program's user, as the system has it. One it does not know is written into it as `user`, with a home there, for `ssh` and `git`
// ask it who they work for: what a person is called outside is nothing for a system that may be given away. `home`: where they have it.
User user_here(const std::string& home = {});

// A program's variables with what they say of its user, and of where it starts.
std::vector<std::string> as_user(const User& user, const std::string& work, std::vector<std::string> variables);

// Hears what the system's xlings is asked to change, `install make`, and has `changes` do it with the streams it was asked with. One
// asked at a terminal holds that terminal raw until it is answered, and what is run for it is to have one of its own. The answer is
// what a program would end with, and why where it did nothing. What serves it goes with this program.
struct Changed {
    int         status { 0 };
    std::string why, help;
};
std::expected<void, std::string> hear_changes(std::function<Changed(std::vector<std::string> words, Handles streams, bool at_a_terminal)> changes);

}  // namespace luban

module :private;

import luban.home;
import luban.provision.zone;
import mcpplibs.os.channel;
import openkal.types;

namespace luban {

namespace {

namespace fs = std::filesystem;

constexpr const char *kUsers = "/etc/passwd", *kGroups = "/etc/group";

std::string text_of(const char* file) {
    auto text = read_file(file);
    return text && *text ? std::move(**text) : std::string{};
}

std::vector<std::string> split(std::string_view text, char at) {
    return text | std::views::split(at) | std::views::transform([](auto&& part) { return std::string{std::string_view{part}}; }) | std::ranges::to<std::vector>();
}

void add_line(const char* file, const std::string& line) {
    const auto text = text_of(file);
    static_cast<void>(write_file(file, std::format("{}{}{}", text, text.empty() || text.ends_with('\n') ? "" : "\n", line)));
}

// Its numbers, of which the kernel has several of each and the second is meant: whom it acts as.
std::pair<std::string, std::string> numbers() {
    std::pair<std::string, std::string> out;
    for (const auto& line : split(text_of("/proc/self/status"), '\n')) {
        const auto words = split(line, '\t');
        if (words.size() > 2 && words[0] == "Uid:") out.first = words[2];
        if (words.size() > 2 && words[0] == "Gid:") out.second = words[2];
    }
    return out;
}

}  // namespace

User user_here(const std::string& home) {
    const auto [user, group] = numbers();
    const auto text = text_of(kUsers);
    std::vector<std::vector<std::string>> all;
    for (const auto& line : split(text, '\n'))
        if (auto entry = split(line, ':'); entry.size() == 7) all.push_back(std::move(entry));
    for (const auto& e : all)
        if (e[2] == user) return {e[0], e[5], e[6].empty() ? "/bin/sh" : e[6]};

    const auto root  = std::ranges::find(all, std::string{"0"}, [](const auto& e) { return e[2]; });
    User       out {.name = "user", .home = {}, .shell = root == all.end() || (*root)[6].empty() ? "/bin/sh" : (*root)[6]};
    while (std::ranges::contains(all, out.name, [](const auto& e) { return e[0]; })) out.name += '-';
    out.home = home.empty() ? "/home/" + out.name : home;
    if (user.empty()) return out;
    // Two runs that begin at once find each other's line, or write the same.
    const auto entry = std::format("{}:x:{}:{}::{}:{}\n", out.name, user, group, out.home, out.shell);
    add_line(kUsers, entry);
    if (const auto groups = split(text_of(kGroups), '\n'); std::ranges::none_of(groups, [&](const auto& line) { const auto g = split(line, ':'); return g.size() > 2 && g[2] == group; }))
        add_line(kGroups, std::format("{}:x:{}:\n", out.name, group));
    std::error_code none;
    fs::create_directories(out.home, none);
    return out;
}

std::vector<std::string> as_user(const User& user, const std::string& work, std::vector<std::string> variables) {
    // The zone of the person outside, where the system says none itself.
    if (const auto zone = std::ranges::find_if(variables, [](const std::string& v) { return v.starts_with(kZone); }); zone != variables.end()) {
        std::error_code none;
        const bool said = std::ranges::any_of(variables, [](const std::string& v) { return v.starts_with("TZ="); });    // its environment names it
        if (said || fs::exists("/etc/localtime", none)) variables.erase(zone);
        else *zone = "TZ" + zone->substr(kZone.size());
    }
    const std::pair<std::string_view, std::string_view> all[] {{"HOME", user.home}, {"USER", user.name}, {"LOGNAME", user.name}, {"SHELL", user.shell}, {"PWD", work}};
    std::erase_if(variables, [&](std::string_view v) { return std::ranges::contains(all | std::views::keys, v.substr(0, v.find('='))); });
    for (const auto& [name, value] : all) variables.push_back(std::format("{}={}", name, value));
    // What xlings has for this user alone, a project's programs with it, comes before the system's.
    for (auto& v : variables)
        if (v.starts_with("PATH=")) v.insert(5, user.home + "/.xlings/subos/current/bin:");
    return variables;
}

// As xlings asks (luban-os/base, luban.subos.broker): a message with `argv` and the three streams at this name, and one with `exit`
// back when it is done.
std::expected<void, std::string> hear_changes(std::function<Changed(std::vector<std::string>, Handles, bool)> changes) {
    namespace channel = mcpplibs::os::channel;
    const fs::path  at {"/run/xlings"};
    std::error_code none;
    fs::create_directories(at, none);
    auto heard = channel::listener::listen(at, "broker");
    if (!heard) return std::unexpected(heard.error().message());
    std::thread([changes = std::move(changes), heard = std::move(*heard)]() mutable {
        for (;;) {
            auto one = heard.accept();
            if (!one) return;
            std::thread([&changes, one = std::move(*one)]() mutable {
                const auto asked = one.receive();
                if (!asked) return;
                const auto with = read_json(asked->bytes);
                Changed    done {.status = kFailed, .why = "what was asked does not read"};
                if (with.is_object() && with.value("op", "") == "run" && asked->streams.size() == 3) {
                    Handles streams;
                    for (const auto& s : asked->streams) streams.push_back(Handle::lent(static_cast<std::intptr_t>(s.handle()), kal::kind::stream));
                    done = changes(with.value("argv", std::vector<std::string>{}), std::move(streams), with.value("tty", false));
                }
                Json said {{"exit", done.status}};
                if (!done.why.empty()) said["error"] = done.why, said["hint"] = done.help;
                static_cast<void>(one.send(said.dump(-1, ' ', false, Json::error_handler_t::replace)));
                static_cast<void>(one.receive());    // until it has read that and gone
            }).detach();
        }
    }).detach();
    return {};
}

}  // namespace luban
