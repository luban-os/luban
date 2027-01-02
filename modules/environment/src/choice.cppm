// luban.environment.choice: what a run that is asked for becomes. The command line is completed by what is known of the
// program and by the defaults; the environment's name becomes the environment, with the directories it gives; who
// does it is settled; and what is asked from inside another run is held against that run's environment, beyond
// which it never goes. A refusal has every reason in it, and nothing has been made or started by then.
export module luban.environment.choice;

import std;
export import luban.environment.request;
export import luban.home;
export import luban.run.record;

export namespace luban {

// A file whoever asks has read, by its name.
struct Text {
    std::string name, text;
    bool operator==(const Text&) const = default;
};

// What whoever asks says of the program and of themselves.
struct Request {
    std::string              path;         // the program, as it is found where the run is asked for; empty where it is not
    std::vector<std::string> arguments;    // the first is the name it is told it has
    std::vector<Through>     through;      // what starts it, where the system does not
    std::string              work;         // the directory it starts in
    std::vector<std::string> finds;        // the directories programs are found in by their names: `finds_in` of its variables
    std::string              person;       // whose run it is; of a run asked for in another, that one's
    Asked                    line;         // what the command line says, without a program and without needs
    std::optional<Text>      file;         // a description it names
    std::optional<Text>      environment;  // a definition it names
    std::string              once;         // the same where the same thing is asked again, its answer having been lost
    std::optional<Text>      definition;   // what the definition of the agent it is says of its run, where that has a name
    std::string              otherwise;    // what holds where that says nothing: no person's word
    bool                     beside { false };     // not beneath the run it is asked for in, but as its owner would start it
    bool                     on_the_host { false };    // beside, a command of the computer outside: `luban host -- git push`
    std::vector<std::string> may;          // what is passed on of what whoever asks may: grants without their actor
    std::vector<std::string> again {};     // the arguments it goes on with where it was, where whoever asks knows them
    std::optional<RunId>     upon {};      // its branch begins with what that run's began with, where that had one
    std::string              visits {};    // of somebody who came from another node (luban.service.nodes.visits): `<name>:<node>`
    // Of a run that comes from another node (luban.service.runs.moving), which nobody's question says: the directories it has branches
    // of, which need not be here, the first the project's top.
    std::optional<std::vector<std::string>> comes {};
    bool operator==(const Request&) const = default;
};
std::vector<std::string>            finds_in(const std::vector<std::string>& variables);
Json                                to_json(const Request& request);
std::expected<Request, std::string> read_request(const Json& json);

// What is there already when a run is chosen.
struct Before {
    RunId                                      id { 0 };                 // the number it will have
    const Record*                              parent { nullptr };       // the run it is asked for in, and beneath
    const Record*                              asker { nullptr };        // the run it is asked for in, where it will be beside it
    std::function<const Record*(RunId)>        run {};                   // one whoever asks may name
};

struct Choice {
    Request                    asked;      // with the places a run finds elsewhere said by their own names
    Record                     record;     // its number is given, and who does it is left to `actor_of`
    Description                from;       // which source decided what
    std::optional<std::string> agent;      // the agent's name, where it has one
    std::string                defined;    // who wrote the definition of the environment; empty where it is another run's
    std::optional<Definition>  brought;    // that definition, where it came with the request
    // Limits that nobody stated: what was left of the run it is asked for in, when this was chosen.
    bool                       derived_memory { false }, derived_time { false };
};

std::expected<Choice, Problems> choose(const Home& home, const Request& request, const Before& before);

// Who does a run, in openas's form: the agent named, a new one called after its program and the run's number, or
// the program itself; for the person, and for whoever asked for the run it is asked in.
std::string actor_of(const Choice& choice, const Request& request, const Record* asker);
// What the name of an actor cannot hold (openas 2.4), and that of a person or a program may, is a `-` there.
std::string as_actors_name(std::string name);

// What a name leads to outside of a run, where its programs find something there by it: a directory of the host's, or the project a run
// has a branch of. Nothing: it is there for the run alone.
std::optional<std::string> outside_of(const Record& run, const std::string& path);

// The number of a run, where a name is one.
std::optional<RunId> number_of(std::string_view name);

// The words an agent program is started with, but for what it was asked to begin with: that is said once, and not again where it goes
// on. A word that is no option and that no option can have for its value is such a one.
std::vector<std::string> without_what_is_said_once(std::vector<std::string> arguments);

}  // namespace luban

module :private;

import luban.environment.catalog;
import luban.environment.devices;
import luban.environment.links;
import luban.home.devices;
import luban.home.programs;
import luban.environment.project;
import luban.environment.contents;
import luban.subos.core;
import luban.subos.core.path;
import mcpplibs.os.env;
import openas;
import openkal.types;

// Resolved by a loader that has it (openkal 0.27.6).
extern "C" [[gnu::weak]] int kal_process_limits(kal_uintptr* grants);

