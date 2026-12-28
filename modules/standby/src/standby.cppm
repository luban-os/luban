// luban.standby: an agent that another node of its owner's can go on with. That one is sent what the agent is, as often as it changes: its
// self, and the last its program wrote down; and once the next key of the agent, which is nowhere else from then on. Whoever takes that key
// up speaks as the agent, and nothing signed by the one before it is taken by anybody: there is one at a time, whatever either believes.
//
// With a lease the two agree beforehand: the agent acts where it is for so long after the other one was last reached, and no longer; and
// over there it goes on some time after that. Here is what each side keeps, and when it is time; who sends is the service of the agents.
export module luban.standby;

import std;
export import luban.home;
export import luban.home.terms;

export namespace luban {

// ── where the agent is ──────────────────────────────────────────────────

// Written before anything goes there: what the other one may have is what counts, and not what it said it has.
struct Sent {
    std::string                         to;                // the node, as the definition names it; empty: none was sent anything
    bool                                key { false };     // the next key may be there
    std::string                         print;             // of what it said it took; empty: it said so of nothing yet
    std::int64_t                        when { 0 };        // milliseconds since 1970: it was reached after that
    std::optional<std::chrono::seconds> lease;             // the shortest it may go by
    std::string                         over;              // it goes on there: what it is called there
    RunId                               held { 0 };        // its run, where that is held still until the node is reached again
    bool                                alone { false };   // its owner said that it goes on here without the node, which is told so when it is reached
};
std::expected<Sent, std::string> read_sent(const Home& home, std::string_view agent);
std::expected<void, std::string> write_sent(const Home& home, std::string_view agent, const Sent& sent);
void                             forget_sent(const Home& home, std::string_view agent);
// The last its program wrote down: `<name beneath its directory>`, and the file. `print` changes with these and with its self.
struct Written_down {
    std::vector<std::pair<std::string, std::filesystem::path>> sessions;
    std::string                                                print;
};
Written_down written_down(const Home& home, std::string_view agent);
// The number of the self an agent has here; empty: there is no such agent, or it has none yet.
std::string  number_of(const Home& home, std::string_view agent);

// One that was removed here, and could go on elsewhere: that node is told, now or when it is reached. Written before it is removed.
struct Gone {
    std::string agent, number, to;
};
std::expected<void, std::string> write_gone(const Home& home, const Gone& one);
std::vector<Gone>                gone_here(const Home& home);
void                             forget_gone(const Home& home, std::string_view number);

// ── where it can go on ──────────────────────────────────────────────────

// `<Home::standby>/<agent>`: `said.json`, what was said of it; `self/`, as `luban agent export` gives it; `home/`, its sessions; `key`. Once it
// goes on there `over` stands beside that, by which whoever sends more is told, and after it nothing else is left.
struct Held {
    std::string                         agent, number, from;    // its name and its self's number; the node it is at
    std::optional<std::chrono::seconds> lease;
    Json                                is;                     // as that node lists it: when it is there, and in what
    std::filesystem::path               at;
};
std::vector<Held>   held_here(const Home& home);
std::optional<Held> held_here(const Home& home, std::string_view agent);

// What goes over in one piece: a line that says what it is, `files` among it, and those after it.
std::expected<std::string, std::string> packed(Json head, const std::vector<std::pair<std::string, std::filesystem::path>>& files);
// What came, answered as whoever sent it is told. By `what` it is: `still`, whether all of it is here; `all`; `back`, the key is asked for, and
// it goes on here by itself no more; `end`, nothing of it is needed here.
std::expected<Json, Problems>           receive(const Home& home, std::string_view all);
// Whom it is of, of what came; empty: that is not what luban sends.
std::string                             agent_in(std::string_view all);
std::string                             number_in(std::string_view all);
std::string                             keys_in(std::string_view all);
// It goes on here from now on, as `called`; and nothing but that is kept. `begun_as`: it was begun before, as that.
std::expected<void, std::string>        goes_on(const Held& one, std::string_view called);
std::optional<std::string>              begun_as(const Held& one);
void                                    went_on(const Held& one);
void                                    does_not_go_on(const Held& one);

// ── the time ────────────────────────────────────────────────────────────

// How long it is since a moment, by two clocks: one goes on while the computer sleeps, and the other cannot be set. The longer of the two,
// and for ever where a clock was set back.
struct Moment {
    std::int64_t                                         wall { 0 };
    std::optional<std::chrono::steady_clock::time_point> steady;    // nothing: it was before this program began
    static Moment             now();
    std::chrono::milliseconds since() const;
};
// Over there it goes on so long after it was last heard of: clocks differ, and a program takes a moment to end.
constexpr std::chrono::seconds more_than(std::chrono::seconds lease) { return lease + std::max<std::chrono::seconds>(std::chrono::minutes{1}, lease / 2); }

}  // namespace luban

