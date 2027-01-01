// luban.cli.several: one command about several runs. Whoever answers for the owner is asked once, with all of them, before anything is
// done. Then each is done by itself: one that cannot be done leaves the others as they are, and is told with why.
export module luban.cli.several;

import std;
export import luban.ipc.client;

export namespace luban {

// Words that are numbers of runs, each once and in their order; nothing where one of them is none, or there is none.
std::optional<std::vector<RunId>> runs_in(std::span<const std::string> words);

// In a run, where somebody else may have to let it: the status where they are asked now, and nothing was done.
std::optional<int> asked_together(Outside& outside, std::string_view asked, std::span<const RunId> runs, const Json& with, bool json);

// Each by `one`, which says what became of it as a command about that one alone does; the status of all. To a program it is one answer:
// `done`, `failed` and, where one failed, why. `apart`: a person reads which run what follows is about.
int each_of(std::span<const RunId> runs, bool json, bool apart, const std::function<int(RunId)>& one);

// One thing asked of each, several at the same time, and told in their order.
int ask_of_each(Outside& outside, std::string_view asked, std::span<const RunId> runs, const Json& with, std::string_view otherwise, bool json);

}  // namespace luban

module :private;

import luban.cli.output;

namespace luban {

using namespace std::chrono_literals;

std::optional<std::vector<RunId>> runs_in(std::span<const std::string> words) {
    std::vector<RunId> out;
    for (const std::string_view word : words) {
        RunId id = 0;
        const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), id);
        if (error != std::errc{} || end != word.data() + word.size() || id == 0) return std::nullopt;
        if (!std::ranges::contains(out, id)) out.push_back(id);
    }
    return out.empty() ? std::nullopt : std::optional{std::move(out)};
}

std::optional<int> asked_together(Outside& outside, std::string_view asked, std::span<const RunId> runs, const Json& with, bool json) {
    if (!outside.in_a_run() || runs.size() < 2) return std::nullopt;
    const auto said = outside.ask("together", {{"asked", asked}, {"runs", runs}, {"with", with}});
    return said ? std::nullopt : std::optional{refuse("nothing was done", said.error(), json)};
}

int each_of(std::span<const RunId> runs, bool json, bool apart, const std::function<int(RunId)>& one) {
    int  status = 0;
    Json done = Json::array(), failed = Json::array(), why = Json::array();
    for (const auto id : runs) {
        if (!json && apart) heading("run {}", id);
        auto [became, said] = json ? told_by([&] { return one(id); }) : std::pair{one(id), Json{}};
        // Where one waits for a word and another failed, the word is what it waits for.
        if (became != 0 && status != kAsked) status = became;
        if (!json) continue;
        Json is {{"run", id}};
        if (said.is_object()) is.update(said);
        if (became != 0)
            for (const auto& p : is.value("why", Json::array())) why.push_back(p);
        (became == 0 ? done : failed).push_back(std::move(is));
    }
    if (!json) return status;
    Json out {{"done", std::move(done)}, {"failed", failed}};
    if (!failed.empty()) out["code"] = status == kAsked ? "needs-answer" : "failed", out["why"] = std::move(why);
    return give(std::move(out)), status;
}

int ask_of_each(Outside& outside, std::string_view asked, std::span<const RunId> runs, const Json& with, std::string_view otherwise, bool json) {
    const auto does = [&](RunId id) {
        auto that   = with;
        that["run"] = id;
        return outside.ask(asked, that, {}, nullptr, 3min);
    };
    const auto tells = [&](const Answer& said) { return !said ? refuse(otherwise, said.error(), json) : json ? give(*said) : 0; };
    if (runs.size() == 1) return tells(does(runs.front()));
    if (const auto status = asked_together(outside, asked, runs, with, json)) return *status;
    constexpr std::size_t kAtOnce = 8;
    std::vector<std::optional<Answer>> said(runs.size());
    std::atomic<std::size_t>           next = 0;
    {
        std::vector<std::jthread> hands;
        for (std::size_t i = 0; i < std::min(kAtOnce, runs.size()); ++i)
            hands.emplace_back([&] {
                for (auto n = next++; n < runs.size(); n = next++) said[n] = does(runs[n]);
            });
    }
    std::vector<std::string> done;
    const auto status = each_of(runs, json, false, [&](RunId id) {
        const auto& one = *said[static_cast<std::size_t>(std::ranges::find(runs, id) - runs.begin())];
        if (one) done.push_back(std::to_string(id));
        return tells(one);
    });
    if (!json && !done.empty()) did("done: {}", done | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
    return status;
}

}  // namespace luban