namespace luban {

namespace {

// How many directories an environment may have: what a start gives a program at most, which is 64 where nobody says, less
// what a machine takes of them for itself.
std::size_t most_places() {
    kal_uintptr most = 0;
    if (!kal_process_limits || kal_process_limits(&most) != 0 || most == 0) most = 64;
    return most - std::min<std::size_t>(most, 4);
}

// How many names a start gives for these: where this system shows no directory at another name, one that lies elsewhere, or within
// one that does, has two of them (luban.provision.places).
std::size_t names_of(const std::vector<subos::Place>& places) {
    if (subos::abilities().names) return places.size();
    const auto elsewhere = [](const subos::Place& p) { return p.from != std::string{kHost} + p.at; };
    return places.size() + std::ranges::count_if(places, [&](const auto& p) {
        return std::ranges::any_of(places, [&](const auto& q) { return elsewhere(q) && subos::below(p.at, q.at); });
    });
}

// Who says how runs are in a system of which no environment is written.
constexpr std::string_view kAsItWasMade = "luban new";
constexpr std::string_view kThisComputer = "127.0.0.1";

Json to_json(const Asked& a) {
    Json out = Json::object();
    if (a.in) out["in"] = *a.in;
    if (a.files) out["files"] = *a.files;
    if (!a.hide_secrets_in.empty()) out["hide_secrets_in"] = a.hide_secrets_in;
    if (a.agent) out["agent"] = *a.agent;
    if (a.as) out["as"] = *a.as;
    if (a.detached) out["detached"] = *a.detached;
    if (a.link) out["link"] = *a.link;
    if (a.host) out["host"] = *a.host;
    if (a.temp) out["temp"] = *a.temp;
    if (a.memory) out["memory"] = *a.memory;
    if (a.time) out["time"] = a.time->count();
    return out;
}

template <class T>
void take(const Json& from, const char* name, std::optional<T>& into) {
    if (const auto it = from.find(name); it != from.end()) into = it->get<T>();
}

Asked read_line(const Json& json) {
    Asked a;
    take(json, "in", a.in);
    take(json, "files", a.files);
    a.hide_secrets_in = json.value("hide_secrets_in", std::vector<std::string>{});
    take(json, "agent", a.agent);
    take(json, "as", a.as);
    take(json, "detached", a.detached);
    take(json, "link", a.link);
    take(json, "host", a.host);
    take(json, "temp", a.temp);
    take(json, "memory", a.memory);
    std::optional<std::int64_t> seconds;
    take(json, "time", seconds);
    if (seconds) a.time = std::chrono::seconds{*seconds};
    return a;
}

std::optional<Text> read_text(const Json& json, const char* name) {
    const auto it = json.find(name);
    if (it == json.end()) return std::nullopt;
    return Text{it->at("name").get<std::string>(), it->at("text").get<std::string>()};
}

// What of a request is longer than is looked through.
std::optional<std::string> too_much(const Request& r) {
    std::vector<std::pair<std::string_view, std::size_t>> lists {
        {"arguments", r.arguments.size()}, {"finds", r.finds.size()}, {"through", r.through.size()}, {"may", r.may.size()}, {"again", r.again.size()}, {"hide_secrets_in", r.line.hide_secrets_in.size()}};
    for (const auto& one : r.through) lists.emplace_back("through.command", one.command.size());
    for (const auto& [name, entries] : lists)
        if (entries > kMostListed) return std::format("`{}` lists {} entries: at most {} are taken", name, entries, kMostListed);
    std::vector<std::pair<std::string_view, std::size_t>> texts {{"otherwise", r.otherwise.size()}, {"visits", r.visits.size()}};
    for (const auto* one : {&r.file, &r.environment, &r.definition})
        if (*one) texts.emplace_back((*one)->name, (*one)->text.size());
    for (const auto& [name, size] : texts)
        if (size > kLongestText) return std::format("`{}` is {} bytes: at most {} are read", name, size, kLongestText);
    return std::nullopt;
}

void name_the_file(Problems& wrong, std::string_view file, Problems found) {
    for (auto& p : found) wrong.push_back({std::format("{}: {}", file, p.where), std::move(p.what), std::move(p.help)});
}

// One file of a person's directory of such files; nothing where there is none, as for a system named as one, `system:box`.
std::expected<std::optional<std::string>, subos::Problem> written(const std::filesystem::path& directory, std::string_view name) {
    if (!may_be_a_name(name)) return std::nullopt;
    const auto file = directory / (std::string{name} + ".toml");
    const auto text = read_file(file);
    if (!text) return std::unexpected(subos::Problem{file.string(), text.error(), {}});
    return *text;
}

// The directories that are branched for a run that starts in `work`: those of the project it is in, or, asked for
// in a run that works on a branch of that project already, the same. `held`: to what it is given.
std::expected<std::vector<std::string>, subos::Problem> directories_of(const Home& home, const std::string& work, const Record* parent, bool held) {
    if (parent) {
        const auto branched = parent->environment.places | std::views::filter([](const auto& p) { return p.from.starts_with(kBranched); })
                            | std::views::transform(&subos::Place::at) | std::ranges::to<std::vector>();
        if (!branched.empty() && subos::below(work, branched.front())) return branched;
    }
    auto project = project_of(work, home);
    if (!project) return std::unexpected(project.error());
    if (held && project->one_sided) return std::unexpected(*project->one_sided);
    return std::move(project->directories);
}

// What a program in a run says of a place it finds at another path is said of the place.
std::string at_its_name(const Record& run, std::string path) {
    for (const auto& [at, where] : run.elsewhere)
        if (const auto rest = subos::below(path, where)) return rest->empty() ? at : std::format("{}/{}", at, *rest);
    return path;
}

// What a run needs of luban in an environment of its own: the loader, its first program, and the luban its programs ask.
std::vector<std::string> luban_files() {
    auto files = files_of(Part::init);
    files.push_back(file_of(Part::luban));
    return files;
}

// What an environment would give that the one outside does not have. What is made for the run alone gives nothing that was
// there before, and covers what it stands over.
Problems more_than(const subos::Environment& outer, subos::Environment inner) {
    const auto own = inner.places | std::views::filter(made_for_the_run) | std::views::transform(&subos::Place::at) | std::ranges::to<std::vector>();
    std::erase_if(inner.places, made_for_the_run);
    std::erase(inner.devices, kVirtualWindows);    // windows nobody sees
    return subos::wider(outer, inner, own);
}

// Whether a program in `outer` could have these places, or reach this host, already.
bool had(const subos::Environment& outer, subos::Environment inner) {
    inner.name      = "one";
    inner.finds     = subos::Finds::given;
    inner.isolation = subos::Isolation::kernel;
    inner.life      = subos::Life::run;
    return subos::wider(outer, inner).empty();
}

class Choosing {
public:
    Choosing(const Home& home, const Request& request, const Before& before) : home_(home), request_(request), before_(before) {
        std::ranges::copy_if(request.through, std::back_inserter(programs_), [](const Through& t) { return t.kernel.empty(); });
    }

