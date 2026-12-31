// luban.environment.definition: an environment as a person defines it, and what a program needs of one, read from a file and
// not looked at yet: a directory may be named from the person's home (`~/notes`), as the project of the run
// (`project`), and hosts by what they are for (`models`). What the names are here is settled when a run is chosen.
export module luban.environment.definition;

import std;
export import luban.run.record;
export import luban.home.config;

export namespace luban {

// The project of the run, as the name of a place.
inline constexpr std::string_view kProject = "project";
// A place whose source begins so is read as the host has it, and what is written there goes with the run.
inline constexpr std::string_view kApart = "apart:";
// What an environment that gives only what it names is laid over: the directories programs of the host need, and the person's
// tools; nothing; or, by any other word, the system of that name (luban.environment.systems).
inline constexpr std::string_view kBaseHost = "host", kBaseNone = "none";

struct Wants {
    std::vector<subos::Place> places;          // without a source: the host's directory of the same name
    std::vector<std::string>  hosts;
    bool                      every_host { false };
    std::string               proxy;           // the one every host is reached by, and the only way out; empty: as the person's programs go
    std::vector<std::string>  tools, devices;
    std::vector<std::string>  variables;       // that hold a key and are passed all the same
    std::vector<std::string>  copies;          // files a home of the run's own begins with
    bool operator==(const Wants&) const = default;
};
// `more` after what is there; of two places of one name the first stays.
void add(Wants& to, const Wants& more);

struct Definition {
    subos::Environment environment;    // without places
    Wants              wants;
    std::string        base { kBaseHost };
    std::string        like;                  // the preset it begins with
    bool               root { false };        // its programs are root, on the kernel of their own
    std::chrono::seconds ahead {};            // of this computer's time, its machine's clock is; below 0: behind
    // The Linux it has keeps its files on a disk of its own: one machine at a time has that, and whoever works in it shares it.
    bool               disk { false };
    std::string        link;                  // the network with other machines it is on (luban.environment.links); empty: none
    // What a run may have of the computer that started it; nothing: it is not said. A file that whoever asks brought says nothing of it.
    std::optional<Host_may> host;
    // What its programs read is of others from the beginning: whoever may have written it may lead them (luban.authority.may).
    bool               outside { false };

    // The system it is laid over, where it is one.
    std::optional<std::string> system() const { return base == kBaseHost || base == kBaseNone ? std::nullopt : std::optional{base}; }
};

// `files`, `connect`, `tools`, `devices`, `windows`, `variables` and `copies` of a table.
Wants read_wants(Written& table);
std::expected<Definition, Problems> read_definition(std::string_view toml, std::string_view name);

// What a definition gives that the preset it is like does not: each kind of it, in words, with what it is of. Nothing
// about how strong its boundary is, which is said of every environment.
std::vector<std::pair<std::string_view, std::vector<std::string>>> beyond(const Definition& definition);

}  // namespace luban

module :private;

import luban.environment.links;
import luban.home.devices;
import luban.subos.core.path;
import luban.subos.core.preset;

