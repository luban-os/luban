// luban.run.description: how a run is asked for, as data. A command line, a file, what is known of the program
// and the defaults each say some of it; what several say, the first of them decides.
export module luban.run.description;

import std;

export namespace luban::run {

// What one source says; an item it does not say is empty.
struct Asked {
    std::vector<std::string>   program;    // the file, then its arguments
    std::optional<std::string> in;         // the environment, by name
    std::optional<std::string> files;      // `original` or `branch`
    std::optional<bool>        agent;      // a new agent, or none
    std::optional<std::string> as;         // an agent that has a name
    std::optional<bool>        detached;
    bool operator==(const Asked&) const = default;
};

// One source and what a person calls it.
struct Source {
    std::string name;    // `the command line`, `programs/omp.toml`, `the default`
    Asked       asked;
};

template <class T>
struct Said {
    T           value;
    std::string by;    // the source's name
};

struct Description {
    std::vector<std::string>         program;
    Said<std::string>                in;
    Said<std::string>                files;
    Said<bool>                       agent;
    std::optional<Said<std::string>> as;
    Said<bool>                       detached;
};

// `program`, `in`, `files`, `agent`, `as` and `detached` of a TOML text; a name it does not know is refused, so
// that a word mistyped is not a word ignored.
std::expected<Asked, std::string> read_asked(std::string_view toml);

// The first source that says an item decides it. Naming an agent asks for one, and asking for none forgets the
// name a later source gives. A run is `direct`, on the original files, by no agent, unless something says
// otherwise.
Description described(std::span<const Source> sources);

}  // namespace luban::run

module :private;

import tomlplusplus;

namespace luban::run {

namespace {

constexpr std::string_view kDefault = "the default";

template <class T>
std::optional<Said<T>> first(std::span<const Source> sources, std::optional<T> Asked::* item) {
    for (const auto& s : sources)
        if (const auto& value = s.asked.*item) return Said<T>{*value, s.name};
    return std::nullopt;
}

template <class T>
Said<T> first_or(std::span<const Source> sources, std::optional<T> Asked::* item, T otherwise) {
    return first(sources, item).value_or(Said<T>{std::move(otherwise), std::string{kDefault}});
}

}  // namespace

std::expected<Asked, std::string> read_asked(std::string_view text) {
    toml::table table;
    try {
        table = toml::parse(text);
    } catch (const toml::parse_error& e) {
        return std::unexpected(std::format("line {}: {}", e.source().begin.line, e.description()));
    }
    Asked out;
    std::string wrong;
    const auto expected = [&](std::string_view name, std::string_view what) {
        if (wrong.empty()) wrong = std::format("`{}` is not {}", name, what);
    };
    for (const auto& [key, node] : table) {
        const std::string_view name {key.str()};
        if (name == "program") {
            const auto* words = node.as_array();
            if (!words) { expected(name, "a list of words"); continue; }
            for (const auto& word : *words) {
                if (const auto text = word.value_exact<std::string>()) out.program.push_back(*text);
                else expected(name, "a list of words");
            }
        } else if (name == "in" || name == "files" || name == "as") {
            const auto value = node.value_exact<std::string>();
            if (!value || value->empty()) { expected(name, "a word"); continue; }
            (name == "in" ? out.in : name == "files" ? out.files : out.as) = *value;
        } else if (name == "agent" || name == "detached") {
            const auto value = node.value_exact<bool>();
            if (!value) { expected(name, "true or false"); continue; }
            (name == "agent" ? out.agent : out.detached) = *value;
        } else if (wrong.empty()) {
            wrong = std::format("`{}` is no part of a run: program, in, files, agent, as, detached", name);
        }
    }
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return out;
}

Description described(std::span<const Source> sources) {
    Description out {.program  = {},
                     .in       = first_or(sources, &Asked::in, std::string{"direct"}),
                     .files    = first_or(sources, &Asked::files, std::string{"original"}),
                     .agent    = first_or(sources, &Asked::agent, false),
                     .as       = std::nullopt,
                     .detached = first_or(sources, &Asked::detached, false)};
    for (const auto& s : sources) {
        if (out.program.empty()) out.program = s.asked.program;
    }
    // In their order: a name is an agent's, and where an earlier source wants no agent, a later one's name is
    // not asked for.
    for (const auto& s : sources) {
        if (s.asked.as) {
            out.as    = {*s.asked.as, s.name};
            out.agent = {true, s.name};
            break;
        }
        if (s.asked.agent) break;
    }
    return out;
}

}  // namespace luban::run
