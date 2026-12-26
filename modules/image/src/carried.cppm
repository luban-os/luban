// luban.image.carried: the packages a system stands on: those its generation and its root lead to, and those they were put together with.
// Its programs know each by one name, `/xlings/data/xpkgs/xim-x-glibc/2.44.3`; here it is a directory.
export module luban.image.carried;

import std;
export import luban.environment.systems;
export import luban.home.terms;

export namespace luban {

struct Carried_package {
    std::string           name;    // `xim-x-glibc/2.44.3`, as the store has it
    std::string           at;      // for its programs
    std::filesystem::path here;
};

// Of what lies in a store by this name the package it is in, `xim-x-glibc/2.44.3`; empty where it is in none.
std::string package_in(std::string_view name);
// `leads`: every name something in the system leads to, of which those in its store are packages; `more`: packages by their whole names,
// `xim:terminfo@6.6`. Each is found as the programs of the system find it.
std::expected<std::vector<Carried_package>, subos::Problem> packages_of(const System& system, const std::set<std::string>& leads, std::span<const std::string> more);
// Where the links in a directory of the system lead, each from the root: a relative one from where it is.
void links_in(const std::filesystem::path& here, const std::string& at, std::set<std::string>& to);

}  // namespace luban

module :private;

import luban.home;

namespace luban {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kStore = "/data/xpkgs/";

// Of a name beneath a store, `xim-x-glibc/2.44.3/lib`, the package and its version; empty where it names none.
std::string in_store(std::string_view rest) {
    const auto one = rest.find('/');
    if (one == rest.npos) return {};
    const auto two     = std::min(rest.find('/', one + 1), rest.size());
    const auto package = rest.substr(0, one), version = rest.substr(one + 1, two - one - 1);
    if (package.empty() || version.empty() || package.starts_with('.') || version.starts_with('.')) return {};
    return std::string{rest.substr(0, two)};
}

}  // namespace

std::string package_in(std::string_view name) {
    const auto at = name.find(kStore);
    return at == name.npos ? std::string{} : in_store(name.substr(at + kStore.size()));
}

void links_in(const fs::path& here, const std::string& at, std::set<std::string>& to) {
    std::error_code none;
    for (fs::recursive_directory_iterator it {here, none}, end; !none && it != end; it.increment(none)) {
        std::error_code gone;
        if (!it->is_symlink(gone)) continue;
        const auto leads = fs::read_symlink(it->path(), gone).string();
        if (gone) continue;
        const auto name = std::format("{}/{}", at, it->path().lexically_relative(here).generic_string());
        to.insert(leads.starts_with('/') ? leads : beneath(leads, name.substr(0, name.rfind('/'))));
    }
}

std::expected<std::vector<Carried_package>, subos::Problem> packages_of(const System& system, const std::set<std::string>& leads, std::span<const std::string> more) {
    // A name anywhere else is no package, whatever it looks like.
    const auto store = system.store() + "/";
    const auto of    = [&](std::string_view name) { return name.starts_with(store) ? in_store(name.substr(store.size())) : std::string{}; };
    std::set<std::string>    seen, led;
    std::vector<std::string> todo;
    for (const auto& name : leads)
        if (auto one = of(name); !one.empty()) led.insert(one), todo.push_back(std::move(one));
    for (const auto& spec : more) {
        const auto colon = spec.find(':'), version = spec.rfind('@');
        if (colon != spec.npos && version != spec.npos && version > colon) todo.push_back(std::format("{}-x-{}/{}", spec.substr(0, colon), spec.substr(colon + 1, version - colon - 1), spec.substr(version + 1)));
    }
    std::vector<Carried_package> out;
    while (!todo.empty()) {
        const auto name = std::move(todo.back());
        todo.pop_back();
        if (!seen.insert(name).second) continue;
        const auto      at   = store + name;
        const auto      real = system.resolved(at);
        std::error_code none;
        if (!real || !fs::is_directory(system.here(*real), none)) {
            // One that is only named, and was removed since, is nothing it stands on.
            if (led.contains(name)) return std::unexpected(subos::Problem{std::format("the system {}", system.name()), std::format("leads to {}, which is not there", at), std::format("luban status {} --check", system.name())});
            continue;
        }
        const fs::path here = system.here(*real);
        Json           json = Json::object();
        if (const auto said = system.leads_to(at + "/.xlings-resolution.json"); said && fs::is_regular_file(*said, none))
            if (const auto text = read_file(*said); text && *text) json = read_json(**text);
        const auto add  = [&](const Json& directory) {
            if (!directory.is_string()) return;
            if (auto one = package_in(directory.get<std::string>() + "/"); !one.empty()) todo.push_back(std::move(one));
        };
        for (const auto& dep : json.is_object() ? json.value("deps", Json::array()) : Json::array()) {
            if (!dep.is_object()) continue;
            add(dep.value("install_dir", Json{}));
            for (const auto& libraries : dep.value("libdirs", Json::array())) add(libraries);
        }
        std::set<std::string> further;
        links_in(here, *real, further);
        for (const auto& to : further)
            if (auto one = of(to); !one.empty()) todo.push_back(std::move(one));
        out.push_back({name, at, here});
    }
    std::ranges::sort(out, {}, &Carried_package::name);
    return out;
}

}  // namespace luban
