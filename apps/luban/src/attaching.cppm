// luban.cli.attaching: `luban windows 12 attach`: the windows of a run upon the desktop of whoever asks, until this command ends; and with
// `luban windows study:12 attach` those of a run at another node of the owner's. The program goes on where it runs, and its windows are in
// memory there again afterwards. A way to a node that breaks is looked for again, and meanwhile the windows stay as they were.
export module luban.cli.attaching;

import std;
export import luban.cli.command_tree;
import luban.run.record;

export namespace luban {

// `node` is empty for one here.
int attach_windows(const Typed& t, const std::string& node, RunId run);

}  // namespace luban

module :private;

import luban.cli.output;
import luban.cli.visit;
import luban.ipc.ends;
import luban.ipc.wire;
import luban.windows;
import mcpplibs.os.interrupt;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr std::string_view kNot = "its windows are not shown here";
constexpr auto kLooks = 300ms;    // between two looks at which programs have windows
constexpr auto kStays = 5min;     // of windows whose program is not reached
constexpr auto kAgain = 1s;       // between two tries to reach it
constexpr int  kTries = 20;       // to have the windows of one that is reached

// Where the run is: this computer, or a node.
class There {
public:
    static std::expected<There, Problems> reach(Outside& outside, const std::string& node, RunId run) {
        if (node.empty()) return There{outside, {}, run};
        auto visit = Visit::to(outside, node);
        if (!visit) return std::unexpected(visit.error());
        return There{outside, std::move(*visit), run};
    }
    bool reached() { return !visit_ || visit_->reached(); }
    Answer programs() {
        return visit_ ? visit_->ask("windows", {{"run", run_}}, 10s) : outside_->ask("windows", {{"run", run_}, {"do", "programs"}});
    }
    // The windows of one are the shown one's from now on. What comes of it is seen by `programs` and by the stream.
    void give(std::uint32_t program, const std::string& by, Shown& to) {
        Json with {{"run", run_}, {"program", program}, {"by", by}};
        if (visit_) {
            if (auto stream = visit_->node().open(there("window"), with.dump())) to.take(side_of(std::move(*stream)));
            return;
        }
        auto two = ends();
        if (!two) return;
        to.take(side_of(two->mine));
        with["do"] = "attach";
        Handles beside;
        beside.push_back(std::move(two->theirs));
        if (!outside_->ask("windows", with, std::move(beside))) two->mine->shutdown();
    }

private:
    There(Outside& outside, std::optional<Visit> visit, RunId run) : outside_(&outside), visit_(std::move(visit)), run_(run) {}
    Outside*             outside_;
    std::optional<Visit> visit_;
    RunId                run_;
};

}  // namespace

int attach_windows(const Typed& t, const std::string& node, RunId run) {
    const auto of = node.empty() ? std::format("run {}", run) : std::format("run {} of {}", run, node);
    auto outside = Outside::here();
    if (!outside) return refuse(kNot, outside.error(), t.json());
    const auto person = outside->home() ? outside->home()->person_home : std::string{};
    auto there = There::reach(*outside, node, run);
    if (!there) return refuse(kNot, there.error(), t.json());
    auto now = there->programs();
    if (!now) return refuse(kNot, now.error(), t.json());
    if (!now->value("active", false)) return refuse(kNot, {{of, "has ended", {}}}, t.json());
    if (t.json()) give_at_once({{"run", run}, {"node", node}}, "windows");
    else tell("the windows of {} are on this desktop until this ends (Ctrl-C); the program goes on", of);

    // One of these at a time has the windows of a program: whoever came last.
    const auto by = std::format("{:08x}{:08x}", std::random_device{}(), std::random_device{}());
    struct One {
        std::unique_ptr<Shown> shown;
        int                    tries { 0 };    // since they were last seen to be here
    };
    std::map<std::uint32_t, One>     all;
    std::set<std::uint32_t>          gone;    // those that are not shown here any more, though they have windows
    std::optional<Clock::time_point> lost;
    const auto enough = os::interrupt::token();
    for (; !enough.stop_requested(); std::this_thread::sleep_for(lost ? Clock::duration{kAgain} : Clock::duration{kLooks})) {
        std::erase_if(all, [&](const auto& one) {
            if (!one.second.shown->over()) return false;
            if (const auto why = one.second.shown->why(); !why.empty()) say("a program is not shown here any more", {{of, why, {}}});
            gone.insert(one.first);
            return true;
        });
        if (there && !there->reached()) {
            there = std::unexpected(Problems{});
            lost  = Clock::now();
            if (!t.json()) tell("{} is not reached now: its windows stay as they are for {}", node, "5m");
        }
        if (!there) {
            if (Clock::now() - *lost > kStays) return refuse(kNot, {{node, "was not reached for 5m", std::format("luban windows {}:{} attach", node, run)}}, t.json());
            there = There::reach(*outside, node, run);
            if (!there) continue;
            lost.reset();
            if (!t.json()) tell("{} is reached again", node);
        }
        // Which streams have broken is seen first, for who has the windows is said there before somebody else's ends.
        const auto broken = all | std::views::filter([](const auto& one) { return one.second.shown->broken(); }) | std::views::keys | std::ranges::to<std::set>();
        now = there->programs();
        if (!now) {
            if (!there->reached()) continue;    // it is looked for again
            return refuse(kNot, now.error(), t.json());
        }
        for (const auto& p : now->value("programs", Json::array())) {
            const auto program = p.value("program", 0u);
            const auto has     = p.value("by", std::string{});
            if (gone.contains(program)) continue;
            auto it = all.find(program);
            if (it != all.end() && !broken.contains(program)) {
                if (has == by) it->second.tries = 0;
                continue;
            }
            if (it != all.end() && !has.empty() && has != by) {
                if (!t.json()) tell("the windows of {} are on another desktop now", of);
                all.erase(it), gone.insert(program);
                continue;
            }
            if (it == all.end()) {
                // Its title says already which environment holds it. What is another device's is held apart here as well.
                const auto whose = !node.empty() ? node : p.value("confined", std::string{}).empty() ? std::string{} : std::format("run {}", run);
                auto shown = Shown::here(whose, person, kStays);
                if (!shown) return refuse(kNot, {{"this desktop", shown.error(), {}}}, t.json());
                it = all.emplace(program, One{std::move(*shown)}).first;
            }
            if (++it->second.tries > kTries) {
                say("a program is not shown here", {{of, "its windows did not come", {}}});
                all.erase(it), gone.insert(program);
                continue;
            }
            there->give(program, by, *it->second.shown);
        }
        const auto there_are = now->value("programs", Json::array());
        if (there_are.empty() ? !now->value("active", false) : std::ranges::all_of(there_are, [&](const auto& p) { return gone.contains(p.value("program", 0u)); })) break;
    }
    return 0;
}

}  // namespace luban
