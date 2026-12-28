// luban.cli.standby: an agent goes on at another node of its owner's (luban.standby): what that node is sent of it, and the word by which it
// goes on there. The service of the agents gives both by itself where there is a lease (luban.agent.standbys).
export module luban.cli.standby;

import std;
export import luban.cli.asking;

export namespace luban {

// `luban agent receive`: what another node of the owner's says of an agent of its, on the input, and what it is told on the output.
int receive_agent(const Typed& t);
// `luban agent takeover`: it goes on here. With no name: those that could.
int take_over(const Typed& t);

}  // namespace luban

module :private;

import luban.standby;
import mcpplibs.os.env;
import openkal.stream;
import openkal.types;

namespace luban {

namespace {

namespace fs = std::filesystem;
namespace os = mcpplibs::os;

// To the service of the agents, which knows when one was heard of last.
Answer say(Outside& outside, std::string_view agent, std::string_view what, Json with = Json::object()) {
    with["agent"] = agent, with["what"] = what;
    return outside.ask("standby", std::move(with));
}

bool is_environment(Outside& outside, const Home& home, const std::string& name) {
    std::error_code none;
    if (std::ranges::contains(std::array<std::string_view, 3>{"direct", "branch", "confined"}, name) || fs::exists(home.environments() / (name + ".toml"), none)) return true;
    const auto systems = outside.ask("system-list");
    return systems && std::ranges::any_of(*systems, [&](const Json& one) { return one.is_object() && one.value("name", std::string{}) == name; });
}

// What its body had here before it went on elsewhere is its again: its home, and where it works.
constexpr std::string_view kBodys[] = {"home", "work"};

// The one it was here until it went on elsewhere, whatever it is called.
std::optional<std::string> that_went(const Home& home, std::string_view number) {
    std::error_code none;
    for (const auto& one : fs::directory_iterator{home.agents(), none}) {
        const auto name = one.path().filename().string();
        if (number_of(home, name) != number) continue;
        if (const auto sent = read_sent(home, name); sent && !sent->over.empty()) return name;
    }
    return std::nullopt;
}

// It becomes an agent of this system, speaks as the one others know, and is what it was there as far as that is there here too. Each step is
// looked at first: one that was ended in between is done again from the beginning.
std::expected<Json, Problems> is_here(Outside& outside, const Home& home, const Held& one, const std::string& called, Problems& notes) {
    std::error_code none;
    const auto      its = home.agents() / called, was = home.standby() / ".was" / one.number;    // where nothing that comes from there replaces it
    if (const auto before = that_went(home, one.number)) {
        fs::create_directories(was, none);
        for (const auto part : kBodys) {
            const auto from = home.agents() / *before / part;
            if (!fs::exists(from, none)) continue;
            if (!fs::exists(was / part, none)) fs::rename(from, was / part, none);
            if (fs::exists(from, none) && !fs::is_empty(from, none)) return refused(plain(from.string()), std::format("cannot be put aside, and is what the agent had here: {}", none.message()));
        }
        if (const auto gone = outside.ask("agent-remove", {{"name", *before}}); !gone) return std::unexpected(gone.error());
    }
    const auto agent = outside.ask("agent-import", {{"to", plain((one.at / "self").string())}, {"as", called}});
    if (!agent) return agent;
    std::ranges::copy(read_problems(agent->value("notes", Json::array())), std::back_inserter(notes));
    const auto keys = outside.ask("agent-keys", {{"name", called}});
    if (!keys) return keys;
    const auto then = text_in({{"keys", read_file(one.at / "self" / "keys").value_or(std::nullopt).value_or("")}}, "keys"), are = text_in(*keys, "keys");
    if (then.empty() || !are.starts_with(then)) return refused("its keys", "are not those it had where it was: nobody would take what it signs here");
    if (are == then) {    // else it has taken up the next one already
        const auto key = read_file(one.at / "key").value_or(std::nullopt);
        if (!key) return refused("its next key", "cannot be read here: without it the one before is still taken for the agent");
        if (const auto in = outside.ask("key-in", {{"keys", (*keys)["keys"]}, {"key", *key}, {"called", called}}); !in) return in;
        if (const auto has = outside.ask("agent-rekey", {{"name", called}}); !has) return has;
    }
    // Its body's: what that had here, and in its home the last it wrote down there.
    for (const auto part : kBodys)
        if (fs::exists(was / part, none)) fs::remove_all(its / part, none), fs::rename(was / part, its / part, none);
    fs::remove(was, none);    // where all of it is there
    fs::copy(one.at / "home", its / "home", fs::copy_options::recursive | fs::copy_options::overwrite_existing, none);
    if (none && fs::exists(one.at / "home")) notes.push_back({"what its program wrote down", std::format("is not here: {}", none.message()), {}});
    // Both nodes are one person's, and so is what is said of it there: it holds here too, but for who could go on with it.
    if (const auto said = read_file(one.at / "self" / "agent.toml").value_or(std::nullopt))
        if (const auto wrote = write_file(its / "agent.toml", *said); !wrote) return refused(plain((its / "agent.toml").string()), wrote.error());
    Json with {{"name", called}, {"standby", "none"}};
    if (const auto in = one.is.value("in", std::string{}); !in.empty() && !is_environment(outside, home, in)) {
        with["when"] = "asked";
        notes.push_back({std::format("environment {}", in), "is not here, and the agent is not started before it is, or another is said", std::format("luban agent set {} --in <environment> --when always", called)});
    }
    auto set = outside.ask("agent-set", with);
    // One that is there by itself, or comes when something wakes it, begins now: it may have been stopped here before it went on elsewhere.
    if (set && !set->contains("run") && (set->value("always", false) || set->contains("wake"))) {
        if (const auto run = outside.ask("want", {{"name", called}, {"variables", os::env::variables()}}); run) (*set)["run"] = (*run)["run"], (*set)["state"] = "running";
        else std::ranges::copy(run.error(), std::back_inserter(notes));
    }
    return set;
}

int those_that_could(const Typed& t, const Home& home) {
    const auto all = held_here(home);
    if (t.json()) return give(all | std::views::transform([](const Held& one) { return Json{{"name", one.agent}, {"number", one.number}, {"from", one.from}, {"lease", one.lease.value_or(std::chrono::seconds{0}).count()}}; }) | std::ranges::to<std::vector>());
    if (all.empty()) return std::println("no node of yours has this one as the standby of an agent"), 0;
    std::vector<std::vector<std::string>> rows {{"AGENT", "AT NODE", "BY ITSELF", "FOR"}};
    for (const auto& one : all)
        rows.push_back({one.agent, one.from.substr(0, 12), one.lease ? std::format("{} after it was last heard of", since(0, more_than(*one.lease).count() * 1000)) : "never", word(one.is, "purpose")});
    table(rows);
    return 0;
}

}  // namespace

int receive_agent(const Typed& t) {
    constexpr std::string_view kNot = "nothing was kept";
    std::string all;
    for (std::vector<char> piece(64u << 10);;) {    // as it is: a stream of characters changes it on Windows
        const auto n = kal_stream_read(kal_stdin(), piece.data(), piece.size());
        if (n <= 0) break;
        all.append(piece.data(), static_cast<std::size_t>(n));
    }
    const auto agent = agent_in(all);
    if (agent.empty()) return refuse(kNot, {{"the input", "is not what luban sends of an agent", "luban agent set <name> --standby <node>, at the node it is at"}}, t.json());
    auto outside = Outside::here();
    if (!outside) return refuse(kNot, outside.error(), t.json());
    if (!outside->home()) return refuse(kNot, {{"an agent of another node", "is kept by a person, outside of every run", {}}}, t.json());
    // First: from then on that node has all its time again, whether the answer comes there or not.
    if (const auto heard = say(*outside, agent, "heard", {{"number", number_in(all)}, {"keys", keys_in(all)}}); !heard) return refuse(kNot, heard.error(), t.json());
    const auto answer = receive(*outside->home(), all);
    return answer ? give(*answer) : refuse(kNot, answer.error(), t.json());
}

int take_over(const Typed& t) {
    constexpr std::string_view kNot = "it does not go on here";
    auto outside = Outside::here();
    if (!outside) return refuse(kNot, outside.error(), t.json());
    if (!outside->home()) return refuse(kNot, {{"that", "is for a person to say, outside of every run", {}}}, t.json());
    const auto& home = *outside->home();
    if (t.words.empty()) return those_that_could(t, home);
    const auto name = t.words.front();
    const auto one  = held_here(home, name);
    if (!one) {
        // One that is here, and whose standby is lost or not to be waited for.
        const auto sent = is_agents_name(name) ? read_sent(home, name).value_or(Sent{}) : Sent{};
        if (sent.to.empty()) return refuse(kNot, {{std::format("agent {}", name), "is not known here: no node of yours sent it", "luban agent takeover lists those that can go on here"}}, t.json());
        if (!sent.over.empty()) return refuse(kNot, {{std::format("agent {}", name), std::format("goes on at {}, as {}", sent.to, sent.over), std::format("luban at {} agent set {} --standby <this node>, and then this again", sent.to, sent.over)}}, t.json());
        const auto alone = say(*outside, name, "alone");
        const auto set   = alone ? outside->ask("agent-set", {{"name", name}, {"standby", "none"}}) : alone;
        if (!set) return refuse(kNot, set.error(), t.json());
        if (t.json()) return give(*set);
        std::println("agent {} goes on here, and {} is told as soon as it is reached", name, sent.to);
        if (sent.lease) std::println(std::cerr, "note: {} goes on with it by itself {} after it heard of this node last, if it is not told before; what is signed here is taken by nobody then", sent.to, since(0, more_than(*sent.lease).count() * 1000));
        else if (sent.key) std::println(std::cerr, "note: until then its next key is there, and it cannot be given another one here");
        return 0;
    }
    const auto called = t.value("--as").value_or(name);
    const auto begun  = begun_as(*one);
    const auto is_it  = [&](const std::string& as) { return number_of(home, as) == one->number; };
    std::error_code none;
    // Before that node is told that it goes on here, nothing that can be seen keeps it from it.
    if (begun && *begun != called && is_it(*begun)) return refuse(kNot, {{std::format("agent {}", name), std::format("is being taken up already, as {}", *begun), std::format("luban agent takeover {} --as {}", name, *begun)}}, t.json());
    if (!is_agents_name(called)) return refuse(kNot, {{called, "is no name for an agent: small letters, digits, `-` and `_`", {}}}, t.json());
    if (fs::exists(home.agents() / called, none) && !is_it(called)) return refuse(kNot, {{std::format("agent {}", called), "is here already, and is another one", std::format("luban agent takeover {} --as <another name>", name)}}, t.json());
    if (const auto takes = say(*outside, name, "takes"); !takes) return refuse(kNot, takes.error(), t.json());
    Problems   notes;
    // Before anything is here: from now on whoever sends more of it is told that it goes on here.
    const auto said = goes_on(*one, called);
    if (!said) return refuse(kNot, {{plain(one->at.string()), said.error(), {}}}, t.json());
    auto agent = is_here(*outside, home, *one, called, notes);
    if (!agent && !begun && !is_it(called)) does_not_go_on(*one);
    if (agent) went_on(*one);
    static_cast<void>(say(*outside, name, "done"));
    if (!agent) return refuse(kNot, agent.error(), t.json());
    if (!notes.empty()) (*agent)["notes"] = to_json(notes);
    if (t.json()) return give(*agent);
    std::println("agent {} goes on here{}; what it signs from now on is taken, and nothing the one before it signs", called, agent->contains("run") ? std::format(", in run {}", (*agent)["run"].get<RunId>()) : std::format(": luban run --as {}", called));
    tell_notes(*agent);
    return 0;
}

}  // namespace luban
