// luban.cli.pairing: `luban node pair`, at two computers of one person's: they find each other, the person sees at both that it is these two,
// and from then on they are one owner's (openferry 10.5 to 10.11). What strangers say comes from the service of the nodes; what follows from
// it is done here, by the word of whoever is at this terminal: what they were shown, and nothing that was said since.
export module luban.cli.pairing;

import std;
export import luban.cli.asking;

export namespace luban {

int pair(const Typed& t);
// This node as it says itself to be, once it goes by the settings that `node-set` answered with: another program answers for it from then on.
Answer node_that_goes_by(Outside& outside, const Json& said);

}  // namespace luban

module :private;

import mcpplibs.os.env;
import mcpplibs.os.interrupt;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr std::string_view kNot   = "the two are as they were";
constexpr std::string_view kDoor  = "0.0.0.0:7411", kAnyDoor = "0.0.0.0:0";
constexpr auto             kSoon  = 15s;     // for another program to answer for this node
constexpr auto             kTold  = 90s;     // for the word of the owner to come to the other
constexpr auto             kLooks = 200ms;

// What this computer is called where nobody said it: as its system has it, where a program is told that.
std::string own_name() {
    std::string name;
    for (const auto* one : {"COMPUTERNAME", "HOSTNAME"})
        if (name.empty()) name = os::env::get(one).value_or("");
    if (name.empty()) name = of_etc("hostname").value_or("");
    name = name.substr(0, name.find_first_of(".\r\n"));
    for (auto& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    std::erase_if(name, [](unsigned char c) { return !std::isalnum(c) && c != '-' && c != '_'; });
    return name.substr(0, 40);
}

std::string in_two(std::string_view digits) { return digits.size() == 6 ? std::format("{} {}", digits.substr(0, 3), digits.substr(3)) : std::string{digits}; }
std::string called(const Json& other) { const auto name = word(other, "called"); return name.empty() ? word(other, "node").substr(0, 12) : name; }

// Ends the pairing however this command ends; and lets a node that had to do with nobody before be so again where nothing came of it.
struct Pairs {
    Outside& outside;
    bool     off_again { false }, done { false };
    ~Pairs() {
        if (!done) static_cast<void>(outside.ask("pair", {{"op", "end"}}));
        if (!done && off_again) static_cast<void>(outside.ask("node-set", {{"words", Json::object()}, {"off", true}}));
    }
};

// What has to be so before anybody can be found: this node has to do with others, they can come to it, and it has a name.
Answer made_ready(Outside& outside, const Typed& t, bool& was_off) {
    auto node = outside.ask("node");
    if (!node) return node;
    was_off = !node->value("on", false);
    if (t.has("--apart") && word(*node, "lets") == "domain") return refused("this node", "lets all your other nodes do here what you may, and with them this one", "luban node set --lets none");
    std::map<std::string, std::vector<std::string>> words;
    if (was_off) words["listen"] = {std::string{kDoor}};
    if (const auto name = t.value("--called")) words["called"] = {*name};
    else if (word(*node, "called").empty()) {
        const auto own  = own_name();
        const auto said = asked_here(own.empty() ? std::string{"What is this computer called?"} : std::format("What is this computer called? [{}]", own));
        if (const auto name = said && !said->empty() ? *said : own; !name.empty()) words["called"] = {name};
    }
    const auto sets = [&]() -> Answer {
        auto said = outside.ask("node-set", {{"words", words}, {"off", false}});
        return said ? node_that_goes_by(outside, *said) : said;
    };
    if (!words.empty()) node = sets();
    // Another of this computer is at that door: any will do, for the link says which.
    if (node && was_off && node->contains("no_door")) words["listen"] = {std::string{kAnyDoor}}, node = sets();
    return node;
}

// What the other may do here is said once both agreed, and not before: another program answers for this node from then on.
std::expected<void, Problems> lets_the_other(Outside& outside) {
    const auto node = outside.ask("node");
    if (node && word(*node, "lets") == "domain") return {};
    const auto said = outside.ask("node-set", {{"words", {{"lets", Json::array({"domain"})}}}, {"off", false}});
    if (!said) return std::unexpected(said.error());
    const auto now = node_that_goes_by(outside, *said);
    return now ? std::expected<void, Problems>{} : std::unexpected(now.error());
}

// The one that was taken in has waited to be told.
void took_in(Outside& outside, const std::string& other) {
    static_cast<void>(outside.ask("pair", {{"op", "added"}, {"node", other}}));
    for (const auto until = Clock::now() + kSoon; Clock::now() < until; std::this_thread::sleep_for(kLooks / 4)) {
        const auto state = outside.ask("pair", {{"op", "state"}});
        if (!state) return;
        for (const auto& one : state->value("others", Json::array()))
            if (word(one, "node") == other && one.value("told", false)) return;
    }
}

// Until the owner's word of both is here.
bool are_both(Outside& outside, const std::string& other) {
    for (const auto until = Clock::now() + kTold; Clock::now() < until && !os::interrupt::token().stop_requested(); std::this_thread::sleep_for(kLooks)) {
        const auto node = outside.ask("node");
        const auto all  = node ? node->value("nodes", std::vector<std::string>{}) : std::vector<std::string>{};
        if (std::ranges::contains(all, other) && std::ranges::contains(all, node->value("node", std::string{})) && node->value("waiting", 0u) == 0) return true;
    }
    return false;
}

}  // namespace

