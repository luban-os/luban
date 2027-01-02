// luban.cli.commands: what a person types. The commands of runs are answered here; what is of agents, of systems and of what a run
// changed has a module of its own.
export module luban.cli.commands;

import std;

export namespace luban {

// The words after the program's name; the status it ends with.
int luban(std::vector<std::string> words);

}  // namespace luban

module :private;

import luban.ipc.client;
import luban.cli.attach;
import luban.cli.beside;
import luban.environment.choice;
import luban.environment.devices;
import luban.environment.request;
import luban.provision.explained;
import luban.supervisor;
import luban.home;
import luban.ipc.protocol;
import luban.ipc.streams;
import luban.environment.packages;
import luban.environment.systems;
import luban.systems.settled;
import luban.provision.places;
import luban.home.experiments;
import luban.home.programs;
import luban.home.settings;
import luban.home.version;
import luban.run.doing;
import luban.run.record;
import luban.run.reports;
import luban.run.table;
import luban.cli.move;
import luban.cli.network;
import luban.cli.system;
import luban.cli.changes;
import luban.cli.git_there;
import luban.cli.shared_linux;
import luban.cli.packages;
import luban.cli.setup;
import luban.cli.several;
import luban.cli.sharing;
import luban.cli.images;
import luban.cli.systems;
import luban.cli.tradeoffs;
import luban.cli.windows;
import luban.cli.attaching;
import luban.cli.output;
import luban.ipc.terminal;
import luban.environment.launch;
import luban.cli.command_tree;
import luban.cli.debugging;
import luban.cli.completion;
import luban.cli.help;
import luban.cli.host;
import luban.cli.language;
import luban.i18n;
import luban.subos.core;
import luban.xbus.node;
import luban.subos.core.path;
import openas;
import openbus;
import openkal.types;
import openkal.process;
import openkal.stream;
import mcpplibs.cliui.block;
import mcpplibs.cliui.help;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import mcpplibs.os.interrupt;
import mcpplibs.os.process;
import mcpplibs.os.terminal;

