// luban.image.portable: a system as one file, `box.luban`, which another luban makes the same system from without a network. In it are what
// it is made from, the files of whoever worked in it, the packages it stands on and the index that names them. It is a `tar`:
//
//   manifest.json     what it is
//   state/...         `/etc`, `/root`, `/home`, `/var`, `/opt` and `/srv`, as they are
//   payloads/...      each package, `xim-x-glibc/2.44.3`
//   index/...         the indexes
//
// Not in it is who the system is: the number of its machine is made anew.
export module luban.image.portable;

import std;
export import luban.systems;
export import luban.image.listing;

export namespace luban {

// The files of a system that are its own, and no package's.
inline constexpr std::array<std::string_view, 6> kState {"etc", "root", "home", "var", "opt", "srv"};

struct Portable {
    std::string              name;
    Lineage                  lineage;
    std::vector<std::string> packages;    // all that are in it, by their whole names
    std::vector<std::string> payloads;    // those it carries the files of, `xim-x-glibc/2.44.3`
    std::size_t              files { 0 };
    // One that was written before there were environments a person writes: what was settled of it.
    Json                     settings = Json::object(), policy = Json::object();
};

// Writes the system of that name. Whether the file is there is seen to by whoever asks.
std::expected<Portable, Problems> write_portable(const Systems& systems, const std::string& name, const std::filesystem::path& to, const Sink& tell, std::stop_token over);
// What a file says it is, and that all of it reads.
std::expected<Portable, Problems> read_portable(const std::filesystem::path& file, std::stop_token over = {});
Portable                          read_manifest(const Json& manifest);
// Makes the system it is under this name. `beside`: a directory of the person's with room for what is in it.
std::expected<Standing, Problems> make_from(const Systems& systems, const Portable& what, const std::filesystem::path& file, const std::string& name, const std::filesystem::path& beside, const Tried& tried, const Sink& tell,
                                            std::stop_token over);

}  // namespace luban

module :private;

import luban.home;
import luban.image.carried;
import luban.image.tar;
import mcpplibs.os.fs;

