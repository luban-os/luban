// luban.home.programs: the programs luban consists of, and how one of them starts another. They lie beside one another, or in one
// file (an okb), images started by the loader that started this one.
export module luban.home.programs;

import std;

export namespace luban {

enum class Part : std::uint8_t {
    luban,    // what a person or an agent types, and the supervisor of the run it waits for
    init,     // the system's side: the first program in an environment and in a machine, and what sees to the services
    service,  // one of the services, by its name
    agent,    // the service of the agents
    aflow     // the engine of an action flow
};

// The file of one: this one, where it holds several programs; else beside this program's, or in a directory `kPrograms` names.
inline constexpr std::string_view kPrograms = "LUBAN_PROGRAMS";
std::string file_of(Part part);
// What it is called: a file of several programs, started by that name, enters that one.
std::string_view name_of(Part part);
// The file of several programs this one is in; empty where each is a file of its own.
std::string in_one_file();
// A name of its own for the file of one, by which that one is entered where the file has several.
std::string file_name_of(Part part);
// The words after a loader's name that start a program of luban's from the file at `at`.
std::vector<std::string> started_from(std::string_view name, const std::string& at);
// The files it is started with: the loader where there is one, and its own.
std::vector<std::string> files_of(Part part);
// How it is started, with these words after its name.
std::vector<std::string> command_of(Part part, std::vector<std::string> words = {});
// The first word of luban for a command of somebody who came from another node (luban.service.nodes.visits). The second is `admin` for
// one that has the place of this system's, and `guest` for any other; the third says who, `dev:lap`, whatever they call themselves.
inline constexpr std::string_view kVisit = "__visit";
// And before a command that is asked for from another node: what that calls this one, by which whoever is there goes on.
inline constexpr std::string_view kAt = "__at";
// The first word of luban-init for a program in an environment made for it alone (luban.init.within).
inline constexpr std::string_view kWithin = "within";

// Where the loader of images keeps what it starts them sooner with (openkal-image, docs/snapshot.md), as it finds
// it by these variables; empty where there is no such directory. `kLoadersCache` names it for one that would not.
inline constexpr std::string_view kLoadersCache = "OKRUN_CACHE";
std::string loaders_cache(const std::string& person);

// Which of a program's variables is the list of directories it finds others in by their names: `PATH`, or on Windows `Path`.
std::optional<std::size_t> path_among(std::span<const std::string> variables);

}  // namespace luban

module :private;

import luban.home;
import mcpplibs.os.env;

namespace luban {

std::optional<std::size_t> path_among(std::span<const std::string> variables) {
    const auto is = [](std::string_view variable, auto&& as) {
        return variable.size() > 4 && variable[4] == '=' && std::ranges::equal(variable.substr(0, 4), std::string_view{"PATH"}, {}, as);
    };
    const auto large = [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - ('a' - 'A')) : c; };
    std::optional<std::size_t> found;
    for (std::size_t i = 0; i < variables.size(); ++i)
        if (is(variables[i], std::identity{})) return i;
        else if (!found && is(variables[i], large)) found = i;
    return found;
}

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

// The loader where there is one, and this program's file.
const std::vector<std::string>& own() {
    static const auto words = os::env::self_command() | std::views::transform([](const auto& w) { return plain(w); }) | std::ranges::to<std::vector<std::string>>();
    return words;
}

}  // namespace

std::string_view name_of(Part part) {
    static constexpr std::string_view names[] = {"luban", "luban-init", "luban-service", "luban-agent", "luban-aflow"};
    return names[static_cast<std::size_t>(part)];
}

std::string file_name_of(Part part) { return std::format("{}{}", name_of(part), fs::path{own().back()}.extension().string()); }

std::string in_one_file() { return own().back().ends_with(".okb") ? own().back() : std::string{}; }

std::vector<std::string> started_from(std::string_view name, const std::string& at) {
    if (!at.ends_with(".okb")) return {at};
    return {std::format("--argv0={}", name), "--", at};
}

std::vector<std::string> files_of(Part part) {
    std::vector<std::string> out;
    if (own().size() > 1) out.push_back(own().front());
    out.push_back(file_of(part));
    return out;
}

std::string file_of(Part part) {
    const fs::path mine {own().back()};
    const auto     name = std::format("{}{}", name_of(part), mine.extension().string());
    if (!in_one_file().empty()) return own().back();
    if (mine.filename() == name) return own().back();
    auto directories = os::env::split_list(os::env::get(kPrograms).value_or(""));
    directories.insert(directories.begin(), mine.parent_path());
    std::error_code none;
    for (const auto& d : directories)
        if (const auto file = d / name; !d.empty() && fs::is_regular_file(file, none)) return plain(file.string());
    return plain((directories.front() / name).string());
}

std::vector<std::string> command_of(Part part, std::vector<std::string> words) {
    std::vector<std::string> out;
    if (own().size() > 1) out.push_back(own().front());
    out.append_range(started_from(name_of(part), file_of(part)));
    std::ranges::move(words, std::back_inserter(out));
    return out;
}

std::string loaders_cache(const std::string& person) {
    const auto in = [](std::string_view name, std::string_view beneath) {
        const auto value = os::env::get(name);
        return value && !value->empty() ? std::format("{}{}", plain(*value), beneath) : std::string{};
    };
    std::error_code ignored;
    for (const auto& at : {in(kLoadersCache, ""), in("XDG_RUNTIME_DIR", "/okrun"), in("XDG_CACHE_HOME", "/okrun"), person + "/.cache/okrun"})
        if (!at.empty() && fs::is_directory(at, ignored)) return at;
    return {};
}

}  // namespace luban