namespace luban {

void add(Wants& to, const Wants& more) {
    for (const auto& p : more.places)
        if (!std::ranges::contains(to.places, p.at, &subos::Place::at)) to.places.push_back(p);
    const auto join = [](std::vector<std::string>& a, const std::vector<std::string>& b) {
        for (const auto& one : b)
            if (!std::ranges::contains(a, one)) a.push_back(one);
    };
    join(to.hosts, more.hosts);
    if (to.proxy.empty()) to.proxy = more.proxy;
    join(to.tools, more.tools);
    join(to.devices, more.devices);
    join(to.variables, more.variables);
    join(to.copies, more.copies);
    to.every_host = to.every_host || more.every_host;
}

Wants read_wants(Written& table) {
    Wants out;
    for (auto& one : table.tables("files")) {
        subos::Place p {.at = one.word("at").value_or(""), .from = one.word("from").value_or("")};
        if (p.at.empty() && !one.has("at")) one.say("at", "is not stated");
        p.write     = one.yes("write").value_or(false);
        p.hidden    = one.words("hide").value_or(std::vector<std::string>{});
        p.read_only = one.words("read_only").value_or(std::vector<std::string>{});
        // A directory is written with a slash at its end or without.
        for (auto* list : {&p.hidden, &p.read_only})
            for (auto& path : *list)
                if (path.size() > 1 && path.ends_with('/')) path.pop_back();
        if (one.yes("apart").value_or(false)) {
            if (one.has("from")) one.say("apart", "is stated together with a source");
            p.from  = std::string{kApart} + p.at;
            p.write = true;
        }
        if (p.at == kProject && !p.from.empty()) one.say("from", "is stated, and the project is the run's own");
        out.places.push_back(std::move(p));
    }
    if (table.has("connect")) {
        // A list of hosts, or every one there is.
        auto hosts     = table.words_or_word("connect").value_or(std::vector<std::string>{});
        out.every_host = std::erase(hosts, "all") != 0;
        out.hosts      = std::move(hosts);
    }
    if (auto proxy = table.word("proxy")) {
        constexpr std::string_view kKinds[] = {"http://", "socks5://", "socks5h://"};
        const auto kind = std::ranges::find_if(kKinds, [&](auto k) { return proxy->starts_with(k); });
        if (kind == std::end(kKinds) || proxy->size() == kind->size()) table.say("proxy", std::format("is `{}`, which names no proxy", *proxy), "http://<host>:<port>, socks5://..., or socks5h://..., which finds the names of hosts itself");
        else if (proxy->contains('@')) table.say("proxy", "holds a name and a password, which everybody who sees the run would read", "a proxy of your own at the loopback that has them");
        else out.proxy = std::move(*proxy);
    }
    out.tools     = table.words("tools").value_or(std::vector<std::string>{});
    out.devices   = table.words("devices").value_or(std::vector<std::string>{});
    // Its programs' windows: on the desktop of whoever is at this computer, or in memory.
    if (table.is("windows", "virtual")) out.devices.emplace_back(kVirtualWindows);
    else if (table.yes("windows").value_or(false)) out.devices.emplace_back(kWindows);
    out.variables = table.words("variables").value_or(std::vector<std::string>{});
    out.copies    = table.words("copies").value_or(std::vector<std::string>{});
    return out;
}

// `host`, one of the levels, and `host_may`, what is otherwise in this one.
std::optional<Host_may> read_host(Written& has) {
    const auto level = has.one_of("host", kHostLevels);
    auto       may   = has.table("host_may");
    auto       out   = *host_at(level ? kHostLevels[*level] : "ask");
    bool       said  = level.has_value();
    for (std::size_t i = 0; i < kOfHost.size(); ++i) {
        const auto words = may.words_or_word(kOfHost[i]);
        if (!words) continue;
        said = true;
        const auto kind = static_cast<Of_host>(i);
        if (const auto one = read_of_it(kind, *words)) out[kind] = *one;
        else may.say(kOfHost[i], std::format("is `{}`, which is nothing to let", in_short(*words | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>(), 64)),
                     kind == Of_host::run ? "yes, no, ask, or commands by their names: [\"git\", \"code\"]" : kind == Of_host::ports ? "yes, no, ask, or ports: [\"5432\"]" : "yes, no, ask");
    }
    return said ? std::optional{std::move(out)} : std::nullopt;
}

constexpr std::chrono::seconds kFarthest = std::chrono::days{14'600};    // as mvm has it: within it every clock a machine has can say the date

std::expected<Definition, Problems> read_definition(std::string_view toml, std::string_view name) {
    using namespace subos;
    if (toml.size() > kLongestText) return std::unexpected(Problems{{"size", std::format("is {} bytes: a definition of at most {} is read", toml.size(), kLongestText), {}}});
    Written    file {toml, kMostListed};
    Definition out;

    out.like = file.word("like").value_or("confined");
    if (auto known = preset(out.like)) out.environment = std::move(*known);
    else file.say("like", std::format("is `{}`, which is no environment to begin with", out.like), "confined, branch, direct, system, machine");
    auto& e = out.environment;
    e.name  = file.word("name").value_or(std::string{name});
    if (!may_be_a_name(e.name)) file.say("name", std::format("is `{}`, which is no name", in_short(e.name, 64)), "up to 100 letters, without `/`, `\\` or `:`");
    {
        auto has = file.table("has");
        out.wants = read_wants(has);
        static constexpr std::string_view kernels[] = {"outer", "linux"};
        if (const auto k = has.one_of("kernel", kernels)) e.kernel = *k == 0 ? Kernel::outer : Kernel::own_linux;
        static constexpr std::string_view users[] = {"person", "root"};
        out.root = has.one_of("user", users) == 1u;
        if (out.root && e.kernel == Kernel::outer) has.say("user", "is `root`, which a run is on no kernel but its own", "kernel = \"linux\"");
        if (const auto clock = has.word("clock")) {
            const auto by = clock->starts_with('+') || clock->starts_with('-') ? read_time(std::string_view{*clock}.substr(1)) : std::nullopt;
            if (!by || *by > kFarthest) has.say("clock", std::format("is `{}`, which does not say how far from this computer's it is", in_short(*clock, 64)), "+40d or -90m: at most forty years");
            else if (e.kernel == Kernel::outer) has.say("clock", "is of a machine, and this has the kernel outside", "kernel = \"linux\"");
            else out.ahead = clock->starts_with('-') ? -*by : *by;
        }
        out.disk = has.yes("disk").value_or(false);
        if (out.disk && e.kernel == Kernel::outer) has.say("disk", "is of a machine, and this has the kernel outside", "kernel = \"linux\"");
        out.link = has.word("link").value_or("");
        if (!out.link.empty() && e.kernel == Kernel::outer) has.say("link", "is a network of machines, and this has the kernel outside", "kernel = \"linux\"");
        if (!out.link.empty() && !is_name_on_a_link(out.link)) has.say("link", std::format("is `{}`, which is no name of a link", in_short(out.link, 64)), "small letters, digits, `-` and `_`");
        if (out.disk)
            for (const auto name : {"base", "files", "tools", "copies"})
                if (has.has(name)) has.say(name, "is stated together with `disk`, on which the machine has all its own files", {});
        out.host = read_host(has);
        if (auto base = has.word("base")) {
            if (!may_be_a_name(*base)) has.say("base", std::format("is `{}`, which is no name", *base), "host, none, or the name of a system: luban ls");
            else out.base = std::move(*base);
        }
    }
    {
        auto bounds = file.table("bounds");
        static constexpr std::string_view strengths[] = {"agreed", "kernel", "separate"};
        if (const auto i = bounds.one_of("isolation", strengths)) e.isolation = static_cast<Isolation>(*i);
        else if (e.kernel != Kernel::outer) e.isolation = Isolation::separate;
        // A boundary is of what is given: whoever states one states that nothing else is found.
        if (e.isolation != Isolation::agreed) e.finds = Finds::given;
        e.limits.memory_bytes = bounds.bytes("memory");
        if (const auto n = bounds.number("processors")) e.limits.processors = static_cast<std::uint32_t>(std::min<std::uint64_t>(*n, 1u << 20));
        e.limits.time = bounds.time("time");
        out.outside   = bounds.yes("outside").value_or(false);
    }
    {
        auto keeps = file.table("keeps");
        static constexpr std::string_view changes[] = {"discard", "branch", "keep"}, lives[] = {"run", "task", "agent"};
        if (const auto c = keeps.one_of("changes", changes)) e.changes = static_cast<Changes>(*c);
        if (const auto l = keeps.one_of("life", lives)) e.life = static_cast<Life>(*l);
    }
    auto wrong = file.problems();
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return out;
}

std::vector<std::pair<std::string_view, std::vector<std::string>>> beyond(const Definition& d) {
    const auto  like = subos::preset(d.like);
    const auto& w    = d.wants;
    std::vector<std::string> written, read;
    for (const auto& p : w.places) {
        // The project is there without being named.
        if (p.at == kProject) continue;
        const bool elsewhere = !p.from.empty() && !p.from.starts_with(kApart);
        (p.write && !p.from.starts_with(kApart) ? written : read).push_back(elsewhere ? p.from.substr(p.from.find(':') + 1) : p.at);
    }
    if (like && like->changes != subos::Changes::keep && d.environment.changes == subos::Changes::keep) written.push_back("the project itself");
    std::vector<std::pair<std::string_view, std::vector<std::string>>> out;
    const auto say = [&](std::string_view kind, std::vector<std::string> what) {
        if (!what.empty()) out.emplace_back(kind, std::move(what));
    };
    if (const auto system = d.system()) say("is in the system", {*system});
    say("writes", std::move(written));
    say("reads", std::move(read));
    if (like && like->network != subos::Network::all) say("connects to", w.every_host ? std::vector<std::string>{"all"} : w.hosts);
    if (!w.proxy.empty()) say("connects through", {w.proxy});
    say("copies", w.copies);
    say("passes", w.variables);
    say("has the tools", w.tools);
    say("has the devices", w.devices);
    if (d.root) say("is", {"root in its machine"});
    if (d.disk) say("is in", {"the Linux on its disk, with whoever else works there"});
    if (d.host && runs_there(*d.host)) say("runs on this computer", {(*d.host)[Of_host::run].only.empty() ? "any command" : in_words((*d.host)[Of_host::run])});
    if (!d.link.empty()) say("is on a network with", {std::format("the machines on the link {}", d.link)});
    return out;
}

}  // namespace luban
