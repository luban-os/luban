// luban.run.choice: what a run that is asked for becomes. The command line is completed by what is known of the
// program and by the defaults; the environment's name becomes the environment; who does it is settled; and what
// is asked from inside another run is held against that run's environment, beyond which it never goes. A refusal
// has every reason in it, and nothing has been made or started by then.
export module luban.run.choice;

import std;
export import luban.run.description;
export import luban.run.home;
export import luban.run.record;

export namespace luban::run {

// What whoever asks says of the program and of themselves.
struct Request {
    std::string              path;         // the program, as it is found where the run is asked for
    std::vector<std::string> arguments;    // the first is the name it is told it has
    std::string              work;         // the directory it starts in
    std::string              person;       // whose run it is; of a run asked for in another, that one's
    std::vector<Source>      sources;      // the command line, then a file it names
    bool operator==(const Request&) const = default;
};
Json                                to_json(const Request& request);
std::expected<Request, std::string> read_request(const Json& json);

struct Choice {
    Record                   record;     // without its number, and with who does it left to `actor`
    Description              from;       // which source decided what
    std::optional<std::string> agent;    // the agent's name, where it has one
};

std::expected<Choice, Problems> choose(const Home& home, const Request& request, const Record* parent);

// Who does a run, in openas's form: the agent named, a new one called after its program and the run's number, or
// the program itself; for the person, and for whoever asked for the run it is asked in.
std::string actor_of(const Choice& choice, RunId id, const Request& request, const Record* parent);

// The name a person calls a program by: its file's, without what a system or an image adds at the end.
std::string called(std::string_view path);

}  // namespace luban::run

module :private;

import luban.run.project;
import luban.subos.core;
import luban.subos.core.path;
import openas;