    std::expected<Choice, Problems> done() {
        auto sources = sources_of();
        out_.from    = described(sources);
        auto& from   = out_.from;
        for (const auto& one : programs_)
            for (const auto& source : of_program(called(one.command.front()))) add(from.needs, source.asked.needs);
        // What is asked for in one that is held to what it is given is held as well, where nobody names an environment.
        if (held_within() && (from.of_files || from.in.by == kOfAgents || from.in.by == kOfThisAgent || from.in.by == kKnown)) from.in.value = "confined";
        if (const auto* owner = shared()) {
            // What is written there stays as it does for that one, whatever is asked here.
            if (from.temp.value)
                wrong_.push_back({"temp", std::format("is asked by {}, and the run is in the environment of run {}, where what is written stays as it does for that one", from.temp.by, owner->id),
                                  "without --temp; or with --in confined, or --in <system>, which is an environment of its own"});
            in_anothers_            = true;
            out_.record.environment = owner->environment;
            out_.record.boundary    = owner->boundary;
            // The way to luban is its own.
            std::erase_if(out_.record.environment.places, [](const auto& p) { return p.from.starts_with(kLubans); });
            if (!out_.record.environment.places.empty()) out_.record.shares = owner->shares.value_or(owner->id);
            if (owner->environment.finds == subos::Finds::given) out_.record.environment.places.append_range(lubans_beside(owner->environment));
            // In a system, packages are asked for at a socket in `/run`, which the two have alike, and the one who hears
            // there asks with the other's rights: this one has a place of its own there, where its own first program hears.
            if (!system_in(owner->environment).empty()) out_.record.environment.places.push_back({.at = "/run/xlings", .from = std::string{kLubans} + "broker", .write = true});
            // What is started where a disk has all files is found there, and by whoever is there already.
            if (owner->disk) wrong_.push_back({"in", std::format("is run {}, whose machine has its own files: what is started there is started beside its program", owner->id), "without --detach, --branch, --agent and --as"});
            // Whoever asks from a directory it does not have begins where it did.
            const auto& places = owner->environment.places;
            if (owner->environment.finds == subos::Finds::given && std::ranges::none_of(places, [&](const auto& p) { return subos::below(work_, p.at).has_value(); })) work_ = owner->work;
            out_.record.keys   = owner->keys;
            out_.record.proxy  = owner->proxy;
            out_.record.host   = owner->host;
            if (request_.line.host) wrong_.push_back({"--host", std::format("was said for run {}, in whose environment this is", owner->id), "--in an environment of its own"});
            if (from.link) wrong_.push_back({"link", std::format("is said by {}, and the run is in the environment of run {}", from.link->by, owner->id), "--in an environment of its own"});
            out_.record.root   = owner->root;
            out_.record.generation = owner->generation;
            out_.record.ahead  = owner->ahead;
            out_.record.outside = owner->outside;
            out_.record.tools  = owner->tools;
            out_.record.copies = owner->copies;
            if (const auto name = system_in(owner->environment); !name.empty() && !typed().contains('/')) {
                const auto system = System::named(Installed::of(home_.person_home).directory(), owner->generation ? std::format("{}@{}", name, owner->generation) : name);
                path_ = system ? system->program(typed()).value_or("") : "";
                programs_.clear();
            }
            // Its tools are its own directory, and there already.
            if (!owner->tools.empty() && !typed().contains('/')) {
                const auto in = home_.own(owner->shares.value_or(owner->id)) / kOfTools.substr(kOwn.size()) / "bin";
                if (const auto it = mcpplibs::os::env::find_executable(typed(), in.string())) path_ = std::format("{}/{}", owner->tools, it->filename().string());
            }
            path_ = found_there(owner->environment, std::move(path_));
            if (path_.empty()) wrong_.push_back({typed(), "is not on the path", {}});
            from.files.value = owner->files;
        } else if (wrong_.empty()) {
            auto definition = named(from.in.value);
            if (definition) environment(std::move(*definition));
        }
        if (from.memory) out_.record.environment.limits.memory_bytes = from.memory->value;
        if (from.time) out_.record.environment.limits.time = from.time->value;
        identity();
        for (const auto& one : from.hide_secrets_in)
            if (one.starts_with('!')) wrong_.push_back({"hide_secrets_in", std::format("holds `{}`, and names what is hidden, not what is shown", one), {}});
        if (!from.hide_secrets_in.empty() && out_.record.branches.empty() && wrong_.empty())
            wrong_.push_back({"hide_secrets_in", "is for a branch, and this run works on the files themselves", "luban run --branch"});
        // Beneath a run that is held, nothing is held less.
        if (auto& e = out_.record.environment; held_within() && !in_anothers_ && e.finds == subos::Finds::given && e.kernel == subos::Kernel::outer)
            e.isolation = std::max(e.isolation, std::min(before_.parent->boundary, subos::Isolation::kernel));
        // One that is in another's environment has that one, and nothing more to be judged.
        if (held_within() && wrong_.empty() && !in_anothers_ && out_.record.environment.finds == subos::Finds::all)
            wrong_.push_back({"in", std::format("is `{}`, said by {}, which is weaker: run {} is held to what it is given", from.in.value, from.in.by, before_.parent->id), "--in confined, or no --in"});
        if (before_.parent && wrong_.empty() && !in_anothers_) {
            for (auto& p : more_than(before_.parent->environment, out_.record.environment)) {
                // As whoever asked knows it: they named a directory, a host or a tool, and no part of a description.
                if (const auto open = p.where.find('['), end = p.where.rfind(']'); end != p.where.npos && open < end && !p.where.contains("]."))
                    p.where = std::format("{}{}{}", p.where.starts_with("places") ? "" : p.where.substr(0, open - 1) + " ", p.where.substr(open + 1, end - open - 1), p.where.substr(end + 1));
                wrong_.push_back(std::move(p));
            }
            if (!wrong_.empty() && wrong_.back().help.empty())
                wrong_.back().help = std::format("run {} is held to what it is given: ask for no more than it has, or with --beside, which its owner is asked about", before_.parent->id);
        }
        if (!wrong_.empty()) return std::unexpected(std::move(wrong_));

        auto& r     = out_.record;
        // Whoever reaches hosts by luban's word gives what they ask for their own way there, and no other: a proxy is an address as well.
        if (before_.parent && (!before_.parent->proxy.empty() || asks_for_hosts(before_.parent->environment))) {
            if (r.proxy.empty()) r.proxy = before_.parent->proxy;
            if (r.proxy != before_.parent->proxy)
                return std::unexpected(Problems{{"proxy", std::format("is another than that of the environment outside, {}", before_.parent->proxy.empty() ? "which names none" : before_.parent->proxy), "without `proxy`: hosts are reached as outside"}});
        }
        // Whoever is asked about it is told the boundary it will have, and its supervisor makes no weaker one.
        if (!in_anothers_) {
            const auto plan = subos::plan(r.environment, subos::abilities());
            r.boundary = plan ? plan->boundary : r.environment.isolation;
        }
        r.id        = before_.id;
        r.parent    = before_.parent ? std::optional{before_.parent->id} : std::nullopt;
        if (request_.upon) {
            if (!before_.run || !before_.run(*request_.upon)) return std::unexpected(Problems{{"upon", std::format("names run {}, and there is none for whoever asks", *request_.upon), {}}});
            r.upon = request_.upon;
        }
        r.agent     = from.agent.value;
        r.path      = path_;
        // Whoever goes into a system without a word is at its shell, as one who logs in.
        r.arguments = !request_.arguments.empty() ? request_.arguments : request_.path.empty() ? std::vector<std::string>{path_, "-l"} : std::vector{path_};
        // What holds the run holds what the program starts as well, and leaves it no sandbox to make where there is no namespace to be had.
        if (!from.own_sandbox.empty() && !request_.arguments.empty() && r.environment.isolation == subos::Isolation::kernel && r.environment.kernel == subos::Kernel::outer && !makes_another(subos::abilities())) {
            r.arguments.insert(r.arguments.begin() + 1, from.own_sandbox.begin(), from.own_sandbox.end());
            r.notes.push_back({"the program's own sandbox", std::format("is off, since none can be made within this run: the commands of {} are held as it is, and can read its login", typed()), {}});
        }
        r.may = request_.may;
        r.through   = programs_;
        r.work      = work_;
        r.files     = from.files.value;
        r.hide_secrets_in = secrets_hidden();
        r.detached  = from.detached.value;
        // It is the same program with more words, whoever says how it goes on.
        r.again     = std::ranges::starts_with(request_.again, r.arguments) ? request_.again : std::vector<std::string>{};
        r.own_words = r.agent ? without_what_is_said_once(r.arguments) : r.arguments;
        if (r.again.empty() && !from.again.empty()) r.again = r.own_words, r.again.append_range(from.again);
        r.resume    = from.resume;
        if (from.sessions && from.sessions->value.starts_with("~/")) r.sessions = at_home(from.sessions->value, home_.person_home);
        return std::move(out_);
    }

private:
    // Whether a program in a run that is held can hold another so.
    static bool makes_another(const subos::Abilities& can) { return can.confines && can.names && (!can.holds_parts || can.holds_parts()); }
    // The program as it was asked for.
    const std::string& typed() const { return request_.arguments.empty() ? request_.path : request_.arguments.front(); }

    std::vector<Source> sources_of() {
        std::vector<Source> sources {{"the command line", request_.line}};
        const auto read = [&](const std::string& name, std::string_view text) {
            if (auto asked = read_asked(text)) sources.push_back({name, std::move(*asked)});
            else name_the_file(wrong_, name, std::move(asked.error()));
        };
        if (request_.file) read(request_.file->name, request_.file->text);
        if (request_.definition) read(request_.definition->name, request_.definition->text);
        if (!request_.otherwise.empty()) read(std::string{kOfThisAgent}, request_.otherwise);
        sources.append_range(of_program(called(request_.path.empty() ? typed() : request_.path)));
        return sources;
    }

