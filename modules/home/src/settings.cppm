// luban.home.settings: what a person chose for all of luban, a word for each in settings.toml. It is read whenever it is asked about,
// and what else a person wrote there stays as it is.
export module luban.home.settings;

import std;
export import luban.home;
export import luban.home.config;

export namespace luban {

// The file as it stands; nothing chosen where there is none, or it does not read.
Written settings_of(const Home& home);
// `value` as TOML writes it; nothing: the word goes. Else why it is as it was.
std::expected<void, std::string> choose(const Home& home, std::string_view name, std::optional<std::string_view> value);

}  // namespace luban

module :private;

namespace luban {

Written settings_of(const Home& home) { return Written{read_file(home.settings()).value_or(std::nullopt).value_or("")}; }

std::expected<void, std::string> choose(const Home& home, std::string_view name, std::optional<std::string_view> value) {
    const auto text = read_file(home.settings());
    if (!text) return std::unexpected(text.error());
    const auto changed = value ? with_word(text->value_or(""), name, *value) : without_word(text->value_or(""), name);
    if (!changed) return std::unexpected(std::format("{} does not read", plain(home.settings().string())));
    // It may be the first thing that is kept of theirs.
    std::error_code wrong;
    if (std::filesystem::create_directories(home.root, wrong); wrong) return std::unexpected(std::format("{} cannot be made: {}", plain(home.root.string()), wrong.message()));
    return write_file(home.settings(), *changed);
}

}  // namespace luban
