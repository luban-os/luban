// luban.service.runs.links: the machines that are on a network with one another (luban.environment.links). What one asks for at the name
// or the address of another is given to that one: a connection has an end in each, joined by the service of the network, and a datagram
// is told. Nothing listens on this system for it, and no machine sees what another sends to a third.
export module luban.service.runs.links;

import std;
export import luban.service.runs.live_runs;

export namespace luban {

// A record that is about to be, under the board's lock: its name on its link is nobody else's there, and it has an address.
std::expected<void, Problems> put_on_its_link(const Board& board, Record& record);

class On_links {
public:
    explicit On_links(Board& board) : board_(board) {}

    // A connection to a host by its name or its number; nothing where that is no matter of a link.
    std::optional<Answer> connect(RunId id, const std::string& host, std::uint16_t port, Handles& out);
    // `delay` in milliseconds and `forgets` in seconds, of what goes out of its link to a host that is on none.
    Json on_its_way_out(RunId id) const;
    Answer datagram(RunId id, const Json& with);    // `from`, a port, `to`, `port`, and `bytes` in hexadecimal
    Answer list() const;
    // To another link, or to none where `link` is empty: what it had open says nothing any more, and ends when somebody loses patience.
    Answer move(RunId id, const std::string& link);

private:
    Board& board_;
};

}  // namespace luban

module :private;

import luban.environment.links;
import luban.ipc.protocol;

