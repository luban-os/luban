// luban.environment.request: how a run is asked for, as data. A command line, a file, what is known of the program
// and the defaults each say some of it; what several say, the first of them decides.
export module luban.environment.request;

import std;
export import luban.environment.definition;

export namespace luban {

// What one source says; an item it does not say is empty.
struct Asked {
    std::vector<std::string>            program;    // the file, then its arguments
    std::optional<std::string>          in;         // the environment, by name
    std::optional<std::string>          files;      // `original` or `branch`
    // Files and directories of the project whose secrets a branch is given as marks (luban.secrets); none: all is as
    // it is. What several say adds up.
    std::vector<std::string>            hide_secrets_in;
    std::optional<bool>                 agent;      // a new agent, or none
    std::optional<std::string>          as;         // an agent that has a name
    std::optional<bool>                 detached;
    std::optional<std::string>          link;       // the network with other machines it is on, and `:<name>` for what it is called there
    std::optional<std::string>          host;       // of the computer outside: none, ask, common, all; said where the run is asked for, and in no file
    std::optional<bool>                 temp;       // what it writes goes with it: its branch, and what it changed of a system
    std::optional<std::uint64_t>        memory;     // bytes at most
    std::optional<std::chrono::seconds> time;       // from its start to its end at most
    Wants                               needs;      // of an environment that gives only what it names
    // The arguments by which a program is told who it is, for whoever knows the agents (luban.agentsys), and those by which it
    // goes on with what it did before: such a run can sleep.
    std::vector<std::string>            told, again, own_sandbox;
    // And those by which it goes on with one session, wherever that lies: `${session}` stands for its file. Such a run can move.
    std::vector<std::string>            resume;
    std::optional<std::string>          sessions;   // the directory it writes its sessions to
    bool operator==(const Asked&) const = default;
};

// Who decides what nobody says; and what luban says of an agent that has a name and what it knows of a program, whose
// words are weaker than any person's.
inline constexpr std::string_view kDefault = "the default", kOfAgents = "the default for an agent", kOfThisAgent = "what is said of the agent here",
                                  kKnown = "what is known of the program";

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
    std::vector<std::string>                  program;
    Said<std::string>                         in;
    bool                                      of_files { false };    // nobody named it: it is the one that goes with the files
    Said<std::string>                         files;    // empty where only the environment says it
    Said<bool>                                agent;
    std::optional<Said<std::string>>          as;
    Said<bool>                                detached;
    std::optional<Said<std::string>>          link;
    Said<bool>                                temp;
    std::optional<Said<std::uint64_t>>        memory;
    std::optional<Said<std::chrono::seconds>> time;
    Wants                                     needs;    // what every source says, the first ones first
    std::vector<std::string>                  hide_secrets_in;
    std::optional<Said<std::string>>          sessions;
    std::vector<std::string>                  again;    // by which the program goes on, as the first that says it does
    std::vector<std::string>                  resume;   // by which it goes on with one session, wherever that lies
    std::vector<std::string>                  own_sandbox;    // by which the program makes no sandbox of its own for what it starts
};

// Those items of a TOML text, `needs` a table of its own.
std::expected<Asked, Problems> read_asked(std::string_view toml);
Asked                          read_asked(Written& table);

// The first source that says an item decides it. Naming an agent asks for one, and asking for none forgets the
// name a later source gives. The environment says which files a run works on, where what names it does not; and
// where only the files are named, the environment is the one that goes with them. With nothing said a program runs
// `direct`, which in a run is where that runs, and an agent in a `branch`.
Description described(std::span<const Source> sources);

}  // namespace luban

module :private;

namespace luban {

namespace {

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

Asked read_asked(Written& table) {
    Asked out;
    out.program  = table.words("program").value_or(std::vector<std::string>{});
    out.in       = table.word("in");
    out.files    = table.word("files");
    out.hide_secrets_in = table.words("hide_secrets_in").value_or(std::vector<std::string>{});
    out.as       = table.word("as");
    out.agent    = table.yes("agent");
    out.detached = table.yes("detached");
    out.link     = table.word("link");
    out.temp     = table.yes("temp");
    out.memory   = table.bytes("memory");
    out.time     = table.time("time");
    out.told     = table.words("told").value_or(std::vector<std::string>{});
    out.again    = table.words("again").value_or(std::vector<std::string>{});
    out.resume   = table.words("resume").value_or(std::vector<std::string>{});
    out.own_sandbox = table.words("own_sandbox").value_or(std::vector<std::string>{});
    out.sessions = table.word("sessions");
    auto needs   = table.table("needs");
    out.needs    = read_wants(needs);
    return out;
}

std::expected<Asked, Problems> read_asked(std::string_view text) {
    if (text.size() > kLongestText) return std::unexpected(Problems{{"size", std::format("is {} bytes: a description of at most {} is read", text.size(), kLongestText), {}}});
    Written file {text, kMostListed};
    auto    out   = read_asked(file);
    auto    wrong = file.problems();
    if (!wrong.empty()) return std::unexpected(std::move(wrong));
    return out;
}

Description described(std::span<const Source> sources) {
    Description out {.program  = {},
                     .in       = {},
                     .files    = {},
                     .agent    = first_or(sources, &Asked::agent, false),
                     .as       = std::nullopt,
                     .detached = first_or(sources, &Asked::detached, false),
                     .link     = first(sources, &Asked::link),
                     .temp     = first_or(sources, &Asked::temp, false),
                     .memory   = first(sources, &Asked::memory),
                     .time     = first(sources, &Asked::time),
                     .needs    = {},
                     .hide_secrets_in = {},
                     .sessions = first(sources, &Asked::sessions),
                     .again    = {},
                     .resume   = {},
                     .own_sandbox = {}};
    for (const auto& s : sources) {
        if (out.program.empty()) out.program = s.asked.program;
        if (out.again.empty()) out.again = s.asked.again;
        if (out.resume.empty()) out.resume = s.asked.resume;
        if (out.own_sandbox.empty()) out.own_sandbox = s.asked.own_sandbox;
        add(out.needs, s.asked.needs);
        for (const auto& one : s.asked.hide_secrets_in)
            if (!std::ranges::contains(out.hide_secrets_in, one)) out.hide_secrets_in.push_back(one);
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
    // Whoever names the environment without the files means the files that go with it.
    for (const auto& s : sources) {
        if (s.asked.files) out.files = {*s.asked.files, s.name};
        if (s.asked.files || s.asked.in) break;
    }
    if (const auto in = first(sources, &Asked::in)) out.in = *in;
    else if (out.of_files = !out.files.by.empty(); out.of_files) out.in = {out.files.value == "branch" ? "branch" : "direct", out.files.by};
    else out.in = out.agent.value ? Said<std::string>{"branch", std::string{kOfAgents}} : Said<std::string>{"direct", std::string{kDefault}};
    if (out.files.by.empty()) out.files.by = out.in.by;
    return out;
}

}  // namespace luban
