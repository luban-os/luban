// luban.cli.commands: what a person types. The commands of runs are answered here; those for systems are
// `luban-native`'s and are handed to it as they were typed, with this program's streams and its status.
export module luban.cli.commands;

import std;

export namespace luban {

// The words after the program's name; the status it ends with.
int luban(std::vector<std::string> words);

}  // namespace luban

module :private;

import luban.ipc.client;
import luban.cli.attach;
import luban.environment.choice;
import luban.environment.request;
import luban.provision.explained;
import luban.supervisor;
import luban.home;
import luban.ipc.protocol;
import luban.ipc.streams;
import luban.environment.packages;
import luban.environment.systems;
import luban.provision.places;
import luban.home.programs;
import luban.home.version;
import luban.run.record;
import luban.cli.system;
import luban.cli.changes;
import luban.cli.git_there;
import luban.cli.packages;
import luban.cli.setup;
import luban.cli.output;
import luban.ipc.terminal;
import luban.environment.launch;
import luban.cli.command_tree;
import luban.subos.core;
import luban.subos.core.path;
import openas;
import openbus;
import openkal.types;
import openkal.process;
import openkal.stream;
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

// Whether an environment that is named is a system of the person's, and by no other word.
bool of_the_systems(const std::string& in) {
    const auto home = Home::of_this_person();
    if (in.starts_with(kOfSystem)) return true;
    std::error_code none;
    return home && !subos::preset(in) && !std::filesystem::exists(home->environments() / (in + ".toml"), none) && System::there(Installed::of(home->person_home).directory(), in);
}

