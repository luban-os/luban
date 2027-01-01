// luban.service.runs.system: what is asked about the system and not about one run: who somebody is here and what waits for them, what
// of the system is there for them, luban's services, and what has happened. Whether they may was judged before.
export module luban.service.runs.system;

import std;
export import luban.service.runs.admission;
export import luban.run.events;
import openas;

export namespace luban {

class Desk {
public:
    Desk(Board& board, Authority& authority, Events& events) : board_(board), authority_(authority), events_(events) {}

    // The first look: who, for whom, where, what they may, and what waits.
    Answer me(From from);
    // Of luban-init.
    Answer services();
    Answer service_again(const std::string& name);
    // What has happened since, for whoever asks.
    std::vector<Event> events(From from, std::uint64_t since);

    Snapshot snapshot();
    // Whether whoever asks sees what is at a place, their own included.
    bool sees(From from, std::string_view place);

private:
    Answer of_init(std::string_view verb, const Json& with);

    Board&     board_;
    Authority& authority_;
    Events&    events_;
};

}  // namespace luban

module :private;

import luban.home.experiments;
import luban.home.services;
import openbus;

namespace luban {

using namespace std::chrono_literals;
namespace fs = std::filesystem;

bool Desk::sees(From from, std::string_view place) {
    const auto rest = [&](std::string_view of) { return place.starts_with(of) && place.size() > of.size() ? std::optional{place.substr(of.size() + 1)} : std::nullopt; };
    if (const auto text = rest(at::runs)) {
        RunId id = 0;
        std::from_chars(text->data(), text->data() + text->size(), id);
        if (id != 0 && is_own(board_, id, from)) return true;
    }
    const auto by = whoever(board_, from);
    if (const auto text = rest(at::questions)) {
        std::uint32_t id = 0;
        std::from_chars(text->data(), text->data() + text->size(), id);
        // One that is over may be gone: that it is, is for whoever saw it as one who sees all of them.
        return id != 0 && (authority_.one(id, by) || authority_.sees(place, by));
    }
    return authority_.sees(place, by);
}

Snapshot Desk::snapshot() {
    Snapshot out;
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& r : board_.table.all() | std::views::values) {
            if (r.active()) ++(r.state == State::paused ? out.paused : r.state == State::lost ? out.lost : out.running);
            else if (r.waits()) ++out.undecided;
        }
    }
    if (const auto asked = authority_.list({.who = {openas::Kind::person, {}, {}}}))
        for (const auto& q : (*asked)["questions"])
            if (q["state"] == "waits") ++out.questions;
    std::error_code ec;
    if (const auto space = fs::space(board_.home.root, ec); !ec && space.capacity != 0) {
        out.room  = space.available;
        out.whole = space.capacity;
    }
    if (const auto all = services())
        for (const auto& s : *all)
            if (s.value("running", false)) out.services.push_back(s.value("name", std::string{}));
    return out;
}

Answer Desk::me(From from) {
    const auto  by  = whoever(board_, from);
    const auto& who = by.who;
    Json out {{"who", openas::format(who)}, {"kind", openas::name(who.kind)}, {"name", who.name}, {"for", who.via}};
    auto rights = authority_.list(by);
    if (!rights) return rights;
    out["may"] = std::move(*rights);
    const auto may = read_may(board_.home);
    const bool owner = may && is_owner(*may, who);
    const bool all   = owner || authority_.sees(at::runs, by);
    out["owner"]     = owner;
    out["tries"]     = tried(board_.home);
    if (from) {
        const std::scoped_lock held{board_.lock};
        const auto& r = *board_.table.find(*from);
        out["run"]    = to_json(r);
        Json below = Json::array(), undecided = Json::array();
        for (const auto& [id, one] : board_.table.all())
            if (one.parent == *from || one.beside == *from) {
                if (one.active()) below.push_back(id);
                else if (one.waits()) undecided.push_back(id);
            }
        out["runs"]      = std::move(below);
        out["undecided"] = std::move(undecided);
    }
    if (all) {
        const auto is = snapshot();
        out["system"] = luban::to_json(is);
        out["system"]["line"] = line_of(is);
        if (little_room(is)) out["system"]["little_room"] = true;
        Json undecided = Json::array();
        {
            const std::scoped_lock held{board_.lock};
            for (const auto& [id, one] : board_.table.all())
                if (one.waits()) undecided.push_back(id);
        }
        out["undecided"] = std::move(undecided);
    }
    return out;
}

Answer Desk::of_init(std::string_view verb, const Json& with) {
    const auto said = ask_init(*board_.node, verb, with);
    return said ? answer_of(*said | std::views::join | std::ranges::to<std::string>()) : Answer{refused("luban-init", said.error().message)};
}

Answer Desk::services() { return of_init("list", Json::object()); }

Answer Desk::service_again(const std::string& name) {
    if (!service(name)) return refused(std::format("service {}", name), "is none of luban's", "luban services");
    return of_init("restart", {{"name", name}});
}

std::vector<Event> Desk::events(From from, std::uint64_t since) {
    return events_.after(since, [&](const Event& e) { return sees(from, e.place); });
}

}  // namespace luban
