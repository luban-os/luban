// luban.cli.completion: what may stand where a person is typing, for the shell they type in. The shell asks at every press of a key, so
// it is told from the tree of commands and from what lies on the disk: no service is asked, and none is started for it.
export module luban.cli.completion;

import std;

export namespace luban {

// The words after the program's name, the last of them unfinished: a line for each that may stand there, and after a tab what it is.
int complete(const std::vector<std::string>& words);
// What a shell reads once to ask that; nothing for a shell that is not known.
std::optional<std::string> completion_for(std::string_view shell);
inline constexpr std::string_view kShells[] = {"bash", "zsh", "fish", "powershell"};
// What is said of the names it gives.
inline constexpr std::string_view kOfLuban = "an environment luban has", kOfYours = "an environment of yours", kSystem = "a system there is", kAgent = "an agent there is",
                                  kShell = "a shell luban completes in", kLanguage = "a language of the help", kSpareCopy = "whether a copy is kept there", kExperiment = "an experiment";

}  // namespace luban

module :private;

import luban.cli.command_tree;
import luban.cli.language;
import luban.home;
import luban.home.experiments;
import luban.home.terms;
import luban.i18n;
import luban.run.record;
import luban.tradeoff;

namespace luban {

namespace {

namespace fs         = std::filesystem;
namespace completion = luban::climodel::completion;
using Candidates     = std::vector<completion::Candidate>;
constexpr std::size_t kLongest = 200;

// The names of a directory's files that end so, or of its directories where nothing is said of the end.
std::vector<std::string> names_in(const fs::path& directory, std::string_view ending = {}) {
    std::vector<std::string> out;
    std::error_code          none;
    for (fs::directory_iterator it {directory, none}, end; !none && it != end; it.increment(none)) {
        const auto name = it->path().filename().string();
        if (name.starts_with('.') || (ending.empty() ? !it->is_directory(none) : !name.ends_with(ending))) continue;
        out.push_back(name.substr(0, name.size() - ending.size()));
    }
    std::ranges::sort(out);
    return out;
}

Candidates of(const std::vector<std::string>& names, std::string_view is) {
    return names | std::views::transform([&](const auto& n) { return completion::Candidate{n, std::string{is}}; }) | std::ranges::to<Candidates>();
}

// The last of them first: that is the one a person means.
Candidates runs(const Home& home, std::string_view command) {
    std::vector<RunId> numbers;
    for (const auto& name : names_in(home.runs()))
        if (RunId id = 0; std::from_chars(name.data(), name.data() + name.size(), id).ptr == name.data() + name.size()) numbers.push_back(id);
    std::ranges::sort(numbers, std::greater{});
    // What was changed is looked at of one that is over as well.
    const bool over = command == "show" || command == "diff" || command == "take" || command == "drop";
    Candidates out;
    for (const auto id : numbers | std::views::take(200)) {
        const auto text   = read_file(home.record(id)).value_or(std::nullopt);
        const auto record = text ? read_record(read_json(*text)) : std::unexpected(std::string{});
        if (record && (over || record->active())) out.push_back({std::to_string(id), record->arguments | std::views::join_with(' ') | std::ranges::to<std::string>()});
        if (out.size() == 30) break;
    }
    return out;
}

Candidates questions(const Home& home) {
    const auto text = read_file(home.root / "authority.json").value_or(std::nullopt);
    const auto all  = text ? read_json(*text) : Json{};
    Candidates out;
    if (all.is_object())
        for (const auto& q : all.value("questions", Json::array()))
            if (q.value("state", std::string{}) == "waits") out.push_back({std::to_string(q.value("question", 0u)), q.value("what", std::string{})});
    return out;
}

Candidates environments(const Home& home) {
    auto out = of({"direct", "branch", "confined"}, kOfLuban);
    out.append_range(of(names_in(home.environments(), ".toml"), kOfYours));
    out.append_range(of(names_in(home.systems(), ".json"), kSystem));
    return out;
}

Candidates values(const Home& home, const completion::Request& asked) {
    if (asked.option == "--in") return asked.command.starts_with("matter") ? Candidates{} : environments(home);
    if (asked.option == "--agent" || asked.option == "--as") return of(names_in(home.agents()), kAgent);
    if (asked.option == "--language") return of({"en", "zh", "auto"}, kLanguage);
    if (asked.option == "--spare") return of({"on", "off"}, kSpareCopy);
    if (asked.command == "setup" && asked.option == "--try") return of({"none", std::string{kMove}}, kExperiment);
    if (asked.option == "--completion") return of(kShells | std::ranges::to<std::vector<std::string>>(), kShell);
    if (!asked.option.empty()) return {};
    if (asked.command.starts_with("tradeoff") && asked.argument == "name") return tradeoffs() | std::views::transform([](const Tradeoff& one) { return Candidates::value_type{one.name, i18n::language().starts_with("zh") ? one.in_chinese.says : one.said.says}; }) | std::ranges::to<std::vector>();
    if (asked.argument == "run") return runs(home, asked.command);
    if (asked.argument == "what" && asked.command == "show") {
        auto out = runs(home, asked.command);
        for (const auto& [kind, those] : {std::pair{"agent/", of(names_in(home.agents()), kAgent)}, {"environment/", environments(home)}, {"question/", questions(home)}})
            for (const auto& one : those) out.push_back({kind + one.value, one.description});
        return out;
    }
    if (asked.argument == "question") return questions(home);
    if (asked.argument == "system") return of(names_in(home.systems(), ".json"), kSystem);
    if (asked.argument == "name" && asked.command.starts_with("agent")) return of(names_in(home.agents()), kAgent);
    return {};
}

}  // namespace

int complete(const std::vector<std::string>& typed) {
    speak_their_language(false);
    auto words = typed;
    // Windows' PowerShell gives a program no empty word, so its script says it so.
    if (!words.empty() && words.back() == R"("")") words.back().clear();
    const auto home = Home::of_this_person();
    if (home) list_with(tried(*home));
    for (const auto& one : completion::complete_in(listed(), words, [&](const completion::Request& asked) { return home ? values(*home, asked) : Candidates{}; })) {
        // What only a program asks for is not what a person is typing.
        if (one.value == "--json" || one.value == "--steps") continue;
        // Nor is the number of a run that is there already, where a command takes several.
        if (words.size() > 1 && one.value.find_first_not_of("0123456789") == std::string::npos && std::ranges::contains(words | std::views::take(words.size() - 1), one.value)) continue;
        // One line each, whatever a program was started with.
        std::string is {i18n::tr(one.description)};
        std::ranges::replace_if(is, [](unsigned char c) { return c < ' ' || c == 0x7f; }, ' ');
        // Cut between two characters, never within one.
        auto end = std::min(is.size(), kLongest);
        while (end < is.size() && end > 0 && (static_cast<unsigned char>(is[end]) & 0xc0) == 0x80) --end;
        is.resize(end);
        std::println("{}\t{}", one.value, is);
    }
    return 0;
}

std::optional<std::string> completion_for(std::string_view shell) {
    // Where luban has nothing to say the shell completes the name of a file.
    if (shell == "bash") return R"(# luban, completed by itself: in ~/.bashrc,  source <(luban setup --completion bash)
_luban() {
    local line word=${COMP_WORDS[COMP_CWORD]}
    COMPREPLY=()
    while IFS=$'\t' read -r line _; do [[ $line == "$word"* ]] && COMPREPLY+=("$line"); done < <(luban __complete "${COMP_WORDS[@]:1:COMP_CWORD}" 2>/dev/null)
}
complete -o default -F _luban luban
)";
    if (shell == "zsh") return R"(# luban, completed by itself: in ~/.zshrc, after compinit,  source <(luban setup --completion zsh)
_luban() {
    local line; local -a those
    while IFS= read -r line; do those+=("${${line%%$'\t'*}//:/\\:}:${line#*$'\t'}"); done < <(luban __complete "${(@)words[2,CURRENT]}" 2>/dev/null)
    if (( ${#those} )); then _describe luban those; else _files; fi
}
compdef _luban luban
)";
    if (shell == "fish") return R"(# luban, completed by itself:  luban setup --completion fish > ~/.config/fish/completions/luban.fish
function __luban_words
    set -l those (luban __complete (commandline -opc)[2..] (commandline -ct) 2>/dev/null)
    if set -q those[1]; printf '%s\n' $those; else; __fish_complete_path (commandline -ct); end
end
complete -c luban -f -a '(__luban_words)'
)";
    if (shell == "powershell") return R"(# luban, completed by itself: in $PROFILE,  luban setup --completion powershell | Out-String | Invoke-Expression
Register-ArgumentCompleter -Native -CommandName luban -ScriptBlock {
    param($word, $line, $at)
    $words = @($line.CommandElements | Select-Object -Skip 1 | ForEach-Object { "$_" })
    if ($word -eq '') { $words += '""' }
    luban __complete @words 2>$null | ForEach-Object {
        $one, $is = $_ -split "`t", 2
        [System.Management.Automation.CompletionResult]::new($one, $one, 'ParameterValue', $(if ($is) { $is } else { $one }))
    }
}
)";
    return std::nullopt;
}

}  // namespace luban