Answer node_that_goes_by(Outside& outside, const Json& said) {
    for (const auto until = Clock::now() + kSoon;; std::this_thread::sleep_for(50ms)) {
        auto       now   = outside.ask("node");
        // By the settings of its own, and by what its owner said last of all nodes.
        const bool is_it = now && word(*now, "settings") == word(said, "settings") && now->value("domain", std::uint64_t{0}) >= said.value("domain", std::uint64_t{0});
        if (is_it || (!now && Clock::now() >= until)) return now;
        if (Clock::now() >= until) return std::unexpected(Problems{{"this node", "goes by its settings from before", "luban services restart nodes"}});
    }
}

int pair(const Typed& t) {
    const auto with = t.words.empty() ? std::string{} : t.words.front();
    // Before anything is said to the other: what it was told once it is held to.
    const bool of_a_line = with.starts_with("openferry:");
    const bool asks      = can_be_asked();
    if (!asks && !(t.has("--yes") && (with.empty() || of_a_line)))
        return refuse(kNot, {of_a_line ? subos::Problem{"what follows from the line", "is for a person to agree to, and there is none at this terminal", "--yes, where you carried it"}
                                       : subos::Problem{"the digits", "are for a person to compare, and there is none at this terminal", "the line that `luban node pair` shows, carried to the other"}}, t.json());
    auto outside = Outside::here();
    if (!outside) return refuse(kNot, outside.error(), t.json());
    Pairs      pairs {.outside = *outside};
    const auto node = made_ready(*outside, t, pairs.off_again);
    if (!node) return refuse(kNot, node.error(), t.json());
    const auto began = outside->ask("pair", {{"op", "begin"}, {"with", with}});
    if (!began) return refuse(kNot, began.error(), t.json());
    const auto shut = word(*node, "no_door");    // it was to be come to, and cannot
    if (!asks && with.empty() && word(*began, "line").empty())
        return refuse(kNot, {shut.empty() ? subos::Problem{"this node", "has no address for a line, and there is nobody at this terminal to compare digits", "luban node set --listen 0.0.0.0:7411 --at <address>:7411"}
                                          : subos::Problem{"this node", std::format("cannot be come to: {}", shut), "luban node set --listen <another>"}}, t.json());
    const auto me = word(*node, "called");
    // For a person: what this command answers is said at its end.
    const auto tells = [](std::string_view line) { each_step_is_read() ? noted(line) : tell(Stream::Err, "{}", line); };
    if (with.empty()) {
        tells(std::format("This computer is {}. At your other one: luban node pair", me.empty() ? "ready" : std::format("`{}`", me)));
        if (const auto line = word(*began, "line"); !line.empty()) tells(std::format("Where it is on another network: luban node pair {}", line));
        if (!began->value("comes_in", false))
            tells(shut.empty() ? "note: nobody can come to this one, so the other has to be one that others can come to: luban node set --listen 0.0.0.0:7411"
                               : std::format("note: nobody can come to this one ({}), so the other has to be one that others can come to; or here: luban node set --listen <another>", shut));
    } else if (!of_a_line) tells(std::format("Looking for it at {}, for five minutes at most. At that one: luban node pair", with));

    std::map<std::string, std::string> agreed;    // of each that the person was asked about, whose owner it is to be: `here`, `there`; or nothing
    for (;; std::this_thread::sleep_for(kLooks)) {
        if (os::interrupt::token().stop_requested()) return kFailed;
        const auto state = outside->ask("pair", {{"op", "state"}});
        if (!state) return refuse(kNot, state.error(), t.json());
        for (const auto& one : state->value("others", Json::array())) {
            const auto name = word(one, "node"), who = called(one), stays = word(one, "stays");
            const bool here = stays == "here", lined = one.value("lined", false);
            if (const auto known = agreed.find(name); known != agreed.end()) {
                const auto cards = one.value("cards", std::string{});
                if (cards.empty() || known->second != stays) continue;
                // Both persons said so. The one that stays takes the other in; the other has waited for that.
                const auto made = outside->ask(here ? "node-add" : "node-join", {{"cards", cards}});
                if (!made) return refuse(kNot, made.error(), t.json());
                if (here) took_in(*outside, name);
                pairs.done = true;
                const bool both = are_both(*outside, name);
                static_cast<void>(outside->ask("pair", {{"op", "end"}}));
                const auto lets = t.has("--apart") ? std::expected<void, Problems>{} : lets_the_other(*outside);
                if (!lets) return refuse("the two are one owner's, and the other may do nothing here", lets.error(), t.json());
                if (t.json()) return give({{"node", name}, {"called", who}, {"stays", stays}, {"both", both}});
                did("{} and this computer are {}.", who, here ? "yours" : "of one owner, whose key is there");
                if (!both) noted("the other was not told of it yet; it is once the two reach each other", true);
                else if (!t.has("--apart")) go_on({{"use it from here", {"luban", "at", name_to_type(word(one, "called"), name), "ps"}}});
                return 0;
            }
            // Whoever comes without the line is left alone, and may have it yet: nobody is here to compare digits.
            if (!asks && !lined) continue;
            const auto not_with = [&] {
                static_cast<void>(outside->ask("pair", {{"op", "refuse"}, {"node", name}}));
                agreed.emplace(name, "");
            };
            if (stays == "neither") {
                not_with();
                tells(std::format("{} is there, and cannot be joined with this one: each has other computers already, or the key of its owner is at another. Take one out of its owner's first (`luban node rm`).", who));
                continue;
            }
            if (!lined || !t.has("--yes")) {
                // A line proves who has it, and not who that is: whoever saw it could have used it.
                const auto what  = here ? std::format("{} becomes one of yours", who) : std::format("this computer becomes one of the owner of {}", who);
                const auto used  = t.has("--apart") ? std::string{} : ", and each is used from the other as if you were at it";
                const auto said  = agreed_here(lined ? std::format("{} {}. With your yes {}{}.", who, with.empty() ? "has the line you gave" : "is the one that made this line", what, used)
                                                     : std::format("{} is there.\n\n    {}\n\nDoes it show the same? Then {}{}.", who, in_two(word(one, "digits")), what, used));
                if (!said) return refuse(kNot, {{"the person at this terminal", "has gone", "luban node pair"}}, t.json());
                if (!*said) {
                    not_with();
                    tells("Not with that one, then. Looking on.");
                    continue;
                }
            }
            if (const auto said = outside->ask("pair", {{"op", "agree"}, {"node", name}, {"stays", stays}}); !said) return refuse(kNot, said.error(), t.json());
            agreed.emplace(name, stays);
            tells(std::format("Waiting for the same at {} ...", who));
        }
        if (state->value("over", false)) return refuse(kNot, {{"nobody", "was there within five minutes, or did not say yes", "both on one network; or at the other: luban node pair <address of this one>"}}, t.json());
    }
}

}  // namespace luban