namespace luban::run {

bool operator==(const Source& a, const Source& b);

namespace {

Json to_json(const Asked& a) {
    Json out = Json::object();
    if (a.in) out["in"] = *a.in;
    if (a.files) out["files"] = *a.files;
    if (a.agent) out["agent"] = *a.agent;
    if (a.as) out["as"] = *a.as;
    if (a.detached) out["detached"] = *a.detached;
    return out;
}

template <class T>
void take(const Json& from, const char* name, std::optional<T>& into) {
    if (const auto it = from.find(name); it != from.end()) into = it->get<T>();
}

Asked read_asked_json(const Json& json) {
    Asked a;
    take(json, "in", a.in);
    take(json, "files", a.files);
    take(json, "agent", a.agent);
    take(json, "as", a.as);
    take(json, "detached", a.detached);
    return a;
}

// What is known of a program by its name: what the person wrote, where they did.
std::expected<std::optional<Source>, subos::Problem> known(const Home& home, std::string_view name) {
    const auto file = home.programs() / (std::string{name} + ".toml");
    const auto text = read_file(file);
    if (!text) return std::unexpected(subos::Problem{file.string(), text.error(), {}});
    if (!*text) return std::nullopt;
    auto asked = read_asked(**text);
    if (!asked) return std::unexpected(subos::Problem{file.string(), asked.error(), {}});
    return Source{std::format("programs/{}.toml", name), std::move(*asked)};
}

constexpr std::string_view kBranched = "xfs:";

// The directories that are branched for a run that starts in `work`: those of the project it is in, or, asked for
// in a run that works on a branch of that project already, the same.
std::expected<std::vector<std::string>, subos::Problem> directories_of(const Home& home, const std::string& work, const Record* parent) {
    if (parent) {
        const auto branched = parent->environment.places | std::views::filter([](const auto& p) { return p.from.starts_with(kBranched); })
                            | std::views::transform(&subos::Place::at) | std::ranges::to<std::vector>();
        if (!branched.empty() && subos::below(work, branched.front())) return branched;
    }
    return project_of(work, home).transform([](auto project) { return std::move(project.directories); });
}

}  // namespace

bool operator==(const Source& a, const Source& b) { return a.name == b.name && a.asked == b.asked; }

Json to_json(const Request& r) {
    Json sources = Json::array();
    for (const auto& s : r.sources) sources.push_back({{"name", s.name}, {"asked", to_json(s.asked)}});
    return {{"path", r.path}, {"arguments", r.arguments}, {"work", r.work}, {"person", r.person}, {"sources", std::move(sources)}};
}

std::expected<Request, std::string> read_request(const Json& json) {
    try {
        Request r {.path = json.at("path").get<std::string>(), .arguments = json.at("arguments").get<std::vector<std::string>>(),
                   .work = json.at("work").get<std::string>(), .person = json.value("person", std::string{}), .sources = {}};
        for (const auto& s : json.at("sources")) r.sources.push_back({s.at("name").get<std::string>(), read_asked_json(s.at("asked"))});
        return r;
    } catch (const Json::exception& e) {
        return std::unexpected(std::format("what was asked does not read: {}", e.what()));
    }
}

std::string called(std::string_view path) {
    if (const auto slash = path.rfind('/'); slash != path.npos) path.remove_prefix(slash + 1);
    for (const std::string_view end : {".oke", ".okb", ".exe"})
        if (path.size() > end.size() && path.ends_with(end)) path.remove_suffix(end.size());
    return std::string{path};
}

std::expected<Choice, Problems> choose(const Home& home, const Request& request, const Record* parent) {
    Problems wrong;
    auto sources = request.sources;
    if (auto more = known(home, called(request.path)); !more) wrong.push_back(more.error());
    else if (*more) sources.push_back(std::move(**more));
    Choice out {.record = {}, .from = described(sources), .agent = std::nullopt};
    auto&  from = out.from;

    auto environment = subos::preset(from.in.value);
    if (!environment || (environment->name != "direct" && environment->name != "branch")) {
        wrong.push_back({"in", std::format("there is no environment `{}`, said by {}", from.in.value, from.in.by), "direct, branch"});
        environment = subos::preset("direct");
    }
    if (from.files.value.empty()) from.files.value = environment->changes == subos::Changes::keep ? "original" : "branch";
    if (parent && from.in.by == kDefault) {
        // Where whoever asks is, on the same files.
        environment       = parent->environment;
        out.record.shares = parent->branches.empty() ? parent->shares : std::optional{parent->id};
    } else if (from.files.value == "branch") {
        environment->changes = subos::Changes::branch;
        environment->life    = subos::Life::task;
        if (auto directories = directories_of(home, request.work, parent); !directories) wrong.push_back(std::move(directories.error()));
        else {
            for (const auto& d : *directories) {
                environment->places.push_back({.at = d, .from = std::string{kBranched} + d, .write = true});
                out.record.branches.push_back({.at = d, .began = {}, .changed = {}});
            }
            // Every other branch is in there: where a name can be given to another directory, it is an empty one's.
            const auto kept = home.versions().string();
            if (subos::abilities().names) environment->places.push_back({.at = kept, .from = "empty:" + kept});
        }
    } else if (from.files.value != "original") {
        wrong.push_back({"files", std::format("`{}`, said by {}, is not a way to give a run its files", from.files.value, from.files.by), "original, branch"});
    }
    if (from.as) {
        out.agent = from.as->value;
        std::error_code ec;
        if (!std::filesystem::exists(home.agents() / *out.agent, ec))
            wrong.push_back({"as", std::format("there is no agent `{}`, said by {}", *out.agent, from.as->by),
                             std::format("luban agent new {}", *out.agent)});
    }
    if (parent && wrong.empty())
        for (auto& p : subos::wider(parent->environment, *environment)) wrong.push_back(std::move(p));
    if (!wrong.empty()) return std::unexpected(std::move(wrong));

    out.record.parent      = parent ? std::optional{parent->id} : std::nullopt;
    out.record.agent       = from.agent.value;
    out.record.path        = request.path;
    out.record.arguments   = request.arguments.empty() ? std::vector{request.path} : request.arguments;
    out.record.work        = request.work;
    out.record.files       = from.files.value;
    out.record.detached    = from.detached.value;
    out.record.environment = std::move(*environment);
    return out;
}

std::string actor_of(const Choice& choice, RunId id, const Request& request, const Record* parent) {
    const auto above = parent ? openas::parse(parent->actor) : std::nullopt;
    const auto whose = above.value_or(openas::Actor{openas::Kind::person, request.person, {}});
    const auto name  = called(request.path);
    const auto does  = choice.agent               ? openas::delegate(whose, openas::Kind::agent, *choice.agent)
                       : choice.record.agent      ? openas::delegate(whose, openas::Kind::agent, std::format("{}-{}", name, id))
                                                  : openas::delegate(whose, openas::Kind::program, name);
    return openas::format(does);
}

}  // namespace luban::run