module :private;

import luban.subos.core;
import mcpplibs.os.fs;
import nlohmann.json;

namespace luban {

namespace {

namespace fs = std::filesystem;
namespace os = mcpplibs::os;

constexpr auto        kReplaced = std::chrono::seconds{10};    // what was in the place of what came is out of it no longer than this
constexpr std::size_t kSessions = 8, kMost = 64u << 20, kFiles = 20'000, kLine = 8u << 20;

fs::path sent_in(const Home& home, std::string_view agent) { return home.agents() / agent / "standby.json"; }

std::expected<Json, std::string> json_in(const fs::path& file) {
    const auto text = read_file(file);
    if (!text) return std::unexpected(text.error());
    if (!*text) return Json{};
    auto is = Json::parse(**text, nullptr, false);
    if (!is.is_object()) return std::unexpected("does not read");
    return is;
}

std::optional<std::chrono::seconds> lease_in(const Json& is) {
    const auto n = is.value("lease", std::int64_t{0});
    return n > 0 ? std::optional{std::chrono::seconds{n}} : std::nullopt;
}

// A name beneath a directory, and nowhere else.
bool is_beneath(std::string_view name) {
    return !name.empty() && name.size() < 4096 && name.front() != '/' && !name.contains('\\') && !name.contains(':') && !name.contains('\0') &&
           std::ranges::all_of(name | std::views::split('/'), [](auto&& part) { const std::string_view one {part}; return !one.empty() && one != "." && one != ".."; });
}

void add_print(std::string& print, const fs::path& at) {
    std::error_code none;
    const auto      size = fs::file_size(at, none);
    if (none) return;
    print += std::format("{} {} {}\n", at.filename().string(), size, fs::last_write_time(at, none).time_since_epoch().count());
}

Json head_of(std::string_view all) {
    const auto line = all.find('\n');
    auto       head = line == all.npos || line > kLine ? Json{} : Json::parse(all.substr(0, line), nullptr, false);
    return head.is_object() ? head : Json{};
}

// What came is put in the place of what was there in two steps. Where the power went between them, what was there is there again.
void put_back(const Home& home) {
    constexpr std::string_view kWas = "-was";
    std::error_code            none;
    for (const auto& one : fs::directory_iterator{home.standby(), none}) {
        const auto name = one.path().filename().string();    // `.<agent>.<when>-<mark>-was`
        const auto dot  = name.rfind('.');
        if (!name.starts_with('.') || !name.ends_with(kWas) || dot == 0) continue;
        std::int64_t when = 0;
        std::from_chars(name.data() + dot + 1, name.data() + name.size(), when, 16);
        const auto at = home.standby() / name.substr(1, dot - 1);
        if (std::chrono::abs(std::chrono::milliseconds{now() - when}) <= kReplaced) continue;    // it may be just being done
        if (fs::exists(at, none)) fs::remove_all(one.path(), none);
        else fs::rename(one.path(), at, none);
    }
}

// What it is called where it goes on, where that is here: until it is taken from here again, or removed.
std::optional<std::string> over_here(const Home& home, const fs::path& at, std::string_view number) {
    const auto text = read_file(at / "over").value_or(std::nullopt);
    if (!text || !text->starts_with(std::format("{}\n", number))) return std::nullopt;
    auto            called = text->substr(number.size() + 1);
    std::error_code none;
    if (fs::exists(at / "self", none)) return called;    // it is just being taken up
    const auto sent = read_sent(home, called);
    if (is_agents_name(called) && fs::is_directory(home.agents() / called, none) && (!sent || sent->over.empty())) return called;
    fs::remove(at / "over", none);
    return std::nullopt;
}

}  // namespace

std::expected<Sent, std::string> read_sent(const Home& home, std::string_view agent) {
    const auto is = json_in(sent_in(home, agent));
    if (!is) return std::unexpected(is.error());
    if (is->is_null()) return Sent{};
    return Sent{is->value("to", std::string{}), is->value("key", false), is->value("print", std::string{}), is->value("when", std::int64_t{0}), lease_in(*is), is->value("over", std::string{}), is->value("held", RunId{0}), is->value("alone", false)};
}

std::expected<void, std::string> write_sent(const Home& home, std::string_view agent, const Sent& s) {
    return write_file(sent_in(home, agent), Json{{"to", s.to}, {"key", s.key}, {"print", s.print}, {"when", s.when}, {"lease", s.lease.value_or(std::chrono::seconds{0}).count()}, {"over", s.over}, {"held", s.held}, {"alone", s.alone}}.dump(1) + "\n");
}

void forget_sent(const Home& home, std::string_view agent) {
    std::error_code none;
    fs::remove(sent_in(home, agent), none);
}

std::string number_of(const Home& home, std::string_view agent) {
    if (!is_agents_name(agent)) return {};
    const auto self = json_in(home.agents() / agent / "self" / "self.json");
    return self && self->is_object() ? self->value("number", std::string{}) : std::string{};
}

// `<Home::standby>/.gone/<number>`.
std::expected<void, std::string> write_gone(const Home& home, const Gone& one) {
    if (!is_agents_name(one.number)) return std::unexpected("its number is none");
    std::error_code why;
    fs::create_directories(home.standby() / ".gone", why);
    return write_file(home.standby() / ".gone" / one.number, Json{{"agent", one.agent}, {"to", one.to}}.dump(1) + "\n");
}

std::vector<Gone> gone_here(const Home& home) {
    std::vector<Gone> out;
    std::error_code   none;
    for (const auto& one : fs::directory_iterator{home.standby() / ".gone", none}) {
        const auto is = json_in(one.path());
        if (is && is->is_object()) out.push_back({is->value("agent", std::string{}), one.path().filename().string(), is->value("to", std::string{})});
    }
    return out;
}

void forget_gone(const Home& home, std::string_view number) {
    std::error_code none;
    fs::remove(home.standby() / ".gone" / number, none);
}

Written_down written_down(const Home& home, std::string_view agent) {
    Written_down    out;
    std::error_code none;
    const auto      its = home.agents() / agent;
    // What agent programs write down of a session is a file of lines, somewhere beneath their home.
    struct One { fs::file_time_type when; std::string name; fs::path at; std::uintmax_t size; };
    std::vector<One> all;
    std::size_t      seen = 0;
    for (fs::recursive_directory_iterator it {its / "home", fs::directory_options::skip_permission_denied, none}, end; !none && it != end && ++seen < kFiles; it.increment(none)) {
        if (it.depth() > 8) it.disable_recursion_pending();
        std::error_code why;
        if (it->path().extension() == ".jsonl" && it->is_regular_file(why) && !it->is_symlink(why)) all.push_back({it->last_write_time(why), it->path().lexically_relative(its).generic_string(), it->path(), it->file_size(why)});
    }
    std::ranges::sort(all, std::greater{}, &One::when);
    std::uintmax_t size = 0;
    for (const auto& one : all | std::views::take(kSessions))
        if ((size += one.size) < kMost / 2) out.sessions.emplace_back(one.name, one.at), add_print(out.print, one.at);
    for (const auto* file : {"self/history", "memory.json", "relations.json", "agent.toml"}) add_print(out.print, its / file);
    for (const auto& skill : fs::directory_iterator{its / "skills", none}) add_print(out.print, skill.path() / "skill.toml");
    return out;
}

std::optional<Held> held_here(const Home& home, std::string_view agent) {
    std::error_code none;
    const auto      at = home.standby() / agent;
    if (!is_agents_name(agent)) return std::nullopt;
    if (!fs::exists(at, none)) put_back(home);
    if (!fs::is_directory(at / "self", none)) return std::nullopt;
    const auto is = json_in(at / "said.json");
    if (!is || is->is_null()) return std::nullopt;
    return Held{std::string{agent}, is->value("number", std::string{}), is->value("from", std::string{}), lease_in(*is), is->value("is", Json::object()), at};
}

std::vector<Held> held_here(const Home& home) {
    std::vector<Held> out;
    std::error_code   none;
    put_back(home);
    for (const auto& one : fs::directory_iterator{home.standby(), none})
        if (auto is = held_here(home, one.path().filename().string())) out.push_back(std::move(*is));
    std::ranges::sort(out, {}, &Held::agent);
    return out;
}

std::expected<std::string, std::string> packed(Json head, const std::vector<std::pair<std::string, fs::path>>& files) {
    std::string all;
    head["files"] = Json::array();
    for (const auto& [name, at] : files) {
        const auto text = os::fs::read(at);
        if (!text) return std::unexpected(std::format("{} cannot be read: {}", plain(at.string()), text.error().message()));
        if (all.size() + text->size() > kMost) return std::unexpected(std::format("it is larger than {} MiB", kMost >> 20));
        head["files"].push_back({{"name", name}, {"size", text->size()}});
        all += *text;
    }
    return head.dump(-1, ' ', false, Json::error_handler_t::replace) + "\n" + all;
}

std::string agent_in(std::string_view all) {
    const auto head = head_of(all);
    auto       name = head.is_object() ? head.value("agent", std::string{}) : std::string{};
    return is_agents_name(name) && !head.value("number", std::string{}).empty() ? name : std::string{};
}

std::string number_in(std::string_view all) { return head_of(all).value("number", std::string{}); }
std::string keys_in(std::string_view all) { return head_of(all).value("keys", std::string{}); }

std::expected<Json, Problems> receive(const Home& home, std::string_view all) {
    const auto no    = [](std::string where, std::string what) { return std::unexpected(Problems{{std::move(where), std::move(what), {}}}); };
    const auto agent = agent_in(all);
    if (agent.empty()) return no("what came", "is not what luban sends of an agent");
    const auto      head = head_of(all);
    const auto      number = head.value("number", std::string{}), what = head.value("what", std::string{});
    const auto      at = home.standby() / agent;
    std::error_code none;
    put_back(home);
    if (const auto called = over_here(home, at, number)) return Json{{"over", *called}};
    const auto there = held_here(home, agent);
    const bool same  = there && there->number == number;
    if (what == "still") return Json{{"took", same}};
    if (what == "back") {
        const auto key = same ? read_file(at / "key").value_or(std::nullopt) : std::nullopt;
        if (!key) return Json{{"key", ""}};
        // By itself it goes on here no more, whether this answer comes back or not.
        auto said = json_in(at / "said.json").value_or(Json::object());
        said["lease"] = 0;
        if (const auto wrote = write_file(at / "said.json", said.dump(1) + "\n"); !wrote) return no("what is known of it", wrote.error());
        return Json{{"key", *key}};
    }
    if (what == "end") {
        if (!same) return Json{{"took", true}};
        for (const auto& one : fs::directory_iterator{home.standby(), none})    // nor what was in its place before
            if (one.path().filename().string().starts_with(std::format(".{}.", agent))) fs::remove_all(one.path(), none);
        fs::remove_all(at, none);
        return Json{{"took", true}};
    }
    if (what != "all") return no("what came", std::format("is `{}`, which is not known here", what));
    if (there && !same) return no(std::format("agent {}", agent), std::format("is held here already for another node, {}", there->from));
    // It would find its name taken; one that went on elsewhere from here is the same one.
    if (const auto own = number_of(home, agent); !own.empty() && own != number)
        return no(std::format("agent {}", agent), "is there already at that node, and is another one");

    // Beside what is there, and in its place when all of it is written.
    fs::create_directories(home.standby(), none);
    for (const auto& one : fs::directory_iterator{home.standby(), none})
        if (one.path().filename().string().starts_with(std::format(".{}.", agent)) && fs::file_time_type::clock::now() - one.last_write_time(none) > std::chrono::hours{1}) fs::remove_all(one.path(), none);
    const auto mark = std::format("{:x}-{:x}", now(), std::chrono::steady_clock::now().time_since_epoch().count());
    const auto anew = home.standby() / std::format(".{}.{}", agent, mark), old = home.standby() / std::format(".{}.{}-was", agent, mark);
    const auto done = [&] -> std::expected<bool, Problems> {
        auto rest = all.substr(all.find('\n') + 1);
        if (!head.contains("files") || !head["files"].is_array() || head["files"].size() > kFiles) return no("what came", "says of no files");
        for (const auto& one : head["files"]) {
            const auto name = one.value("name", std::string{});
            const auto size = one.value("size", std::uint64_t{0});
            if (!is_beneath(name) || !(name == "key" || name.starts_with("self/") || name.starts_with("home/"))) return no("what came", std::format("has a file `{}`", name));
            if (size > rest.size()) return no("what came", "ended before all of it was there");
            fs::create_directories((anew / name).parent_path(), none);
            if (const auto wrote = write_file(anew / name, rest.substr(0, size)); !wrote) return no(name, wrote.error());
            rest.remove_prefix(size);
        }
        if (!fs::exists(anew / "self" / "self.json", none)) return no("what came", "is no self of an agent");
        // The key came once, and stays.
        if (!fs::exists(anew / "key", none)) {
            const auto key = same ? read_file(at / "key").value_or(std::nullopt) : std::nullopt;
            if (!key) return false;
            if (const auto wrote = write_file(anew / "key", *key); !wrote) return no("the key", wrote.error());
        }
        const Json said {{"number", number}, {"from", head.value("from", std::string{})}, {"lease", head.value("lease", std::int64_t{0})}, {"is", head.value("is", Json::object())}};
        if (const auto wrote = write_file(anew / "said.json", said.dump(1) + "\n"); !wrote) return no("what is known of it", wrote.error());
        std::error_code why;
        if (fs::exists(at, none)) fs::rename(at, old, why);
        if (!why) fs::rename(anew, at, why);
        if (!why) return true;
        if (!fs::exists(at, none)) fs::rename(old, at, none);
        return no(plain(at.string()), std::format("is not in its place: {}", why.message()));
    }();
    if (!done || !*done) return fs::remove_all(anew, none), done ? std::expected<Json, Problems>{Json{{"took", false}}} : std::unexpected(done.error());
    if (const auto lasts = os::fs::sync(home.standby()); !lasts) return no(plain(home.standby().string()), lasts.error().message());
    fs::remove_all(old, none);
    return Json{{"took", true}};
}

std::expected<void, std::string> goes_on(const Held& one, std::string_view called) { return write_file(one.at / "over", std::format("{}\n{}", one.number, called)); }

std::optional<std::string> begun_as(const Held& one) {
    const auto text = read_file(one.at / "over").value_or(std::nullopt);
    return text && text->starts_with(std::format("{}\n", one.number)) ? std::optional{text->substr(one.number.size() + 1)} : std::nullopt;
}

void went_on(const Held& one) {
    std::error_code none;
    for (const auto* part : {"key", "home", "said.json", "self"}) fs::remove_all(one.at / part, none);    // `self` last: by it more is known to be here
}

void does_not_go_on(const Held& one) {
    std::error_code none;
    fs::remove(one.at / "over", none);
}

Moment Moment::now() { return {luban::now(), std::chrono::steady_clock::now()}; }

std::chrono::milliseconds Moment::since() const {
    const auto by_wall = std::chrono::milliseconds{luban::now() - wall};
    // The two are read one after the other, and a clock is set right by a little now and then.
    if (by_wall < std::chrono::seconds{-2}) return std::chrono::milliseconds::max();
    const auto by_steady = steady ? std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - *steady) : std::chrono::milliseconds{0};
    return std::max(by_wall, by_steady);
}

}  // namespace luban
