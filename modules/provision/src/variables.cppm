// luban.provision.variables: what a program in a run is told by the variables it is started with, where its environment gives
// only what it names. The run's program and whatever luban starts to look at the run's files are told the same.
export module luban.provision.variables;

import std;
export import luban.home;
export import luban.run.record;

export namespace luban {

// No key it was not said to need, no name of a place that is not there; what was kept back is noted.
std::vector<std::string> told(const Home& home, const Record& record, std::vector<std::string> variables, Problems& notes);
// Where no directory is shown at another name: what names the person's home and the place for temporary files says where those of
// the run lie. `where`: of a name of the run's, the path there.
std::vector<std::string> as_it_lies(std::vector<std::string> variables, const std::function<std::string(std::string_view)>& where);
// There, too, a program finds beside its loader what gives each device, as anybody does: it is led to nobody for one that is not among
// those the run `has`.
std::vector<std::string> without_others(std::vector<std::string> variables, std::span<const std::string> has);

}  // namespace luban

module :private;

import luban.environment.contents;
import luban.environment.systems;
import luban.home.devices;
import luban.home.finding;
import luban.run.reports;
import luban.provision.proxy;
import luban.provision.zone;
import mcpplibs.os.env;

namespace luban {

namespace {

// Whether a variable is called as those are that hold a key.
bool holds_a_key(std::string_view variable) {
    const auto name = variable.substr(0, variable.find('=')) | std::views::transform([](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - ('a' - 'A')) : c; })
                    | std::ranges::to<std::string>();
    return std::ranges::any_of(std::initializer_list<std::string_view>{"TOKEN", "SECRET", "PASSWORD", "PASSWD", "CREDENTIAL", "API_KEY", "APIKEY", "ACCESS_KEY", "PRIVATE_KEY"},
                               [&](std::string_view part) { return name.contains(part); });
}

// A system has names and words of its own: of the person's variables those are passed that say what terminal they are at, how the
// network is reached, and what is named.
std::vector<std::string> as_in(const Home& home, const std::string& system, const Record& record, std::vector<std::string> variables) {
    static constexpr std::string_view passed[] = {"TERM", "COLORTERM", "NO_COLOR", kOutside, kKeepsReports, kResources, "HTTPS_PROXY", "HTTP_PROXY", "ALL_PROXY", "NO_PROXY", "https_proxy", "http_proxy", "all_proxy", "no_proxy"};
    const auto tz   = std::ranges::find_if(variables, [](const std::string& v) { return v.starts_with("TZ="); });
    const auto zone = zone_rule(tz == variables.end() ? std::string_view{} : std::string_view{*tz}.substr(3));
    std::erase_if(variables, [&](const std::string& v) {
        const auto name = v.substr(0, v.find('='));
        return !std::ranges::contains(passed, name) && !std::ranges::contains(record.keys, name);
    });
    // A package that is installed while the run goes on is of a generation that comes after the one it has at `/usr`: its programs
    // are found where the system itself says which that is. A run in a generation that is not in effect has that one alone.
    auto       finds  = kFindsInSystem | std::views::join_with(':') | std::ranges::to<std::string>();
    const auto itself = std::ranges::find_if(record.environment.places, [&](const auto& p) { return p.from == std::format("{}{}{}", kOfSystem, system, p.at) && p.at.ends_with("/subos/" + system); });
    const auto newest = System::named(Installed::of(home.person_home).directory(), system);
    if (itself != record.environment.places.end() && newest && newest->generation() == record.generation) finds += std::format(":{}/root/usr/bin", itself->at);
    // The system's own luban is found first, where it has one.
    const auto loader = mcpplibs::os::env::loader();
    if (const auto at = loader ? name_in(record.environment, plain(loader->parent_path().string())) : ""; at.starts_with(kLubansFiles)) finds += ":" + at;
    variables.push_back("PATH=" + finds);
    variables.push_back("PWD=" + record.work);
    variables.push_back("LANG=C.UTF-8");
    if (!zone.empty()) variables.push_back(std::format("{}={}", kZone, zone));
    // As the files of a system read it: its prompt says where one is, and its xlings whose it is.
    variables.push_back("LUBAN_KIND=sandbox");
    if (runs_there(record.host)) variables.push_back("LUBAN_HOST=run");    // commands of the host are let: the prompt says that as well
    variables.push_back(std::format("LUBAN_PERSIST={}", record.environment.changes == subos::Changes::keep ? "all" : "none"));
    variables.push_back("XLINGS_ROOT_INSTANCE=" + system);
    variables.push_back("XLINGS_SUBOS_MODE=sandbox");    // what is changed there is asked for outside (luban.init.system)
    return variables;
}

}  // namespace

std::vector<std::string> told(const Home& home, const Record& record, std::vector<std::string> variables, Problems& notes) {
    if (const auto system = system_in(record.environment); !system.empty()) variables = as_in(home, system, record, std::move(variables));
    std::vector<std::string> kept_back;
    if (record.environment.network != subos::Network::all || asks_for_hosts(record.environment)) variables = without_proxies(std::move(variables));
    std::erase_if(variables, [&](const std::string& v) {
        const auto name = v.substr(0, v.find('='));
        if (std::ranges::contains(std::initializer_list<std::string_view>{"TMPDIR", "XDG_RUNTIME_DIR", "SSH_AUTH_SOCK", "SSH_AGENT_PID", "DBUS_SESSION_BUS_ADDRESS"}, name)
            || std::ranges::contains(kDevices, name, &Device::variable)) return true;
        if (!holds_a_key(v) || std::ranges::contains(record.keys, name)) return false;
        kept_back.push_back(name);
        return true;
    });
    if (!kept_back.empty())
        notes.push_back({kept_back | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>(),
                         "not passed: a variable of such a name holds a key", "what needs it names it in `variables`"});
    return variables;
}

std::vector<std::string> as_it_lies(std::vector<std::string> variables, const std::function<std::string(std::string_view)>& where) {
    for (auto& v : variables) {
        const auto name = std::string_view{v}.substr(0, v.find('='));
        if (std::ranges::contains(std::initializer_list<std::string_view>{"HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_STATE_HOME", "XDG_CACHE_HOME", "PWD"}, name) && name.size() + 1 < v.size())
            v = std::format("{}={}", name, where(std::string_view{v}.substr(name.size() + 1)));
    }
    // A shell's word of where it was before is of a place that may not be there.
    std::erase_if(variables, [](const std::string& v) { return v.starts_with("OLDPWD="); });
    if (const auto lies = where("/tmp"); lies != "/tmp") variables.push_back("TMPDIR=" + lies);
    return variables;
}

std::vector<std::string> without_others(std::vector<std::string> variables, std::span<const std::string> has) {
    std::set<std::string_view> said;
    for (const auto& d : kDevices)
        if (std::ranges::none_of(kDevices, [&](const Device& other) { return other.variable == d.variable && given_as(has, other.name); }) && said.insert(d.variable).second)
            variables.push_back(std::format("{}=local:/not-given/{}", d.variable, d.name));
    return variables;
}

}  // namespace luban
