// luban.environment.links: networks between machines, as home and an office have one each. Whoever is on a link finds the others there
// by name and by address, and beyond its router those of the link that is behind, as a computer at home finds the world; nobody comes in
// by a router. What is said of a link is in `links.toml`; one of which nothing is said is a network by itself. Nothing here is
// opened: where a name leads is worked out, and whoever has the machines makes the connection.
export module luban.environment.links;

import std;
export import luban.home.terms;
export import luban.run.record;

export namespace luban {

struct Link {
    std::string               behind;            // the link its router is on; empty: none
    std::string               range;             // `10.77.1`, of the addresses there; empty: one of its own
    std::chrono::milliseconds delay { 0 };       // of whatever crosses it
    std::chrono::seconds      forgets { 0 };     // its router: a connection nothing passed on for so long; 0: none
    bool                      apart { false };   // who is on it sees nobody else there, as guests of a network do
    bool operator==(const Link&) const = default;
};

// One that is on a link.
struct Member {
    RunId     run { 0 };
    On_a_link is;
};

// Where a name or an address leads.
struct Way {
    RunId                     to { 0 };
    std::string               from;            // the address whoever is there sees
    std::chrono::milliseconds delay { 0 };
    std::chrono::seconds      forgets { 0 };
};

class Links {
public:
    Links() = default;
    // Of a text of TOML, each link a table.
    static std::expected<Links, Problems> read(std::string_view toml);

    // By name, where something is said of it.
    const std::map<std::string, Link, std::less<>>& said() const { return said_; }
    Link                                            of(std::string_view link) const;
    // The first three numbers of its addresses. The router has the first of them.
    std::string range(std::string_view link) const;

    // The address of one that comes to a link: none that somebody there has, and where there is room none that somebody had a moment
    // ago, who is still looked for there.
    std::expected<std::string, std::string> free_address(std::string_view link, std::span<const Member> all) const;
    // Where `host` leads from `who`: to a machine; to nobody, which is why; or it is no matter of a link, and nothing is given.
    std::optional<std::expected<Way, std::string>> way(const Member& who, std::string_view host, std::span<const Member> all) const;
    // Whom a datagram to that address gets to: all on the same link, or one there. None passes a router.
    std::vector<Member> heard_by(const Member& who, std::string_view to, std::span<const Member> all) const;
    // What crosses its own link and every router on its way out.
    std::pair<std::chrono::milliseconds, std::chrono::seconds> out_of(std::string_view link) const;

private:
    std::vector<std::string> beyond(std::string_view link) const;    // it, and the links its router leads to, the nearest first

    std::map<std::string, Link, std::less<>> said_;
};

// Whether a link can be called that; and a machine on one, whose name is a host's, with points between its parts as well.
bool is_name_on_a_link(std::string_view name);
bool is_name_of_a_machine(std::string_view name);

}  // namespace luban

module :private;

import luban.home.config;
import luban.sha.sha256;

