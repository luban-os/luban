// luban.authority.words: what a request of an action flow is as a command. The code gives arguments and options by their names; the command
// that does it says the same with words, and what is judged is held against them.
export module luban.authority.words;

import std;
export import luban.home.terms;

export namespace luban {

struct In_words {
    std::vector<std::pair<std::string, std::optional<std::string>>> options;    // `--hide-secrets-in`, and its value where it has one
    std::vector<std::string>                                        words;
    bool operator==(const In_words&) const = default;
};

// What the code gave, in words; or why it has none.
std::expected<In_words, std::string> in_words(const Json& arguments, const Json& options);

// Whether the words of a command, options before the rest, are those: how it is told is nobody's request.
bool are_those(std::span<const std::string> command, const In_words& request);

}  // namespace luban

module :private;

namespace luban {

namespace {

std::optional<std::string> as_text(const Json& value) {
    if (value.is_string()) return value.get<std::string>();
    if (value.is_number()) return value.dump();
    return std::nullopt;
}

// `hideSecretsIn` is `--hide-secrets-in`.
std::optional<std::string> option_of(std::string_view word) {
    std::string out {"--"};
    for (const char c : word)
        if (c >= 'A' && c <= 'Z') out += '-', out += static_cast<char>(c - 'A' + 'a');
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') out += c;
        else return std::nullopt;
    return out.size() > 2 ? std::optional{out} : std::nullopt;
}

}  // namespace

std::expected<In_words, std::string> in_words(const Json& arguments, const Json& options) {
    In_words out;
    for (const auto& given : options.items()) {
        const auto& word   = given.key();
        const auto& value  = given.value();
        const auto  option = option_of(word);
        if (!option) return std::unexpected(std::format("has no option `{}`", word));
        if (value.is_null() || value == false) continue;
        if (value == true) {
            out.options.emplace_back(*option, std::nullopt);
            continue;
        }
        for (const auto& one : value.is_array() ? value : Json::array({value})) {
            auto text = as_text(one);
            if (!text) return std::unexpected(std::format("takes a text, a number, or a list of them for `{}`", word));
            out.options.emplace_back(*option, std::move(*text));
        }
    }
    for (const auto& one : arguments) {
        auto text = as_text(one);
        if (!text) return std::unexpected("takes texts and numbers");
        out.words.push_back(std::move(*text));
    }
    return out;
}

bool are_those(std::span<const std::string> command, const In_words& request) {
    std::vector<std::string> all;
    for (const auto& [option, value] : request.options) {
        all.push_back(option);
        if (value) all.push_back(*value);
    }
    all.append_range(request.words);
    return std::ranges::equal(command | std::views::filter([](const std::string& w) { return w != "--json"; }), all);
}

}  // namespace luban