    // Whether its programs are a Linux's, which this system is not.
    static bool of_another_linux(const subos::Environment& e) { return e.kernel == subos::Kernel::own_linux && system_here() != "Linux"; }
    // A program asked for by its name alone is one of that Linux's then, whatever this system has at the name.
    std::string found_there(const subos::Environment& e, std::string path) const {
        if (!of_another_linux(e) || typed().empty() || typed().contains('/')) return path;
        const auto kind = path.empty() ? std::nullopt : kind_of(path);
        return path.empty() || (kind && kind->form == Form::native && kind->system != "Linux") ? typed() : path;
    }

    // What a person has written of a program, and what is known of it.
    std::vector<Source> of_program(const std::string& name) {
        std::vector<Source> sources;
        const auto read = [&](const std::string& file, std::string_view text) {
            if (auto asked = read_asked(text)) sources.push_back({file, std::move(*asked)});
            else name_the_file(wrong_, file, std::move(asked.error()));
        };
        if (const auto text = written(home_.programs(), name); !text) wrong_.push_back(text.error());
        else if (*text) read(std::format("programs/{}.toml", name), **text);
        if (auto asked = known_of(name)) sources.push_back({std::string{kKnown}, std::move(*asked)});
        return sources;
    }

    // The run whose environment this one is in: the one that is named by its number, or whoever asks where nobody
    // says another.
    const Record* shared() {
        const auto& in = out_.from.in;
        if (const auto number = number_of(in.value)) {
            const auto* r = before_.run ? before_.run(*number) : nullptr;
            if (!r) wrong_.push_back({"in", std::format("names run {}, and there is none for whoever asks", *number), {}});
            else if (!r->active()) wrong_.push_back({"in", std::format("names run {}, which has ended", *number), {}});
            else return r;
            return nullptr;
        }
        return before_.parent && in.by == kDefault ? before_.parent : nullptr;
    }

    std::optional<Definition> named(const std::string& name) {
        const auto read = [&](std::string_view file, std::string_view text) -> std::optional<Definition> {
            auto definition = read_definition(text, called(name));
            if (definition) return std::move(*definition);
            name_the_file(wrong_, file, std::move(definition.error()));
            return std::nullopt;
        };
        if (request_.environment && request_.environment->name == name) {
            auto definition = read(name, request_.environment->text);
            if (!definition || of_another(definition->environment.name, request_.environment->text)) return std::nullopt;
            out_.defined = "whoever asks";
            out_.brought = *definition;
            return definition;
        }
        const auto text = written(home_.environments(), name);
        if (!text) return wrong_.push_back(text.error()), std::nullopt;
        const auto file = std::format("environments/{}.toml", name);
        out_.defined    = *text ? file : "a preset";
        if (*text) return read(file, **text);
        if (name == "system") return wrong_.push_back({"in", "`system` is a root of its own, and names none", "luban new makes one"}), std::nullopt;
        if (auto preset = subos::preset(name)) return Definition{.environment = std::move(*preset), .wants = {}};
        // A system by itself is as whoever made it has it: it stays as it is left, and is on the host's network.
        if (const auto system = name.starts_with(kOfSystem) ? name.substr(kOfSystem.size()) : name;
            System::there(Installed::of(home_.person_home).directory(), system) || name.starts_with(kOfSystem)) {
            Definition out {.environment = *subos::preset("system"), .wants = {}, .base = system, .like = "system"};
            out.environment.name    = system;
            out.environment.network = subos::Network::all;
            out_.defined            = kAsItWasMade;
            return out;
        }
        wrong_.push_back({std::format("environment `{}`", name), std::format("is not known; it is said by {}", out_.from.in.by),
                          std::format("direct, branch, confined, a number of a run, a system, or one written in {}", home_.environments().string())});
        return std::nullopt;
    }

    // A definition that comes with a request is not called what a preset is, or a file of the person's that says
    // something else: whoever answers a question would take it for that one.
    bool of_another(const std::string& name, std::string_view text) {
        const auto theirs = written(home_.environments(), name);
        if (!theirs) wrong_.push_back(theirs.error());
        else if (subos::preset(name) || (*theirs && **theirs != text))
            wrong_.push_back({"in", std::format("`{}` is the name of another environment, and the definition that was brought is not it", name),
                              "give its file another name, and `name` in it where it states one"});
        else return false;
        return true;
    }

    // What the run may have of the computer outside: by the command line, or else by the person's own file; and no more than
    // whoever asks for it has, who else would give themselves what they were not given.
    void of_the_host(const Definition& definition) {
        auto&       may  = out_.record.host;
        const auto& line = request_.line.host;
        const bool  held = definition.environment.finds == subos::Finds::given;
        if (definition.host && out_.defined == "whoever asks")
            wrong_.push_back({"has.host", "is said in a file that was brought, and whoever is within could write that", "--host=<level> where the run is asked for, or the file in " + plain(home_.environments().string())});
        if (line && !host_at(*line)) return wrong_.push_back({"--host", std::format("is `{}`", in_short(*line, 32)), "none, ask, common, all"});
        if (!held && (line || definition.host))
            return wrong_.push_back({line ? "--host" : "has.host", std::format("is for a run that is held to what it is given, and nothing holds one in `{}`: it is on the host", definition.environment.name), "--in confined, or a system"});
        if (line) may = *host_at(*line), may.by = "the command line";
        else if (definition.host) may = *definition.host, may.by = out_.defined;
        if (const auto* outer = before_.parent ? before_.parent : before_.asker; outer && outer->environment.finds == subos::Finds::given) may = within(std::move(may), outer->host);
    }
    // And what of that is its network: a port that is let is a host that is named; and where nothing of the host is let the run has a
    // network of its own, on which every host is reached by luban's word and this computer is none of them.
    void its_ports() {
        auto&       e     = out_.record.environment;
        const auto& ports = out_.record.host[Of_host::ports];
        if (e.finds != subos::Finds::given || ports.lets == Lets::ask || e.kernel != subos::Kernel::outer) return;
        if (ports.lets == Lets::yes) {
            if (e.network != subos::Network::all && !std::ranges::contains(e.hosts, kThisComputer)) e.hosts.emplace_back(kThisComputer), e.network = subos::Network::named;
        } else if (e.network == subos::Network::all) {
            e.network = subos::Network::named, e.hosts = {"*"};
        } else if (ports.only.empty() && std::ranges::any_of(e.hosts, is_this_computer)) {
            wrong_.push_back({"connect", std::format("names this computer, whose ports are not let: `{}`, said by {}", out_.record.host.level, out_.record.host.by), "host_may = { ports = \"yes\" }"});
        }
    }