namespace luban {

namespace {

constexpr std::size_t kMostLinks = 1000, kDeepest = 8;    // and how many routers one may be behind
constexpr int         kRouter = 1, kFirst = 2, kLast = 199;    // of the last number of an address; those of routers on it are from 200 on

bool in_range(std::string_view address, std::string_view range) { return address.size() > range.size() && address.starts_with(range) && address[range.size()] == '.'; }

bool is_range(std::string_view text) {
    int parts = 0;
    for (const auto part : text | std::views::split('.')) {
        int n = -1;
        const auto [end, wrong] = std::from_chars(part.data(), part.data() + part.size(), n);
        if (wrong != std::errc{} || end != part.data() + part.size() || n < 0 || n > 255 || (part.size() > 1 && *part.data() == '0')) return false;
        ++parts;
    }
    return parts == 3 && !text.starts_with("127.") && text != "10.0.2";    // the last is what a machine sees as its own
}

}  // namespace

bool is_name_on_a_link(std::string_view name) {
    const auto may = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'; };
    return !name.empty() && name.size() <= 63 && std::ranges::all_of(name, may) && name.front() != '-' && std::ranges::any_of(name, [](char c) { return c > '9'; });
}

bool is_name_of_a_machine(std::string_view name) {
    const auto part = [](auto&& one) { return is_name_on_a_link(std::format("x{}", std::string_view{one.begin(), one.end()})) && !one.empty() && *one.begin() != '-'; };
    return name.size() <= 253 && std::ranges::all_of(name | std::views::split('.'), part) && std::ranges::any_of(name, [](char c) { return c >= 'a' && c <= 'z'; });
}

std::expected<Links, Problems> Links::read(std::string_view toml) {
    Links   out;
    Written file {toml, kMostLinks};
    for (const auto& name : file.names()) {
        auto one = file.table(name);
        Link link;
        if (!is_name_on_a_link(name)) one.say("", "is no name of a link", "small letters, digits, `-` and `_`, and not digits alone");
        link.behind = one.word("behind").value_or("");
        if (auto range = one.word("range")) {
            if (is_range(*range)) link.range = std::move(*range);
            else one.say("range", std::format("is `{}`, which are not the first three numbers of addresses", *range), "10.77.1");
        }
        if (const auto delay = one.number("delay")) {
            if (*delay <= 60'000) link.delay = std::chrono::milliseconds{*delay};
            else one.say("delay", "is more than a minute", "milliseconds");
        }
        link.forgets = one.time("forgets").value_or(std::chrono::seconds{0});
        link.apart   = one.yes("apart").value_or(false);
        out.said_.emplace(name, std::move(link));
    }
    auto wrong = file.problems();
    for (const auto& [name, link] : out.said_)
        if (!link.behind.empty() && (!is_name_on_a_link(link.behind) || out.beyond(name).size() > kDeepest))
            wrong.push_back({std::format("{}.behind", name), std::format("is `{}`, which leads nowhere", link.behind), "the name of another link, and none that is behind this one"});
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return out;
}

Link Links::of(std::string_view link) const {
    const auto it = said_.find(link);
    return it == said_.end() ? Link{} : it->second;
}

std::string Links::range(std::string_view link) const {
    if (auto range = of(link).range; !range.empty()) return range;
    // The same wherever it is asked, and written nowhere.
    unsigned   n    = 0;
    const auto word = sha256::hex(link).substr(0, 6);
    std::from_chars(word.data(), word.data() + word.size(), n, 16);
    return std::format("10.{}.{}", 64 + n % 64, (n >> 6) % 256);
}

std::vector<std::string> Links::beyond(std::string_view link) const {
    std::vector<std::string> out {std::string{link}};
    while (out.size() <= kDeepest) {
        auto next = of(out.back()).behind;
        if (next.empty()) break;
        out.push_back(std::move(next));
    }
    return out;
}

std::expected<std::string, std::string> Links::free_address(std::string_view link, std::span<const Member> all) const {
    const auto    range = this->range(link);
    std::set<int> had;
    for (const auto& m : all)
        if (int n = 0; m.is.link == link && in_range(m.is.address, range) && std::from_chars(m.is.address.data() + range.size() + 1, m.is.address.data() + m.is.address.size(), n).ec == std::errc{}) had.insert(n);
    const int after = had.empty() ? kFirst : *had.rbegin() + 1;
    if (after <= kLast) return std::format("{}.{}", range, after);
    for (int i = kFirst; i <= kLast; ++i)
        if (!had.contains(i)) return std::format("{}.{}", range, i);
    return std::unexpected(std::format("has {} machines, which is the most", kLast - kFirst + 1));
}

std::optional<std::expected<Way, std::string>> Links::way(const Member& who, std::string_view host, std::span<const Member> all) const {
    if (who.is.link.empty()) return std::unexpected(std::string{"is on no link now"});
    const auto links = beyond(who.is.link);
    Way        way {.from = who.is.address};
    for (std::size_t i = 0; i < links.size(); ++i) {
        const auto& link = links[i];
        const auto  is   = of(link);
        way.delay += is.delay;
        // The router of the link before is a machine of this one, whose address follows from its name.
        if (i > 0) {
            const auto before = std::ranges::count_if(said_, [&](const auto& one) { return one.second.behind == link && one.first < links[i - 1]; });
            way.from = std::format("{}.{}", range(link), kLast + 1 + before % 55);
            if (const auto forgets = of(links[i - 1]).forgets; forgets.count() && (!way.forgets.count() || forgets < way.forgets)) way.forgets = forgets;
        }
        const auto there = std::ranges::find_if(all, [&](const Member& m) { return m.is.link == link && (m.is.address == host || m.is.as == host); });
        if (there != all.end()) {
            if (is.apart && i == 0 && there->run != who.run) return std::unexpected(std::format("is on the link {}, where nobody sees another", link));
            way.to = there->run;
            return way;
        }
        if (in_range(host, range(link))) return std::unexpected(std::format("is nobody's address on the link {}", link));
    }
    // An address of a link that is behind a router is seen by nobody outside of it.
    return std::nullopt;
}

std::vector<Member> Links::heard_by(const Member& who, std::string_view to, std::span<const Member> all) const {
    std::vector<Member> out;
    if (who.is.link.empty() || of(who.is.link).apart) return out;
    const bool every = to == "255.255.255.255" || to == "10.0.2.255" || to == range(who.is.link) + ".255";
    for (const auto& m : all)
        if (m.run != who.run && m.is.link == who.is.link && (every || m.is.address == to)) out.push_back(m);
    return out;
}

std::pair<std::chrono::milliseconds, std::chrono::seconds> Links::out_of(std::string_view link) const {
    std::chrono::milliseconds delay {0};
    std::chrono::seconds      forgets {0};
    for (const auto& one : beyond(link)) {
        const auto is = of(one);
        delay += is.delay;
        if (is.forgets.count() && (!forgets.count() || is.forgets < forgets)) forgets = is.forgets;
    }
    return {delay, forgets};
}

}  // namespace luban
