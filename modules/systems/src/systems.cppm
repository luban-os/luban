// luban.systems: the systems of a person: which there are, making one, upgrading it, going back to what it was, removing it. Each of
// these is one act that ends, and is there whole or not at all. xlings has the packages and lays a generation of them out, where luban
// starts it (luban.systems.domain); which one is in effect, who somebody is there and where it comes from is luban's to say. It answers
// with data and with reasons.
export module luban.systems;

import std;
export import luban.environment.systems;
export import luban.systems.xlings;
export import luban.systems.offers;
export import luban.systems.lineage;
export import luban.systems.accounts;
export import luban.systems.settled;
import luban.home;

export namespace luban {

// What somebody asks for who wants a system.
struct Wanted_system {
    std::string              name;
    std::string              edition;     // one of luban's own by its short name; empty: the usual one
    std::vector<std::string> packages;    // by their whole names, one of them a system at most
    std::string              desktop;     // one of luban's own, or one a package of these brings
};
inline constexpr std::string_view kUsualEdition = "core";

// What would be made of it. Nothing of it is there yet.
struct Plan {
    std::string        name, from;    // the package, as xlings is asked for it
    Lineage            lineage;
    std::vector<Extra> extras;
    std::string        desktop;
    std::string        key;                  // of what has to be agreed to; empty where nothing has
    bool               agreed { false };     // somebody did already
    bool               waits() const { return !key.empty() && !agreed; }
};
Json to_json(const Plan& plan);

struct Generation {
    int           number { 0 };
    bool          in_effect { false };
    std::string   made, why;    // when, as it is written there
    std::uint64_t links { 0 };
};
Json to_json(const Generation& generation);

// A system as it stands, read from its files.
struct Standing {
    std::string              name, title, edition;    // the package it is made from, `luban:core@2026.10.24.1`
    std::vector<std::string> chain, packages, accounts, desktops;
    std::string              shell;    // of whoever is in it; empty where it has none
    int                      generation { 0 };
    std::optional<subos::Problem> wrong;    // why nothing can be started in it
};
Json to_json(const Standing& standing);

struct Moves {
    bool        any { false };
    std::string from, to;
    std::vector<std::pair<std::string, std::string>> upgraded;    // the package, and from which version to which
    std::vector<std::string>                         added, kept;    // kept: they are the person's, or no longer the edition's
    bool        goes_back { false };    // there is another generation now, and the one before
};
Json to_json(const Moves& moves);

// Whether something runs in a system of that name, as it should: asked once it is made, and once it has another generation.
using Tried = std::function<std::expected<void, Problems>(const std::string& name)>;

class Systems {
public:
    Systems(Home home, Sink tell = {}, std::stop_token over = {});
    // The one of this person, which has the indexes; and as it works on the systems.
    const Xlings& xlings() const { return xlings_; }
    std::expected<Xlings, Problems> at_work() const;

    // A name one can have: letters, digits, `.`, `_` and `-`, and no word that means something else where a system is named.
    static std::expected<void, subos::Problem> can_be_called(std::string_view name);
    // Whether this system lets one be made and worked in.
    static std::expected<void, subos::Problem> can_be_made();

    std::vector<std::string> names() const;
    std::expected<Standing, subos::Problem> standing(const std::string& name) const;
    std::expected<std::vector<Generation>, subos::Problem> history(const std::string& name) const;

    std::expected<Plan, Problems> plan(const Wanted_system& wanted) const;
    // That a person has seen what is not luban's own of it, and wants it.
    std::expected<void, Problems> agree(const Plan& plan) const;

    // `carried`: a directory with packages and an index it is made of before anything is fetched. What was begun of one that is not
    // made is gone when this returns.
    std::expected<Standing, Problems> make(const Plan& plan, const std::optional<Account>& account, const Tried& tried, const std::string& carried = {},
                                           const std::function<std::expected<void, Problems>(const System&)>& then = {}) const;
    // `to`: a version of its edition, or the package it is made from afterwards; empty: the newest.
    std::expected<Moves, Problems> would_move(const std::string& name, const std::string& to) const;
    std::expected<Moves, Problems> upgrade(const std::string& name, const std::string& to, const Tried& tried) const;
    // To that generation, or to the one before; which it was and which it is.
    std::expected<std::pair<int, int>, Problems> go_back(const std::string& name, std::optional<int> to) const;
    std::expected<void, Problems> remove(const std::string& name) const;
    // Of these packages, `xim-x-glibc/2.44.3`, those that are not yet where all systems of this person have theirs.
    std::vector<std::string> not_here(std::span<const std::string> packages) const;
    // What of it cannot be had again: the files of whoever worked in it, and their bytes.
    std::pair<std::size_t, std::uintmax_t> holds(const std::string& name) const;

    // Its directory beside its root: what its owner wrote and what xlings keeps of it.
    static std::filesystem::path instance_of(const System& system);
    // What its owner's file says, the edition among it; an object.
    static Json                  owners_file(const System& system);

private:
    struct Edition;    // what of a system says which edition it is made from

