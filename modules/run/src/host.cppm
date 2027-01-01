// luban.run.host: what a run may have of the host, the computer that started it, beside what its environment gives (docs/03-environments.md).
// Five kinds of it, each let, refused, or asked for the first time; or let for what is named and refused for all else. It is said
// outside, when the run is asked for, and written down with the run: nothing within says it anew, and a run within another has no more.
export module luban.run.host;

import std;
import nlohmann.json;

export namespace luban {

enum class Of_host : std::uint8_t {
    notify,       // tell the person something
    open,         // open a link or a file with a program there
    clipboard,    // what is copied there, both ways
    ports,        // what listens there at its loopback
    run           // commands
};
inline constexpr std::array<std::string_view, 5> kOfHost {"notify", "open", "clipboard", "ports", "run"};
constexpr std::string_view name_of(Of_host kind) { return kOfHost[static_cast<std::size_t>(kind)]; }
std::optional<Of_host>     of_host(std::string_view name);

enum class Lets : std::uint8_t { no, ask, yes };
inline constexpr std::array<std::string_view, 3> kLetWords {"no", "ask", "yes"};

// One kind. With `only`, those are let, and nothing else is: `lets` is `no` then.
struct Of_it {
    Lets                     lets { Lets::ask };
    std::vector<std::string> only {};
    bool operator==(const Of_it&) const = default;
};

struct Host_may {
    std::string           level { "ask" };    // none, ask, common, all: what each kind begins with
    std::array<Of_it, 5>  kinds {{{Lets::yes}, {}, {}, {}, {}}};
    std::string           by {};              // who says it: a file, or the command line; empty: nobody did
    const Of_it&          operator[](Of_host kind) const { return kinds[static_cast<std::size_t>(kind)]; }
    Of_it&                operator[](Of_host kind) { return kinds[static_cast<std::size_t>(kind)]; }
    bool                  operator==(const Host_may&) const = default;
};
inline constexpr std::array<std::string_view, 4> kHostLevels {"none", "ask", "common", "all"};
// What a level begins with; nothing: it is none.
std::optional<Host_may> host_at(std::string_view level);

// What is written of one kind: `yes`, `no`, `ask`, `*` for `yes`, or those that are let. Nothing: it is none of these for that kind.
std::optional<Of_it> read_of_it(Of_host kind, std::span<const std::string> words);

// What is said of a thing of that kind: `git`, `5432`.
Lets lets(const Host_may& may, Of_host kind, std::string_view what = {});
// Whether some command may be done there without a word: whoever can has nothing that holds them (docs/03).
bool runs_there(const Host_may& may);
// As much of it as the other has as well.
Host_may within(Host_may may, const Host_may& outer);
// `git, code` or `yes`, for whoever reads it.
std::string in_words(const Of_it& one);

nlohmann::json          to_json(const Host_may& may);
std::optional<Host_may> read_host_may(const nlohmann::json& json);

}  // namespace luban

module :private;

