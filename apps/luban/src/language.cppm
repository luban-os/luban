// luban.cli.language: the language of the help: what $LUBAN_LANG says, else what the person chose (`luban setup --language`), else the
// system's. What a program reads, and what luban answers, is in English.
export module luban.cli.language;

import std;
import luban.home;

export namespace luban {

// The help is in the person's language from then on; a program is told the same words everywhere.
void speak_their_language(bool to_a_program);
// What is written down of it: a language there is help in, or `auto`.
std::expected<void, std::string> choose_language(const Home& home, std::string_view word);

// The language of a locale's name as `reg query` answers it; empty where it says none.
std::string language_in(std::string_view answer);

}  // namespace luban

module :private;

import luban.cli.chinese;
import luban.home.config;
import luban.i18n;
import mcpplibs.os.env;
import mcpplibs.os.process;

namespace luban {

namespace os = mcpplibs::os;

namespace {

constexpr std::string_view kLanguage = "language";

// Of its variables, or of the program that says it where a system has no such variable (Windows').
std::string systems_language() {
    for (const auto name : {"LC_ALL", "LC_MESSAGES", "LANG"})
        if (auto value = os::env::get(name); value && !value->empty()) return *value;
    const auto asks = os::env::find_executable("reg");
    if (!asks) return {};
    os::process::spawn_options how {.program = *asks, .args = {"query", R"(HKCU\Control Panel\International)", "/v", "LocaleName"}};
    how.in = how.err = os::process::stdio::null;
    how.out = os::process::stdio::pipe;
    auto started = os::process::process::spawn(how);
    if (!started) return {};
    const auto said = started->read_output_for(std::chrono::seconds{2});
    static_cast<void>(started->wait_for(std::chrono::seconds{1}));
    return said && *said ? language_in(**said) : std::string{};
}

}  // namespace

std::string language_in(std::string_view answer) {
    const auto at = answer.find("REG_SZ");
    if (at == answer.npos) return {};
    const auto from = answer.find_first_not_of(" \t", at + 6);
    return from == answer.npos ? std::string{} : std::string{answer.substr(from, answer.find_first_of(" \t\r\n", from) - from)};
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
    const auto text = read_file(home.settings());
    if (!text) return std::unexpected(text.error());
    const auto changed = with_word(text->value_or(""), kLanguage, as_toml(word));
    if (!changed) return std::unexpected(std::format("{} does not read", plain(home.settings().string())));
    if (auto written = write_file(home.settings(), *changed); !written) return std::unexpected(written.error());
    i18n::set_language(std::string{word});
    return {};
}

}  // namespace luban