    void tell(Progress::Kind kind, std::string text) const;
    std::expected<System, Problems> named(const std::string& name) const;
    std::expected<Moves, Problems>  moves(const std::string& name, const std::string& to, bool only_said) const;
    std::expected<void, Problems>   complete(const Plan& plan, const std::optional<Account>& account, const Tried& tried, const std::function<std::expected<void, Problems>(const System&)>& then) const;
    std::expected<void, Problems>   begin_the_domain() const;
    // Of what xlings knows of one by that name, in the directory of the systems and in its own.
    std::expected<void, Problems>   take_away(const std::string& name, const Sink& tell = {}) const;
    std::expected<void, Problems>   take_effect(const System& system, int generation) const;
    std::string                     successor_of(const System& system) const;
    std::set<std::filesystem::path> left_over(const std::string& name) const;
    std::vector<std::filesystem::path> homes() const;
    // Where all systems of this person have their packages and the indexes that name them.
    std::filesystem::path           data() const;
    // By their names beneath that, `xpkgs/xim-x-glibc/2.44.3` or `xim-pkgindex`: what a directory of carried things has that is not there.
    std::vector<std::string>        brought_by(const std::filesystem::path& carried) const;
    void                            take_back(std::span<const std::string> brought) const;
    void                            sweep() const;    // of makings that were not finished
    bool                            gone(const std::string& name, const std::set<std::filesystem::path>& were) const;
    void                            clear(const std::string& name, const std::set<std::filesystem::path>& were) const;

    Home                          home_;
    Sink                          tell_;
    std::stop_token               over_;
    Xlings                        xlings_;
    mutable std::optional<Xlings> at_work_;
};

}  // namespace luban

module :private;

import luban.environment.packages;
import luban.subos.core;
import luban.systems.domain;
import mcpplibs.os.fs;

namespace luban {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

namespace {

// Whose a system is; and that luban goes into it by itself, so xlings asks for nothing on this system that could.
constexpr std::string_view kOwner = R"({"kind":"rootfs","owner":"luban"})", kEnters = R"({"kind":"rootfs","owner":"luban","enters":"owner"})";
constexpr std::string_view kPointer = "root", kGenerations = "root.gen";
// Of the manifest beside a system: what is its own, and not its edition's.
constexpr std::string_view kItsOwn[] = {"workspace", "configured", "subos_info"};

std::unexpected<Problems> no(std::string where, std::string what, std::string help = {}) { return std::unexpected(Problems{{std::move(where), std::move(what), std::move(help)}}); }

Json json_in(const fs::path& file) {
    const auto text = read_file(file);
    auto       json = text && *text ? read_json(**text) : Json::object();
    return json.is_object() ? json : Json::object();
}

// What an object holds, by name.
Json::object_t members(const Json& of) { return of.is_object() ? of.get<Json::object_t>() : Json::object_t{}; }
Json::object_t members(const Json& of, std::string_view name) {
    const auto it = of.is_object() ? of.find(name) : of.end();
    return it != of.end() ? members(*it) : Json::object_t{};
}

std::string word(const Json& of, std::string_view name) {
    const auto it = of.is_object() ? of.find(name) : of.end();
    return it != of.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

std::vector<std::string> words(const Json& of, std::string_view name) {
    std::vector<std::string> out;
    if (const auto it = of.is_object() ? of.find(name) : of.end(); it != of.end() && it->is_array())
        for (const auto& one : *it)
            if (one.is_string()) out.push_back(one.get<std::string>());
    return out;
}

std::optional<int> number_in(std::string_view text) {
    int n = 0;
    const auto [end, wrong] = std::from_chars(text.data(), text.data() + text.size(), n);
    return wrong == std::errc{} && end == text.data() + text.size() && n > 0 ? std::optional{n} : std::nullopt;
}

std::vector<int> generations_in(const fs::path& instance) {
    std::vector<int> out;
    std::error_code  none;
    for (fs::directory_iterator it {instance / kGenerations, none}, end; !none && it != end; it.increment(none))
        if (const auto n = number_in(it->path().filename().string())) out.push_back(*n);
    std::ranges::sort(out);
    return out;
}

std::optional<int> in_effect(const fs::path& instance) {
    std::error_code none;
    const auto to = fs::read_symlink(instance / kPointer, none);
    return none ? std::nullopt : number_in(to.filename().string());
}

// The generation is in effect whole or not at all: whoever begins a run finds one or the other.
std::expected<void, std::string> point_to(const fs::path& instance, int generation) {
    const auto beside = instance / std::format("{}.next", kPointer);
    std::error_code none;
    fs::remove(beside, none);
    auto done = os::fs::create_link(std::format("{}/{}", kGenerations, generation), beside, true);
    if (done) done = os::fs::rename(beside, instance / kPointer);
    if (!done) return std::unexpected(done.error().message());
    return {};
}

std::vector<std::string> desktops_in(const System& system) {
    std::vector<std::string> out;
    for (const auto* where : {"/usr/local/share/wayland-sessions", "/usr/share/wayland-sessions"}) {
        const auto      directory = system.leads_to(where);
        std::error_code none;
        if (!directory) continue;
        for (fs::directory_iterator it {*directory, none}, end; !none && it != end; it.increment(none))
            if (it->path().extension() == ".desktop") out.push_back(it->path().stem().string());
    }
    std::ranges::sort(out);
    out.erase(std::ranges::unique(out).begin(), out.end());
    return out;
}

// A system while it is made or changed: by one luban at a time.
std::expected<os::fs::lock, Problems> held(const Home& home, const std::string& name) {
    std::error_code why;
    fs::create_directories(home.systems(), why);
    if (why) return no(home.systems().string(), why.message());
    auto lock = os::fs::lock::acquire(home.systems() / (name + ".lock"), os::fs::lock::kind::exclusive, false);
    if (!lock) return no(std::format("the system {}", name), "is being made or changed by another luban", "wait for that");
    return std::move(*lock);
}

}  // namespace

// ── which edition each generation was made from ──────────────────────
//
// An upgrade changes the packages and what is written of the edition; a generation holds the packages alone. So luban keeps the other
// half, by the number of the generation, and puts it back with that.

struct Systems::Edition {
    fs::path instance, owners, kept;

    Edition(const Home& home, const System& system)
        : instance(instance_of(system)), owners(plain((instance.parent_path().parent_path() / "config/subos" / system.name() / "instance.json").string())), kept(home.systems() / (system.name() + ".json")) {}

