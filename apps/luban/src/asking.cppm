// luban.cli.asking: a command that is one question to the luban outside of a run, or to the manager of this home, and what is made
// of its answer: the words of it as a person reads them, and what a file says that is named on the command line.
export module luban.cli.asking;

import std;
export import luban.cli.command_tree;
export import luban.cli.output;

export namespace luban {

// One question, and what is made of its answer. `otherwise`: what is said to be so where there is none.
int asks(const Typed& t, std::string_view asked, const Json& with, std::string_view otherwise, const std::function<int(Outside&, Json)>& then);
// Where nothing more is to be said: a program is given the answer, and a person sees that it is done.
int done(const Typed& t, const Json& said);

// What an answer says, as a person reads it: in one line, or in those it has.
std::string word(const Json& of, const char* name);
std::string text_in(const Json& of, const char* name);
std::vector<std::string> words_of(const Json& of, const char* name);
std::string name_to_type(std::string_view called, std::string_view node);    // of a node, for a command
std::string joined_words(const std::vector<std::string>& words);
// What was not done as it was asked, beside the answer and not in it: another program may read that.
void tell_notes(const Json& said);

template <class T>
std::optional<T> number(std::string_view text) {
    T id = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id);
    return error == std::errc{} && end == text.data() + text.size() && id != 0 ? std::optional{id} : std::nullopt;
}

// A path as it is meant where the command was given, or that place where nothing is said; and the text of a file, or of the input where it is `-`.
std::string                          path_here(std::string_view said);
std::expected<std::string, Problems> text_given(const std::string& file);

}  // namespace luban

module :private;

import luban.home;
import luban.subos.core;

namespace luban {

int asks(const Typed& t, std::string_view asked, const Json& with, std::string_view otherwise, const std::function<int(Outside&, Json)>& then) {
    auto outside = Outside::here();
    if (!outside) return refuse(otherwise, outside.error(), t.json());
    auto said = with.value("wait", false) ? outside->wait(asked, with) : outside->ask(asked, with);
    if (!said) return refuse(otherwise, said.error(), t.json());
    return then(*outside, std::move(*said));
}

int done(const Typed& t, const Json& said) { return t.json() ? give(said) : 0; }

std::string word(const Json& of, const char* name) { return legible(of.value(name, std::string{})); }
std::string text_in(const Json& of, const char* name) { return legible(of.value(name, std::string{}), true); }
std::vector<std::string> words_of(const Json& of, const char* name) {
    return of.value(name, std::vector<std::string>{}) | std::views::transform([](const std::string& one) { return legible(one); }) | std::ranges::to<std::vector>();
}
// A node calls itself what it likes: in a command that is shown to be given, that stands only where it is one plain word.
std::string name_to_type(std::string_view called, std::string_view node) {
    const auto plain = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.'; };
    return std::string{!called.empty() && called.front() != '-' && std::ranges::all_of(called, plain) ? called : node.substr(0, 12)};
}
std::string joined_words(const std::vector<std::string>& words) { return words | std::views::join_with(' ') | std::ranges::to<std::string>(); }

void tell_notes(const Json& said) {
    for (const auto& n : read_problems(said.value("notes", Json::array()))) std::println(std::cerr, "note: {}", line_of(n));
}

std::string path_here(std::string_view said) {
    std::error_code ec;
    const auto      here = plain(std::filesystem::current_path(ec).string());
    return said.empty() ? here : beneath(plain(std::string{said}), here);
}

std::expected<std::string, Problems> text_given(const std::string& file) {
    if (file == "-") return std::string{std::istreambuf_iterator<char>{std::cin}, {}};
    auto text = read_file(path_here(file));
    if (!text) return refused(file, text.error());
    if (!*text) return refused(file, "is not there");
    return std::move(**text);
}

}  // namespace luban