    void environment(Definition definition) {
        auto& from = out_.from;
        auto& e    = out_.record.environment = definition.environment;
        of_the_host(definition);
        if (from.temp.value) e.changes = subos::Changes::discard;
        on_a_link(definition);
        if (definition.disk) return on_its_disk(definition);
        const auto installed = Installed::of(home_.person_home);
        const auto system    = laid_over(definition, installed);
        if (definition.system() && !system) return;
        if (system) out_.record.generation = system->generation();
        if (!system && e.kernel == subos::Kernel::outer && programs_.size() != request_.through.size()) {
            e.kernel    = subos::Kernel::own_linux;
            e.finds     = subos::Finds::given;
            e.isolation = subos::Isolation::separate;
            out_.record.notes.push_back({"kernel", std::format("is a Linux of the run's own: {} is a program for Linux, which this system does not start", typed()), {}});
        }
        // Whoever is held to the files themselves has no branch of them to give: what they ask for works there as well, where
        // nobody says otherwise.
        const bool nobodys = std::ranges::contains(std::array{kDefault, kOfAgents, kOfThisAgent, kKnown}, std::string_view{from.files.by});
        if (on_the_files_themselves() && (nobodys || (from.files.value.empty() && out_.defined == "a preset")))
            from.files = {"original", std::format("run {}", before_.parent->id)};
        if (from.files.value.empty()) from.files.value = e.changes == subos::Changes::keep ? "original" : "branch";
        const bool branched = from.files.value == "branch", only_named = e.finds == subos::Finds::given;
        if (!branched && from.files.value != "original") {
            wrong_.push_back({"files", std::format("`{}`, said by {}, is not a way to give a run its files", from.files.value, from.files.by), "original, branch"});
            return;
        }
        if (!branched && from.temp.value && !system)
            wrong_.push_back({"temp", std::format("is said by {}, and the run works on the files themselves, by the word of {}", from.temp.by, from.files.by), "--branch"});
        if (branched) {
            if (e.changes == subos::Changes::keep) e.changes = subos::Changes::branch;
            if (e.life == subos::Life::agent && !only_named) e.life = subos::Life::task;
            if (on_the_files_themselves())
                wrong_.push_back({"files", std::format("would be a branch, and run {} works on the files themselves and is held to them", before_.parent->id),
                                  "without `--branch`, or with `changes = \"keep\"` in the environment, it works there as well"});
        }
        if (branched || only_named) {
            auto directories = request_.comes ? std::expected<std::vector<std::string>, subos::Problem>{*request_.comes} : directories_of(home_, request_.work, before_.parent, only_named);
            if (system) at_home_in(*system, directories);
            if (!directories) return wrong_.push_back(std::move(directories.error()));
            for (const auto& d : *directories) e.places.push_back(as_it_is_outside({.at = d, .from = std::string{branched ? kBranched : kHost} + d, .write = true}));
        }
        std::error_code ignored;
        const Around around {
            .home    = home_.person_home,
            .xlings  = installed.directory(),
            .typed   = typed(),
            .program = found_there(e, request_.path),
            .finds   = request_.finds,
            .through = programs_ | std::views::transform([](const Through& t) { return t.command.front(); }) | std::ranges::to<std::vector<std::string>>(),
            .luban   = luban_files(),
            .persons = persons_here(),
            .cache   = loaders_cache(home_.person_home),
            .door    = home_.door(before_.id).string(),
            .own_home = from.as ? std::format("{}{}/home", kAgents, from.as->value) : std::string{"home"},
            .there   = [&](const std::string& d) { return std::filesystem::is_directory(d, ignored); },
            .in      = [&](const std::string& d) {
                std::vector<std::string> out;
                for (std::filesystem::directory_iterator it {d, ignored}, end; !ignored && it != end; it.increment(ignored))
                    if (it->is_directory(ignored) && !it->is_symlink(ignored)) out.push_back(plain(it->path().filename().string()));
                return out;
            },
            .real    = [&](const std::string& f) { return plain(std::filesystem::weakly_canonical(f, ignored).string()); },
            .given   = [&](const std::vector<subos::Place>& all) { return !before_.parent || had(before_.parent->environment, {.places = all}); },
            .reached = [&](const std::string& h) {
                return !before_.parent || had(before_.parent->environment, {.network = subos::Network::named, .hosts = {h}});
            },
            .package = [&](const std::string& name) { return installed.package(name); },
            .no_device = [&](const std::string& name) -> std::optional<subos::Problem> {
                if (const auto none = none_for(name, e.kernel)) return none;
                const auto by = provider_of(name, home_.person_home);
                return by ? std::nullopt : std::optional{by.error()};
            },
            .tools   = (home_.own(before_.id) / kOfTools.substr(kOwn.size())).string(),
            .ending  = of_another_linux(e) ? std::string{} : ending_of(command_of(Part::luban).front()),
            .system  = system ? &*system : nullptr,
            .of_a_linux = !of_another_linux(e),
            .unix_names = of_another_linux(e) || subos::abilities().names || std::filesystem::is_directory("/usr", ignored)};
        auto outfit = complete(e, definition, from.needs, around, wrong_);
        path_ = std::move(outfit.program);
        if (outfit.systems) programs_.clear();
        else if (system)
            for (auto& one : programs_) one.command.front() = name_in(e, one.command.front());
        out_.record.tools = std::move(outfit.tools);
        if (branched) covered_as_outside(e);
        for (const auto& p : e.places)
            if (p.from.starts_with(kBranched)) out_.record.branches.push_back({.at = p.at, .began = {}, .changed = {}});
        // Every other branch is in there: where a name can be given to another directory, it is an empty one's.
        const auto kept = home_.versions().string();
        if (!only_named && branched && subos::abilities().names) e.places.push_back({.at = kept, .from = std::string{kEmpty} + kept});
        if (only_named) {
            out_.record.keys = definition.wants.variables;
            out_.record.keys.append_range(from.needs.variables);
            // A system has a home for its users, and what is in it.
            if (!system) {
                copies(definition.wants.copies);
                if (from.as || from.agent.value) skills(e);
                if (from.as || request_.comes) own_sessions(e);
            } else if (from.as)
                wrong_.push_back({"as", std::format("agent {} has a home of its own, and the system {} has another", from.as->value, system->name()), "an environment without `base`"});
        }
        if (const auto most = most_places(), many = names_of(e.places); many > most)
            wrong_.push_back({"files", std::format("would be {} directories, those that cover something among them, and a run has room for {}", many, most),
                              "name one that holds several of them"});
        its_ports();
        weaker_where_it_must(e);
        out_.record.proxy = definition.wants.proxy;
        out_.record.root  = definition.root;
        out_.record.ahead = definition.ahead.count();
        out_.record.outside = definition.outside;
    }

    // On a network with other machines: its address there is given with its number. By its environment's name it is found, where
    // nobody says another.
    void on_a_link(const Definition& definition) {
        const auto& said = out_.from.link;
        if (!said && definition.link.empty()) return;
        const auto  by   = said ? said->by : out_.defined;
        const auto  word = said ? said->value : definition.link;
        const auto  mark = word.find(':');
        On_a_link   is {.link = word.substr(0, mark), .as = mark == word.npos ? out_.record.environment.name : word.substr(mark + 1), .address = {}};
        if (mark == word.npos)
            for (auto& c : is.as) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : is_name_on_a_link(std::string{'x', c}) ? c : '-';
        const auto refuse = [&](std::string what, std::string help) { wrong_.push_back({"link", std::format("is said by {}, and {}", by, what), std::move(help)}); };
        if (out_.record.environment.kernel == subos::Kernel::outer) return refuse(std::format("`{}` has the kernel outside: a link is a network of machines", definition.environment.name), "kernel = \"linux\" in its environment");
        if (held_within()) return refuse(std::format("run {} is held to what it is given, which others on a network are not", before_.parent->id), "--beside");
        for (const auto& [name, good] : {std::pair{is.link, is_name_on_a_link(is.link)}, {is.as, is_name_of_a_machine(is.as)}})
            if (!good) return refuse(std::format("`{}` is no name there", name), "small letters, digits, `-` and `_`, as in home:build");
        out_.record.linked = std::move(is);
    }