namespace luban {

namespace {

using namespace std::chrono_literals;

std::expected<Links, Problems> links_of(const Home& home) {
    const auto text = read_file(home.links());
    if (!text) return refused(home.links().string(), std::format("cannot be read: {}", text.error()));
    if (!*text) return Links{};
    return Links::read(**text).transform_error([](Problems all) {
        for (auto& one : all) one.where = std::format("links.toml: {}", one.where);
        return all;
    });
}

// Under the lock.
std::vector<Member> members(const Board& board) {
    std::vector<Member> out;
    for (const auto& r : board.table.all() | std::views::values)
        if (r.linked && r.carried()) out.push_back({r.id, *r.linked});
    return out;
}

struct Seen {
    Links               links;
    std::vector<Member> all;
    std::optional<Member> it;    // the run that asks, where it is on a link or was
};
std::expected<Seen, Problems> seen_by(const Board& board, RunId id) {
    auto links = links_of(board.home);
    if (!links) return std::unexpected(std::move(links.error()));
    const std::scoped_lock held{board.lock};
    Seen out {std::move(*links), members(board), std::nullopt};
    if (const auto it = std::ranges::find(out.all, id, &Member::run); it != out.all.end()) out.it = *it;
    return out;
}

std::string within(RunId id, std::string_view name) { return std::format("run/{}/{}", id, name); }

}  // namespace

std::expected<void, Problems> put_on_its_link(const Board& board, Record& record) {
    if (!record.linked || record.linked->link.empty()) return {};
    const auto links = links_of(board.home);
    if (!links) return std::unexpected(links.error());
    auto&      is  = *record.linked;
    const auto all = members(board);
    const auto called = [&](std::string_view name) { return std::ranges::find_if(all, [&](const Member& m) { return m.run != record.id && m.is.link == is.link && m.is.as == name; }); };
    if (const auto other = called(is.as); other != all.end()) {
        // By its environment's name it is one of several; one that was given a name is that one alone.
        if (is.as != record.environment.name) return refused(std::format("the link {}", is.link), std::format("has a machine called {}, that of run {}", is.as, other->run), std::format("--link {}:<NAME>", is.link));
        is.as += std::format("-{}", record.id);
    }
    auto address = links->free_address(is.link, all);
    if (!address) return refused(std::format("the link {}", is.link), address.error());
    is.address = std::move(*address);
    return {};
}

std::optional<Answer> On_links::connect(RunId id, const std::string& host, std::uint16_t port, Handles& out) {
    const auto seen = seen_by(board_, id);
    if (!seen) return Answer{std::unexpected(seen.error())};
    if (!seen->it) return std::nullopt;
    const auto way = seen->links.way(*seen->it, host, seen->all);
    if (!way) return std::nullopt;
    if (!*way) return refused(host, way->error());
    Handles ends;
    if (auto joined = board_.ask_service("network", "join", {{"run", id}, {"to", (*way)->to}, {"delay", (*way)->delay.count()}, {"forgets", (*way)->forgets.count()}}, {}, &ends); !joined) return joined;
    if (ends.size() != 2) return refused(host, "cannot be connected to: no connection came");
    // Whoever is asked for says whether it takes a connection there; until then there is none.
    Handles theirs;
    theirs.push_back(std::move(ends.back()));
    auto said = board_.node->call_with(within((*way)->to, kMachineOpen), Json{{"from", (*way)->from}, {"port", port}}.dump(), std::move(theirs), 10s);
    const auto taken = said ? joined(*said, nullptr) : Answer{refused(host, "does not answer")};
    if (!taken) return refused(host, taken.error().front().what);
    out.push_back(std::move(ends.front()));
    return nothing();
}

Json On_links::on_its_way_out(RunId id) const {
    const auto seen = seen_by(board_, id);
    if (!seen || !seen->it) return Json::object();
    const auto [delay, forgets] = seen->links.out_of(seen->it->is.link);
    return {{"delay", delay.count()}, {"forgets", forgets.count()}};
}

Answer On_links::datagram(RunId id, const Json& with) {
    const auto seen = seen_by(board_, id);
    if (!seen) return std::unexpected(seen.error());
    if (!seen->it) return refused(std::format("run {}", id), "is on no link");
    const auto delay = seen->links.of(seen->it->is.link).delay;
    if (delay.count()) std::this_thread::sleep_for(delay);
    for (const auto& one : seen->links.heard_by(*seen->it, with.value("to", std::string{}), seen->all))
        static_cast<void>(board_.node->call(within(one.run, kMachineDatagram), Json{{"from", seen->it->is.address}, {"from_port", with.value("from", 0u)}, {"port", with.value("port", 0u)}, {"bytes", with.value("bytes", std::string{})}}.dump(), 2s));
    return nothing();
}

Answer On_links::list() const {
    const auto links = links_of(board_.home);
    if (!links) return std::unexpected(links.error());
    std::map<std::string, Json> out;
    const auto one = [&](const std::string& name) -> Json& {
        auto& there = out[name];
        if (!there.is_null()) return there;
        const auto is = links->of(name);
        there = {{"link", name}, {"machines", Json::array()}};
        if (!name.empty()) there["range"] = links->range(name);
        if (!is.behind.empty()) there["behind"] = is.behind;
        if (is.delay.count()) there["delay"] = is.delay.count();
        if (is.forgets.count()) there["forgets"] = is.forgets.count();
        if (is.apart) there["apart"] = true;
        return there;
    };
    for (const auto& name : links->said() | std::views::keys) one(name);
    const std::scoped_lock held{board_.lock};
    for (const auto& m : members(board_)) one(m.is.link)["machines"].push_back({{"run", m.run}, {"as", m.is.as}, {"address", m.is.address}, {"environment", board_.table.find(m.run)->environment.name}});
    return Json(out | std::views::values | std::ranges::to<std::vector>());
}

Answer On_links::move(RunId id, const std::string& link) {
    const auto called = std::format("run {}", id);
    if (!link.empty() && !is_name_on_a_link(link)) return refused("the link", std::format("cannot be called `{}`", link), "small letters, digits, `-` and `_`");
    std::string was;
    {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (!r || !r->linked) return refused(called, "is on no link, and was on none when it began", "link = \"home\" in its environment, or luban run --link home");
        if (!r->carried()) return refused(called, "has ended, or sleeps");
        auto next = *r;
        was = next.linked->link;
        if (was == link) return nothing();
        next.linked->link = link, next.linked->address.clear();
        if (auto put = put_on_its_link(board_, next); !put) return std::unexpected(std::move(put.error()));
        board_.change(id, [&](Record& it) { it.linked = next.linked; });
        board_.note(luban::journal::Kind::Net, "on another link", *board_.table.find(id), {{"from", was}, {"to", link}});
    }
    static_cast<void>(board_.ask_service("network", "part", {{"run", id}}));
    return nothing();
}

}  // namespace luban