namespace luban {

std::optional<Of_host> of_host(std::string_view name) {
    const auto it = std::ranges::find(kOfHost, name);
    return it == kOfHost.end() ? std::nullopt : std::optional{static_cast<Of_host>(it - kOfHost.begin())};
}

std::optional<Host_may> host_at(std::string_view level) {
    using enum Lets;
    //                                                                          notify open clipboard ports run
    constexpr std::pair<std::string_view, std::array<Lets, 5>> levels[] = {{"none", {no, no, no, no, no}}, {"ask", {yes, ask, ask, ask, ask}},
                                                                            {"common", {yes, yes, ask, ask, ask}}, {"all", {yes, yes, yes, yes, yes}}};
    const auto it = std::ranges::find(levels, level, &std::pair<std::string_view, std::array<Lets, 5>>::first);
    if (it == std::end(levels)) return std::nullopt;
    Host_may out {.level = std::string{level}};
    for (std::size_t i = 0; i < 5; ++i) out.kinds[i] = {it->second[i]};
    return out;
}

std::optional<Of_it> read_of_it(Of_host kind, std::span<const std::string> words) {
    if (words.size() == 1) {
        if (words.front() == "*") return Of_it{Lets::yes};
        if (const auto it = std::ranges::find(kLetWords, words.front()); it != kLetWords.end()) return Of_it{static_cast<Lets>(it - kLetWords.begin())};
    }
    const auto is_one = [&](const std::string& word) {
        if (kind == Of_host::run) return !word.empty() && word.size() <= 64 && word.find_first_of("/\\ \t\n*") == word.npos && word.front() != '-';
        std::uint16_t port = 0;
        return std::from_chars(word.data(), word.data() + word.size(), port).ptr == word.data() + word.size() && port != 0;
    };
    // Of the others there is nothing to name.
    if ((kind != Of_host::run && kind != Of_host::ports) || !std::ranges::all_of(words, is_one)) return std::nullopt;
    return Of_it{Lets::no, {words.begin(), words.end()}};
}

Lets lets(const Host_may& may, Of_host kind, std::string_view what) {
    const auto& one = may[kind];
    return !what.empty() && std::ranges::contains(one.only, what) ? Lets::yes : one.lets;
}

bool runs_there(const Host_may& may) { return may[Of_host::run].lets == Lets::yes || !may[Of_host::run].only.empty(); }

Host_may within(Host_may may, const Host_may& outer) {
    bool less = false;
    for (std::size_t i = 0; i < kOfHost.size(); ++i) {
        const auto was = may.kinds[i];
        const auto& out = outer.kinds[i];
        auto&       in  = may.kinds[i];
        if (!out.only.empty()) {
            if (in.only.empty()) in.only = in.lets == Lets::yes ? out.only : std::vector<std::string>{};    // what would be asked is refused there
            else std::erase_if(in.only, [&](const std::string& one) { return !std::ranges::contains(out.only, one); });
            in.lets = Lets::no;
        } else if (!in.only.empty()) {
            if (out.lets != Lets::yes) in = {out.lets};
        } else {
            in.lets = std::min(in.lets, out.lets);
        }
        less = less || in != was;
    }
    if (less) may.level = outer.level, may.by = outer.by;
    return may;
}

std::string in_words(const Of_it& one) { return one.only.empty() ? std::string{kLetWords[static_cast<std::size_t>(one.lets)]} : one.only | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>(); }

nlohmann::json to_json(const Host_may& may) {
    nlohmann::json out {{"level", may.level}};
    if (!may.by.empty()) out["by"] = may.by;
    for (std::size_t i = 0; i < kOfHost.size(); ++i) {
        const auto& one = may.kinds[i];
        out[std::string{kOfHost[i]}] = one.only.empty() ? nlohmann::json(kLetWords[static_cast<std::size_t>(one.lets)]) : nlohmann::json(one.only);
    }
    return out;
}

std::optional<Host_may> read_host_may(const nlohmann::json& json) {
    if (!json.is_object()) return std::nullopt;
    const auto word = [&](const char* name) { const auto it = json.find(name); return it != json.end() && it->is_string() ? it->get<std::string>() : std::string{}; };
    auto out = host_at(word("level"));
    if (!out) return std::nullopt;
    out->by = word("by");
    for (std::size_t i = 0; i < kOfHost.size(); ++i) {
        const auto it = json.find(kOfHost[i]);
        if (it == json.end()) continue;
        std::vector<std::string> words;
        if (it->is_string()) words = {it->get<std::string>()};
        else if (it->is_array())
            for (const auto& one : *it) words.push_back(one.is_string() ? one.get<std::string>() : one.dump());
        const auto one = read_of_it(static_cast<Of_host>(i), words);
        if (!one) return std::nullopt;
        out->kinds[i] = *one;
    }
    return out;
}

}  // namespace luban