    // A machine whose disk has all its files: the program is one of those, by the name it has there, and nothing of this system's
    // is in it but what is given to it while it runs.
    void on_its_disk(const Definition& definition) {
        auto& from = out_.from;
        auto& e    = out_.record.environment;
        const auto refuse = [&](std::string where, std::string_view by) {
            wrong_.push_back({std::move(where), std::format("is said by {}, and the files of `{}` are on a disk of its own", by, e.name), "luban run --in confined"});
        };
        if (from.files.value == "branch") refuse("files", from.files.by);
        if (from.temp.value) refuse("temp", from.temp.by);
        if (from.as) refuse("as", from.as->by);
        if (held_within()) wrong_.push_back({"in", std::format("is `{}`, which is one Linux for whoever works in it, and run {} is held to what it is given", e.name, before_.parent->id), "--beside"});
        from.files.value = "original";
        e.changes        = subos::Changes::keep;
        for (const auto& one : definition.wants.devices)
            if (auto why = none_for(one, e.kernel)) wrong_.push_back(std::move(*why));
            else if (const auto by = provider_of(one, home_.person_home); !by) wrong_.push_back(by.error());
            else e.devices.push_back(one);
        for (const auto& one : definition.wants.hosts) {
            const auto group = known().hosts.find(one);
            e.hosts.append_range(group == known().hosts.end() ? std::vector{one} : group->second);
        }
        if (definition.wants.every_host) e.network = subos::Network::all, e.hosts.clear();
        else if (!e.hosts.empty()) e.network = subos::Network::named;
        e.places = {{.at = home_.door(before_.id).string(), .from = std::string{kLubans} + "door"}};
        path_    = typed();
        work_    = "/";
        programs_.clear();
        out_.record.proxy = definition.wants.proxy;
        out_.record.root  = definition.root;
        out_.record.ahead = definition.ahead.count();
        out_.record.outside = definition.outside;
        out_.record.disk  = true;
    }

    // The system a definition names, where a run can be in it.
    std::optional<System> laid_over(const Definition& definition, const Installed& installed) {
        const auto name = definition.system();
        if (!name) return std::nullopt;
        const auto& e = out_.record.environment;
        const auto refuse = [&](std::string where, std::string what, std::string help) {
            wrong_.push_back({std::move(where), std::move(what), std::move(help)});
            return std::nullopt;
        };
        if (const auto one = System::called(*name).first; not_finished(home_.systems(), one)) return wrong_.push_back(unfinished(one)), std::nullopt;
        auto system = System::named(installed.directory(), *name);
        if (!system) return wrong_.push_back(system.error()), std::nullopt;
        if (e.finds == subos::Finds::all)
            return refuse("base", std::format("is the system {}, and `{}` leaves everything of the host in its place", *name, definition.like), "like = \"confined\", or none");
        // An environment that is written says how runs are in it, whatever was settled before there were such.
        if (const auto settled = system->settled(); !settled.empty() && out_.defined == kAsItWasMade)
            return refuse("base", std::format("is the system {}, of which {} is settled, and a run holds to what an environment says", *name, settled), std::format("luban config {} --write", *name));
        return std::move(*system);
    }

    // Where the run is in a system it has the project, as it has in every environment; but the system goes before it: where that has
    // something of its own at the name, or there is no project where this is asked for, the run begins in the home it has there.
    void at_home_in(const System& system, std::expected<std::vector<std::string>, subos::Problem>& directories) {
        const bool nowhere = !directories && (request_.work == home_.person_home || subos::is_root(request_.work));    // nobody means these
        const auto whose = directories ? std::ranges::find_if(*directories, [&](const auto& d) { return !system.has_room_at(d); }) : std::vector<std::string>::iterator{};
        if (directories && whose == directories->end()) return;
        if (!nowhere) out_.record.notes.push_back(directories ? subos::Problem{*whose, std::format("is a directory of the system {} for the run, and not the one here", system.name()), {}}
                                                : subos::Problem{directories.error().where, "is not given to the run: it " + directories.error().what, {}});
        directories = std::vector<std::string>{};
        work_       = "/";
    }

    // Whether whoever asks is held to what they are given, and that is the project itself where they are.
    bool on_the_files_themselves() const {
        if (!held_within()) return false;
        const auto holds = [&](std::string_view kind) {
            return std::ranges::any_of(before_.parent->environment.places,
                                       [&](const subos::Place& p) { return p.write && p.from == std::string{kind} + p.at && subos::below(request_.work, p.at); });
        };
        return holds(kHost) && !holds(kBranched);
    }

    // A directory whoever asks has a branch of is given as it is there: without what was hidden from them, with what they
    // can only read still so, and with nothing at a name where they find something else.
    subos::Place as_it_is_outside(subos::Place p) const {
        if (!before_.parent) return p;
        const auto& theirs = before_.parent->environment.places;
        if (const auto same = std::ranges::find(theirs, p.at, &subos::Place::at); same != theirs.end() && same->from == p.from)
            p.hidden = same->hidden, p.read_only = same->read_only;
        return p;
    }
    void covered_as_outside(subos::Environment& e) const {
        if (!before_.parent) return;
        for (const auto& q : before_.parent->environment.places) {
            const auto in_a_branch = [&](const subos::Place& p) { const auto rest = subos::below(q.at, p.at); return p.from.starts_with(kBranched) && rest && !rest->empty(); };
            if (std::ranges::any_of(e.places, in_a_branch) && !std::ranges::contains(e.places, q.at, &subos::Place::at)) e.places.push_back({.at = q.at, .from = std::string{kEmpty} + q.at});
        }
    }

    // An agent finds the skills it may use at their own names, and its own where agent programs look for them as well.
    void skills(subos::Environment& e) const {
        const auto give = [&](const std::string& at, const std::filesystem::path& directory) {
            const subos::Place p {.at = at, .from = std::string{kHost} + directory.string()};
            std::error_code    none;
            if (!std::filesystem::is_directory(directory, none) || std::ranges::contains(e.places, at, &subos::Place::at)) return;
            if (!before_.parent || had(before_.parent->environment, {.places = {p}})) e.places.push_back(p);
        };
        give(home_.skills().string(), home_.skills());
        if (!out_.from.as) return;
        const auto own = home_.agents() / out_.from.as->value / "skills";
        give(own.string(), own);
        give(home_.person_home + "/.agents/skills", own);
    }

