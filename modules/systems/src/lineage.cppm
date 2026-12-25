// luban.systems.lineage: where a system comes from: the packages it is made of one upon the other, the last of them luban's own. What
// somebody else put on top is shown and agreed to before anything is made of it.
export module luban.systems.lineage;

import std;
export import luban.systems.offers;

export namespace luban {

// One of the packages a system is made from, and what that says of itself.
struct Layer {
    std::string ref, index;
    Json        manifest = Json::object();
    bool        official() const { return is_lubans(Named::of(ref), index); }
    std::string name() const;    // as it calls itself, `myos`
};

struct Lineage {
    std::vector<Layer>       layers;      // the one that was named first
    std::vector<std::string> packages;    // of all of them

    // Luban's own that it stands on; nothing where it stands on none.
    const Layer* base() const;
    // `Luban tiny 2026.10.24.1`, or `myos 1.0 (Luban desktop)`.
    std::string  title() const;
    // One of the settings its layers state, the uppermost first; empty where none does.
    std::string  setting(std::string_view name) const;
    // What it needs that luban does not know of; empty where there is nothing.
    std::string  needs() const;
    // What it says of itself in `/etc/os-release`; empty where luban's own layer says it.
    std::string  os_release() const;
    // What those that are not luban's own bring, each in a line.
    std::vector<std::string> beyond() const;
};
// As xlings plans it (`subos_plan`).
Lineage read_lineage(const Json& plan);

// A package that goes into a system beside what that is made from: one as it is installed everywhere, where it comes from luban's index.
struct Extra {
    std::string ref, index;
    bool        desktop { false };
    bool        official() const { return index == kLubansIndex; }
};

// What is agreed to, once: all of it that is not luban's own, whole. Empty where everything is.
std::string agreement_key(const Lineage& lineage, std::span<const Extra> extras);

}  // namespace luban

module :private;

import luban.sha.sha256;

namespace luban {

namespace {

// What a package says to luban, `luban` of its manifest.
Json said_to_luban(const Json& manifest) {
    const auto it = manifest.is_object() ? manifest.find("luban") : manifest.end();
    return it != manifest.end() && it->is_object() ? *it : Json::object();
}

std::string word(const Json& of, std::string_view name) {
    const auto it = of.is_object() ? of.find(name) : of.end();
    return it != of.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

// What a package may ask of whoever makes a system of it, and up to which level that is known here.
constexpr std::pair<std::string_view, int> kKnown[] = {{"root-layout", 2}, {"luban-manifest", 1}, {"gpu", 1}};

bool known(std::string_view need) {
    int level = 1;
    if (const auto at = need.find(">="); at != need.npos) {
        const auto text = need.substr(at + 2);
        if (std::from_chars(text.data(), text.data() + text.size(), level).ec != std::errc{}) return false;
        need = need.substr(0, at);
    }
    return std::ranges::any_of(kKnown, [&](const auto& k) { return k.first == need && k.second >= level; });
}

// In quotes of a shell's, as that file is read.
std::string in_quotes(std::string_view text) {
    std::string out {"\""};
    for (const char c : text)
        if (static_cast<unsigned char>(c) >= ' ' && !std::string_view{"\"\\$`"}.contains(c)) out += c;
    return out + "\"";
}

}  // namespace

std::string Layer::name() const {
    if (auto own = word(said_to_luban(manifest).value("os", Json::object()), "name"); !own.empty()) return own;
    const auto named = Named::of(ref);
    return official() ? short_name(named) : named.name;
}

const Layer* Lineage::base() const {
    const auto it = std::ranges::find_if(layers, &Layer::official);
    return it == layers.end() ? nullptr : &*it;
}

std::string Lineage::title() const {
    if (layers.empty()) return {};
    const auto& top     = layers.front();
    const auto  version = Named::of(top.ref).version;
    if (top.official()) return std::format("Luban {}{}{}", top.name(), version.empty() ? "" : " ", version);
    return std::format("{}{}{}{}", top.name(), version.empty() ? "" : " ", version, base() ? std::format(" (Luban {})", base()->name()) : "");
}

std::string Lineage::setting(std::string_view name) const {
    for (const auto& l : layers)
        if (auto said = word(said_to_luban(l.manifest).value("settings", Json::object()), name); !said.empty()) return said;
    return {};
}

std::string Lineage::needs() const {
    for (const auto& l : layers)
        for (const auto& need : said_to_luban(l.manifest).value("requires", Json::array()))
            if (!need.is_string() || !known(need.get<std::string>())) return need.is_string() ? need.get<std::string>() : need.dump();
    return {};
}

std::string Lineage::os_release() const {
    if (layers.empty() || layers.front().official()) return {};
    const auto& top = layers.front();
    std::string id;
    for (const char c : top.name()) id += (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' ? c : c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : '-';
    return std::format("NAME={}\nID={}\nID_LIKE=luban\nVERSION_ID={}\nPRETTY_NAME={}\n", in_quotes(top.name()), id, in_quotes(Named::of(top.ref).version), in_quotes(title()));
}

std::vector<std::string> Lineage::beyond() const {
    std::vector<std::string> out;
    for (const auto& l : layers) {
        if (l.official()) continue;
        out.push_back(std::format("{}, from the index {}", l.ref, l.index.empty() ? "that is not named" : l.index));
        if (const auto own = l.manifest.value("packages", Json::array()); own.is_array() && !own.empty())
            out.push_back(std::format("  its packages: {}", own | std::views::filter([](const Json& p) { return p.is_string(); }) | std::views::transform([](const Json& p) { return p.get<std::string>(); })
                                                                | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()));
        if (const auto policy = word(l.manifest, "policy"); !policy.empty()) out.push_back(std::format("  what holds it: {}", policy));
        if (const auto settings = said_to_luban(l.manifest).value("settings", Json::object()); settings.is_object() && !settings.empty()) out.push_back(std::format("  its settings: {}", settings.dump()));
    }
    return out;
}

Lineage read_lineage(const Json& plan) {
    Lineage out;
    if (!plan.is_object()) return out;
    for (const auto& l : plan.value("layers", Json::array()))
        if (l.is_object()) out.layers.push_back({word(l, "ref"), word(l, "index"), l.value("manifest", Json::object())});
    for (const auto& p : plan.value("packages", Json::array()))
        if (p.is_string()) out.packages.push_back(p.get<std::string>());
    return out;
}

std::string agreement_key(const Lineage& lineage, std::span<const Extra> extras) {
    Json what = Json::array();
    for (const auto& l : lineage.layers)
        if (!l.official()) what.push_back({{"ref", l.ref}, {"index", l.index}, {"manifest", l.manifest}});
    for (const auto& e : extras)
        if (!e.official()) what.push_back({{"ref", e.ref}, {"index", e.index}});
    return what.empty() ? std::string{} : sha256::hex(what.dump(-1, ' ', false, Json::error_handler_t::replace));
}

}  // namespace luban