namespace luban {

namespace {

namespace os = mcpplibs::os;
// ── who, where ───────────────────────────────────────────────────────

std::string here() {
    std::error_code ec;
    return plain(std::filesystem::current_path(ec).string());
}

// The program a person means, as a name from a root: the file they name, or the first on their path.
std::optional<std::string> program_file(const std::string& name) {
    const auto text = plain(name);
    if (text.contains('/')) return beneath(text, here());
    const auto found = os::env::find_executable(name);
    if (!found) return std::nullopt;
    return beneath(found->string(), here());
}

// ── run ──────────────────────────────────────────────────────────────

// What is said of a run and does not read.
int unread(std::string_view what) { return misunderstood(what, "run"), kFailed; }

struct Wanted {
    Request request;
    bool    detached { false };
};

// A file one that is read names is beside it.
std::string beside(const std::string& name, const std::string& file) {
    if (!name.contains('/') && !name.ends_with(".toml")) return name;
    return beneath(name, plain(std::filesystem::path{beneath(file, here())}.parent_path().string()));
}

// A file whoever asks names, as text: what is in it is judged where the run is chosen.
std::expected<Text, int> text_of(const std::string& name) {
    const auto text = read_file(beneath(name, here()));
    if (!text || !*text) return std::unexpected(unread(std::format("{}: {}", name, text ? "there is no such file" : text.error())));
    return Text{name, std::move(**text)};
}

// Whether an environment that is named is in a system of the person's.
bool in_one_of_theirs(const std::string& in) {
    const auto home = Home::of_this_person();
    if (in.starts_with(kOfSystem)) return true;
    if (!home || subos::preset(in)) return false;
    std::error_code none;
    if (std::filesystem::exists(definition_file(*home, in), none)) return base_of(*home, in).has_value();
    return System::there(Installed::of(home->person_home).directory(), in);
}

std::expected<Wanted, int> wanted(const Typed& t) {
    Request r {.path = {}, .arguments = t.words, .work = here(), .finds = finds_in(os::env::variables()), .person = persons_name(), .line = {}, .file = {}, .environment = {}};
    if (t.has("--branch")) r.line.files = "branch";
    r.line.in = t.value("--in");
    if (t.has("--agent")) r.line.agent = true;
    r.line.as = t.value("--as");
    if (t.has("--detach")) r.line.detached = true;
    if (t.has("--temp")) r.line.temp = true;
    r.line.host = t.value("--host");
    r.line.link = t.value("--link");
    r.beside = t.has("--beside");
    for (const auto& [name, value] : t.options)
        if (name == "--may") r.may.push_back(value);
        else if (name == "--hide-secrets-in") r.line.hide_secrets_in.push_back(value.starts_with('.') && value.find('/') < 3 ? beneath(value, here()) : value);
    if (const auto size = t.value("--memory"); size && !(r.line.memory = read_bytes(*size))) return std::unexpected(unread(std::format("`{}` is no size, as in 512M or 8G", *size)));
    if (const auto time = t.value("--time"); time && !(r.line.time = read_time(*time))) return std::unexpected(unread(std::format("`{}` is no time, as in 30m or 2h", *time)));
    bool detached = r.line.detached.value_or(false);
    if (const auto file = t.value("--from")) {
        auto text = text_of(*file);
        if (!text) return std::unexpected(text.error());
        const auto asked = read_asked(text->text);
        if (!asked) return tell_why(*file, asked.error()), std::unexpected(kFailed);
        if (r.arguments.empty()) r.arguments = asked->program;
        if (!r.line.in && asked->in) r.line.in = beside(*asked->in, *file);
        detached = detached || asked->detached.value_or(false);
        r.file   = std::move(*text);
    }
    if (r.line.in && (r.line.in->contains('/') || r.line.in->ends_with(".toml"))) {
        auto text = text_of(*r.line.in);
        if (!text) return std::unexpected(text.error());
        r.environment = std::move(*text);
    }
    // One that has a name is what its definition says, which the service of the agents knows.
    if (r.line.as) {
        auto outside = Outside::here();
        const auto is = outside ? outside->ask("as", {{"name", *r.line.as}, {"program", r.arguments}}) : Answer{std::unexpected(outside.error())};
        if (!is) return tell_why("nothing was started", is.error()), std::unexpected(kFailed);
        r.arguments  = is->at("arguments").get<std::vector<std::string>>();
        r.again      = is->value("again", std::vector<std::string>{});
        r.definition = Text{is->at("file").get<std::string>(), is->at("description").get<std::string>()};
        r.otherwise  = is->value("otherwise", std::string{});
    }
    // Without one, whoever names a system is at its shell.
    if (r.arguments.empty() && !(r.line.in && in_one_of_theirs(*r.line.in))) return std::unexpected(unread("which program is to run is not said"));
    // Asked for and written down as text, the program would be given something else than was typed.
    for (std::size_t i = 0; i < r.arguments.size(); ++i)
        if (!is_text(r.arguments[i])) return std::unexpected(unread(std::format("word {} of the program is no text (UTF-8), and would not reach it as it is", i + 1)));
    if (!is_text(r.work)) return std::unexpected(unread("the name of the directory this starts in is no text (UTF-8)"));
    // One that is not found here may be of the environment's tools.
    if (!r.arguments.empty()) r.path = program_file(r.arguments.front()).value_or("");
    if (!r.path.empty()) {
        const auto home = Home::of_this_person();
        auto       by   = through_here(r.path, home ? std::optional{*home} : std::nullopt);
        if (!by) return tell_why("nothing was started", by.error()), std::unexpected(kFailed);
        r.through = std::move(*by);
    }
    // Asked again after an answer that was lost, it is known by this.
    std::random_device any;
    r.once = std::format("{:08x}{:08x}{:08x}{:08x}", any(), any(), any(), any());
    return Wanted{std::move(r), detached};
}

std::vector<std::string> variables() { return os::env::variables(); }

// Why nothing was started, and the status: that of a question, or a shell's own for a program that is nowhere.
int not_started(const Problems& why, const Wanted& w, bool json) {
    const auto status = refuse("nothing was started", why, json);
    const bool nowhere = w.request.path.empty() && !w.request.arguments.empty() && std::ranges::contains(why, w.request.arguments.front(), &subos::Problem::where);
    return status == kAsked ? kAsked : nowhere ? kNotFound : kFailed;
}

// The way to the manager, for the supervisor of a run. Where there is none, why is written down for whoever asks after the run.
std::expected<Post, int> post_of(const Home& home, RunId id) {
    auto post = Post::open(home);
    if (post) return std::move(*post);
    tell_why("this supervisor found no manager", post.error());
    static_cast<void>(write_ending(home, id, {{How::refused, kFailed, post.error()}, now(), false}));
    return std::unexpected(kFailed);
}

// A program is told that nothing was started as it is told all else, and a person at a terminal what became of the run as all else is.
Voice voice() {
    return {.why   = a_program_reads() ? tell_why : decltype(Voice::why){},
            .of_it = [](std::string_view what, const std::vector<Follows>& next) { aside_text(what, next | std::views::transform([](const Follows& f) { return Step{f.why, f.words}; }) | std::ranges::to<Steps>()); }};
}

// This program is the supervisor of a run it asked for in another: what it was told, and where that luban is at home.
int supervisor_here(const Json& told) {
    const Home home {.root = told.at("home").at("root").get<std::string>(), .person_home = told.at("home").at("person").get<std::string>()};
    const auto record = read_record(told);
    if (!record) return misunderstood(record.error()), kFailed;
    auto post = post_of(home, record->id);
    return post ? supervise(home, *post, *record, variables(), voice()) : post.error();
}

// A run asked for inside another, or one that goes on by itself: the manager starts its supervisor. At a terminal that
// is for the programs at it alone, that of one inside is this program.
int run_elsewhere(Outside& outside, const Wanted& w, bool json, RunId* is = nullptr) {
    auto with = to_json(w.request);
    with["variables"] = variables();
    if (const auto size = w.detached ? os::terminal::size() : std::nullopt) with["terminal"] = {{"columns", size->columns}, {"rows", size->rows}};
    const bool here = !w.detached && !w.request.beside && at_one_of_its_own();
    if (here) with["own_supervisor"] = true;
    std::optional<Lent> streams;
    if (!w.detached && !here) streams.emplace();
    const auto started = outside.ask("start", with, streams ? streams->handles() : Handles{});
    if (!started) return not_started(started.error(), w, json);
    const auto id = started->at("run").get<RunId>();
    if (is) *is = id;
    if (here) return supervisor_here(*started);
    if (w.detached) {
        if (!json) put("{}", id);
        // It is told whether it runs: what comes to nothing is no run that goes on.
        const auto now = outside.wait("wait", {{"run", id}, {"until", "started"}});
        if (!now) return refuse(std::format("whether run {} has started is not known", id), now.error(), json), kFailed;
        const auto record = read_record(*now);
        if (record && record->ending && record->ending->how == How::refused) return tell_why("nothing was started", record->ending->why), status_of(*record->ending);
        if (json) return give(*started);
        if (os::terminal::interactive(os::terminal::stream::err)) aside_text(std::format("run {} goes on by itself", id), {{"see it at its terminal", {"luban", "attach", std::to_string(id)}}, {"end it", {"luban", "stop", std::to_string(id)}}});
        return 0;
    }
    // A request to end this program is one to end the run.
    std::jthread asking;
    const std::stop_callback ask {os::interrupt::token(), [&] {
        asking = std::jthread([&] { static_cast<void>(outside.ask("stop", {{"run", id}})); });
    }};
    const auto ended = outside.wait("wait", {{"run", id}});
    if (streams) streams->over();
    if (!ended) return refuse(std::format("how run {} ended is not known", id), ended.error(), json), kFailed;
    const auto record = read_record(*ended);
    if (!record || !record->ending) return kFailed;
    if (record->ending->how == How::refused) tell_why("nothing was started", record->ending->why);
    return status_of(*record->ending);
}

// In a run the manager of runs says it: what is there for that run is known to it alone.
int explain(const Wanted& w, Outside* outside, bool json) {
    if (outside) {
        const auto told = outside->ask("explain", to_json(w.request));
        if (!told) return refuse("this would not run", told.error(), json);
        const auto record = read_record(*told);
        if (!record) return misunderstood(record.error()), kFailed;
        return json ? give(*told) + (told->contains("missing") ? 1 : 0) : show_explained(*record, *told);
    }
    const auto home = Home::of_this_person();
    if (!home) return refuse("this would not run", {{"luban's directory", home.error(), {}}}, json);
    auto choice = choose(*home, w.request, {.id = 0, .parent = nullptr, .run = [](RunId) { return nullptr; }});
    if (!choice) return refuse("this would not run", choice.error(), json);
    const auto told = explained(w.request, *choice, *home);
    return json ? give(told) + (told.contains("missing") ? 1 : 0) : show_explained(choice->record, told);
}

// Beside the programs of a run that goes on, on its loopback and among them, where it has a luban of its own in
// its environment. The streams are this program's; what is asked of it is asked of the one there.
std::optional<int> join(Outside& manager, const Wanted& w, bool json) {
    const auto run = w.request.line.in ? number_of(*w.request.line.in) : std::nullopt;
    if (!run || w.request.line.files || w.request.line.agent || w.request.line.as || w.detached) return std::nullopt;
    const auto shown  = manager.ask("show", {{"run", *run}});
    const auto record = shown ? read_record(*shown) : std::unexpected(std::string{});
    if (!record || !record->active() || record->environment.finds == subos::Finds::all) return std::nullopt;
    const auto direct = started_through(w.request.through, w.request.path, w.request.arguments);
    Json with {{"path", direct.path}, {"arguments", direct.arguments}, {"work", w.request.work}};
    // In a system a program is that system's, which is found by its name there.
    if (!system_in(record->environment).empty() && !direct.arguments.front().contains('/')) with["path"] = direct.arguments.front();
    // A directory it does not have is none to start in: it begins where the run did.
    if (std::ranges::none_of(record->environment.places, [&](const auto& p) { return !p.from.starts_with(kOfSystem) && subos::below(w.request.work, p.at); })) with["work"] = record->work;
    return start_beside(manager, *record, std::move(with), json);
}

int run(const Typed& t);

// `luban host -- git push`: a command on the computer this run was started on, with the streams and the terminal that are here.
int run_on_the_host(const Typed& t) {
    auto outside = Outside::of_this_run();
    if (!outside) return refuse("nothing was started", {{"the host", "is this computer: nothing is outside of it", "without `luban host --`"}}, t.json()), kFailed;
    if (!*outside) return refuse("nothing was started", outside->error(), t.json()), kFailed;
    std::random_device any;
    Request r {.path = {}, .arguments = t.words, .work = here(), .finds = {}, .person = persons_name(), .line = {}, .file = {}, .environment = {},
               .once = std::format("{:08x}{:08x}{:08x}{:08x}", any(), any(), any(), any())};
    for (std::size_t i = 0; i < r.arguments.size(); ++i)
        if (!is_text(r.arguments[i])) return unread(std::format("word {} of the command is no text (UTF-8), and would not reach it as it is", i + 1));
    r.beside = r.on_the_host = true;
    return run_elsewhere(**outside, {std::move(r), false}, t.json());
}

// The program of a skill, as any program is run: by whoever asks, with what they have.
int run_skill(const Typed& t) {
    const auto name = t.words.front();
    auto outside = Outside::here();
    if (!outside) return refuse("the skill was not run", outside.error(), t.json()), kFailed;
    const auto k = outside->ask("skill-run", {{"name", name}});
    if (!k) return refuse("the skill was not run", k.error(), t.json()) == kAsked ? kAsked : kFailed;
    if (!k->value("runs", false)) return refuse("the skill was not run", {{std::format("skill {}", name), "has no program: it says how something is done", std::format("luban show skill/{}", name)}}, t.json()), kFailed;
    Typed program {.command = "run", .options = {}, .words = {k->at("at").get<std::string>() + "/run"}};
    program.words.append_range(t.words | std::views::drop(1));
    return run(program);
}

// Whoever comes into a system is told where they are, and how they leave it.
void greet(const Home& home, const Record& record) {
    const auto system = System::named(Installed::of(home.person_home).directory(), system_in(record.environment));
    if (!system) return;
    const auto title = system->title();
    aside("in the system {}{}{}: `exit` leaves it", system->name(), title.empty() ? "" : std::format(" ({})", title),
                 record.environment.changes == subos::Changes::keep ? "" : ", for this time only");
}

// Of a program that finds less than whoever starts it, by no word of theirs, they are told the first time.
void tell_it_is_held(const Home& home, const std::string& program) {
    const auto      told = home.told(std::format("held-{}", program));
    std::error_code none;
    if (std::filesystem::exists(told, none)) return;
    std::filesystem::create_directories(told.parent_path(), none);
    if (!write_file(told, {})) return;
    aside_text(std::format("{} finds this project, its own directories and nothing else of yours, as every agent luban knows; `in = \"branch\"` in {} lets it find all, each time", program,
                           plain((home.programs() / (program + ".toml")).string())),
               {{"what it finds", {"luban", "run", "--explain", "--", program}}, {"all of it, this once", {"luban", "run", "--in", "branch", "--", program}}});
}

// Whether a run is asked for in an environment and nothing else is said of it.
bool only_in(const Typed& t) { return std::ranges::all_of(t.options, [](const auto& o) { return o.first == "--in" || is_for_a_program(o.first); }); }

// What is started and seen to by this program; `is`: which run it became.
int run_here(const Wanted& w, bool json, RunId* is = nullptr) {
    const auto home = Home::of_this_person();
    if (!home) return refuse("nothing was started", {{"luban's directory", home.error(), {}}}, json), kFailed;
    auto post = Post::open(*home);
    if (!post) return refuse("nothing was started", post.error(), json), kFailed;
    if (const auto status = join(post->manager(), w, json)) return *status;
    if (w.detached) return run_elsewhere(post->manager(), w, json, is);
    const auto begun = post->manager().ask("begin", to_json(w.request));
    if (!begun) return not_started(begun.error(), w, json);
    const auto record = read_record(*begun);
    if (!record) return misunderstood(record.error()), kFailed;
    if (is) *is = record->id;
    const bool seen = os::terminal::interactive(os::terminal::stream::err);
    if (w.request.arguments.empty() && seen) greet(*home, *record);
    if (begun->value("held_unasked", false) && seen && !json) tell_it_is_held(*home, called(record->path));
    return supervise(*home, *post, *record, variables(), voice());
}

// A command of luban's for somebody who came from another node, `dev:lap`: a run of this system's as any other, whose program is luban.
// The admin of the node the owner chose is the admin here, and is where that one is; a guest is in a directory of its own, and may what
// nobody was let, whatever it is called.
int visit_here(bool admin, const std::string& who, std::vector<std::string> words) {
    Typed t {.command = "run", .options = {}, .words = command_of(Part::luban, std::move(words))};
    if (admin) t.options.emplace_back("--as", std::string{kAdmin});
    else t.options.append_range(std::array<std::pair<std::string, std::string>, 2>{{{"--agent", ""}, {"--in", "confined"}}});
    auto w = wanted(t);
    if (!w) return w.error();
    w->request.visits = who;
    return run_here(*w, false);
}

int run(const Typed& t) {
    if (const auto in = t.value("--in"); in && only_in(t) && !t.words.empty() && !Outside::of_this_run())
        if (const auto home = Home::of_this_person())
            if (const auto status = run_on_its_disk(*home, *in, t.words, t.json())) return *status;
    const auto w = wanted(t);
    if (!w) return w.error();
    if (auto outside = Outside::of_this_run()) {
        if (!*outside) return refuse("nothing was started", outside->error(), t.json()), kFailed;
        return t.has("--explain") ? explain(*w, &**outside, t.json()) : run_elsewhere(**outside, *w, t.json());
    }
    return t.has("--explain") ? explain(*w, nullptr, t.json()) : run_here(*w, t.json());
}

// What a run was, once more: the same command in the environment of that name as it is now, on a branch that is dropped as it ends. That begins with
// what the earlier one's began with, where that had one.
int run_again(const Typed& t) {
    const auto id = number<RunId>(t.words.front());
    if (!id) return unread(std::format("`{}` is no number of a run", t.words.front()));
    const auto whole = std::format("run {} was not run again", *id);
    auto outside = Outside::here();
    if (!outside) return refuse(whole, outside.error(), t.json()), kFailed;
    const auto shown = outside->ask("show", {{"run", *id}});
    const auto before = shown ? read_record(*shown) : std::unexpected(std::string{});
    if (!shown) return refuse(whole, shown.error(), t.json()), kFailed;
    if (!before) return misunderstood(before.error()), kFailed;
    const auto of = std::format("run {}", *id);
    if (before->active()) return refuse(whole, {{of, "is not over", std::format("luban stop {}", *id)}}, t.json()), kFailed;
    if (before->agent) return refuse(whole, {{of, "is an agent's: what it was told is not all it knew", "luban sessions"}}, t.json()), kFailed;
    if (before->shares) return refuse(whole, {{of, std::format("was in the environment of run {}, which is its own", *before->shares), std::format("luban debug again {}", *before->shares)}}, t.json()), kFailed;
    std::random_device any;
    Request r {.path = {}, .arguments = before->arguments, .work = before->work, .finds = finds_in(os::env::variables()), .person = persons_name(), .line = {}, .file = {}, .environment = {},
               .once = std::format("{:08x}{:08x}{:08x}{:08x}", any(), any(), any(), any())};
    std::error_code none;
    r.path = std::filesystem::is_regular_file(before->path, none) ? before->path : program_file(before->arguments.front()).value_or("");
    if (!r.path.empty()) {
        const auto home = Home::of_this_person();
        auto       by   = through_here(r.path, home ? std::optional{*home} : std::nullopt);
        if (!by) return tell_why("nothing was started", by.error()), kFailed;
        r.through = std::move(*by);
    }
    const auto system = system_in(before->environment);
    if (!before->environment.name.empty()) r.line.in = before->environment.name;
    if (system.empty()) r.line.files = "branch";
    r.line.temp            = true;
    r.line.memory          = before->environment.limits.memory_bytes;
    r.line.time            = before->environment.limits.time;
    r.line.hide_secrets_in = before->hide_secrets_in;
    const bool held = !before->branches.empty() && !before->branches.front().began.empty();
    if (held) r.upon = *id;
    const Wanted w {std::move(r), false};
    aside_text(held ? std::format("with the files run {} began with", *id) : std::format("with the files as they are now: run {} was on no branch", *id), {});
    RunId now = 0;
    auto  within = Outside::of_this_run();
    const auto status = within && *within ? run_elsewhere(**within, w, false, &now) : run_here(w, false, &now);
    if (now == 0) return status;
    const auto told = outside->ask("show", {{"run", now}});
    const auto after = told ? read_record(*told) : std::unexpected(std::string{});
    if (!after || !after->ending || after->ending->how == How::refused) return status;
    const auto one = read_reports(shown->value("reports", Json{})), other = read_reports(told->value("reports", Json{}));
    const auto ended = [](const Record& of) { return of.ending ? status_of(*of.ending) : 0; };
    const bool same = one.empty() == other.empty() && (one.empty() ? ended(*before) == ended(*after) : problem_of(one.front()) == problem_of(other.front()));
    Steps next;
    if (!other.empty()) next.push_back({"all that is known of it", {"luban", "debug", std::to_string(now)}});
    const auto was = ended(*before), is = ended(*after);
    aside_text(!other.empty() ? same ? std::format("It crashed as run {} did: {}", *id, line_of(other.front())) : std::format("It crashed, and not as run {} ended: {}", *id, line_of(other.front()))
               : same         ? is == 0 ? std::format("It went well, as run {} did.", *id) : std::format("It ended with status {}, as run {} did.", is, *id)
               : is == 0      ? std::format("It went well, where run {} did not.", *id)
                              : std::format("It ended with status {}, and run {} with {}.", is, *id, was),
               next);
    return status;
}

// The supervisor of a run asked for elsewhere.
int supervisor_of(const std::string& number, const std::string& term) {
    const auto home = Home::of_this_person();
    if (!home) return kFailed;
    RunId id = 0;
    std::from_chars(number.data(), number.data() + number.size(), id);
    auto post = post_of(*home, id);
    if (!post) return post.error();
    std::uint64_t which = 1;
    std::from_chars(term.data(), term.data() + term.size(), which);
    const auto taken = post->manager().ask("take", {{"run", id}, {"term", which}});
    if (!taken) return tell_why(std::format("run {} is not there", number), taken.error()), kFailed;
    const auto record = read_record(*taken);
    if (!record) return kFailed;
    return supervise(*home, *post, *record, taken->value("variables", std::vector<std::string>{}));
}

// ── what a person reads ──────────────────────────────────────────────

// How a run stands, as a list has it. What it changed waits for a word where `undecided`.
Cell standing(const Record& r, bool undecided) {
    if (r.away) return {std::format("{} {}", r.away->settled ? "at" : "on its way to", r.away->called), Tone::quiet};
    if (r.state != State::ended || !r.ending) return {std::string{name_of(r.state)}, r.state == State::running ? Tone::good : r.state == State::lost ? Tone::bad : Tone::quiet};
    const bool well = r.ending->how == How::terminated || (r.ending->how == How::returned && r.ending->status == 0);
    return undecided ? Cell{how(*r.ending) + ", undecided", Tone::waits} : Cell{how(*r.ending), well ? Tone::quiet : Tone::bad};
}

int ps(const Typed& t) {
    auto outside = Outside::here();
    if (!outside) return refuse("what runs is not known", outside.error(), t.json());
    const bool numbers = t.has("--ids"), waiting = t.has("--undecided");
    const auto listed = outside->ask("list", {{"all", t.has("--all")}, {"undecided", waiting}, {"lines", !t.json() && !numbers}, {"use", !numbers}});
    if (!listed) return refuse("what runs is not known", listed.error(), t.json());
    if (numbers) {
        // Those that `luban ps` shows with the same words.
        auto those = Json::array();
        for (const auto& one : *listed)
            if (const auto r = read_record(one)) those.push_back(r->id);
        if (t.json()) return give(std::move(those));
        for (const auto& id : those) put("{}", id.get<RunId>());
        return 0;
    }
    if (t.json()) {
        give(*listed);
        return 0;
    }
    struct Line { Record record; Json use; std::string command; bool undecided; };
    std::vector<std::vector<Cell>>      rows;
    std::map<RunId, Line>               runs;
    std::map<RunId, std::vector<RunId>> beneath;
    std::vector<RunId>                  undecided;
    for (const auto& one : *listed)
        if (auto r = read_record(one)) {
            const bool waits = one.value("waits", false);
            if (waits) undecided.push_back(r->id);
            if (r->active() || waiting || t.has("--all")) runs.emplace(r->id, Line{std::move(*r), one.value("use", Json::object()), one.value("command", std::string{}), waits});
        }
    for (const auto& [id, line] : runs)
        if (line.record.parent) beneath[*line.record.parent].push_back(id);
    Steps next;
    bool  unmeasured = false;
    // Each beneath the one that asked for it.
    const auto show = [&](this auto&& self, RunId id, std::size_t depth) -> void {
        const auto& [r, use, command, waits] = runs.at(id);
        unmeasured = unmeasured || (use.empty() && (r.state == State::running || r.state == State::paused));
        if (r.state == State::lost) next.push_back({std::format("what is known of run {}", id), {"luban", "show", std::to_string(id)}});
        rows.push_back({std::string(depth * 2, ' ') + std::to_string(id), standing(r, waits), r.environment.name, who_of(r.actor), since(r.started ? r.started : r.asked, r.over ? r.over : now()),
                        use.contains("memory") ? bytes(use["memory"].get<std::uint64_t>()) : "", use.empty() ? "" : std::to_string(use.value("programs", Json::array()).size()), command});
        if (const auto it = beneath.find(id); it != beneath.end())
            for (const auto other : it->second) self(other, depth + 1);
    };
    for (const auto& [id, line] : runs)
        if (!line.record.parent || !runs.contains(*line.record.parent)) show(id, 0);
    if (rows.empty()) tell_text(Stream::Out, waiting ? "nothing waits for your word" : "nothing runs");
    else list({{"RUN"}, {"STATE"}, {"IN", 1}, {"WHO", 2}, {"FOR", 3}, {"MEMORY", 4, Holds::number}, {"PROGRAMS", 5, Holds::number}, {"COMMAND", 0, Holds::words}}, rows);
    if (!undecided.empty() && !waiting) tell("what {} changed waits for your word", undecided.size() == 1 ? "a run" : std::format("{} runs", undecided.size()));
    for (const auto id : undecided | std::views::take(3)) next.push_back({std::format("what run {} changed", id), {"luban", "diff", std::to_string(id)}});
    if (waiting && undecided.size() > 1 && undecided.size() <= 9) {
        std::vector<std::string> all {"luban", "take"};
        for (const auto id : undecided) all.push_back(std::to_string(id));
        next.push_back({"take all of it into the project", std::move(all)});
    }
    if (!t.has("--all") && !waiting && (rows.empty() || undecided.size() > 3)) next.push_back({"those that have ended as well", {"luban", "ps", "--all"}});
    if (unmeasured) next.push_back({"what one of them uses, which takes a moment to measure here", {"luban", "show", "<run>"}});
    go_on(next);
    return 0;
}

std::optional<RunId> number(std::string_view text) {
    RunId id = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id);
    return error == std::errc{} && end == text.data() + text.size() && id != 0 ? std::optional{id} : std::nullopt;
}

// What a run does now, in a sentence.
std::string says(const Doing& d, RunId id) {
    using Is = Doing::Is;
    const auto lasts = since(0, d.lasts);
    switch (d.is) {
        case Is::prepares: return std::format("Its environment is being made ready, for {}.", lasts);
        case Is::asks: return d.run == id ? std::format("It waits for an answer to question {}, for {}.", d.question, lasts) : std::format("Run {}, which it started, waits for an answer to question {}, for {}.", d.run, d.question, lasts);
        case Is::paused: return "It is paused.";
        case Is::rests: return "It rests: nothing of it is carried until it is woken.";
        case Is::moves: return std::format("It goes on at {}.", d.host);
        case Is::full: return std::format("It is at the limit of its memory: {} of {}.", bytes(d.memory), bytes(d.most));
        case Is::waits:
            if (d.connecting) return std::format("It waits to be connected to {}, for {}.", d.host.empty() ? "a host" : d.host, lasts);
            return std::format("It waits for {}, which has not answered for {}.", d.host.empty() ? "a host" : d.host, lasts);
        case Is::computes: return std::format("It computes, on {:.1f} processors.", d.processors);
        case Is::quiet: return "It is quiet: it waits for something that luban does not see.";
        case Is::ends: return "It was asked to end.";
    }
    return {};
}

int show(const Typed& t) {
    // `agent/dev`, or as a place is written, `agents/dev`.
    const auto& what  = t.words.front();
    const auto  slash = what.find('/');
    auto        kind  = slash == what.npos ? std::string{"run"} : what.substr(0, slash);
    if (kind.ends_with('s')) kind.pop_back();
    const auto name = slash == what.npos ? what : what.substr(slash + 1);
    constexpr std::string_view kinds[] = {"run", "agent", "service", "skill", "environment", "question"};
    const auto id = number(name);
    if (!std::ranges::contains(kinds, kind) || name.empty() || (kind == "run" && !id))
        return misunderstood(std::format("`{}` is none of a run's number, agent/<name>, service/<name>, skill/<name>, environment/<name> and question/<number>", what), "show");
    if (kind != "run") return show(t, kind, name);
    auto outside = Outside::here();
    if (!outside) return refuse("the run is not known", outside.error(), t.json());
    const auto shown = outside->ask("show", {{"run", *id}, {"last", true}, {"doing", true}});
    if (!shown) return refuse("the run is not known", shown.error(), t.json());
    const auto r = read_record(*shown);
    if (!r) return misunderstood(r.error());
    auto            next = next_of(*r);
    std::error_code none;
    // Whoever asks in a run finds what that was given, and what another worked on may be no part of it: how to come to it
    // is said, or it is looked for everywhere.
    const auto away = outside->in_a_run() && !r->work.empty() && !std::filesystem::exists(r->work, none)
                          ? std::optional{Step{"its files are not here: this asks for a look at them", {"luban", "run", "--beside", "--", "ls", "-la", r->work}}}
                          : std::nullopt;
    if (away) next.push_back(*away);
    const auto doing = read_doing(shown->value("doing", Json{}));
    if (doing && doing->is == Doing::Is::asks) next.insert(next.begin(), {"what it asks", {"luban", "show", std::format("question/{}", doing->question)}});
    if (t.json()) return give(*shown, next);
    // What the person has to do something about is marked.
    if (doing) (doing->is == Doing::Is::asks || doing->is == Doing::Is::full ? warned_text : tell_text)(Stream::Out, says(*doing, r->id));
    // What came last, first. A run that ended well had them end, as its tests may.
    const auto reports = read_reports(shown->value("reports", Json{}));
    const bool well    = !r->ending || (r->ending->how == How::returned && r->ending->status == 0);
    for (const auto& one : reports | std::views::take(3)) {
        (well ? tell_text : warned_text)(Stream::Out, line_of(one));
        if (one.times > 1) tell("It came by the same way {} times.", one.times);
    }
    if (!reports.empty()) {
        for (const auto& line : leads(reports.front(), read_earlier(shown->value("earlier", Json{})), read_computer(shown->value("computer", Json{})))) tell_text(Stream::Out, line);
        if (!tell_what_was_learnt(*outside, reports.front())) next.push_back(keep_what_solved(reports.front()));
    }
    const auto lasted = r->started ? since(r->started, r->over ? r->over : now()) : std::string{};
    const auto state  = r->ending ? how(*r->ending) + (lasted.empty() ? "" : std::format(", after {}", lasted)) : std::string{name_of(r->state)} + (lasted.empty() ? "" : std::format(", for {}", lasted));
    std::vector<std::vector<std::string>> rows {
        {"run", std::to_string(r->id)}, {"command", command_line(*r)}, {"state", state}, {"in", r->environment.name}, {"directory", r->work}, {"who", who_for_whom(r->actor)}, {"program", r->path}};
    if (r->upon) rows.push_back({"runs again", std::format("run {}, with the files that one began with", *r->upon)});
    // What it was given is all it finds, and that is all: one that looks for a way out has it.
    const bool by_agreement = r->environment.finds == subos::Finds::given && r->boundary == subos::Isolation::agreed;
    if (by_agreement) rows.push_back({"held by", "agreement alone: its programs find nothing else, and nothing here holds them to that"}), next.push_back({"what this system can hold", {"luban", "setup", "--check"}});
    rows.append_range(nodes_of_it(*r));
    if (!r->through.empty()) rows.push_back({"through", by_names(r->through)});
    if (r->parent) rows.push_back({"asked for by", std::format("run {}", *r->parent)});
    if (r->beside) rows.push_back({"asked for by", std::format("run {}, and beside it", *r->beside)});
    for (std::string_view head = "may"; const auto& grant : r->may) rows.push_back({std::string{std::exchange(head, "")}, grant});
    for (std::string_view head = "branch of"; const auto& b : r->branches)
        if (b.at != r->work) rows.push_back({std::string{std::exchange(head, "")}, b.at});
    for (std::string_view head = "with marks in"; const auto& b : r->branches)
        for (const auto& f : b.marked) rows.push_back({std::string{std::exchange(head, "")}, f});
    if (r->shares) rows.push_back({"on the files of", std::format("run {}", *r->shares)});
    if (!r->branches.empty() && !r->active())
        rows.push_back({"changes", r->half_taken() ? "taken in part"
                                   : r->waits()    ? std::format("{}undecided", r->branches.front().changed ? count(*r->branches.front().changed, "file") + ", " : "")
                                                   : std::string{name_of(r->decided_already().value_or(r->outcome))} + (r->can_be_undone(now()) ? std::format(", and can be taken back for {}", since(now(), r->undo->until)) : "")});
    // Whoever looks for why finds that nothing it wrote is here.
    if (!reports.empty()) rows.append_range(stack_of(reports.front()));
    if (!r->terminal && r->ending && (r->ending->how != How::returned || r->ending->status != 0)) rows.push_back({"output", "went to where it was started, and is not kept"});
    const auto use = shown->value("use", Json::object());
    if (use.contains("memory")) rows.push_back({"memory", bytes(use["memory"].get<std::uint64_t>())});
    else if (!reports.empty() && reports.front().most) rows.push_back({"memory", std::format("{} as it ended, {} at most", bytes(reports.front().memory), bytes(reports.front().most))});
    if (use.contains("processor")) rows.push_back({"processor", std::format("{:.1f}s", use["processor"].get<double>() / 1000)});
    for (std::string_view head = "programs"; const auto& p : use.value("programs", Json::array()))
        rows.push_back({std::string{std::exchange(head, "")}, std::format("{} {}", p.value("id", std::uint64_t{0}), p.value("name", std::string{}))});
    if (r->belonging == "grouped" && r->active()) rows.push_back({use.contains("programs") ? "" : "programs", "one that made itself a background service may have left the run: this system keeps none together"});
    facts(rows);
    if (r->ending)
        for (const auto& p : r->ending->why) tell("{}", line_of(p));
    // Of the unit all is said above, where it matters.
    for (const auto& n : r->notes)
        if (n.where != "unit") noted(line_of(n), true);
    tell_what_it_wrote(*shown);
    if (r->state == State::lost)
        tell("Its supervisor is gone, and its programs can neither be told of nor ended from here. Look for them by name; "
                     "`luban stop --now {}` marks the run as ended once they are gone.", r->id);
    go_on(next);
    return 0;
}

// What a run changed: looked at, taken, dropped.
int changes(const Typed& t) {
    const auto runs = runs_in(t.words);
    if (!runs) return misunderstood(std::format("`luban {} <run>`: its number, as `luban ps --all` lists it", t.command), t.command);
    if (t.has("--mine") && t.has("--theirs")) return misunderstood("--mine and --theirs are two answers to one question", t.command);
    auto outside = Outside::here();
    if (!outside) return refuse("nothing was done", outside.error(), t.json());
    if (t.command == "diff") return tell_diff(*outside, runs->front(), t.has("--names"), t.json());
    if (t.has("--undo") && (t.has("--ignored") || t.has("--marks"))) return misunderstood("with --undo there is a choice of --files, --mine and --theirs", t.command);
    const auto   becomes = t.command == "drop" ? Becomes::dropped : t.has("--undo") ? Becomes::undone : Becomes::taken;
    const Taking how {.files = t.has("--files"), .ignored = t.has("--ignored"), .mine = t.has("--mine"), .theirs = t.has("--theirs"), .marks = t.has("--marks")};
    Told         told {.yes = t.has("--yes"), .json = t.json()};
    const auto   one = [&](RunId id) {
        return becomes == Becomes::dropped ? do_drop(*outside, id, told) : becomes == Becomes::undone ? do_undo(*outside, id, how, told) : do_take(*outside, id, how, told);
    };
    if (runs->size() == 1) return one(runs->front());
    const Json with = becomes == Becomes::dropped ? Json{{"outcome", name_of(Outcome::dropped)}}
                                                  : Json{{"files", how.files}, {"ignored", how.ignored}, {"mine", how.mine}, {"theirs", how.theirs}, {"marks", how.marks}, {"undo", becomes == Becomes::undone}};
    if (const auto status = asked_together(*outside, becomes == Becomes::dropped ? "decide" : "bring", *runs, with, t.json())) return *status;
    if (!told.yes && !outside->in_a_run()) {
        const auto yes = agreed_to_all(*outside, *runs, becomes, how);
        if (!yes) return refuse("nothing was done", yes.error(), t.json());
        if (!*yes) return not_agreed();
        told.yes = true;
    }
    told.of_several = true;
    // What was taken last goes back first: it may rest on what was taken before.
    const auto those = becomes == Becomes::undone ? *runs | std::views::reverse | std::ranges::to<std::vector>() : *runs;
    std::vector<std::string> back {"luban", "take", "--undo"};
    const auto status = each_of(those, t.json(), true, [&](RunId id) {
        const auto became = one(id);
        if (became == 0) back.push_back(std::to_string(id));
        return became;
    });
    if (becomes == Becomes::taken && !t.json() && back.size() > 3) go_on({{"put all of it back", back}});
    return status;
}

int come_to(const Typed& t) {
    const auto id = t.words.size() == 1 ? number(t.words.front()) : std::nullopt;
    if (!id) return misunderstood("`luban attach <run>`: its number, as `luban ps` lists it", "attach");
    if (Outside::of_this_run()) return refuse("this is not at its terminal", {{std::format("run {}", *id), "has a terminal for a person, and this is asked in a run", {}}}, t.json());
    auto outside = Outside::here();
    if (!outside) return refuse("the run is not known", outside.error(), t.json());
    return attach(*outside, *id, t.json());
}

// Whoever ends what they did not name one by one sees what that is, and is asked once: `those`, or all that runs where none are given.
// Where nobody is at a terminal it goes on: to end what runs is there for everybody at any time.
std::expected<bool, Problems> agreed_to_end(Outside& outside, std::span<const RunId> those = {}) {
    if (!can_be_asked()) return true;
    const auto listed = outside.ask("list", {{"all", false}, {"lines", true}, {"use", false}});
    if (!listed) return std::unexpected(listed.error());
    std::size_t ending = 0;
    for (const auto& one : *listed)
        if (const auto r = read_record(one); r && r->active() && (those.empty() || std::ranges::contains(those, r->id))) {
            tell(Stream::Err, "run {}, for {}: {}", r->id, since(r->started ? r->started : r->asked, now()), one.value("command", std::string{}));
            ++ending;
        }
    if (ending == 0) return true;
    return agreed_here(ending == 1 ? "end it, with what it started?" : "end all of them, with what they started?").value_or(true);
}

int act(const Typed& t) {
    const bool all  = t.has("--all");
    const auto runs = runs_in(t.words);
    if (all ? !t.words.empty() : !runs) return misunderstood(std::format("`luban {} <run>`: its number, as `luban ps` lists it", t.command), t.command);
    auto outside = Outside::here();
    if (!outside) return refuse("nothing was done", outside.error(), t.json());
    auto with = Json::object();
    if (t.has("--now")) with["grace"] = 0;
    // What begins again has what whoever asks has now: of what it had before nothing is kept.
    if (t.command == "wake" || t.command == "renew") {
        with["variables"] = variables();
        if (const auto size = os::terminal::size()) with["terminal"] = {{"columns", size->columns}, {"rows", size->rows}};
    }
    const std::string_view otherwise = t.command == "stop" ? "not everything has ended" : "not everything was done";
    if (!all) return ask_of_each(*outside, t.command, *runs, with, otherwise, t.json());
    if (!t.has("--yes") && !t.json() && !outside->in_a_run()) {
        const auto agreed = agreed_to_end(*outside);
        if (!agreed) return refuse("what runs is not known", agreed.error(), t.json());
        if (!*agreed) return not_agreed();
    }
    with["all"]     = true;
    const auto done = outside->ask(t.command, with, {}, nullptr, std::chrono::minutes{3});
    if (!done) return refuse(otherwise, done.error(), t.json());
    if (t.json()) give(*done);
    else did("{} ended, with all beneath", done->value("stopped", std::vector<RunId>{}).size());
    return 0;
}

// ── what is not of runs ──────────────────────────────────────────────

// Systems are made by xlings where luban starts it, which asks nothing of this system. One that has to give them a root itself prepares
// that, and what it says goes where a person reads.
int prepare_systems(bool agreed) {
    const auto home   = Home::of_this_person();
    const auto xlings = home ? std::filesystem::path{Installed::of(home->person_home).directory()} / "bin/xlings" : std::filesystem::path{};
    std::error_code none;
    if (systems_are_elsewhere() || !std::filesystem::is_regular_file(xlings, none)) return 0;
    if (are_made_from_inside(*home)) return 0;
    heading("Systems (luban new)");
    hand_over();
    os::process::spawn_options how {.program = xlings, .args = {"self", "doctor", "--isolation", "--fix"}};
    if (agreed) how.args.push_back("-y");
    if (a_program_reads()) {
        const auto ran = os::process::run(how);
        if (ran) put(Stream::Err, ran->out + ran->err);
        return ran ? ran->status.shell_code() : kFailed;
    }
    how.in = how.out = how.err = os::process::stdio::inherit;
    auto started = os::process::process::spawn(how);
    if (!started) return tell_why("systems were not prepared", {{plain(xlings.string()), started.error().message(), {}}}), kNotStarted;
    const auto ended = started->wait();
    return ended ? ended->shell_code() : kFailed;
}

int prepare(const Typed& t) {
    if (t.has("--check")) return say_abilities() ? 0 : 1;
    if (const int status = prepare_for_runs(); status != 0) return status;
    if (t.json()) return prepare_systems(t.has("--yes")), say_them_anew();
    if (systems_are_elsewhere()) {
        const auto home = Home::of_this_person();
        const auto can  = home ? can_have_them(*home) : std::unexpected(Problems{{"luban's directory", home.error(), {}}});
        heading("Systems (luban new): {}", can ? "in a Linux of their own, which is prepared when the first is made" : "not here yet");
        for (const auto& p : can ? Problems{} : can.error()) tell("{}", line_of(p));
        return can ? 0 : 1;
    }
    return prepare_systems(t.has("--yes"));
}

// What there is now, where luban's services are at work or this is asked in a run: nothing is started to tell it.
Now as_it_stands() {
    bool agents = true;
    if (!Outside::of_this_run()) {
        const auto home = Home::of_this_person();
        if (!home) return {};
        const auto node = xbus::Node::connect({.name = "luban", .router = name_in(home->bus()), .telemetry = false});
        if (!node || !is_there(**node, "runs")) return {};
        agents = is_there(**node, "agents");
    }
    auto outside = Outside::here();
    if (!outside) return {};
    const auto told = [&](std::string_view asked) { return outside->ask(asked, Json::object(), {}, nullptr, std::chrono::seconds{3}).value_or(Json::object()); };
    const auto me   = told("me"), more = agents ? told("mine") : Json::object();
    const auto questions = me.value("may", Json::object()).value("questions", Json::array());
    return {.runs = me.value("system", Json::object()).value("running", me.value("runs", Json::array()).size()),
            .questions = static_cast<std::size_t>(std::ranges::count_if(questions, [](const Json& q) { return q.value("state", std::string{}) == "waits"; })),
            .notices = more.value("notices", Json::array()).size(), .undecided = me.value("undecided", std::vector<std::uint64_t>{})};
}

// The experiments that are on, which are listed with the rest. In a run luban outside says it.
std::vector<std::string> tried_here() {
    if (Outside::of_this_run()) {
        auto outside = Outside::here();
        return outside ? outside->ask("me", Json::object(), {}, nullptr, std::chrono::seconds{3}).value_or(Json::object()).value("tries", std::vector<std::string>{}) : std::vector<std::string>{};
    }
    const auto home = Home::of_this_person();
    return home ? tried(*home) : std::vector<std::string>{};
}

int show_page(const Page& page) {
    mcpplibs::cliui::show(page, mcpplibs::cliui::screen::Kind::Message);
    return 0;
}

// `luban help`, of a category, or of one command by its words. The commands are said to a program all at once.
int help(std::span<const std::string> words, bool whole, bool json) {
    list_with(tried_here());
    if (json) return give(description());
    if (words.empty()) return show_page(overview(whole));
    const auto together = words | std::views::join_with(' ') | std::ranges::to<std::string>();
    if (const auto page = words.size() == 1 ? page_of_category(words.front(), whole) : std::nullopt; page && !found(together)) return show_page(*page);
    if (found(together)) return show_page(page_of_command(together, whole));
    const auto t = read_line(words);
    return misunderstood(t ? i18n::trf("there is no `luban {}`", together) : t.error().what, {}, t ? std::vector<std::string>{} : t.error().near);
}

// What a shell reads once, as it is: it stands on standard output alone.
int completes(const Typed& t) {
    const auto shell = *t.value("--completion");
    const auto it    = completion_for(shell);
    if (!it) return misunderstood(std::format("`{}` is none of the shells luban completes in: {}", shell, kShells | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()), t.command);
    std::print("{}", *it);
    return 0;
}

// What is chosen for all of luban is the person's to choose, outside of every run.
std::expected<Home, Problems> where_it_is_chosen() {
    if (Outside::of_this_run()) return refused("this", "is asked in a run", "ask it outside of every run");
    auto home = Home::of_this_person();
    if (!home) return refused("luban's directory", home.error());
    return std::move(*home);
}

int choose_language(const Typed& t) {
    const auto home = where_it_is_chosen();
    if (!home) return refuse("nothing was changed", home.error(), t.json());
    const auto word = *t.value("--language");
    if (const auto chosen = luban::choose_language(*home, word); !chosen) return refuse("nothing was changed", {{word, chosen.error(), {}}}, t.json());
    if (t.json()) return give(Json{{"language", word}});
    did("the help is in {}", word == "auto" ? "the language of this system" : word);
    go_on({{"see it", {"luban", "help"}}});
    return 0;
}

// Which experiments are on: these, and no others.
int choose_what_is_tried(const Typed& t) {
    const auto home = where_it_is_chosen();
    if (!home) return refuse("nothing was changed", home.error(), t.json());
    std::vector<std::string> those;
    const auto word = *t.value("--try");
    if (word.empty()) return misunderstood("--try takes the name of an experiment, or none", t.command);
    if (word != "none")
        for (const auto part : word | std::views::split(',')) {
            const std::string one {std::string_view{part}};
            if (!std::ranges::contains(kExperiments, one)) return refuse("nothing was changed", {{"--try", std::format("`{}` is no experiment", one), "move, or none"}}, t.json());
            if (!std::ranges::contains(those, one)) those.push_back(one);
        }
    if (const auto chosen = choose(*home, kTry, as_toml(std::span<const std::string>{those})); !chosen) return refuse("nothing was changed", {{"--try", chosen.error(), {}}}, t.json());
    if (t.json()) return give(Json{{"try", those}});
    if (those.empty()) return did("no experiment is on"), 0;
    did("on: {}", those | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
    go_on(those | std::views::transform([](const auto& one) { return Step{"what it is", {"luban", "help", one}}; }) | std::ranges::to<Steps>());
    return 0;
}

// Of the commands both have, whether this is about a system: `luban stop <name>` ends what runs there, where
// `luban stop <number>` ends a run, and `luban run <name> [options] -- <command>` runs one in a system. Where a program
// has the name too, it is the system's if there is that system; `luban run -- <name>` always means the program.
bool of_a_system(std::string_view command, std::span<const std::string> rest) {
    if (command == "enter") return true;
    if (command == "stop") return std::ranges::none_of(rest, [](const auto& w) { return number(w).has_value() || w == "--all"; });
    if (command != "run" || !std::ranges::contains(rest, "--")) return false;
    const auto& first = rest.front();
    if (first.starts_with('-') || plain(first).contains('/')) return false;
    const auto home = Home::of_this_person();
    return (home && System::there(Installed::of(home->person_home).directory(), first)) || !program_file(first);
}

// Whether `luban run --in <name>` names one of the systems in their Linux: they are not here, and nothing here has the name.
bool in_a_system_there(std::span<const std::string> rest) {
    if (!systems_are_elsewhere()) return false;
    std::string_view in;
    for (std::size_t i = 0; i < rest.size() && rest[i] != "--"; ++i)
        if (rest[i] == "--in" && i + 1 < rest.size()) in = rest[++i];
        else if (rest[i].starts_with("--in=")) in = std::string_view{rest[i]}.substr(5);
    const auto home = Home::of_this_person();
    std::error_code none;
    return home && !in.empty() && !in.contains('/') && !in.contains('\\') && !number(in) && !subos::preset(in) && in != "system"
        && !std::filesystem::exists(definition_file(*home, in), none);
}

// `run -C <directory>`: as if luban were started there, from where all else that is named with it is meant. What is the program's stays so.
std::expected<void, Problems> begin_there(std::vector<std::string>& rest, bool a_system_is_named) {
    for (std::size_t i = 1; i < rest.size() && rest[i] != "--";) {
        const std::string_view one = rest[i];
        if (!one.starts_with('-')) {
            if (!a_system_is_named) return {};
            ++i;
            continue;
        }
        constexpr std::string_view kWith = "--directory=";
        const bool with = one.starts_with(kWith), its = with || one == "-C" || one == "--directory";
        const std::size_t many = with || !takes_a_value(rest.front(), one) ? 1 : 2;
        if (!its) {
            i += many;
            continue;
        }
        if (i + many > rest.size()) return {};    // that it needs a value is said where the words are read
        const auto      at = with ? std::string{one.substr(kWith.size())} : rest[i + 1];
        std::error_code wrong;
        std::filesystem::current_path(plain(at), wrong);
        if (wrong) return refused(at, std::filesystem::is_directory(plain(at), wrong) ? "cannot be gone into" : "is no directory");
        rest.erase(rest.begin() + static_cast<std::ptrdiff_t>(i), rest.begin() + static_cast<std::ptrdiff_t>(i + many));
    }
    return {};
}

// Such a command as one of a run: `luban run --in system:<name> -- <command>`, or in the environment a person wrote for that system.
std::vector<std::string> in_a_system(std::span<const std::string> rest) {
    const auto before = rest.subspan(1, static_cast<std::size_t>(std::ranges::find(rest, "--") - rest.begin()) - 1);
    // Its name is the first word that is no option and no option's value.
    auto named = before.begin();
    while (named != before.end() && named->starts_with('-')) named += takes_a_value(rest.front(), *named) && named + 1 != before.end() ? 2 : 1;
    const auto home = Home::of_this_person();
    if (named == before.end()) return {rest.begin(), rest.end()};
    std::vector<std::string> words {"run", "--in", home && is_defined(*home, *named) ? *named : std::string{kOfSystem} + *named};
    for (const auto& w : before)
        if (&w != &*named) words.push_back(w);
    words.append_range(rest.subspan(1 + before.size()));
    return words;
}

// Such a command where the systems are in a Linux of their own; nothing where it is answered as well here.
std::optional<int> in_their_own(const std::vector<std::string>& rest) {
    const auto home = Home::of_this_person();
    const bool json = a_program_reads();
    if (!home || Outside::of_this_run()) return std::nullopt;
    if (rest.front() == "stop")
        if (const auto name = std::ranges::find_if(rest.begin() + 1, rest.end(), [](const auto& w) { return !w.starts_with('-'); }); name != rest.end())
            if (const auto status = stop_on_its_disk(*home, *name, std::ranges::contains(rest, "--now"), json)) return status;
    return systems_are_elsewhere() ? in_their_linux(*home, rest, rest.front() == "stop" ? Needs::it_runs : Needs::systems, json) : std::nullopt;
}

// `luban stop <name>`: every run there, with all it asked for. Who names a system names the one run that is in it; of several they are asked.
int stop_in(std::span<const std::string> rest) {
    const auto name = std::ranges::find_if(rest.subspan(1), [](const auto& w) { return !w.starts_with('-'); });
    const bool json = a_program_reads();
    if (name == rest.end()) return misunderstood("`luban stop <run>`: its number, as `luban ps` lists it, or the name of a system", "stop");
    auto outside = Outside::here();
    if (!outside) return refuse("nothing was done", outside.error(), json);
    const auto all = outside->ask("list", {{"all", false}});
    if (!all) return refuse("what runs is not known", all.error(), json);
    std::vector<RunId> those;
    for (const auto& one : *all)
        if (const auto r = read_record(one); r && system_in(r->environment) == *name) those.push_back(r->id);
    const bool yes = std::ranges::contains(rest, "--yes") || std::ranges::contains(rest, "-y");
    if (those.size() > 1 && !yes && !json && !outside->in_a_run()) {
        const auto agreed = agreed_to_end(*outside, those);
        if (!agreed) return refuse("what runs is not known", agreed.error(), json);
        if (!*agreed) return not_agreed();
    }
    auto with = Json::object();
    if (std::ranges::contains(rest, "--now")) with["grace"] = 0;
    if (const auto status = asked_together(*outside, "stop", those, with, json)) return *status;
    std::size_t ended = 0;
    for (const auto id : those) {
        with["run"] = id;
        if (const auto done = outside->ask("stop", with); !done && done.error().front().what != "has ended") return refuse("not everything has ended", done.error(), json);
        ++ended;
    }
    if (ended == 0) return refuse("nothing was done", {{std::format("the system {}", *name), "has nothing at work in it", "luban ps"}}, json);
    if (json) give({{"stopped", ended}});
    else did("{} ended in {}", ended, *name);
    return 0;
}

// All of a command but its last line.
int does(std::vector<std::string> words) {
    if (words.size() > 2 && words.front() == kAt) {
        asked_from_elsewhere(std::move(words[1]));
        words.erase(words.begin(), words.begin() + 2);
    }
    if (words.size() > 3 && words.front() == kVisit) return visit_here(words[1] == "admin", words[2], {words.begin() + 3, words.end()});
    if ((words.size() == 2 || words.size() == 3) && words.front() == "__supervise") return supervisor_of(words[1], words.size() == 3 ? words[2] : "1");
    if (!words.empty() && words.front() == kBorrow) return borrows(std::span{words}.subspan(1));
    if (!words.empty() && words.front() == kLend) return lends(std::span{words}.subspan(1));
    if (words.size() == 1 && words.front() == kCome) return comes();
    if (!words.empty() && words.front() == kGive) return gives({words.begin() + 1, words.end()});
    if (!words.empty() && words.front() == kMoved) return became_of_a_move({words.begin() + 1, words.end()});
    if (!words.empty() && words.front() == "__complete") return complete({words.begin() + 1, words.end()});
    if (!words.empty() && words.front() == "__git") return git_of_a_run({words.begin() + 1, words.end()});
    if (!words.empty() && words.front() == "__packages") return change_packages({words.begin() + 1, words.end()});
    if (!words.empty() && words.front() == "__systems") return systems_asked_for({words.begin() + 1, words.end()});

    // The command is the first word that is no option.
    std::size_t at = 0;
    std::vector<std::string> before;
    while (at < words.size() && words[at].starts_with('-')) {
        before.push_back(words[at]);
        ++at;
    }
    // What is luban's of it: the words of the program it runs are that program's (`luban run omp --help`).
    const auto viewed = words | std::views::transform([](const auto& w) { return std::string_view{w}; }) | std::ranges::to<std::vector>();
    const auto own    = std::span{viewed}.first(climodel::spec::passthrough_from(tree(), viewed));
    const auto said   = [&](std::string_view option) { return std::ranges::contains(own, option); };
    begin_to_speak(said("--steps") ? Reader::each_step : said("--json") ? Reader::program : Reader::person);
    const bool json = a_program_reads();
    speak_their_language(a_program_reads());
    // Asked for after a command, `--help` is of that command: `luban help diff` and `luban diff --help` are one.
    if ((at < words.size() && words[at] == "help") || said("--help") || said("-h")) {
        auto of = own | std::views::filter([](auto w) { return !w.starts_with('-'); }) | std::ranges::to<std::vector<std::string>>();
        if (!of.empty() && of.front() == "help") of.erase(of.begin());
        // Behind the words of a command may be others that are none: `luban diff 12 --help`.
        while (of.size() > 1 && !found(of | std::views::join_with(' ') | std::ranges::to<std::string>()) && is_command(of.front())) of.pop_back();
        return help(of, said("--all"), json);
    }
    if (at >= words.size()) {
        if (said("--version")) return json ? give(Json{{"client", "luban"}, {"version", kVersion}, {"interface", kInterface}}) : (put("luban {}", kVersion), 0);
        if (json) return list_with(tried_here()), give(description());
        if (const auto odd = std::ranges::find_if_not(before, is_for_a_program); odd != before.end())
            return misunderstood(read_line({odd, 1}).error().what), kNo;
        return show_page(beginning(as_it_stands()));
    }
    const auto name = words[at];
    // Of a word before the command that is not looked at nobody would know.
    if (const auto odd = std::ranges::find_if_not(before, is_for_a_program); odd != before.end())
        return misunderstood(read_line({odd, 1}).error().what), kNo;

    std::vector<std::string> rest {words.begin() + static_cast<std::ptrdiff_t>(at), words.end()};
    const bool of_one = is_command(name) && of_a_system(name, std::span{rest}.subspan(1));
    // Behind all the words of the command, as in `agent new`, and before what is said with it.
    std::ptrdiff_t of_it = 1;
    while (of_it < std::ssize(rest) && found(rest | std::views::take(of_it + 1) | std::views::join_with(' ') | std::ranges::to<std::string>())) ++of_it;
    rest.insert_range(rest.begin() + of_it, before);
    if (name == "run")
        if (const auto there = begin_there(rest, of_one); !there) return refuse("nothing was started", there.error(), json), kFailed;
    // The words of `luban stop` are read before it is looked for where that system is.
    const auto stops = of_one && name == "stop" ? read_line(rest) : Typed{};
    if (!stops) return misunderstood(stops.error().what, stops.error().command, stops.error().near);
    if (of_one || (name == "run" && in_a_system_there(std::span{rest}.subspan(1))))
        if (const auto status = in_their_own(rest)) return *status;
    if (of_one) {
        if (name == "stop") return stop_in(rest);
        rest = in_a_system(rest);
    }
    const auto t = read_line(rest);
    if (!t) return misunderstood(t.error().what, t.error().command, t.error().near), name == "run" ? kFailed : kNo;
    if (t->command == "skill run") return run_skill(*t);
    if (const auto status = of_the_system(*t)) return *status;
    if (const auto status = of_the_network(*t)) return *status;
    if (const auto status = of_the_images(*t)) return *status;
    if (const auto status = of_the_systems(*t)) return *status;
    if (t->command == "run") return run(*t);
    if (t->command == "host" && !t->words.empty()) return run_on_the_host(*t);
    if (name == "host") return host(*t);
    if (name == "ps") return ps(*t);
    if (name == "show") return show(*t);
    if (name == "attach") return come_to(*t);
    if (name == "move") return move(*t);
    if (name == "setup") return t->has("--completion") ? completes(*t) : t->has("--language") ? choose_language(*t) : t->has("--spare") ? choose_tradeoff(*t, "xfs.spare", *t->value("--spare")) : t->has("--try") ? choose_what_is_tried(*t) : t->has("--undo") ? undo(t->has("--yes")) : prepare(*t);
    if (name == "diff" || name == "take" || name == "drop") return changes(*t);
    if (name == "tradeoff") return tradeoff(*t);
    if (t->command == "debug again") return run_again(*t);
    if (name == "debug") return debug(*t);
    if (name == "windows") {
        // `12`, or `study:12`: of another node.
        const auto& of     = t->words.front();
        const auto  colon  = of.find(':');
        const auto  node   = colon == of.npos ? std::string{} : of.substr(0, colon);
        const auto  run    = number(colon == of.npos ? of : of.substr(colon + 1));
        const bool  attach = t->words.size() == 2 && t->words[1] == "attach";
        if (!run || (colon == 0)) return misunderstood("`luban windows <run>`: its number, as `luban ps` lists it, or that of one at another device, as in study:12", "windows"), kNo;
        if (attach) return attach_windows(*t, node, *run);
        if (!node.empty()) return misunderstood(std::format("`{}` is a run of another device: `luban windows {} attach` shows its windows here, and `luban at {} windows {}` does the rest there", of, of, node, *run), "windows"), kNo;
        return windows(*t, *run);
    }
    return act(*t);
}

}  // namespace

int luban(std::vector<std::string> words) { return end_with(does(std::move(words))); }

}  // namespace luban