namespace luban {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

namespace {

constexpr std::string_view kFormat = "luban-environment";
constexpr int              kNow = 2;    // the second says what it is made of; the first is read as well
constexpr std::size_t      kMostManifest = 64 << 20;

std::unexpected<Problems> no(std::string where, std::string what, std::string help = {}) { return std::unexpected(Problems{{std::move(where), std::move(what), std::move(help)}}); }

Json json_in(const fs::path& file) {
    const auto text = read_file(file);
    auto       json = text && *text ? read_json(**text) : Json::object();
    return json.is_object() ? json : Json::object();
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

// A name a store has for a package, a version or an index. What xlings places is made beside it as `<name>.offline` first.
bool a_stores_name(std::string_view name) { return !name.empty() && !name.starts_with('.') && !name.ends_with(".offline"); }

// `<namespace>-x-<name>`.
bool a_packages_name(std::string_view name) {
    const auto at = name.find("-x-");
    return a_stores_name(name) && at != name.npos && at != 0 && at + 3 < name.size();
}

// One of the usual two, or a plain name that is nothing else beside the packages of a home.
bool an_indexes_name(std::string_view name) {
    static constexpr std::string_view usual[] = {"xim-pkgindex", "xim-index-repos"};
    static constexpr std::string_view others[] = {"archive-index", "bound", "kept-by-the-home", "libs", "local-indexrepo", "logs", "roots", "runtimedir", "stale", "team", "trash", "xim-pkgindex-local", "xpkgs"};
    const auto plain_one = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.'; };
    return std::ranges::contains(usual, name)
        || (a_stores_name(name) && std::ranges::all_of(name, plain_one) && !name.ends_with(".json") && !name.ends_with(".tsv") && !std::ranges::contains(others, name));
}

// xlings is given what is carried by its names, and follows a link at a package's or an index's: each of those is a real directory with a
// name a store has, or nothing of the archive is taken. Why not, of one of its entries; nothing where it may be.
std::optional<std::string> not_carried(std::string_view name, bool directory) {
    const auto parts = name | std::views::split('/') | std::views::transform([](auto part) { return std::string_view{part}; }) | std::ranges::to<std::vector<std::string_view>>();
    const bool wrong = parts[0] == "payloads" ? (parts.size() <= 3 && !directory) || (parts.size() > 1 && !a_packages_name(parts[1])) || (parts.size() > 2 && !a_stores_name(parts[2]))
                       : parts[0] == "index"  ? (parts.size() <= 2 && !directory) || (parts.size() > 1 && !an_indexes_name(parts[1]))
                                              : false;
    return wrong ? std::optional{std::format("holds `{}`, where only a directory of a package or an index can be", name)} : std::nullopt;
}

constexpr std::string_view kNotExported = "it was not exported as a system is: ask whoever gave it for another";

// The indexes beside the packages of a system: the usual ones, and those its home names.
std::vector<std::pair<std::string, fs::path>> indexes_of(const fs::path& domain) {
    std::set<std::string> names {"xim-pkgindex", "xim-index-repos"};
    const auto repos = json_in(domain / ".xlings.json").value("index_repos", Json::array());
    if (repos.is_array())
        for (const auto& r : repos)
            if (const auto name = word(r, "name"); name != "xim" && an_indexes_name(name)) names.insert(name);
    std::vector<std::pair<std::string, fs::path>> out;
    std::error_code none;
    for (const auto& name : names)
        // One may be a link to where it is kept.
        if (auto at = fs::canonical(domain / "data" / name, none); !none && fs::is_directory(at, none)) out.emplace_back(name, std::move(at));
    return out;
}

// As the first form says which packages are in it: each program, its versions, and which package brings which.
std::vector<std::string> packages_said_before(const Json& manifest) {
    std::set<std::string> out;
    const auto providers = manifest.value("providers", Json::object());
    const auto all       = manifest.value("packages", Json::object());
    if (!all.is_object()) return {};
    for (const auto& [program, is] : all.get<Json::object_t>()) {
        std::vector<std::string> versions = is.is_string() ? std::vector{is.get<std::string>()} : words(is, "installed");
        if (const auto active = word(is, "active"); !active.empty() && !std::ranges::contains(versions, active)) versions.push_back(active);
        for (const auto& version : versions) {
            const auto of = providers.is_object() ? providers.find(program) : providers.end();
            if (const auto spec = of != providers.end() ? word(*of, version) : std::string{}; !spec.empty()) out.insert(spec);
            else if (const auto colon = version.find(':'); colon != version.npos) out.insert(std::format("{}:{}@{}", version.substr(0, colon), program, version.substr(colon + 1)));
        }
    }
    return {out.begin(), out.end()};
}

// How many programs a package has registered is counted by the xlings that installed it; to another one that has none of them the package
// is one whose installation broke off, and is fetched again.
std::expected<void, std::string> forget_registrations(const fs::path& payloads) {
    std::error_code none;
    for (fs::directory_iterator name {payloads, none}, end; !none && name != end; name.increment(none))
        for (fs::directory_iterator version {name->path(), none}; !none && version != end; version.increment(none)) {
            // Only a file of the package's own: a link there is not read, and writing replaces the file by its name, through nothing.
            const auto      file = version->path() / ".xpkg-install.json";
            std::error_code gone;
            if (fs::symlink_status(file, gone).type() != fs::file_type::regular) continue;
            auto json = json_in(file);
            if (json.erase("registered") == 0) continue;
            if (auto done = write_file(file, json.dump(2) + "\n"); !done) return done;
        }
    return {};
}

}  // namespace

Portable read_manifest(const Json& m) {
    Portable   out {.name = word(m, "name")};
    const auto edition = m.value("edition", Json::object());
    if (const auto layers = m.find("lineage"); layers != m.end() && layers->is_object()) out.lineage = read_lineage(*layers);
    else if (const auto ref = word(edition, "ref"); !ref.empty()) {
        out.lineage.layers.push_back({ref, word(edition, "index"), Json::object()});
        const auto chain = words(edition, "chain"), from = words(edition, "chain_index");
        for (std::size_t i = 0; i < chain.size(); ++i) out.lineage.layers.push_back({chain[i], i < from.size() ? from[i] : std::string{}, Json::object()});
    }
    out.packages = m.contains("lineage") ? words(m, "packages") : packages_said_before(m);
    if (const auto it = m.find("settings"); it != m.end() && it->is_object()) out.settings = *it;
    if (const auto it = m.find("policy"); it != m.end() && it->is_object()) out.policy = *it;
    return out;
}

std::expected<Portable, Problems> write_portable(const Systems& systems, const std::string& name, const fs::path& to, const Sink& tell, std::stop_token over) {
    const auto system = System::named(systems.xlings().directory(), name);
    if (!system) return std::unexpected(Problems{system.error()});
    const auto standing = systems.standing(name);
    if (!standing) return std::unexpected(Problems{standing.error()});
    const auto instance = Systems::instance_of(*system), domain = instance.parent_path().parent_path();
    const auto edition  = Systems::owners_file(*system).value("edition", Json::object());

    Portable out {.name = name, .packages = standing->packages};
    const auto manifest = json_in(instance / ".xlings.json");
    out.lineage.layers.push_back({word(edition, "ref"), word(edition, "index"), Json{{"luban", manifest.value("luban", Json::object())}, {"packages", words(manifest, "packages")}, {"policy", word(manifest, "policy")}}});
    const auto from = words(edition, "chain_index");
    for (std::size_t i = 0; i < standing->chain.size(); ++i) out.lineage.layers.push_back({standing->chain[i], i < from.size() ? from[i] : std::string{}, Json::object()});

    if (tell) tell({.kind = Progress::Kind::step, .text = std::format("reading {}", name)});
    Listing all;
    const auto add = [&](const fs::path& directory, const std::string& at, const Adding& how = {}) {
        all.push_back({.kind = Entry::Kind::directory, .at = at, .from = directory, .mode = 0755});
        return add_tree(all, directory, at, how);
    };
    std::error_code none;
    const fs::path  root {system->here("/")};
    // What is of the moment, or of this computer, is not the system's; nor what a program can make again, as it is kept in a cache.
    Adding own {.without = {"state/etc/machine-id", "state/etc/resolv.conf", "state/var/tmp", "state/var/cache", "state/root/.cache"}, .never = {}};
    for (fs::directory_iterator it {root / "home", none}, end; !none && it != end; it.increment(none)) own.without.insert(std::format("state/home/{}/.cache", it->path().filename().string()));
    for (const auto part : kState)
        if (fs::is_directory(fs::symlink_status(root / part, none)))
            if (auto done = add(root / part, std::format("state/{}", part), own); !done) return no(std::format("the system {}", name), done.error());

    // A link that goes up more often than there are directories ends at the root, there as here; in an archive it would leave that.
    for (auto& e : all) {
        const auto name = std::string_view{e.at}.substr(std::string_view{"state/"}.size());
        if (e.kind == Entry::Kind::link && !leads_beneath(name, e.text)) e.text = beneath(e.text, std::format("/{}", name.substr(0, name.rfind('/'))));
    }

    std::set<std::string> leads;
    links_in(system->here("/usr"), "/usr", leads);
    // `/etc` is a directory that its programs can replace: where that is a link, what it leads to is not looked into from here.
    if (fs::is_directory(fs::symlink_status(root / "etc", none))) links_in(system->here("/etc"), "/etc", leads);
    for (const auto& p : system->places())
        if (p.at.starts_with("/usr/")) leads.insert(beneath(plain(fs::path{system->here(p.at)}.lexically_relative(domain).generic_string()), "/xlings") + "/");
    auto named = standing->packages;
    named.append_range(standing->chain);
    named.push_back(standing->edition);
    const auto packages = packages_of(*system, leads, named);
    if (!packages) return std::unexpected(Problems{packages.error()});
    for (const auto& p : *packages) {
        // What another luban would not take is not written.
        if (const auto wrong = not_carried("payloads/" + p.name, true)) return no(p.name, "is no name a store has for a package and its version", std::format("luban status {} --check", name));
        if (auto done = add(p.here, "payloads/" + p.name); !done) return no(p.name, done.error());
    }
    const auto indexes = indexes_of(domain);
    // One that was imported with no network has none of luban's until there is one, and the file is made into a system only there.
    if (tell && std::ranges::none_of(indexes, [](const auto& one) { return one.first == "xim-pkgindex"; }))
        tell({.kind = Progress::Kind::note, .text = "there is no package index here to carry: this file makes a system only where there is a network"});
    for (const auto& [index, at] : indexes)
        if (auto done = add(at, "index/" + index, {.without = {}, .never = ".git"}); !done) return no(std::format("the index {}", index), done.error());
    if (auto done = read_modes(all, over); !done) return no(std::format("the system {}", name), done.error());

    Json lineage {{"layers", Json::array()}};
    for (const auto& l : out.lineage.layers) lineage["layers"].push_back({{"ref", l.ref}, {"index", l.index}, {"manifest", l.manifest}});
    const Json says {{"format", kFormat}, {"version", kNow}, {"name", name}, {"edition", edition}, {"lineage", std::move(lineage)}, {"packages", out.packages}};
    if (tell) tell({.kind = Progress::Kind::step, .text = std::format("writing {}", name)});
    std::ofstream file {to, std::ios::binary | std::ios::trunc};
    if (!file) return no(to.string(), "cannot be written");
    TarWriter writer {file};
    auto      done = writer.add({.at = "manifest.json", .text = says.dump(1) + "\n"});
    for (std::size_t i = 0; done && i < all.size(); ++i) {
        if (over.stop_requested()) return no(to.string(), std::string{kNoMore});
        if (tell && i % 64 == 0) tell({.text = all[i].at, .part = static_cast<double>(i) / static_cast<double>(all.size())});
        done = writer.add(all[i]);
    }
    if (done) done = writer.end();
    if (!done) return no(to.string(), done.error());
    out.files = all.size();
    return out;
}

std::expected<Portable, Problems> read_portable(const fs::path& file, std::stop_token over) {
    const auto where  = plain(file.string());
    auto       reader = TarReader::open(file);
    if (!reader) return no(where, reader.error());
    std::optional<Portable> out;
    std::size_t             files = 0;
    std::set<std::string>   payloads;
    for (;;) {
        if (over.stop_requested()) return no(where, std::string{kNoMore});
        const auto e = reader->next();
        if (!e) return no(where, e.error());
        if (!*e) break;
        if (const auto why = not_carried((*e)->at, (*e)->kind == Entry::Kind::directory)) return no(where, *why, std::string{kNotExported});
        if (const std::string_view at {(*e)->at}; at.starts_with("payloads/"))
            if (const auto one = at.find('/', std::string_view{"payloads/"}.size()); one != at.npos) payloads.emplace(at.substr(9, std::min(at.find('/', one + 1), at.size()) - 9));
        if ((*e)->at != "manifest.json") {
            ++files;
            continue;
        }
        const auto text = reader->text(kMostManifest);
        const auto json = text ? read_json(*text) : Json{};
        if (!text || !json.is_object() || word(json, "format") != kFormat) return no(where, "is no system that was exported");
        if (out) return no(where, "says twice what it is");
        // Whoever wrote it may have written a word where a number belongs.
        try {
            if (json.value("version", 0) > kNow) return no(where, "was written by a newer luban", "xlings update luban");
            out = read_manifest(json);
        } catch (const Json::exception& e) {
            return no(where, std::format("does not say what it is: {}", e.what()));
        }
    }
    if (!out) return no(where, "does not say what it is, and is no system that was exported");
    if (out->lineage.layers.empty() || !out->lineage.base()) return no(where, "is made from none of luban's editions");
    out->files = files;
    out->payloads.assign(payloads.begin(), payloads.end());
    return std::move(*out);
}

std::expected<Standing, Problems> make_from(const Systems& systems, const Portable& what, const fs::path& file, const std::string& name, const fs::path& beside, const Tried& tried, const Sink& tell, std::stop_token over) {
    if (const auto can = Systems::can_be_made(); !can) return std::unexpected(Problems{can.error()});
    if (const auto can = Systems::can_be_called(name); !can) return std::unexpected(Problems{can.error()});
    const auto where = plain(file.string());
    // Gone with this, whatever becomes of it.
    struct Room {
        fs::path at;
        ~Room() { static_cast<void>(os::fs::remove_tree(at)); }
    } const room {beside / std::format("carried-{}-{:08x}", name, std::random_device{}())};
    std::error_code none;
    if (const auto space = fs::space(beside, none); !none && space.available < 2 * fs::file_size(file, none)) return no(beside.string(), "has too little room for what is in it", std::format("{} MB are free", space.available >> 20));

    if (tell) tell({.kind = Progress::Kind::step, .text = std::format("unpacking what {} carries", where)});
    // Asked again of what is unpacked, whatever the file has said meanwhile: that is what xlings is given.
    for (const std::string part : {"payloads", "index"}) {
        std::optional<std::string> wrong;
        const auto told = [&](Entry& e) {
            if (const auto why = not_carried(part + "/" + e.at, e.kind == Entry::Kind::directory)) wrong = why;
            else if (tell) tell({.text = e.at});
            return !wrong;
        };
        if (auto done = unpack(file, part, room.at / part, told, over); !done) return no(where, done.error());
        if (wrong) return no(where, *wrong, std::string{kNotExported});
    }

    if (auto done = forget_registrations(room.at / "payloads"); !done) return no(where, done.error());

    Plan plan {.name = name, .from = what.lineage.layers.front().ref, .lineage = what.lineage, .key = {}, .agreed = true};
    const auto edition = words(what.lineage.layers.front().manifest, "packages");
    for (const auto& p : what.packages)
        if (!std::ranges::contains(edition, p)) plan.extras.push_back({p, {}, false});
    return systems.make(plan, std::nullopt, tried, room.at.string(), [&](const System& system) -> std::expected<void, Problems> {
        if (tell) tell({.kind = Progress::Kind::step, .text = "putting its files back"});
        const auto own = [&](Entry& e) {
            const auto top = e.at.substr(0, e.at.find('/'));
            // Of this computer, or in another place than its own; nobody becomes somebody else by a file of theirs.
            if (!std::ranges::contains(kState, top) || e.at == "etc/machine-id" || e.at == "etc/resolv.conf") return false;
            e.mode &= 01777;
            // Beside its root it is found by its name, and that may be another now.
            if (const auto was = std::format("/xlings/subos/{}/", what.name); e.kind == Entry::Kind::link && e.text.starts_with(was)) e.text = std::format("/xlings/subos/{}/{}", name, e.text.substr(was.size()));
            return true;
        };
        if (auto done = unpack(file, "state", system.here("/"), own, over); !done) return no(where, done.error());
        return {};
    });
}

}  // namespace luban
