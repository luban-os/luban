// luban.systems.offers: what the indexes a person has offer of systems: distributions to make one from, and desktops to put into one.
export module luban.systems.offers;

import std;
export import luban.systems.xlings;

export namespace luban {

// The index whose word is luban's own for a name in `luban:`.
inline constexpr std::string_view kLubansIndex = "xim";

// A package as it is named: `luban:tiny@2026.10.24.1`.
struct Named {
    std::string index_name, name, version;    // the part before `:` first
    static Named of(std::string_view text);
    std::string whole() const;
};
// Whether it is one of luban's own editions, which nobody has to agree to: by its name, and the index it comes from.
bool is_lubans(const Named& package, std::string_view index);
// What a person calls one of these: `core` for `luban:core`, and for `subos:luban-core`, as it was called before.
std::string short_name(const Named& package);

struct Offer {
    std::string              ref, name, version, index, status, about, summary;
    bool                     official { false };
    std::optional<int>       weight;     // of a desktop: 1 the lightest, 4 the heaviest
    std::string              gpu;        // `better` or `needed`
    std::string              cannot;     // why it cannot be had here; empty where it can
    std::vector<std::string> keywords;
};
struct Offers {
    std::vector<Offer> systems, desktops;
};
Json to_json(const Offer& offer);
// Whether a word somebody looks for is about it.
bool about(const Offer& offer, std::string_view word);

// The packages of one answer (`search_packages`), as they are offered here: each edition by its newer name alone, what is no longer
// kept left out, luban's own first. `processor`: this system's, `x86_64`.
std::vector<Offer> read_offers(const Json& packages, std::string_view processor);

std::expected<Offers, Problems> offers(const Xlings& xlings);
// Luban's own system of that name, with the version it is asked for in; or what there is.
std::expected<std::string, subos::Problem> edition(const Offers& offers, std::string_view called);
std::optional<std::string>                 desktop(const Offers& offers, std::string_view called);

}  // namespace luban

module :private;

import mcpplibs.os.machine;

