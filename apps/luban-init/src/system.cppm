// luban.init.system: who somebody is in a system of the person's. A program there is started by the same user of the kernel as one
// outside; what that user is called, where they are at home and which shell is theirs, the system itself says.
export module luban.init.system;

import std;

export namespace luban {

struct User {
    std::string name, home, shell;
};
// This program's user, as the system has it. One it does not know is written into it, with a home there: `ssh` and `git` ask it who
// they work for.
User user_here(std::string_view called);

// A program's variables with what they say of its user, and of where it starts.
std::vector<std::string> as_user(const User& user, const std::string& work, std::vector<std::string> variables);

}  // namespace luban

module :private;

import luban.home;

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

// What a user can be called there: small letters, digits, `-` and `_`, a letter first.
std::string as_name(std::string_view called) {
    std::string out;
    for (const char c : called) {
        const char small = c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
        if ((small >= 'a' && small <= 'z') || (!out.empty() && ((small >= '0' && small <= '9') || small == '-' || small == '_'))) out += small;
    }
    return out.empty() ? "user" : out;
}

}  // namespace

User user_here(std::string_view called) {
    const auto [user, group] = numbers();
    const auto text = text_of(kUsers);
    std::vector<std::vector<std::string>> all;
    for (const auto& line : split(text, '\n'))
        if (auto entry = split(line, ':'); entry.size() == 7) all.push_back(std::move(entry));
    for (const auto& e : all)
        if (e[2] == user) return {e[0], e[5], e[6].empty() ? "/bin/sh" : e[6]};

    const auto root  = std::ranges::find(all, std::string{"0"}, [](const auto& e) { return e[2]; });
    User       out {.name = as_name(called), .home = {}, .shell = root == all.end() || (*root)[6].empty() ? "/bin/sh" : (*root)[6]};
    while (std::ranges::contains(all, out.name, [](const auto& e) { return e[0]; })) out.name += '-';
    out.home = "/home/" + out.name;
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
    const std::pair<std::string_view, std::string_view> all[] {{"HOME", user.home}, {"USER", user.name}, {"LOGNAME", user.name}, {"SHELL", user.shell}, {"PWD", work}};
    std::erase_if(variables, [&](std::string_view v) { return std::ranges::contains(all | std::views::keys, v.substr(0, v.find('='))); });
    for (const auto& [name, value] : all) variables.push_back(std::format("{}={}", name, value));
    return variables;
}

}  // namespace luban
