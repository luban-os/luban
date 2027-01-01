// luban.cli.language: the language of the help and of what luban answers a person: what $LUBAN_LANG says, else what the person chose
// (`luban setup --language`), else the system's. What a program reads is in English.
export module luban.cli.language;

import std;
import luban.home;

export namespace luban {

// The help is in the person's language from then on; a program is told the same words everywhere.
void speak_their_language(bool to_a_program);
// What is written down of it: a language there is help in, or `auto`.
std::expected<void, std::string> choose_language(const Home& home, std::string_view word);
// A word of what they chose for all of luban (settings.toml), `value` as TOML writes it; else why it is as it was.
std::expected<void, std::string> choose(const Home& home, std::string_view name, std::string_view value);

// The language a file of a system's locale names (`LANG=zh_CN.UTF-8`); empty where it names none.
std::string language_in(std::string_view file);

}  // namespace luban

module :private;

import luban.cli.chinese;
import luban.home.config;
import luban.i18n;
import mcpplibs.os.env;

namespace luban {

namespace os = mcpplibs::os;

namespace {

constexpr std::string_view kLanguage = "language";

// Of its variables, or of the file a system keeps it in: where nobody logged in, and on Windows, which has no such variable.
std::string systems_language() {
    for (const auto name : {"LC_ALL", "LC_MESSAGES", "LANG"})
        if (auto value = os::env::get(name); value && !value->empty()) return *value;
    return language_in(of_etc("locale.conf").value_or(""));
}

}  // namespace

std::string language_in(std::string_view file) {
    for (const auto part : file | std::views::split('\n')) {
        std::string_view line {part};
        if (!line.starts_with("LANG=")) continue;
        line.remove_prefix(5);
        if (line.size() > 1 && line.front() == '"' && line.back() == '"') line = line.substr(1, line.size() - 2);
        return std::string{line};
    }
    return {};
}

void speak_their_language(bool to_a_program) {
    speak_chinese();
    if (to_a_program) return i18n::set_language("en");
    i18n::set_override_env("LUBAN_LANG");
    i18n::set_system_language_source(systems_language);
    if (const auto home = Home::of_this_person())
        if (const auto text = read_file(home->settings()); text && *text) i18n::set_language(Written{**text}.word(kLanguage).value_or(""));
}

std::expected<void, std::string> choose_language(const Home& home, std::string_view word) {
    if (word != "auto" && !i18n::speaks(i18n::fallback_chain(word).front())) return std::unexpected("there is no help in this language: en, zh, or auto");
    if (auto chosen = choose(home, kLanguage, as_toml(word)); !chosen) return chosen;
    i18n::set_language(std::string{word});
    return {};
}

std::expected<void, std::string> choose(const Home& home, std::string_view name, std::string_view value) {
    const auto text = read_file(home.settings());
    if (!text) return std::unexpected(text.error());
    const auto changed = with_word(text->value_or(""), name, value);
    if (!changed) return std::unexpected(std::format("{} does not read", plain(home.settings().string())));
    // It may be the first thing that is kept of theirs.
    std::error_code wrong;
    if (std::filesystem::create_directories(home.root, wrong); wrong) return std::unexpected(std::format("{} cannot be made: {}", plain(home.root.string()), wrong.message()));
    return write_file(home.settings(), *changed);
}

}  // namespace luban