    Json now() const {
        auto of_the_template = json_in(instance / ".xlings.json");
        for (const auto own : kItsOwn) of_the_template.erase(std::string{own});
        return {{"edition", json_in(owners).value("edition", Json::object())}, {"manifest", std::move(of_the_template)}};
    }
    std::expected<void, std::string> put(const Json& what) const {
        auto file = json_in(owners), manifest = json_in(instance / ".xlings.json"), whole = what.value("manifest", Json::object());
        file["edition"] = what.value("edition", Json::object());
        for (const auto own : kItsOwn)
            if (manifest.contains(own)) whole[std::string{own}] = manifest[std::string{own}];
        if (auto done = write_file(instance / ".xlings.json", whole.dump(2) + "\n"); !done) return done;
        return write_file(owners, file.dump(2) + "\n");
    }
    // Of a generation nothing is written of, it is that of the one it came after.
    Json of(int generation) const {
        const auto  all   = members(json_in(kept));
        const Json* found = nullptr;
        int below = 0, above = std::numeric_limits<int>::max();
        for (const auto& [number, what] : all) {
            const auto n = number_in(number).value_or(0);
            if (n <= generation && n > below) below = n, above = 0, found = &what;
            else if (n > generation && n < above) above = n, found = &what;
        }
        return found ? *found : now();
    }
    std::expected<void, std::string> remember(const std::map<int, Json>& more) const {
        auto       all = json_in(kept);
        const auto are = generations_in(instance);
        for (auto it = all.begin(); it != all.end();)
            it = !are.empty() && number_in(it.key()).value_or(0) < are.front() ? all.erase(it) : std::next(it);
        for (const auto& [generation, what] : more) all[std::to_string(generation)] = what;
        return write_file(kept, all.dump());
    }
};

// ── data ─────────────────────────────────────────────────────────────

Json to_json(const Plan& p) {
    Json out {{"name", p.name}, {"title", p.lineage.title()}, {"from", p.from}, {"packages", p.lineage.packages}, {"layers", Json::array()}, {"more", Json::array()}, {"waits", p.waits()}};
    for (const auto& l : p.lineage.layers) out["layers"].push_back({{"ref", l.ref}, {"index", l.index}, {"name", l.name()}, {"official", l.official()}});
    for (const auto& e : p.extras) out["more"].push_back({{"ref", e.ref}, {"index", e.index}, {"desktop", e.desktop}, {"official", e.official()}});
    if (!p.desktop.empty()) out["desktop"] = p.desktop;
    if (auto beyond = p.lineage.beyond(); !beyond.empty()) out["beyond"] = std::move(beyond);
    return out;
}

Json to_json(const Generation& g) { return {{"generation", g.number}, {"in_effect", g.in_effect}, {"made", g.made}, {"why", g.why}, {"links", g.links}}; }

Json to_json(const Standing& s) {
    Json out {{"name", s.name}, {"title", s.title}, {"edition", s.edition}, {"chain", s.chain}, {"packages", s.packages}, {"generation", s.generation}, {"users", s.accounts}, {"shell", s.shell}, {"desktops", s.desktops}};
    if (s.wrong) out["wrong"] = {{"where", s.wrong->where}, {"what", s.wrong->what}, {"help", s.wrong->help}};
    return out;
}

Json to_json(const Moves& m) {
    Json out {{"any", m.any}, {"from", m.from}, {"to", m.to}, {"upgraded", Json::array()}, {"added", m.added}, {"kept", m.kept}, {"goes_back", m.goes_back}};
    for (const auto& [package, versions] : m.upgraded) out["upgraded"].push_back({{"package", package}, {"versions", versions}});
    return out;
}

// ── what there is ────────────────────────────────────────────────────

Systems::Systems(Home home, Sink tell, std::stop_token over)
    : home_(std::move(home)), tell_(std::move(tell)), over_(std::move(over)), xlings_(Installed::of(home_.person_home).directory(), over_) {}

std::expected<Xlings, Problems> Systems::at_work() const {
    if (!at_work_) {
        auto one = in_the_domain(home_, xlings_, over_, tell_);
        if (!one) return one;
        at_work_ = std::move(*one);
    }
    return *at_work_;
}

void Systems::tell(Progress::Kind kind, std::string text) const {
    if (tell_) tell_({.kind = kind, .text = std::move(text)});
}

std::expected<void, subos::Problem> Systems::can_be_called(std::string_view name) {
    const auto refuse = [&](std::string what) { return std::unexpected(subos::Problem{std::format("`{}`", name), std::move(what), "letters, digits, `.`, `_` and `-`, a letter first"}); };
    constexpr std::string_view meant[] = {"default", "current", "none", "host", "project"};
    const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    if (name.empty() || name.size() > 64 || !letter(name.front()) || !std::ranges::all_of(name, [&](char c) { return letter(c) || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-'; }))
        return refuse("is no name of a system");
    if (std::ranges::contains(meant, name) || subos::preset(name)) return refuse("means something else where a system is named");
    return {};
}

std::expected<void, subos::Problem> Systems::can_be_made() {
    if (subos::abilities().names) return {};
    return std::unexpected(subos::Problem{"a system", "is made and worked in where Linux gives its programs a root of their own, which is not so here", "on Linux: luban setup; elsewhere: an environment with kernel = \"linux\""});
}

fs::path Systems::instance_of(const System& system) { return fs::path{system.here("/")}.parent_path(); }

Json Systems::owners_file(const System& system) {
    const auto instance = instance_of(system);
    return json_in(instance.parent_path().parent_path() / "config/subos" / system.name() / "instance.json");
}

std::expected<System, Problems> Systems::named(const std::string& name) const {
    if (not_finished(home_.systems(), name)) return std::unexpected(Problems{unfinished(name)});
    return System::named(xlings_.directory(), name).transform_error([](const subos::Problem& p) { return Problems{p}; });
}

std::vector<std::string> Systems::names() const {
    std::set<std::string> out;
    std::error_code       none;
    std::vector<fs::path> homes {xlings_.directory()};
    for (fs::directory_iterator it {fs::path{xlings_.directory()} / "domains", none}, end; !none && it != end; it.increment(none)) homes.push_back(it->path() / "private");
    for (const auto& home : homes)
        for (fs::directory_iterator it {home / "subos", none}, end; !none && it != end; it.increment(none))
            if (const auto name = it->path().filename().string(); System::there(xlings_.directory(), name)) out.insert(name);
    // One that was not finished is there as far as that says so, whatever there is of it.
    for (fs::directory_iterator it {home_.systems(), none}, end; !none && it != end; it.increment(none))
        if (const auto name = it->path().stem().string(); it->path().extension() == ".making" && not_finished(home_.systems(), name)) out.insert(name);
    return {out.begin(), out.end()};
}

std::expected<Standing, subos::Problem> Systems::standing(const std::string& name) const {
    Standing out {.name = name};
    if (not_finished(home_.systems(), name)) {
        out.wrong = unfinished(name);
        return out;
    }
    if (std::error_code none; fs::exists(making_of(home_.systems(), name), none)) {    // by another command of luban's, or it would be unfinished
        out.wrong = {std::format("the system {}", name), "is being made now", {}};
        return out;
    }
    const auto system = System::named(xlings_.directory(), name);
    if (!system) {
        if (!System::there(xlings_.directory(), name)) return std::unexpected(system.error());
        out.wrong = system.error();
        return out;
    }
    const auto instance = instance_of(*system);
    const auto edition  = owners_file(*system).value("edition", Json::object());
    const auto made     = json_in(instance / ".xlings.json");
    out.title      = system->title();
    out.edition    = word(edition, "ref");
    out.chain      = words(edition, "chain");
    out.shell      = system->program(system->shell()).value_or("");
    out.generation = in_effect(instance).value_or(0);
    out.accounts   = accounts_in(system->here("/"));
    out.desktops   = desktops_in(*system);
    // Each that was put into it, by its name and version. Those a generation left behind have no program in effect, and are not told;
    // one that has none at all is known by the edition that brings it.
    const auto active = made.value("workspace", Json::object());
    const auto brought = words(made, "packages");
    for (const auto& [spec, revision] : members(made, "configured")) {
        const auto package = Named::of(spec);
        const auto it      = active.find(package.name);
        if (it == active.end() ? std::ranges::contains(brought, spec) : word(*it, "active").ends_with(package.version)) out.packages.push_back(spec);
    }
    if (out.packages.empty()) out.packages = brought;
    return out;
}

std::expected<std::vector<Generation>, subos::Problem> Systems::history(const std::string& name) const {
    const auto system = System::named(xlings_.directory(), name);
    if (!system) return std::unexpected(system.error());
    const auto instance = instance_of(*system);
    const auto current  = in_effect(instance);
    std::vector<Generation> out;
    for (const int n : generations_in(instance)) {
        const auto said = json_in(instance / kGenerations / std::to_string(n) / "generation.json");
        Generation g {.number = n, .in_effect = current == n, .made = word(said, "created"), .why = word(said, "reason")};
        if (const auto links = said.find("links"); links != said.end() && links->is_number_unsigned()) g.links = links->get<std::uint64_t>();
        out.push_back(std::move(g));
    }
    return out;
}

// ── a new one ────────────────────────────────────────────────────────

std::expected<Plan, Problems> Systems::plan(const Wanted_system& wanted) const {
    if (const auto can = can_be_made(); !can) return std::unexpected(Problems{can.error()});
    if (const auto can = can_be_called(wanted.name); !can) return std::unexpected(Problems{can.error()});
    std::error_code none;
    if (not_finished(home_.systems(), wanted.name)) return std::unexpected(Problems{unfinished(wanted.name)});
    if (System::there(xlings_.directory(), wanted.name) || fs::exists(fs::path{xlings_.directory()} / "subos" / wanted.name, none))
        return no(std::format("the system {}", wanted.name), "is there already", std::format("luban rm {}", wanted.name));

    Plan out {.name = wanted.name, .desktop = wanted.desktop == "none" ? "" : wanted.desktop};
    for (const auto& given : wanted.packages) {
        const auto said = xlings_.ask("package_info", {{"target", given}, {"platform", "linux"}});
        if (!said) return std::unexpected(said.error());
        auto about = said->last("package_info").value_or(Json::object());
        if (about.empty()) about = said->last("info_panel").value_or(Json::object()).value("package", Json::object());
        if (word(about, "name").empty()) return no(given, "is in no index there is here", "xlings search " + Named::of(given).name);
        if (word(about, "type") == "subos") {
            if (!out.from.empty()) return no(given, std::format("is a system, and so is {}: one is made of one", out.from));
            out.from = given;
            continue;
        }
        const Named named {word(about, "namespace"), word(about, "name"), given.contains('@') ? Named::of(given).version : word(about, "version")};
        out.extras.push_back({named.whole(), word(about, "index"), std::ranges::contains(words(about, "categories"), "luban-desktop")});
    }
    if (!out.from.empty() && !wanted.edition.empty()) return no(out.from, std::format("is a system, and so is the edition {}: one is made of one", wanted.edition));
    if (out.from.empty() || !out.desktop.empty()) {
        const auto all = offers(xlings_);
        if (!all) return std::unexpected(all.error());
        if (out.from.empty()) {
            auto one = edition(*all, wanted.edition.empty() ? kUsualEdition : wanted.edition);
            if (!one) return std::unexpected(Problems{one.error()});
            out.from = std::move(*one);
        }
        if (!out.desktop.empty() && !desktop(*all, out.desktop) && std::ranges::none_of(out.extras, &Extra::desktop))
            return no(std::format("the desktop {}", out.desktop), "is none of luban's", all->desktops | std::views::transform(&Offer::name) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
    }
    tell(Progress::Kind::detail, std::format("looking up {}", out.from));
    const auto said = xlings_.subos({"new", wanted.name, "--from", out.from, "--dry-run"}, false, tell_);
    if (!said) return std::unexpected(said.error());
    out.lineage = read_lineage(said->last("subos_plan").value_or(Json::object()));
    if (out.lineage.layers.empty()) return no(out.from, "does not say what it is made of");
    // What is shown is what is made, also where the index has another a moment later.
    out.from = out.lineage.layers.front().ref;
    if (!out.lineage.base()) return no(out.from, "stands on none of luban's editions, as a system has to", "luban search");
    if (const auto needs = out.lineage.needs(); !needs.empty()) return no(out.from, std::format("needs {}, which this luban does not know", needs), "xlings update luban");
    out.key    = agreement_key(out.lineage, out.extras);
    out.agreed = !out.key.empty() && json_in(home_.systems() / "agreed.json").contains(out.key);
    return out;
}

std::expected<void, Problems> Systems::agree(const Plan& plan) const {
    if (!plan.waits()) return {};
    const auto      file = home_.systems() / "agreed.json";
    std::error_code why;
    fs::create_directories(home_.systems(), why);
    auto all      = json_in(file);
    all[plan.key] = {{"what", plan.lineage.title()}, {"when", now()}};
    if (const auto done = write_file(file, all.dump(1)); !done) return no(file.string(), done.error());
    return {};
}

// Where xlings has systems: in its own directory, and in each domain, which is a directory of an xlings itself.
std::vector<fs::path> Systems::homes() const {
    std::error_code       none;
    std::vector<fs::path> out {xlings_.directory()};
    for (fs::directory_iterator it {fs::path{xlings_.directory()} / "domains", none}, end; !none && it != end; it.increment(none)) out.push_back(it->path() / "private");
    return out;
}

// What makings that ended halfway put aside.
std::set<fs::path> Systems::left_over(const std::string& name) const {
    std::set<fs::path> out;
    std::error_code    none;
    for (const auto& home : homes())
        for (fs::directory_iterator it {home / "subos", none}, end; !none && it != end; it.increment(none)) {
            const auto file = it->path().filename().string(), begins = std::format(".unfinished-{}-", name);
            if (file.starts_with(begins) && number_in(file.substr(begins.size()))) out.insert(it->path());
        }
    return out;
}

void Systems::clear(const std::string& name, const std::set<fs::path>& were) const {
    std::error_code none;
    static_cast<void>(take_away(name));
    // One that could not be made is known to the domain still, which is asked itself then: no other of that name would be made.
    for (const auto& home : homes() | std::views::drop(1))
        if (fs::exists(home / "config/subos" / name, none)) static_cast<void>(Xlings{home.string()}.subos({"remove", name}, true));
    for (const auto& one : left_over(name))
        if (!were.contains(one)) static_cast<void>(os::fs::remove_tree(one));
    for (const auto* kept : {".json", ".lock"}) fs::remove(home_.systems() / (name + kept), none);
}

std::expected<void, Problems> Systems::take_away(const std::string& name, const Sink& tell) const {
    std::error_code none;
    const auto known = [&](const fs::path& home) { return fs::exists(home / "subos" / name, none) || fs::exists(home / "config/subos" / name, none); };
    // One that nobody waits for any more is cleared all the same.
    if (std::ranges::any_of(homes() | std::views::drop(1), known)) {
        const auto one = at_work_ ? std::expected<Xlings, Problems>{*at_work_} : in_the_domain(home_, xlings_.to_its_end(), {}, tell);
        if (!one) return std::unexpected(one.error());
        if (one->is_elsewhere())
            if (const auto done = one->to_its_end().subos({"remove", name}, true, tell); !done) return std::unexpected(done.error());
    }
    // One an older luban made is in xlings' own directory by its name.
    if (known(xlings_.directory()) || System::there(xlings_.directory(), name))
        if (const auto done = xlings_.to_its_end().subos({"remove", name}, true, tell); !done) return std::unexpected(done.error());
    return {};
}

bool Systems::gone(const std::string& name, const std::set<fs::path>& were) const {
    std::error_code none;
    const fs::path  xlings {xlings_.directory()};
    if (System::there(xlings_.directory(), name) || fs::exists(xlings / "subos" / name, none)) return false;
    for (const auto& home : homes())
        if (fs::exists(home / "config/subos" / name, none)) return false;
    return std::ranges::all_of(left_over(name), [&](const auto& one) { return were.contains(one); });
}

// ── what is brought ──────────────────────────────────────────────────

fs::path Systems::data() const { return fs::path{xlings_.directory()} / "domains/xlings/private/data"; }

std::vector<std::string> Systems::not_here(std::span<const std::string> packages) const {
    std::error_code none;
    return packages | std::views::filter([&](const std::string& p) { return !fs::exists(data() / "xpkgs" / p, none); }) | std::ranges::to<std::vector<std::string>>();
}

std::vector<std::string> Systems::brought_by(const fs::path& carried) const {
    std::vector<std::string> packages, indexes;
    std::error_code          none;
    for (fs::directory_iterator name {carried / "payloads", none}, end; !none && name != end; name.increment(none))
        for (fs::directory_iterator version {name->path(), none}; !none && version != end; version.increment(none))
            packages.push_back(std::format("{}/{}", name->path().filename().string(), version->path().filename().string()));
    std::vector<std::string> out;
    for (const auto& p : not_here(packages)) out.push_back("xpkgs/" + p);
    none.clear();
    for (fs::directory_iterator index {carried / "index", none}, end; !none && index != end; index.increment(none))
        if (const auto name = index->path().filename().string(); !fs::exists(data() / name, none)) out.push_back(name);
    return out;
}

void Systems::take_back(std::span<const std::string> brought) const {
    for (const auto& one : brought) {
        static_cast<void>(os::fs::remove_tree(data() / one));
        std::error_code none;
        if (one.starts_with("xpkgs/")) fs::remove((data() / one).parent_path(), none);    // the package's, where no version is left in it
    }
}

void Systems::sweep() const {
    std::error_code          none;
    std::vector<std::string> names;
    for (fs::directory_iterator it {home_.systems(), none}, end; !none && it != end; it.increment(none))
        if (it->path().extension() == ".making") names.push_back(it->path().stem().string());
    for (const auto& name : names) {
        const auto marker = making_of(home_.systems(), name);
        const auto brought = words(json_in(marker), "brought");
        if (brought.empty() || !not_finished(home_.systems(), name)) continue;
        take_back(brought);
        static_cast<void>(write_file(marker, "{}"));
    }
}

std::expected<Standing, Problems> Systems::make(const Plan& plan, const std::optional<Account>& account, const Tried& tried, const std::string& carried,
                                                const std::function<std::expected<void, Problems>(const System&)>& then) const {
    if (plan.waits()) return no(plan.lineage.title(), "is not luban's own, and nobody has agreed to it yet", std::format("luban new {} --dry-run shows it", plan.name));
    const auto one_at_a_time = held(home_, plan.name);
    if (!one_at_a_time) return std::unexpected(one_at_a_time.error());
    // Whoever was making one of this name has ended, or this luban would not hold its lock.
    const auto      marker = making_of(home_.systems(), plan.name);
    std::error_code none;
    if (fs::exists(marker, none)) return std::unexpected(Problems{unfinished(plan.name)});
    if (System::there(xlings_.directory(), plan.name)) return no(std::format("the system {}", plan.name), "is there already", std::format("luban rm {}", plan.name));
    // What an import that was not finished brought is taken back before anything is made, which would find it there.
    sweep();
    const auto were = left_over(plan.name);
    if (const auto said = write_file(marker, "{}"); !said) return no(marker.string(), said.error());
    tell(Progress::Kind::step, std::format("making {} ({})", plan.name, plan.lineage.title()));
    const auto one     = carried.empty() ? at_work() : in_the_domain(home_, xlings_, over_, tell_, carried);
    const bool domains = one && one->is_elsewhere();
    std::vector<std::string> words {"new", plan.name, "--from", plan.from, "--rootfs", "--owner", std::string{domains ? kEnters : kOwner}, "--domain", std::string{kDomain}};
    if (!carried.empty()) words.append_range(std::vector<std::string>{"--offline-from", domains ? std::string{kCarried} : carried});
    auto                     done = !one ? std::unexpected(one.error()) : carried.empty() || domains ? std::expected<void, Problems>{} : begin_the_domain();
    std::vector<std::string> brought;
    if (done && !carried.empty()) {
        brought = brought_by(carried);
        if (const auto said = write_file(marker, Json{{"brought", brought}}.dump()); !said) done = no(marker.string(), said.error());
    }
    if (done) done = one->subos(words, false, tell_).transform([](const Heard&) {});
    if (done) done = complete(plan, account, tried, then);
    if (!done) {
        clear(plan.name, were);
        take_back(brought);
        if (gone(plan.name, were)) fs::remove(marker, none);
        return std::unexpected(done.error());
    }
    // An index that came with it is not one that later systems are made from: the next command fetches the official one.
    take_back(brought | std::views::filter([](const std::string& one) { return !one.starts_with("xpkgs/"); }) | std::ranges::to<std::vector<std::string>>());
    if (!fs::remove(marker, none) && none) return no(marker.string(), none.message(), std::format("remove it: {} is made", plan.name));
    return standing(plan.name).transform_error([](const subos::Problem& p) { return Problems{p}; });
}

// xlings puts what is carried into the place all systems of a person have their packages in, and makes no such place then: where this is the
// first system, an empty one is made and removed before it. (Before xlings 2026.12.26.1: `subos new --offline-from` in a new home.)
std::expected<void, Problems> Systems::begin_the_domain() const {
    std::error_code none;
    if (fs::exists(fs::path{xlings_.directory()} / "domains/xlings/private/.xlings-domain.json", none)) return {};
    const std::string empty = "begins-the-place";
    const auto made = xlings_.subos({"new", empty, "--rootfs", "--owner", std::string{kOwner}, "--domain", std::string{kDomain}}, false);
    static_cast<void>(xlings_.subos({"remove", empty}, true));
    return made.transform([](const Heard&) {});
}

// All that is done in it once its packages are there.
std::expected<void, Problems> Systems::complete(const Plan& plan, const std::optional<Account>& account, const Tried& tried, const std::function<std::expected<void, Problems>(const System&)>& then) const {
    const auto one = at_work();
    if (!one) return std::unexpected(one.error());
    for (const auto& e : plan.extras) {
        tell(Progress::Kind::step, std::format("installing {}", e.ref));
        if (auto done = one->install({e.ref}, plan.name, tell_); !done) return done;
    }
    auto system = named(plan.name);
    if (!system) return std::unexpected(system.error());
    if (!plan.desktop.empty() && !std::ranges::contains(desktops_in(*system), plan.desktop)) {
        const auto ref = std::format("luban:{}", plan.desktop);
        tell(Progress::Kind::step, std::format("installing {}, its desktop", ref));
        if (auto done = one->install({ref}, plan.name, tell_); !done) return done;
        if (system = named(plan.name); !system) return std::unexpected(system.error());
        if (!std::ranges::contains(desktops_in(*system), plan.desktop)) return no(std::format("the desktop {}", plan.desktop), std::format("is not in {} once it is installed", ref));
    }
    const fs::path root {system->here("/")};
    if (const auto says = plan.lineage.os_release(); !says.empty()) {
        std::error_code none;
        fs::remove(root / "etc/os-release", none);
        if (const auto done = write_file(root / "etc/os-release", says); !done) return no("/etc/os-release", done.error());
    }
    // The shell it is worked in: as its edition says, or the best it has.
    std::vector<std::string> shells {plan.lineage.setting("login_shell"), "/usr/bin/fish", "/usr/bin/bash"};
    if (const auto shell = std::ranges::find_if(shells, [&](const auto& s) { return !s.empty() && system->program(s); }); shell != shells.end())
        if (const auto done = set_shell(root, "root", *shell); !done) return no("/etc/passwd", done.error());
    if (account) {
        const auto shell = std::ranges::find_if(shells, [&](const auto& s) { return !s.empty() && system->program(s); });
        if (const auto done = add_account(root, *account, shell == shells.end() ? "/bin/sh" : *shell, own_number().value_or(0)); !done) return no(std::format("the user {}", account->name), done.error());
    }
    if (then)
        if (auto done = then(*system); !done) return done;
    if (tried && system->program("/bin/sh")) {
        tell(Progress::Kind::step, std::format("trying {}", plan.name));
        if (auto works = tried(plan.name); !works) return works;
    }
    return {};
}

// ── another generation ───────────────────────────────────────────────

// Its edition's name has changed since: the one that takes its place says so itself, and xlings holds it to that.
std::string Systems::successor_of(const System& system) const {
    const auto was = Named::of(word(owners_file(system).value("edition", Json::object()), "ref"));
    if (was.index_name != "subos" || !was.name.starts_with("luban-")) return {};
    const auto all = offers(xlings_);
    if (!all) return {};
    const auto one = std::ranges::find_if(all->systems, [&](const Offer& o) { return o.official && o.name == short_name(was) && o.ref.starts_with("luban:"); });
    return one == all->systems.end() ? std::string{} : one->ref;
}

std::expected<Moves, Problems> Systems::moves(const std::string& name, const std::string& to, bool only_said) const {
    std::vector<std::string> words {"upgrade", name};
    if (!to.empty()) words.append_range(std::vector<std::string>{"--to", to});
    if (only_said) words.push_back("--dry-run");
    const auto one = at_work();
    if (!one) return std::unexpected(one.error());
    const auto said = one->subos(words, true, tell_);
    if (!said) return std::unexpected(said.error());
    const auto plan = said->last("subos_upgrade_plan").value_or(Json::object());
    Moves out {.any = !plan.value("up_to_date", false), .from = word(plan, "from"), .to = word(plan, "to")};
    for (const auto& one : plan.value("upgrade", Json::array())) out.upgraded.emplace_back(word(one, "key"), std::format("{} to {}", word(one, "from"), word(one, "to")));
    out.added = luban::words(plan, "add");
    for (const auto& one : plan.value("keep", Json::array())) out.kept.push_back(word(one, "key"));
    return out;
}

std::expected<Moves, Problems> Systems::would_move(const std::string& name, const std::string& to) const {
    const auto system = named(name);
    if (!system) return std::unexpected(system.error());
    return moves(name, to.empty() ? successor_of(*system) : to, true);
}

std::expected<Moves, Problems> Systems::upgrade(const std::string& name, const std::string& to, const Tried& tried) const {
    const auto system = named(name);
    if (!system) return std::unexpected(system.error());
    const auto one_at_a_time = held(home_, name);
    if (!one_at_a_time) return std::unexpected(one_at_a_time.error());
    const Edition edition {home_, *system};
    const auto    before = in_effect(edition.instance);
    if (!before) return no(std::format("the system {}", name), "has no generation in effect", "luban history " + name);
    const auto was = edition.now();
    // What is written of it before is what it goes back to.
    if (const auto kept = edition.remember({{*before, was}}); !kept) return no(edition.kept.string(), kept.error());

    tell(Progress::Kind::step, std::format("upgrading {}", name));
    auto moved = moves(name, to.empty() ? successor_of(*system) : to, false);
    const auto back = [&](Problems why, std::string_view what) -> std::expected<Moves, Problems> {
        tell(Progress::Kind::step, std::format("going back to generation {} of {}", *before, name));
        auto undone = take_effect(*system, *before);
        if (const auto put = edition.put(was); undone && !put) undone = no(edition.instance.string(), put.error());
        if (undone) why.push_back({std::format("the system {}", name), std::format("{}, and is as it was before: generation {}", what, *before), {}});
        else why.append_range(undone.error());
        return std::unexpected(std::move(why));
    };
    if (!moved) return in_effect(edition.instance) == before && edition.now() == was ? std::expected<Moves, Problems>{std::unexpected(moved.error())} : back(moved.error(), "was upgraded in part");
    const auto after = in_effect(edition.instance).value_or(0);
    if (!moved->any) return moved;
    moved->goes_back = after != *before;
    if (tried && system->program("/bin/sh")) {
        tell(Progress::Kind::step, std::format("trying {}", name));
        if (auto works = tried(name); !works) return back(works.error(), "does not work once it is upgraded");
    }
    if (const auto kept = edition.remember({{after, edition.now()}}); !kept) tell(Progress::Kind::note, std::format("{}: {}", edition.kept.string(), kept.error()));
    return moved;
}

// The generation, with the packages it was made from, and what its programs look libraries up in.
std::expected<void, Problems> Systems::take_effect(const System& system, int generation) const {
    const auto instance = instance_of(system);
    const auto before   = in_effect(instance);
    if (const auto done = point_to(instance, generation); !done) return no(std::format("generation {}", generation), done.error());
    const auto recorded = json_in(instance / "generations" / std::format("{}.content.json", generation)).value("content", 0);
    const auto one = at_work();
    if (!one) {
        if (before) static_cast<void>(point_to(instance, *before));
        return std::unexpected(one.error());
    }
    // By whoever ends it: from here it is done to its end.
    const Xlings xlings = one->to_its_end();
    auto restored = xlings.ask("scope_restore", {{"name", system.name()}, {"source", recorded > 0 ? "content" : "record"}, {"generation", recorded > 0 ? recorded : generation}});
    if (!restored) {
        if (before) static_cast<void>(point_to(instance, *before));
        auto why = restored.error();
        why.push_back({std::format("generation {} of {}", generation, system.name()), "was not brought back", {}});
        return std::unexpected(std::move(why));
    }
    // A package that is there is installed once more, which fetches nothing and lays out what goes with the generation.
    for (const auto& [package, version] : members(owners_file(system).value("edition", Json::object()), "packages")) {
        if (!version.is_string()) continue;
        if (const auto laid = xlings.install({std::format("{}@{}", package, version.get<std::string>())}, system.name()); !laid)
            tell(Progress::Kind::note, std::format("generation {} is in effect; its list of libraries is from the one before: {}", generation, laid.error().front().what));
        break;
    }
    // What is made of the same packages is the same generation.
    if (in_effect(instance) != generation) return point_to(instance, generation).transform_error([&](const std::string& why) { return Problems{{std::format("generation {}", generation), why, {}}}; });
    return {};
}

std::expected<std::pair<int, int>, Problems> Systems::go_back(const std::string& name, std::optional<int> to) const {
    const auto system = named(name);
    if (!system) return std::unexpected(system.error());
    const auto one_at_a_time = held(home_, name);
    if (!one_at_a_time) return std::unexpected(one_at_a_time.error());
    const Edition edition {home_, *system};
    const auto    all = generations_in(edition.instance);
    const auto    now = in_effect(edition.instance).value_or(0);
    if (!to) {
        const auto below = std::ranges::lower_bound(all, now);
        if (below == all.begin()) return no(std::format("the system {}", name), "has no generation before the one in effect", "luban history " + name);
        to = *std::prev(below);
    }
    if (!std::ranges::contains(all, *to)) return no(std::format("generation {} of {}", *to, name), "is not there", "luban history " + name);
    if (*to == now) return no(std::format("generation {} of {}", *to, name), "is the one in effect");
    // The next generation there will be comes of this one, whatever number it has.
    const auto then = edition.of(*to);
    if (const auto kept = edition.remember({{now, edition.now()}, {*to, then}, {all.back() + 1, then}}); !kept) return no(edition.kept.string(), kept.error());
    tell(Progress::Kind::step, std::format("going back to generation {} of {}", *to, name));
    if (auto done = take_effect(*system, *to); !done) return std::unexpected(done.error());
    if (const auto put = edition.put(then); !put) return no(edition.instance.string(), put.error());
    return std::pair{now, *to};
}

std::pair<std::size_t, std::uintmax_t> Systems::holds(const std::string& name) const {
    std::pair<std::size_t, std::uintmax_t> out;
    const auto system = named(name);
    for (const auto* where : {"home", "root", "opt", "srv", "var"}) {
        if (!system) break;
        std::error_code none;
        const auto      top = fs::path{system->here("/")} / where;
        // Its programs can put a link there: what that leads to is none of this system's, and may be all there is here.
        if (!fs::is_directory(fs::symlink_status(top, none))) continue;
        for (fs::recursive_directory_iterator it {top, fs::directory_options::skip_permission_denied, none}, end; !none && it != end; it.increment(none)) {
            std::error_code gone;
            if (it->is_symlink(gone) || !it->is_regular_file(gone)) continue;
            const auto size = it->file_size(gone);
            ++out.first, out.second += gone ? 0 : size;
        }
    }
    return out;
}

std::expected<void, Problems> Systems::remove(const std::string& name) const {
    std::error_code none;
    const bool begun = fs::exists(fs::path{xlings_.directory()} / "config/subos" / name, none);
    const auto marker = making_of(home_.systems(), name);
    if (!can_be_called(name) || (!System::there(xlings_.directory(), name) && !begun && left_over(name).empty() && !not_finished(home_.systems(), name))) return no(std::format("the system {}", name), "is none of yours", "luban ls");
    const auto one_at_a_time = held(home_, name);
    if (!one_at_a_time) return std::unexpected(one_at_a_time.error());
    tell(Progress::Kind::step, std::format("removing {}", name));
    // Of one that was not finished xlings may know anything or nothing: what it knows is asked for, and what came with it goes.
    if (fs::exists(marker, none)) {
        const auto brought = words(json_in(marker), "brought");
        clear(name, {});
        take_back(brought);
        if (!gone(name, {})) return no(std::format("the system {}", name), "could not be removed whole", std::format("luban rm {} once more", name));
        fs::remove(marker, none);
        return {};
    }
    if (System::there(xlings_.directory(), name) || begun)
        if (const auto done = take_away(name, tell_); !done) return done;
    clear(name, {});
    return {};
}

}  // namespace luban
