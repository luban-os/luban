// luban.service.versions.symlinks: names in a directory that are links, or that lead through one, as names of the files they are of. Whoever
// names a file to have its secrets hidden means what is in it, by whatever name they know it.
export module luban.service.versions.symlinks;

import std;

export namespace luban {

struct Led {
    std::map<std::string, std::string> to;     // another name, from the top (`/keys/real.env`), and the one that led to it
    std::map<std::string, std::string> out;    // a link that is meant and leads out of the directory, and what it says
};

// `names` are written as a list of names is (luban.xfs.rules): one word is at any depth, more are read from the top, and what is
// beneath one is meant with it. `links`: every link of the directory by its name, and what it says. `tops`: the names of
// the directory itself. What a name found here leads to in its turn is found as well.
Led led(std::span<const std::string> names, const std::map<std::string, std::string>& links, std::span<const std::string> tops);

}  // namespace luban

module :private;

import luban.xfs.rules;

namespace luban {

namespace {

constexpr std::size_t kMost = 1000, kDeep = 64;    // names, and parts of one: links that lead into themselves end here
constexpr int         kLinks = 40;                 // on the way of one, as many as a system follows

using Parts = std::vector<std::string>;
using Links = std::map<std::string, std::string>;

Parts parts_of(std::string_view path) {
    Parts out;
    for (const auto part : path | std::views::split('/'))
        if (const std::string_view text{part}; !text.empty()) out.emplace_back(text);
    return out;
}

std::string from_the_top(std::span<const std::string> parts) {
    std::string out;
    for (const auto& part : parts) out += "/" + part;
    return out;
}

// Where the link at `at` leads, from the top, as the system goes there: through every link on the way, so that `..` is above
// what one leads to and not above its name. The last part may be a link itself. Nothing where it leaves the directory.
std::optional<Parts> where(std::string_view at, const Links& links, std::span<const std::string> tops, int& left) {
    if (left-- <= 0) return std::nullopt;
    std::string_view says = links.find(std::string{at})->second;
    Parts out;
    if (says.starts_with('/') || (says.size() > 1 && says[1] == ':')) {
        const auto top = std::ranges::find_if(tops, [&](const std::string& t) { return says.starts_with(t) && (says.size() == t.size() || says[t.size()] == '/'); });
        if (top == tops.end()) return std::nullopt;
        says.remove_prefix(top->size());
    } else if (const auto slash = at.rfind('/'); slash != at.npos) {
        out = parts_of(at.substr(0, slash));
    }
    const auto parts = parts_of(says);
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (parts[i] == ".") continue;
        if (parts[i] == "..") {
            if (out.empty()) return std::nullopt;
            out.pop_back();
            continue;
        }
        out.push_back(parts[i]);
        while (i + 1 < parts.size() && !out.empty()) {
            const auto here = from_the_top(out).substr(1);
            if (!links.contains(here)) break;
            auto to = where(here, links, tops, left);
            if (!to) return std::nullopt;
            out = std::move(*to);
        }
    }
    return out;
}

// A name with its beginnings, of which a link may be one.
struct Meant {
    xfs::Patterns                        whole;
    Parts                                parts;
    std::map<std::size_t, xfs::Patterns> first;    // [n]: its first n parts

    explicit Meant(const std::string& name) : whole({name}, true), parts(parts_of(name)) {}
    // What of the name goes on beneath a link: nothing where the link is meant itself. None where it is not on the way, as it
    // is of no word that is at any depth.
    std::optional<std::span<const std::string>> beneath(std::string_view link) {
        if (whole.match(link)) return std::span<const std::string>{};
        const auto depth = static_cast<std::size_t>(std::ranges::count(link, '/')) + 1;
        if (depth >= parts.size()) return std::nullopt;
        const auto upto = first.try_emplace(depth, std::vector{from_the_top(std::span{parts}.first(depth))}, true).first;
        return upto->second.match(link) ? std::optional{std::span<const std::string>{parts}.subspan(depth)} : std::nullopt;
    }
};

}  // namespace

Led led(std::span<const std::string> names, const std::map<std::string, std::string>& links, std::span<const std::string> tops) {
    Led out;
    if (links.empty()) return out;
    std::set<std::string> seen(names.begin(), names.end());
    std::deque<std::pair<std::string, std::string>> todo;    // a name, and the one somebody wrote
    for (const auto& name : names) todo.emplace_back(name, name);
    for (; !todo.empty(); todo.pop_front()) {
        const auto [name, written] = todo.front();
        Meant meant{name};
        for (const auto& [at, says] : links) {
            const auto rest = meant.beneath(at);
            if (!rest) continue;
            int        left = kLinks;
            const auto to   = where(at, links, tops, left);
            if (!to) {
                out.out.emplace(at, says);
                continue;
            }
            // One that leads to the top or back to itself names nothing more.
            auto other = from_the_top(*to) + from_the_top(*rest);
            if (other.empty() || to->size() + rest->size() > kDeep || seen.size() >= kMost || !seen.insert(other).second) continue;
            out.to.emplace(other, written);
            todo.emplace_back(std::move(other), written);
        }
    }
    return out;
}

}  // namespace luban