namespace luban {

namespace {

std::string word(const Json& of, const char* name) {
    const auto it = of.is_object() ? of.find(name) : of.end();
    return it != of.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

std::string lower(std::string_view text) {
    return text | std::views::transform([](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; }) | std::ranges::to<std::string>();
}

// The names a processor goes by.
std::string processor_of(std::string name) {
    name = lower(name);
    if (name == "arm64") return "aarch64";
    if (name == "amd64" || name == "x64") return "x86_64";
    return name;
}

}  // namespace

Named Named::of(std::string_view text) {
    Named out;
    if (const auto at = text.rfind('@'); at != text.npos) out.version = text.substr(at + 1), text = text.substr(0, at);
    if (const auto colon = text.find(':'); colon != text.npos) out.index_name = text.substr(0, colon), text = text.substr(colon + 1);
    out.name = text;
    return out;
}

std::string Named::whole() const { return std::format("{}{}{}{}{}", index_name, index_name.empty() ? "" : ":", name, version.empty() ? "" : "@", version); }

bool is_lubans(const Named& p, std::string_view index) { return index == kLubansIndex && (p.index_name == "luban" || (p.index_name == "subos" && p.name.starts_with("luban-"))); }

std::string short_name(const Named& p) { return p.index_name == "subos" && p.name.starts_with("luban-") ? p.name.substr(6) : p.name; }

Json to_json(const Offer& o) {
    Json out {{"ref", o.ref}, {"name", o.name}, {"version", o.version}, {"index", o.index}, {"official", o.official}, {"status", o.status}, {"description", o.about}, {"available", o.cannot.empty()}};
    if (!o.summary.empty()) out["summary"] = o.summary;
    if (o.weight) out["weight"] = *o.weight;
    if (!o.gpu.empty()) out["gpu"] = o.gpu;
    if (!o.cannot.empty()) out["why"] = o.cannot;
    return out;
}

bool about(const Offer& o, std::string_view asked) {
    const auto word = lower(asked);
    const auto has  = [&](std::string_view text) { return lower(text).contains(word); };
    return has(o.ref) || has(o.name) || has(o.about) || has(o.summary) || std::ranges::any_of(o.keywords, has);
}

std::vector<Offer> read_offers(const Json& packages, std::string_view processor) {
    std::vector<Offer> out;
    if (!packages.is_array()) return out;
    for (const auto& p : packages) {
        if (!p.is_object() || word(p, "status") == "deprecated") continue;
        const Named named {word(p, "namespace"), word(p, "name"), {}};
        if (named.name.empty()) continue;
        Offer o {.ref = named.whole(), .name = named.name, .version = word(p, "version"), .index = word(p, "index"), .status = word(p, "status"), .about = word(p, "description"), .summary = {}};
        o.official = is_lubans(named, o.index);
        if (o.official) o.name = short_name(named);
        if (const auto of = p.value("archs", Json::array()); of.is_array() && !of.empty() && !processor.empty()
            && std::ranges::none_of(of, [&](const Json& one) { return one.is_string() && processor_of(one.get<std::string>()) == processor_of(std::string{processor}); }))
            o.cannot = std::format("is not made for {}", processor_of(std::string{processor}));
        for (const auto& k : p.value("keywords", Json::array()))
            if (k.is_string()) o.keywords.push_back(k.get<std::string>());
        const auto extensions = p.value("extensions", Json::object());
        const auto lubans     = extensions.is_object() ? extensions.value("luban", Json::object()) : Json::object();
        if (lubans.is_object()) {
            o.summary = word(lubans.value("summary", Json::object()), "en");
            if (const auto tier = lubans.find("tier"); tier != lubans.end() && tier->is_number_integer() && *tier >= 1 && *tier <= 4) o.weight = tier->get<int>();
            if (const auto gpu = word(lubans, "gpu"); gpu == "better" || gpu == "needed") o.gpu = gpu;
        }
        // Of two of one short name the newer name is the one that is kept.
        const auto same = std::ranges::find_if(out, [&](const Offer& other) { return o.official && other.official && other.name == o.name; });
        if (same == out.end()) out.push_back(std::move(o));
        else if (named.index_name == "luban") *same = std::move(o);
    }
    std::ranges::stable_sort(out, {}, [](const Offer& o) { return std::tuple{o.weight.value_or(5), !o.official, o.name}; });
    return out;
}

std::expected<Offers, Problems> offers(const Xlings& xlings) {
    // Each waits for a program of its own, and both are asked at once.
    const auto found = [&](std::string category) -> std::expected<std::vector<Offer>, Problems> {
        const auto said = xlings.ask("search_packages", {{"keyword", ""}, {"category", category}});
        if (!said) return std::unexpected(said.error());
        return read_offers(said->last("packages").value_or(Json::array()), mcpplibs::os::machine::arch());
    };
    auto       desktops = std::async(std::launch::async, found, "luban-desktop");
    auto       systems  = found("distribution");
    auto       others   = desktops.get();
    if (!systems) return std::unexpected(systems.error());
    if (!others) return std::unexpected(others.error());
    return Offers{std::move(*systems), std::move(*others)};
}

std::expected<std::string, subos::Problem> edition(const Offers& all, std::string_view called) {
    auto asked = Named::of(called);
    if (asked.name.starts_with("luban-")) asked.name.erase(0, 6);
    const auto one = std::ranges::find_if(all.systems, [&](const Offer& o) { return o.official && o.name == asked.name; });
    if (one != all.systems.end() && asked.index_name.empty()) return one->ref + (asked.version.empty() ? "" : "@" + asked.version);
    if (!asked.index_name.empty())
        return std::unexpected(subos::Problem{std::format("the edition {}", called), "is the whole name of a package, and an edition is one of luban's own by its short name", std::format("--xpkg {}", called)});
    if (desktop(all, asked.name)) return std::unexpected(subos::Problem{std::format("the edition {}", asked.name), "is a desktop and no system", std::format("--desktop {}", asked.name)});
    const auto names = all.systems | std::views::filter(&Offer::official) | std::views::transform(&Offer::name) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>();
    return std::unexpected(subos::Problem{std::format("the edition {}", asked.name), "is none there is", names.empty() ? "xlings update" : names});
}

std::optional<std::string> desktop(const Offers& all, std::string_view called) {
    const auto one = std::ranges::find_if(all.desktops, [&](const Offer& o) { return o.official && o.name == called; });
    return one == all.desktops.end() ? std::nullopt : std::optional{one->ref};
}

}  // namespace luban