std::expected<Wanted, int> wanted(const Typed& t) {
    Request r {.path = {}, .arguments = t.words, .work = here(), .finds = finds_in(os::env::variables()), .person = persons_name(), .line = {}, .file = {}, .environment = {}};
    if (t.has("--branch")) r.line.files = "branch";
    r.line.in = t.value("--in");
    if (t.has("--agent")) r.line.agent = true;
    r.line.as = t.value("--as");
    if (t.has("--detach")) r.line.detached = true;
    if (t.has("--temp")) r.line.temp = true;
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
        if (!asked) return say(*file, asked.error()), std::unexpected(kFailed);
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
        if (!is) return say("nothing was started", is.error()), std::unexpected(kFailed);
        r.arguments  = is->at("arguments").get<std::vector<std::string>>();
        r.definition = Text{is->at("file").get<std::string>(), is->at("description").get<std::string>()};
        r.otherwise  = is->value("otherwise", std::string{});
    }
    // Without one, whoever names a system is at its shell.
    if (r.arguments.empty() && !(r.line.in && of_the_systems(*r.line.in))) return std::unexpected(unread("which program is to run is not said"));
    // Asked for and written down as text, the program would be given something else than was typed.
    for (std::size_t i = 0; i < r.arguments.size(); ++i)
        if (!is_text(r.arguments[i])) return std::unexpected(unread(std::format("word {} of the program is no text (UTF-8), and would not reach it as it is", i + 1)));
    if (!is_text(r.work)) return std::unexpected(unread("the name of the directory this starts in is no text (UTF-8)"));
    // One that is not found here may be of the environment's tools.
    if (!r.arguments.empty()) r.path = program_file(r.arguments.front()).value_or("");
    if (!r.path.empty()) {
        const auto home = Home::of_this_person();
        auto       by   = through_here(r.path, home ? std::optional{*home} : std::nullopt);
        if (!by) return say("nothing was started", by.error()), std::unexpected(kFailed);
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

// This program is the supervisor of a run it asked for in another: what it was told, and where that luban is at home.
int supervisor_here(const Json& told) {
    const Home home {.root = told.at("home").at("root").get<std::string>(), .person_home = told.at("home").at("person").get<std::string>()};
    const auto record = read_record(told);
    if (!record) return misunderstood(record.error()), kFailed;
    auto post = Post::open(home);
    if (!post) return say("this supervisor found no manager", post.error()), kFailed;
    return supervise(home, *post, *record, variables());
}

// A run asked for inside another, or one that goes on by itself: the manager starts its supervisor. At a terminal that
// is for the programs at it alone, that of one inside is this program.
int run_elsewhere(Outside& outside, const Wanted& w, bool json) {
    auto with = to_json(w.request);
    with["variables"] = variables();
    if (const auto size = w.detached ? os::terminal::size() : std::nullopt) with["terminal"] = {{"columns", size->columns}, {"rows", size->rows}};
    const bool here = !w.detached && !w.request.beside && at_one_of_its_own();
    if (here) with["own_supervisor"] = true;
    std::optional<Lent> streams;
    if (!w.detached && !here) streams.emplace();
    const auto started = outside.ask("start", with, streams ? streams->handles() : Handles{});
    if (!started) return not_started(started.error(), w, json);
    if (here) return supervisor_here(*started);
    const auto id = started->at("run").get<RunId>();
    if (w.detached) {
        if (json) std::println("{}", started->dump());
        else std::println("{}", id);
        if (!json && os::terminal::interactive(os::terminal::stream::err)) std::println(std::cerr, "luban: run {0} goes on by itself: luban attach {0}, luban stop {0}", id);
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
    if (record->ending->how == How::refused) say("nothing was started", record->ending->why);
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
    if (!record || !record->active() || record->environment.isolation == subos::Isolation::agreed) return std::nullopt;
    const auto at = [&](std::string_view name) { return std::format("run/{}/{}", *run, name); };
    const auto direct = started_through(w.request.through, w.request.path, w.request.arguments);
    Json with {{"path", direct.path}, {"arguments", direct.arguments}, {"work", w.request.work}};
    // In a system a program is that system's, which is found by its name there; and a directory it does not have is none to start in.
    if (!system_in(record->environment).empty()) {
        if (!direct.arguments.front().contains('/')) with["path"] = direct.arguments.front();
        if (std::ranges::none_of(record->environment.places, [&](const auto& p) { return !p.from.starts_with(kOfSystem) && subos::below(w.request.work, p.at); })) with["work"] = "";
    }
    // A program in a machine has its streams carried to it: at a terminal it is given one of its own there, and what is
    // typed goes to it as it is.
    const bool in_a_machine = record->environment.kernel != subos::Kernel::outer;
    auto size = in_a_machine && os::terminal::interactive(os::terminal::stream::in) && os::terminal::interactive(os::terminal::stream::out)
                    ? os::terminal::size()
                    : std::nullopt;
    std::optional<Passing> passing;
    if (size) {
        with["terminal"] = {{"columns", size->columns}, {"rows", size->rows}};
        if (auto begun = Passing::begin()) passing.emplace(std::move(*begun));
    }
    Lent streams {{.piped = in_a_machine}};
    // The terminal is as it was before anything is said there.
    const auto gives = [&](std::string_view what, const Problems& why, int status) {
        streams.over();
        passing.reset();
        return refuse(what, why, json), status;
    };
    auto&      node = *manager.node();
    const auto what = with.dump(-1, ' ', false, Json::error_handler_t::replace);
    const auto ask_it = [&] { return node.call_with(at(kInsideStart), what, streams.handles(), std::chrono::seconds{30}); };
    auto said = ask_it();
    // The luban there answers a moment after its run has begun.
    for (const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{5}; !said && said.error().code == openbus::ErrorCode::not_found && std::chrono::steady_clock::now() < until; said = ask_it()) {
        const auto now = manager.ask("show", {{"run", *run}});
        if (!now || now->value("state", std::string{}) == name_of(State::ended)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
    }
    if (!said) return gives("nothing was started", {{std::format("run {}", *run), "has no luban in its environment that answers", {}}}, kFailed);
    const auto started = joined(*said, nullptr);
    if (!started) return gives("nothing was started", started.error(), kNotStarted);
    const auto which = started->dump();
    std::jthread asking;
    const std::stop_callback ask {os::interrupt::token(), [&] { asking = std::jthread([&] { static_cast<void>(node.call(at(kInsideAsk), which)); }); }};
    std::jthread resizing;
    if (size)
        resizing = std::jthread([&, number = started->value("number", std::uint64_t{0})](std::stop_token over) {
            while (!over.stop_requested()) {
                std::this_thread::sleep_for(std::chrono::milliseconds{100});
                const auto now = os::terminal::size();
                if (!now || (now->columns == size->columns && now->rows == size->rows)) continue;
                size = now;
                static_cast<void>(node.call(at(kInsideResize), Json{{"number", number}, {"columns", now->columns}, {"rows", now->rows}}.dump()));
            }
        });
    const auto went = [&] { return gives("the program was ended", {{std::format("run {}", *run), "has ended, and what was started beside its program with it", {}}}, kWentWithTheRun); };
    for (;;) {
        auto told = node.call_with(at(kInsideWait), which, {}, std::chrono::seconds{30});
        if (!told) {
            // The run has ended, or whoever carries this between the two has, and comes again.
            const auto now = manager.ask("show", {{"run", *run}});
            if (!now || now->value("state", std::string{}) == name_of(State::ended)) return went();
            std::this_thread::sleep_for(std::chrono::milliseconds{100});
            continue;
        }
        const auto ended = joined(*told, nullptr);
        if (!ended) return gives("how it ended is not known", ended.error(), kFailed);
        if (ended->contains("status")) return streams.over(), (*ended)["status"].get<int>();
        if (ended->contains("went")) return went();
    }
}

int run(const Typed& t);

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
    std::println(std::cerr, "luban: in the system {}{}{}: `exit` leaves it", system->name(), title.empty() ? "" : std::format(" ({})", title),
                 record.environment.changes == subos::Changes::keep ? "" : ", for this time only");
}

int run(const Typed& t) {
    const auto w = wanted(t);
    if (!w) return w.error();
    if (auto outside = Outside::of_this_run()) {
        if (!*outside) return refuse("nothing was started", outside->error(), t.json()), kFailed;
        return t.has("--explain") ? explain(*w, &**outside, t.json()) : run_elsewhere(**outside, *w, t.json());
    }
    if (t.has("--explain")) return explain(*w, nullptr, t.json());
    const auto home = Home::of_this_person();
    if (!home) return refuse("nothing was started", {{"luban's directory", home.error(), {}}}, t.json()), kFailed;
    auto post = Post::open(*home);
    if (!post) return refuse("nothing was started", post.error(), t.json()), kFailed;
    if (const auto status = join(post->manager(), *w, t.json())) return *status;
    if (w->detached) return run_elsewhere(post->manager(), *w, t.json());
    const auto begun = post->manager().ask("begin", to_json(w->request));
    if (!begun) return not_started(begun.error(), *w, t.json());
    const auto record = read_record(*begun);
    if (!record) return misunderstood(record.error()), kFailed;
    if (w->request.arguments.empty() && os::terminal::interactive(os::terminal::stream::err)) greet(*home, *record);
    return supervise(*home, *post, *record, variables());
}

// The supervisor of a run asked for elsewhere.
int supervisor_of(const std::string& number) {
    const auto home = Home::of_this_person();
    if (!home) return kFailed;
    auto post = Post::open(*home);
    if (!post) return say("this supervisor found no manager", post.error()), kFailed;
    RunId id = 0;
    std::from_chars(number.data(), number.data() + number.size(), id);
    const auto taken = post->manager().ask("take", {{"run", id}});
    if (!taken) return say(std::format("run {} is not there", number), taken.error()), kFailed;
    const auto record = read_record(*taken);
    if (!record) return kFailed;
    return supervise(*home, *post, *record, taken->value("variables", std::vector<std::string>{}));
}

// ── what a person reads ──────────────────────────────────────────────

std::string command_of(const Record& r) {
    std::string out = called(r.arguments.empty() ? r.path : r.arguments.front());
    for (const auto& a : r.arguments | std::views::drop(1)) out += " " + a;
    return out;
}

int ps(const Typed& t) {
    auto outside = Outside::here();
    if (!outside) return refuse("what runs is not known", outside.error(), t.json());
    const auto listed = outside->ask("list", {{"all", t.has("--all")}});
    if (!listed) return refuse("what runs is not known", listed.error(), t.json());
    if (t.json()) {
        std::println("{}", listed->dump());
        return 0;
    }
    std::vector<std::vector<std::string>> rows {{"RUN", "STATE", "WHO", "IN", "SINCE", "PROGRAMS", "MEMORY", "COMMAND"}};
    std::map<RunId, std::pair<Record, Json>> runs;
    for (const auto& one : *listed)
        if (auto r = read_record(one)) runs.emplace(r->id, std::pair{std::move(*r), one.value("use", Json::object())});
    bool incomplete = false, lost = false;
    std::vector<RunId> waiting;
    // Each beneath the one that asked for it.
    const auto show = [&](this auto&& self, RunId id, std::size_t depth) -> void {
        const auto& [r, use] = runs.at(id);
        const auto  programs = use.value("programs", Json::array()).size();
        const bool  maybe    = r.belonging == "grouped" && r.active();
        incomplete = incomplete || maybe;
        lost       = lost || r.state == State::lost;
        rows.push_back({std::string(depth * 2, ' ') + std::to_string(id),
                        r.state == State::ended && r.ending ? how(*r.ending) : std::string{name_of(r.state)}, who_of(r.actor), r.environment.name,
                        since(r.started ? r.started : r.asked, r.over ? r.over : now()),
                        use.empty() ? "" : std::format("{}{}", programs, maybe ? "+" : ""), use.contains("memory") ? bytes(use["memory"].get<std::uint64_t>()) : "",
                        in_short(command_of(r), 60)});
        for (const auto& [other, pair] : runs)
            if (pair.first.parent == id) self(other, depth + 1);
    };
    for (const auto& [id, pair] : runs)
        if (!pair.first.parent || !runs.contains(*pair.first.parent)) show(id, 0);
    for (const auto& one : listed->is_array() && !t.has("--all") ? outside->ask("list", {{"all", true}}).value_or(Json::array()) : *listed)
        if (const auto r = read_record(one); r && r->waits()) waiting.push_back(r->id);
    if (rows.size() == 1) std::println("nothing runs");
    else table(rows);
    if (!waiting.empty())
        std::println("waiting for a word on what they changed: {}; luban diff, take or drop", waiting | std::views::transform([](RunId id) { return std::format("run {}", id); }) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
    if (rows.size() == 1) return 0;
    if (incomplete) std::println("+ a program that made itself a background service may have left the run: this system keeps none together");
    if (lost) std::println("lost: whether a program of it is left cannot be told; luban show says what is known");
    return 0;
}

std::optional<RunId> number(std::string_view text) {
    RunId id = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id);
    return error == std::errc{} && end == text.data() + text.size() && id != 0 ? std::optional{id} : std::nullopt;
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
    const auto shown = outside->ask("show", {{"run", *id}, {"last", true}});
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
    if (t.json()) return give(*shown, next);
    std::vector<std::vector<std::string>> rows {
        {"run", std::to_string(r->id)}, {"state", std::string{name_of(r->state)}}, {"command", command_of(*r)}, {"file", r->path},
        {"directory", r->work}, {"who", who_for_whom(r->actor)}, {"in", r->environment.name}};
    if (!r->through.empty()) rows.push_back({"through", by_names(r->through)});
    if (r->parent) rows.push_back({"asked for by", std::format("run {}", *r->parent)});
    if (r->beside) rows.push_back({"asked for by", std::format("run {}, and beside it", *r->beside)});
    for (std::string_view head = "may"; const auto& grant : r->may) rows.push_back({std::string{std::exchange(head, "")}, grant});
    for (std::string_view head = "branch of"; const auto& b : r->branches) rows.push_back({std::string{std::exchange(head, "")}, b.at});
    for (std::string_view head = "with marks in"; const auto& b : r->branches)
        for (const auto& f : b.marked) rows.push_back({std::string{std::exchange(head, "")}, f});
    if (r->shares) rows.push_back({"on the files of", std::format("run {}", *r->shares)});
    if (r->terminal && r->active()) rows.push_back({"terminal", std::format("luban attach {}", r->id)});
    if (!r->branches.empty() && !r->active())
        rows.push_back({"changes", r->waits() ? std::format("{0}undecided: luban diff {1}, luban take {1}, luban drop {1}", r->branches.front().changed ? count(*r->branches.front().changed, "file") + ", " : "", r->id)
                                              : std::string{name_of(r->decided_already().value_or(r->outcome))}
                                                    + (r->can_be_undone(now()) ? std::format(": luban take --undo {}, for {} more", r->id, since(now(), r->undo->until)) : "")});
    if (r->ending) rows.push_back({"ending", how(*r->ending)});
    if (!r->terminal) rows.push_back({"output", "goes to where it was started, and is not kept"});
    if (r->started) rows.push_back({"for", since(r->started, r->over ? r->over : now())});
    const auto use = shown->value("use", Json::object());
    if (use.contains("memory")) rows.push_back({"memory", bytes(use["memory"].get<std::uint64_t>())});
    if (use.contains("processor")) rows.push_back({"processor", std::format("{:.1f}s", use["processor"].get<double>() / 1000)});
    for (std::string_view head = "programs"; const auto& p : use.value("programs", Json::array()))
        rows.push_back({std::string{std::exchange(head, "")}, std::format("{} {}", p.value("id", std::uint64_t{0}), p.value("name", std::string{}))});
    table(rows);
    if (r->ending)
        for (const auto& p : r->ending->why) std::println("  {}", line_of(p));
    for (const auto& n : r->notes) std::println("note: {}", line_of(n));
    if (shown->contains("wrote_last")) std::println("--- what it wrote last; nothing in it is said by luban\n{}", legible(shown->value("wrote_last", std::string{}), true));
    if (r->state == State::lost)
        std::println("Its supervisor is gone, and its programs can neither be told of nor ended from here. Look for them by name; "
                     "`luban stop --now {}` marks the run as ended once they are gone.", r->id);
    if (away) std::println("next: {}    {}", line_of(*away), away->why);
    return 0;
}

// What a run changed: looked at, taken, dropped.
int changes(const Typed& t) {
    const auto id = t.words.size() == 1 ? number(t.words.front()) : std::nullopt;
    if (!id) return misunderstood(std::format("`luban {} <run>`: its number, as `luban ps --all` lists it", t.command), t.command);
    if (t.has("--mine") && t.has("--theirs")) return misunderstood("--mine and --theirs are two answers to one question", t.command);
    auto outside = Outside::here();
    if (!outside) return refuse("nothing was done", outside.error(), t.json());
    const Told told {.yes = t.has("--yes"), .json = t.json()};
    if (t.command == "diff") return tell_diff(*outside, *id, t.has("--names"), t.json());
    if (t.command == "drop") return do_drop(*outside, *id, told);
    if (t.has("--undo") && (t.has("--ignored") || t.has("--marks"))) return misunderstood("with --undo there is a choice of --files, --mine and --theirs", t.command);
    return (t.has("--undo") ? do_undo : do_take)(*outside, *id, {.files = t.has("--files"), .ignored = t.has("--ignored"), .mine = t.has("--mine"), .theirs = t.has("--theirs"), .marks = t.has("--marks")}, told);
}

int come_to(const Typed& t) {
    const auto id = t.words.size() == 1 ? number(t.words.front()) : std::nullopt;
    if (!id) return misunderstood("`luban attach <run>`: its number, as `luban ps` lists it", "attach");
    if (Outside::of_this_run()) return refuse("this is not at its terminal", {{std::format("run {}", *id), "has a terminal for a person, and this is asked in a run", {}}}, t.json());
    auto outside = Outside::here();
    if (!outside) return refuse("the run is not known", outside.error(), t.json());
    return attach(*outside, *id, t.json());
}

int act(const Typed& t) {
    const bool all = t.has("--all");
    const auto id  = t.words.size() == 1 ? number(t.words.front()) : std::nullopt;
    if (all ? !t.words.empty() : !id) return misunderstood(std::format("`luban {} <run>`: its number, as `luban ps` lists it", t.command), t.command);
    auto outside = Outside::here();
    if (!outside) return refuse("nothing was done", outside.error(), t.json());
    Json with = all ? Json{{"all", true}} : Json{{"run", *id}};
    if (t.has("--now")) with["grace"] = 0;
    const auto done = outside->ask(t.command, with);
    if (!done) return refuse(t.command == "stop" ? "not everything has ended" : "not everything was done", done.error(), t.json());
    if (t.json()) std::println("{}", body_of(done));
    else if (all) std::println("{} ended, with all beneath", done->value("stopped", std::vector<RunId>{}).size());
    return 0;
}

// ── what is not of runs ──────────────────────────────────────────────

// $LUBAN_NATIVE, else beside this image or in the `bin` of the directory it was laid out in, else on the path.
std::optional<std::string> native() {
    if (const auto said = os::env::get("LUBAN_NATIVE"); said && !said->empty()) return plain(*said);
    const std::string name = "luban-native";
    if (const auto image = os::env::image()) {
        auto at = plain(image->string());
        for (int up = 0; up < 3; ++up) {
            at = at.substr(0, at.rfind('/'));
            for (const auto& place : {at + "/" + name, at + "/bin/" + name, at + "/" + name + ".exe", at + "/bin/" + name + ".exe"}) {
                std::error_code ec;
                if (std::filesystem::is_regular_file(place, ec)) return place;
            }
            if (!at.contains('/')) break;
        }
    }
    if (const auto found = os::env::find_executable(name)) return plain(found->string());
    return std::nullopt;
}

int hand_on(const std::vector<std::string>& words) {
    const auto program = native();
    if (!program) {
        say("this command is luban-native's", {{"luban-native", "is not beside this program nor on the path", {}}});
        return kNotFound;
    }
    os::process::spawn_options how {.program = *program, .args = words, .argv0 = "luban"};
    how.in = how.out = how.err = os::process::stdio::inherit;
    // The terminal's requests reach both; this program waits for the answer of the other.
    static_cast<void>(os::interrupt::requested());
    auto started = os::process::process::spawn(how);
    if (!started) {
        say("luban-native was not started", {{*program, started.error().message(), {}}});
        return kNotStarted;
    }
    const std::stop_callback ask {os::interrupt::token(), [&] {
        if (!os::terminal::interactive(os::terminal::stream::in)) started->terminate();
    }};
    const auto ended = started->wait();
    return ended ? ended->shell_code() : kFailed;
}

int prepare(const Typed& t) {
    if (t.has("--check")) return say_abilities() ? 0 : 1;
    if (const int status = prepare_for_runs(); status != 0) return status;
    // The systems of `luban new` are luban-native's, and stand in what xlings prepares: for whoever has that.
    if (!native() || !os::env::find_executable("xlings")) return 0;
    std::println("\nSystems (luban new):");
    std::fflush(nullptr);
    return hand_on(t.has("--yes") ? std::vector<std::string>{"setup", "-y"} : std::vector<std::string>{"setup"});
}

// The commands for systems, a Linux of one's own with its packages (docs/12-systems.md), which are luban-native's.
constexpr std::array<std::string_view, 16> kOfSystems {"new", "ls", "search", "status", "config", "history", "upgrade", "rollback",
                                                       "export", "import", "write", "rm", "boot", "logs", "display", "interface"};
bool is_of_systems(std::string_view word) { return std::ranges::contains(kOfSystems, word); }

int help(const Typed& t) {
    if (t.json()) return give(description());
    std::print("{}", luban::help(nullptr, t.has("--all")));
    if (native()) std::println("\nsystems, a Linux of your own with its packages: luban help systems");
    return 0;
}

// What a person who types `luban` alone is after: what it does, in the words that do it.
int begin() {
    std::println("Luban OS {}\n", kVersion);
    for (const auto& [words, does] : std::initializer_list<std::pair<std::string_view, std::string_view>>{
             {"luban run --branch -- <program>", "on a branch of the project here, which stays as it is"},
             {"luban run --in confined -- <program>", "with that branch, and nothing else of yours"},
             {"luban ps --all", "what runs, and what has ended and waits to be taken"},
             {"luban me", "who this is, what it may do, and what waits for a word"},
             {"luban setup --check", "what can be done on this system"},
             {"luban help", "every command"}})
        std::println("  {:<38}{}", words, does);
    return 0;
}

// Of the commands both have, whether this is about a system: `luban stop <name>` ends what runs there, where
// `luban stop <number>` ends a run, and `luban run <name> [options] -- <command>` runs one in a system. Where a program
// has the name too, it is the system's if there is that system; `luban run -- <name>` always means the program.
bool of_a_system(std::string_view command, std::span<const std::string> rest) {
    if (command == "enter") return true;
    if (command == "stop") return std::ranges::none_of(rest, [](const auto& w) { return number(w).has_value() || w == "--help" || w == "-h" || w == "--all"; });
    if (command != "run" || !std::ranges::contains(rest, "--")) return false;
    const auto& first = rest.front();
    if (first.starts_with('-') || plain(first).contains('/')) return false;
    const auto home = Home::of_this_person();
    return (home && System::there(Installed::of(home->person_home).directory(), first)) || !program_file(first);
}

// Such a command as one of a run: `luban run --in system:<name> -- <command>`. Nothing where luban-native still answers it: what
// is no system by its name (an image in a file), what somebody has settled of it that a run does not hold to, options a run
// has not, and a desktop, which it opens.
std::optional<Typed> in_a_system(std::span<const std::string> rest) {
    const auto& command = rest.front();
    const auto  before  = rest.subspan(1, static_cast<std::size_t>(std::ranges::find(rest, "--") - rest.begin()) - 1);
    const auto  named   = std::ranges::find_if(before, [](const auto& w) { return !w.starts_with('-'); });
    const auto  home    = Home::of_this_person();
    if (!home || named == before.end()) return std::nullopt;
    const auto system = System::named(Installed::of(home->person_home).directory(), *named);
    const auto can    = subos::abilities();
    if (!system || !system->settled().empty() || !can.names || !can.confines || (command == "enter" && system->has_a_desktop())) return std::nullopt;

    std::vector<std::string> words {"run", "--in", std::string{kOfSystem} + *named};
    for (const auto& w : before)
        if (&w != &*named) words.push_back(w);
    words.append_range(rest.subspan(1 + before.size()));
    auto t = read_line(words);
    return t ? std::optional{std::move(*t)} : std::nullopt;
}

// `luban stop <name>`: every run there, with all it asked for; nothing where there is none.
std::optional<int> stop_in(std::span<const std::string> rest) {
    const auto name = std::ranges::find_if(rest.subspan(1), [](const auto& w) { return !w.starts_with('-'); });
    auto outside = Outside::here();
    if (!outside || name == rest.end()) return std::nullopt;
    const auto all = outside->ask("list", {{"all", false}});
    if (!all) return std::nullopt;
    std::size_t ended = 0;
    const bool  json  = std::ranges::contains(rest, "--json");
    for (const auto& one : *all) {
        const auto r = read_record(one);
        if (!r || system_in(r->environment) != *name) continue;
        Json with {{"run", r->id}};
        if (std::ranges::contains(rest, "--now")) with["grace"] = 0;
        if (const auto done = outside->ask("stop", with); !done && done.error().front().what != "has ended") return refuse("not everything has ended", done.error(), json);
        ++ended;
    }
    if (ended == 0) return std::nullopt;
    if (json) std::println("{}", Json{{"stopped", ended}}.dump());
    else std::println("{} ended in {}", ended, *name);
    return 0;
}

}  // namespace

int luban(std::vector<std::string> words) {
    if (words.size() == 2 && words.front() == "__supervise") return supervisor_of(words[1]);
    if (!words.empty() && words.front() == "__git") return git_of_a_run({words.begin() + 1, words.end()});
    if (!words.empty() && words.front() == "__packages") return change_packages({words.begin() + 1, words.end()});

    // The command is the first word that is no option: `--as` and its like, before it, are luban-native's.
    std::size_t at = 0;
    std::vector<std::string> before;
    while (at < words.size() && words[at].starts_with('-')) {
        before.push_back(words[at]);
        at += words[at] == "--as" ? 2 : 1;
    }
    // `luban help diff` is `luban diff --help`, and `luban help systems` tells of the commands for these.
    if (at + 1 < words.size() && words[at] == "help" && words[at + 1] == "systems") return hand_on({"--help"});
    if (at + 1 < words.size() && words[at] == "help" && !words[at + 1].starts_with('-')) {
        words.erase(words.begin() + static_cast<std::ptrdiff_t>(at));
        words.push_back("--help");
    }
    const auto said = [&](std::string_view option) { return std::ranges::contains(before, option) || (at < words.size() && std::ranges::contains(std::span{words}.subspan(at + 1), option)); };
    if ((at < words.size() && words[at] == "help" && at + (said("--json") ? 1 : 0) + (said("--all") ? 1 : 0) + 1 >= words.size()) || (at >= words.size() && (said("--help") || said("-h")))) {
        Typed t {.command = "help"};
        for (const auto option : {"--json", "--all"})
            if (said(option)) t.options.emplace_back(option, "");
        return help(t);
    }
    if (at >= words.size()) {
        if (said("--version")) return said("--json") ? give(Json{{"client", "luban"}, {"version", kVersion}}) : (std::println("luban {}", kVersion), 0);
        if (said("--json")) return give(description());
        if (const auto odd = std::ranges::find_if(before, [](const auto& o) { return o != "--json"; }); odd != before.end())
            return misunderstood(std::format("`luban` has no option {}", *odd)), kNo;
        return begin();
    }
    const auto name = words[at];
    if (is_of_systems(name)) return hand_on(words);
    if (is_command(name) && of_a_system(name, std::span{words}.subspan(at + 1))) {
        auto rest = std::vector<std::string>{words.begin() + static_cast<std::ptrdiff_t>(at), words.end()};
        const bool asks = std::ranges::contains(rest | std::views::take_while([](const auto& w) { return w != "--"; }), "--help");
        if (std::ranges::contains(before, "--json")) rest.insert(rest.begin() + 1, "--json");
        if (name == "stop" && !asks) {
            if (const auto status = stop_in(rest)) return *status;
            if (!native()) return misunderstood("nothing runs there", "stop"), kNo;
        }
        if (const auto t = name != "stop" && !asks ? in_a_system(rest) : std::nullopt) return run(*t);
        if (name != "enter" || !asks) return hand_on(words);
    }

    // Of a word before the command that is not looked at nobody would know.
    if (const auto odd = std::ranges::find_if(before, [](const auto& o) { return o != "--json"; }); odd != before.end())
        return misunderstood(std::format("`luban` has no option {}", *odd)), kNo;

    std::vector<std::string> rest {words.begin() + static_cast<std::ptrdiff_t>(at), words.end()};
    if (std::ranges::contains(before, "--json")) rest.insert(rest.begin() + 1, "--json");
    const auto t = read_line(rest);
    if (!t) return misunderstood(t.error().what, t.error().command), name == "run" ? kFailed : kNo;
    if (t->has("--help")) return std::print("{}", luban::help(&*t, true)), 0;
    if (t->command == "skill run") return run_skill(*t);
    if (const auto status = of_the_system(*t)) return *status;
    if (name == "run") return run(*t);
    if (name == "ps") return ps(*t);
    if (name == "show") return show(*t);
    if (name == "attach") return come_to(*t);
    if (name == "setup") return t->has("--undo") ? undo(t->has("--yes")) : prepare(*t);
    if (name == "diff" || name == "take" || name == "drop") return changes(*t);
    return act(*t);
}

}  // namespace luban
