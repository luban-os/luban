// luban.systems.settled: what a person has settled of how runs are in a system: an environment they write, `environments/<name>.toml` with
// that system as its base. What was settled of it before there were such, beside its files, is said as the words of one.
export module luban.systems.settled;

import std;
export import luban.environment.systems;
export import luban.home;

export namespace luban {

// The file it is written in, whether it is there or not; and whether it is there and is about that system.
std::filesystem::path definition_file(const Home& home, std::string_view system);
bool                  is_defined(const Home& home, std::string_view system);
// The system that is the root of an environment of the person's that has this name, whatever that is.
std::optional<std::string> base_of(const Home& home, std::string_view environment);

// What was settled before, as lines of a definition, and what of it none can say.
struct Before_that {
    std::vector<std::string> has, keeps, files;
    std::vector<std::string> lost;
    bool any() const { return !has.empty() || !keeps.empty() || !files.empty() || !lost.empty(); }
};
Before_that settled_before(const std::string& xlings, const System& system);
Before_that read_settled(const Json& settings, const Json& policy);

// A definition that says of a system what holds without one, with these in it.
std::string as_definition(std::string_view system, const Before_that& before);

}  // namespace luban

module :private;

import luban.environment.definition;

namespace luban {

namespace fs = std::filesystem;

namespace {

Json json_in(const fs::path& file) {
    const auto text = read_file(file);
    auto       json = text && *text ? read_json(**text) : Json::object();
    return json.is_object() ? json : Json::object();
}

std::string word(const Json& of, const char* name) {
    const auto it = of.is_object() ? of.find(name) : of.end();
    return it != of.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

}  // namespace

fs::path definition_file(const Home& home, std::string_view system) { return home.environments() / std::format("{}.toml", system); }

std::optional<std::string> base_of(const Home& home, std::string_view environment) {
    if (environment.empty() || environment.contains('/') || environment.starts_with('.')) return std::nullopt;
    const auto text = read_file(definition_file(home, environment));
    if (!text || !*text) return std::nullopt;
    const auto definition = read_definition(**text, environment);
    return definition ? definition->system() : std::nullopt;
}

bool is_defined(const Home& home, std::string_view system) { return base_of(home, system) == system; }

Before_that read_settled(const Json& settings, const Json& policy) {
    Before_that out;
    if (word(settings, "mode") == "machine") out.has.push_back("kernel = \"linux\"");
    if (const auto persist = word(settings, "persist"); persist == "none") out.keeps.push_back("changes = \"discard\"");
    else if (persist == "home") out.lost.push_back("persist = home: a run keeps all that is written there, or nothing");

    if (policy.empty()) return out;
    const auto isolation = policy.value("isolation", Json::object());
    const auto net       = word(isolation, "net");
    if (const auto proxy = word(isolation, "proxy"); net == "proxy" && !proxy.empty()) out.has.push_back(std::format("proxy = {}", as_toml(proxy)));
    else if (net == "none" || net == "proxy") out.has.push_back("connect = []");
    const auto grants = isolation.is_object() ? isolation.value("grants", Json::array()) : Json::array();
    for (const auto& g : grants) {
        if (!g.is_string()) continue;
        if (g == "gpu") out.has.push_back("devices = [\"gpu\"]");
        else out.lost.push_back(std::format("allow = {}", g.get<std::string>()));
    }
    for (const auto& m : policy.value("mounts", Json::array())) {
        const auto from = word(m, "src"), at = word(m, "dst");
        if (from.empty()) continue;
        out.files.push_back(std::format("{{ at = {}{}{} }}", as_toml(at.empty() ? from : at), at.empty() || at == from ? "" : std::format(", from = {}", as_toml(from)), word(m, "mode") == "ro" ? "" : ", write = true"));
    }
    if (isolation.is_object() && isolation.value("identity", Json{}).is_object()) out.lost.push_back("identity = neutral: whoever is in a system is somebody of its own, and what it says of this computer is not hidden");
    return out;
}

Before_that settled_before(const std::string& xlings, const System& system) {
    // The settings are beside the name a person has for it, the policy where it lies.
    const auto inside = fs::path{system.here("/")}.parent_path().parent_path().parent_path() / "config/subos" / system.name();
    auto settings = json_in(fs::path{xlings} / "config/subos" / system.name() / "machine.json");
    if (settings.empty()) settings = json_in(inside / "machine.json");
    return read_settled(settings, json_in(inside / "policy.json"));
}

std::string as_definition(std::string_view system, const Before_that& before) {
    const auto states = [](const std::vector<std::string>& lines, std::string_view word) { return std::ranges::any_of(lines, [&](const auto& l) { return l.starts_with(word); }); };
    std::string out = std::format("# How runs are in the system {0}: `luban enter {0}`, `luban run {0} -- make`. Without this file\n"
                                  "# they are as it says now. What is of the system itself, its users, its shell, its time, is changed in it.\n"
                                  "like = \"system\"\n\n[has]\nbase = \"{0}\"\n", system);
    const auto line = [&](std::string_view text) { out += std::format("{}\n", text); };
    if (!states(before.has, "connect") && !states(before.has, "proxy")) line("connect = \"all\"               # or the hosts by their names, as [\"github.com\"]");
    for (const auto& l : before.has) line(l);
    if (!states(before.has, "proxy")) line("# proxy = \"http://127.0.0.1:7897\"     the only way out");
    if (!states(before.has, "devices")) line("# devices = [\"gpu\"]");
    if (before.files.empty()) line("# files = [{ at = \"~/notes\" }, { at = \"~/work\", write = true }]     beside the project it is started in");
    else {
        line("files = [");
        for (const auto& f : before.files) line(std::format("    {},", f));
        line("]");
    }
    out += "\n[keeps]\n";
    if (before.keeps.empty()) line("changes = \"keep\"              # or \"discard\": what is written there goes with the run");
    for (const auto& l : before.keeps) line(l);
    out += "\n# [bounds]\n# memory = \"8G\"\n# time = \"2h\"\n";
    if (!before.lost.empty()) {
        out += "\n# Was settled before, and is nothing a run has:\n";
        for (const auto& l : before.lost) line(std::format("# {}", l));
    }
    return out;
}

}  // namespace luban