    // Its program is given a directory of the person's, for its login and its settings; what an agent that has a name wrote
    // down of its work is in its own home all the same, and it finds nobody else's. Whatever links lead there, the
    // directory that really is, and every name the run finds it by, is covered by the agent's own.
    void own_sessions(subos::Environment& e) {
        const auto& said = out_.from.sessions;
        if (!said || !said->value.starts_with("~/") || !subos::plain_path(std::string_view{said->value}.substr(2))) return;
        const auto at     = at_home(said->value, home_.person_home);
        const auto really = [](const std::string& name) {
            std::error_code none;
            const auto      found = std::filesystem::weakly_canonical(name, none);
            return plain(none ? name : found.string());
        };
        const auto refuse = [&](std::string what, std::string help) {
            wrong_.push_back({std::format("sessions of {}", said->value), std::move(what), std::move(help)});
        };
        // The places that show a directory of the host's, the directory it is, and whether one can be made in it.
        struct Shows {
            std::string at, of;
            bool        makes;
        };
        std::vector<Shows> shows;
        for (const auto& p : e.places)
            for (const auto kind : {kHost, kApart, kBranched})
                if (const auto from = source(p, kind)) shows.push_back({p.at, really(*from), p.write && kind == kHost});
        const auto real = really(at);
        // Where nothing shows it, the run has a home of its own there.
        if (std::ranges::none_of(shows, [&](const Shows& s) { return subos::below(real, s.of) || subos::below(at, s.at); })) return;
        std::error_code none;
        for (std::filesystem::path name {at}; name.has_relative_path(); name = name.parent_path())
            if (std::filesystem::is_symlink(name, none) && !std::filesystem::exists(name, none))
                return refuse(std::format("cannot be kept apart: {} is a link that leads to nothing", plain(name.string())), "make the directory it leads to, or remove the link");
        if (subos::below(really(home_.person_home), real))
            return refuse(std::format("cannot be kept apart: the directory they are in, {}, holds the person's home", real), "give them a directory of their own");
        const bool there = std::filesystem::is_directory(real, none);
        std::set<std::string> names {real};
        // Where a program is told names and is shown nothing, a link leads to what lies there: its own is at the link's name as well.
        if (!subos::abilities().names) names.insert(at);
        for (const auto& s : shows) {
            // What is given by another name than theirs is not theirs to cover.
            if (s.at != at && subos::below(s.of, real))
                return refuse(std::format("cannot be kept apart: the directory they are in, {}, holds {}, which the run is given", real, s.at), "give them a directory of their own");
            const auto rest = subos::below(real, s.of);
            if (!rest) continue;
            const auto name = rest->empty() ? s.at : std::format("{}/{}", s.at, *rest);
            // One that lies deeper shows something else there.
            if (std::ranges::any_of(e.places, [&](const auto& p) { return p.at.size() > s.at.size() && subos::below(name, p.at); })) continue;
            if (!there && !s.makes)
                return refuse(std::format("cannot be kept apart: {} is not there yet, and {} is only read", name, s.at), std::format("make the directory, or give {} to be written", s.at));
            names.insert(name);
        }
        const auto from = out_.from.as ? std::format("{}{}{}/home/{}", kOwn, kAgents, out_.from.as->value, said->value.substr(2)) : std::format("{}sessions", kOwn);
        for (const auto& name : names) {
            const auto it = std::ranges::find(e.places, name, &subos::Place::at);
            if (it == e.places.end()) e.places.push_back({.at = name, .from = from, .write = true});
            else if (std::ranges::any_of(shows, [&](const Shows& s) { return s.at == name && s.of == real; })) *it = {.at = name, .from = from, .write = true};
        }
    }

    // Whether there is something in the written directory where the part is: what is not there needs no holding off.
    bool holds_something(const subos::Environment& e, const subos::Part& part) const {
        const auto& whole = *std::ranges::find(e.places, part.of, &subos::Place::at);
        const auto  host = source(whole, kHost), own = source(whole, kOwn);
        if (!host && !(own && own->starts_with(kAgents))) return false;
        const auto directory = (host ? std::filesystem::path{*host} : home_.root / *own) / *subos::below(part.at, part.of);
        std::error_code none;
        return std::ranges::any_of(std::filesystem::recursive_directory_iterator{directory, std::filesystem::directory_options::skip_permission_denied, none},
                                   [&](const auto& one) { return !one.is_directory(none); });
    }

    // What luban says of a program or of an agent is no person's word: where this system cannot hold it so, a program runs
    // on a branch, and an agent that has a name, whose directory is its own, as any program does; and that is said.
    void weaker_where_it_must(const subos::Environment& e) {
        const auto by = out_.from.in.by;
        if ((by != kKnown && by != kOfThisAgent) || !wrong_.empty() || e.isolation != subos::Isolation::kernel) return;
        const auto plan  = subos::plan(e, subos::abilities());
        auto       parts = subos::parts_of_written(e);
        std::erase_if(parts, [&](const subos::Part& p) { return !holds_something(e, p); });
        const bool works = !std::ranges::contains(known().not_by_itself, system_here());
        if (works && plan && (parts.empty() || subos::holds_parts())) return;
        // A directory it writes in which it is held off a part: its login, and the sessions of others beside it.
        const auto why     = plan && !works ? std::format("git and node do not work for a person's programs on {} when they are held; `--in confined` holds one all the same", system_here())
                           : plan ? std::format("{} is written, and nothing here holds a program off {} in it", parts.front().of, parts.front().at) : plan.error().front().what;
        const auto instead = by == kKnown ? "branch" : "direct";
        out_.from.in    = {instead, by};
        out_.from.files = {"", by};
        out_.record     = {};
        out_.defined    = "a preset";
        out_.brought.reset();
        environment({.environment = *subos::preset(instead), .wants = {}});
        out_.record.notes.push_back({"in", std::format("is `{}`, not `confined`: {}", instead, why), "luban setup"});
    }

    // The files its home begins with are the person's, and whoever copies them is in no environment: a run that is asked
    // for in one that is held has those that one was given. What a person states and cannot be had is said.
    void copies(const std::vector<std::string>& stated) {
        const auto had = [&](const std::string& file) { return !held_within() || std::ranges::contains(before_.parent->copies, file); };
        auto& all = out_.record.copies;
        for (const auto& file : {std::cref(known().copies), std::cref(out_.from.needs.copies)})
            std::ranges::copy_if(file.get(), std::back_inserter(all), had);
        for (const auto& file : stated) {
            const auto where = std::format("copies[{}] of the environment", file);
            if (!file.starts_with("~/") || !subos::plain_path(std::string_view{file}.substr(2))) wrong_.push_back({where, "is no file beneath the person's home", "~/<file>"});
            else if (!had(file)) wrong_.push_back({where, "is not in the environment outside", {}});
            else all.push_back(file);
        }
    }

    // Files and directories from the top of the project. What is hidden from whoever asks is hidden from what it asks for;
    // that is written down where this one has no branch of its own as well, for what it asks for may have one. Where the
    // names lead to by links is found when its branch is made (luban.service.versions.hidden_files).
    std::vector<std::string> secrets_hidden() {
        std::vector<std::string> out;
        std::set<std::string>    seen;
        const auto add = [&](std::string one) {
            if (seen.insert(one).second) out.push_back(std::move(one));
        };
        for (const auto& one : out_.from.hide_secrets_in) {
            std::string_view name = one;
            for (const auto& b : out_.record.branches)
                if (const auto rest = subos::below(name, b.at); rest && !rest->empty()) name = *rest;
            add(std::string{name});
        }
        if (const auto* asks = before_.parent ? before_.parent : before_.asker) {
            // In another directory by its last name, wherever that is: rather one too many.
            const bool same = project_in(*asks) == project_in(out_.record);
            for (const auto& one : asks->hide_secrets_in) add(same ? one : last_name(one));
        }
        return out;
    }

    // The directory a run works on a branch of, its own or another's; empty where on none.
    static std::string project_in(const Record& r) {
        const auto it = std::ranges::find_if(r.environment.places, [](const auto& p) { return p.from.starts_with(kBranched); });
        return it == r.environment.places.end() ? std::string{} : it->at;
    }
    static std::string last_name(std::string_view one) {
        const bool directory = one.ends_with('/');
        if (directory) one.remove_suffix(1);
        return std::string{one.substr(one.rfind('/') + 1)} + (directory ? "/" : "");
    }
    // Whether it is asked for in a run that has nothing but what it was given.
    bool held_within() const { return before_.parent && before_.parent->environment.finds == subos::Finds::given; }

