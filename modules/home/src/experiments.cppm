// luban.home.experiments: what is no more than tried yet. Each is a command, which is off until whoever this home is of turns it on:
// `luban setup --try move`. That is a word of settings.toml, read whenever it is asked about.
export module luban.home.experiments;

import std;
export import luban.home;
export import luban.home.terms;

export namespace luban {

inline constexpr std::string_view kMove = "move", kAflow = "aflow", kExperiments[] = {kMove, kAflow};
inline constexpr std::string_view kTry = "try";    // the word of settings.toml

// Those that are on, by their names; none where the file does not read.
std::vector<std::string> tried(const Home& home);
bool                     is_tried(const Home& home, std::string_view experiment);
// Why one that is off is not done, with the command that turns it on beside those that are.
Problems not_tried(const Home& home, std::string_view experiment);
std::string turns_on(std::vector<std::string> on, std::string_view experiment);

}  // namespace luban

module :private;

import luban.home.config;

namespace luban {

std::vector<std::string> tried(const Home& home) {
    const auto text = read_file(home.settings()).value_or(std::nullopt);
    auto       out  = text ? Written{*text}.words(kTry).value_or(std::vector<std::string>{}) : std::vector<std::string>{};
    std::erase_if(out, [](const auto& one) { return !std::ranges::contains(kExperiments, one); });
    return out;
}

bool is_tried(const Home& home, std::string_view experiment) { return std::ranges::contains(tried(home), experiment); }

std::string turns_on(std::vector<std::string> on, std::string_view experiment) {
    if (!std::ranges::contains(on, experiment)) on.emplace_back(experiment);
    return std::format("luban setup --try {}", on | std::views::join_with(',') | std::ranges::to<std::string>());
}

Problems not_tried(const Home& home, std::string_view experiment) {
    return {{std::format("luban {}", experiment), "is an experiment, and is off", turns_on(tried(home), experiment)}};
}

}  // namespace luban