    void identity() {
        const auto& as = out_.from.as;
        if (!as) return;
        if (held_within()) return wrong_.push_back({"as", std::format("agent {} has a home of its own, which is not in the environment outside", as->value), {}});
        out_.agent = as->value;
        if (!is_agent(home_, as->value))
            wrong_.push_back({"as", std::format("there is no agent `{}`, said by {}", as->value, as->by), std::format("luban agent new {}", as->value)});
    }

    // The way to luban of a run that is in another's environment: at the name it has there, where that is one for every run.
    std::vector<subos::Place> lubans_beside(const subos::Environment& theirs) const {
        const auto door = system_in(theirs).empty() ? home_.door(before_.id).string() : std::string{kLubansDoor};
        return reports_of(theirs).empty() ? std::vector<subos::Place>{{.at = door, .from = std::string{kLubans} + "door"}} : lubans_own(door);
    }

    const Home&    home_;
    const Request& request_;
    const Before&  before_;
    std::vector<Through> programs_;    // what starts the run's, but for a kernel
    Choice         out_;
    std::string    path_ {request_.path}, work_ {request_.work};
    Problems       wrong_;
    bool           in_anothers_ { false };    // it is in the environment another run has
};

}  // namespace

std::vector<std::string> finds_in(const std::vector<std::string>& variables) {
    std::vector<std::string> out;
    const auto path = path_among(variables);
    if (!path) return out;
    for (const auto& directory : mcpplibs::os::env::split_list(std::string_view{variables[*path]}.substr(5)))
        if (const auto text = plain(directory.string()); subos::absolute_path(text) && is_text(text) && !std::ranges::contains(out, text) && out.size() < kMostListed) out.push_back(text);
    return out;
}

Json to_json(const Request& r) {
    Json out {{"path", r.path}, {"arguments", r.arguments}, {"work", r.work}, {"person", r.person}, {"line", to_json(r.line)}};
    if (!r.finds.empty()) out["finds"] = r.finds;
    if (!r.through.empty()) out["through"] = to_json(r.through);
    if (!r.once.empty()) out["once"] = r.once;
    if (r.definition) out["definition"] = {{"name", r.definition->name}, {"text", r.definition->text}};
    if (!r.otherwise.empty()) out["otherwise"] = r.otherwise;
    if (r.beside) out["beside"] = true;
    if (r.on_the_host) out["on_the_host"] = true;
    if (!r.visits.empty()) out["visits"] = r.visits;
    if (!r.may.empty()) out["may"] = r.may;
    if (!r.again.empty()) out["again"] = r.again;
    if (r.upon) out["upon"] = *r.upon;
    if (r.file) out["file"] = {{"name", r.file->name}, {"text", r.file->text}};
    if (r.environment) out["environment"] = {{"name", r.environment->name}, {"text", r.environment->text}};
    return out;
}

std::expected<Request, std::string> read_request(const Json& json) {
    try {
        Request out {.path = json.at("path").get<std::string>(), .arguments = json.at("arguments").get<std::vector<std::string>>(),
                       .through = read_through(json.value("through", Json::array())), .work = json.at("work").get<std::string>(), .finds = json.value("finds", std::vector<std::string>{}), .person = json.value("person", std::string{}),
                       .line = read_line(json.at("line")), .file = read_text(json, "file"), .environment = read_text(json, "environment"),
                       .once = json.value("once", std::string{}), .definition = read_text(json, "definition"), .otherwise = json.value("otherwise", std::string{}),
                       .beside = json.value("beside", false), .on_the_host = json.value("on_the_host", false), .may = json.value("may", std::vector<std::string>{}), .again = json.value("again", std::vector<std::string>{}), .upon = json.contains("upon") ? std::optional{json.at("upon").get<RunId>()} : std::nullopt, .visits = json.value("visits", std::string{})};
        if (auto more = too_much(out)) return std::unexpected(std::move(*more));
        return out;
    } catch (const Json::exception& e) {
        return std::unexpected(std::format("what was asked does not read: {}", e.what()));
    }
}

std::optional<std::string> outside_of(const Record& run, const std::string& path) {
    const auto named = at_its_name(run, path);
    if (run.environment.finds == subos::Finds::all) return named;
    const subos::Place* of = nullptr;    // the deepest of those it is beneath is the one it is found in
    for (const auto& p : run.environment.places)
        if (subos::below(named, p.at) && (!of || p.at.size() > of->at.size())) of = &p;
    if (!of) return std::nullopt;
    const auto rest = *subos::below(named, of->at);
    const auto from = source(*of, kHost).or_else([&] { return source(*of, kBranched); });
    if (!from) return std::nullopt;
    return rest.empty() ? *from : std::format("{}{}{}", *from, from->ends_with('/') ? "" : "/", rest);
}

std::optional<RunId> number_of(std::string_view name) {
    RunId id = 0;
    const auto [end, wrong] = std::from_chars(name.data(), name.data() + name.size(), id);
    return wrong == std::errc{} && end == name.data() + name.size() && !name.empty() ? std::optional{id} : std::nullopt;
}

std::vector<std::string> without_what_is_said_once(std::vector<std::string> arguments) {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < arguments.size(); ++i)
        if (i == 0 || arguments[i].starts_with('-') || (i > 1 && arguments[i - 1].starts_with('-') && !arguments[i - 1].contains('='))) out.push_back(arguments[i]);
    return out;
}

std::expected<Choice, Problems> choose(const Home& home, const Request& request, const Before& before) {
    auto named = request;
    if (const auto* within = before.parent ? before.parent : before.asker) {
        for (auto* path : {&named.path, &named.work}) *path = at_its_name(*within, std::move(*path));
        for (auto& directory : named.finds) directory = at_its_name(*within, std::move(directory));
        for (auto& one : named.through)
            if (!one.command.empty()) one.command.front() = at_its_name(*within, std::move(one.command.front()));
    }
    auto choice = Choosing{home, named, before}.done();
    if (choice) choice->asked = std::move(named);
    return choice;
}

std::string as_actors_name(std::string name) {
    std::ranges::replace_if(name, [](char c) {
        return !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || std::string_view{"-_.@"}.contains(c));
    }, '-');
    return name;
}

std::string actor_of(const Choice& choice, const Request& request, const Record* asker) {
    const auto above = asker ? openas::parse(asker->actor) : std::nullopt;
    const auto whose = above.value_or(openas::Actor{openas::Kind::person, as_actors_name(request.person), {}});
    const auto name  = as_actors_name(called(request.path.empty() ? choice.record.path : request.path));
    // A guest is called as its node calls it, and by that node: nobody here has the like of its name.
    auto guest = request.visits;
    if (const auto at = guest.find(':'); at != guest.npos) guest[at] = '@';
    const auto does  = choice.agent          ? openas::delegate(whose, openas::Kind::agent, as_actors_name(*choice.agent))
                       : !guest.empty()      ? openas::delegate(whose, openas::Kind::agent, as_actors_name(guest))
                       : choice.record.agent ? openas::delegate(whose, openas::Kind::agent, std::format("{}-{}", name, choice.record.id))
                                             : openas::delegate(whose, openas::Kind::program, name);
    return openas::format(does);
}

}  // namespace luban
