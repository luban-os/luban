// luban.run.commands: what a person types. The commands of runs are answered here; every other one is
// `luban-native`'s and is handed to it as it was typed, with this program's streams and its status.
export module luban.run.commands;

import std;

export namespace luban::run {

// The words after the program's name; the status it ends with.
int luban(std::vector<std::string> words);

}  // namespace luban::run

module :private;

import luban.run.asking;
import luban.run.attach;
import luban.run.choice;
import luban.run.description;
import luban.run.explained;
import luban.run.guard;
import luban.run.home;
import luban.run.first;
import luban.run.packages;
import luban.run.places;
import luban.run.programs;
import luban.run.record;
import luban.run.system;
import luban.run.take;
import luban.run.telling;
import luban.run.through;
import luban.run.tree;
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

namespace luban::run {

namespace {

namespace os = mcpplibs::os;
// ── who, where ───────────────────────────────────────────────────────

std::string person() {
    for (const auto name : {"USER", "LOGNAME", "USERNAME"})
        if (const auto value = os::env::get(name); value && !value->empty()) return *value;
    return {};
}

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

std::expected<Wanted, int> wanted(const Typed& t) {
    Request r {.path = {}, .arguments = t.words, .work = here(), .person = person(), .line = {}, .file = {}, .environment = {}};
    if (t.has("--branch")) r.line.files = "branch";
    r.line.in = t.value("--in");
    if (t.has("--agent")) r.line.agent = true;
    r.line.as = t.value("--as");
    if (t.has("--detach")) r.line.detached = true;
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
    }
    if (r.arguments.empty()) return std::unexpected(unread("which program is to run is not said"));
    // One that is not found here may be of the environment's tools.
    r.path = program_file(r.arguments.front()).value_or("");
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

// What a program is started through, for a person: its own runner first.
std::string by_names(std::span<const Through> through) {
    return through | std::views::transform([](const Through& t) { return std::format("{}  ({})", t.name, t.command | std::views::join_with(' ') | std::ranges::to<std::string>()); })
         | std::views::join_with(std::string_view{", then "}) | std::ranges::to<std::string>();
}

// Why nothing was started, and the status: that of a question, or a shell's own for a program that is nowhere.
int not_started(const Problems& why, const Wanted& w, bool json) {
    const auto status = refuse("nothing was started", why, json);
    return status == kAsked ? kAsked : w.request.path.empty() ? kNotFound : kFailed;
}

// A run asked for inside another, or one that goes on by itself: the manager starts its guard.
int run_elsewhere(Outside& outside, const Wanted& w, bool json) {
    auto with = to_json(w.request);
    with["variables"] = variables();
    if (const auto size = w.detached ? os::terminal::size() : std::nullopt) with["terminal"] = {{"columns", size->columns}, {"rows", size->rows}};
    Handles streams;
    if (!w.detached)
        for (const kal_stream s : {kal_stdin(), kal_stdout(), kal_stderr()})
            streams.push_back(Handle::lent(static_cast<std::intptr_t>(s.h), kal::kind::stream));
    const auto started = outside.ask("start", with, std::move(streams));
    if (!started) return not_started(started.error(), w, json);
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
    if (!ended) return refuse(std::format("how run {} ended is not known", id), ended.error(), json), kFailed;
    const auto record = read_record(*ended);
    if (!record || !record->ending) return kFailed;
    if (record->ending->how == How::refused) say("nothing was started", record->ending->why);
    return status_of(*record->ending);
}

// Where a place comes from, for a person.
std::string from_where(const subos::Place& p) {
    const auto rest = p.from.substr(p.from.find(':') + 1);
    if (p.from.starts_with("xfs:")) return "a branch of it";
    if (p.from.starts_with("own:")) return "the run's own";
    if (p.from.starts_with("apart:")) return "what is written goes with the run";
    if (p.from.starts_with("empty:")) return "nothing is in it";
    if (p.from.starts_with("luban:")) return "the way to luban";
    return rest == p.at ? "" : rest;
}

// What would run, as it was told, and by what each part was decided.
int show_explained(const Record& record, const Json& told, bool json) {
    if (json) return std::println("{}", told.dump()), told.contains("missing") ? 1 : 0;
    const auto& e  = record.environment;
    const auto  by = [&](const char* word) { return told["by"].value(word, "the run it is asked for in"); };
    std::vector<std::vector<std::string>> rows {{"program", record.path}, {"in", std::format("{}  ({})", e.name, by("in"))}, {"files", std::format("{}  ({})", record.files, by("files"))}};
    for (std::string_view head = "marks for secrets in"; const auto& one : record.hide_secrets_in) rows.push_back({std::string{std::exchange(head, "")}, one});
    if (!record.through.empty()) rows.insert(rows.begin() + 1, {"through", by_names(record.through)});
    if (told["by"].contains("as")) rows.push_back({"as", std::format("{}  ({})", told.value("as", std::string{}), by("as"))});
    else rows.push_back({"agent", std::format("{}  ({})", record.agent ? "a new one" : "no", by("agent"))});
    if (e.limits.memory_bytes) rows.push_back({"memory", std::format("{}  ({})", bytes(*e.limits.memory_bytes), by("memory"))});
    if (e.limits.time) rows.push_back({"time", std::format("{} s  ({})", e.limits.time->count(), by("time"))});
    for (std::string_view head = "finds"; const auto& p : e.places) {
        const auto from = from_where(p);
        rows.push_back({std::string{std::exchange(head, "")}, std::format("{}  {}{}", p.at, p.write ? "read and written" : "read", from.empty() ? "" : ": " + from)});
    }
    if (e.isolation != subos::Isolation::agreed) rows.push_back({"", "nothing else"});
    rows.push_back({"network", e.network == subos::Network::all ? "all of it" : e.network == subos::Network::none ? "none"
                                                                              : e.hosts | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()});
    table(rows);
    for (const auto& n : record.notes) std::println("note: {} {}{}{}", n.where, n.what, n.help.empty() ? "" : ": ", n.help);
    if (told.contains("missing")) return refuse("this would not run", read_problems(told["missing"]), false);
    return 0;
}

// In a run the manager of runs says it: what is there for that run is known to it alone.
int explain(const Wanted& w, Outside* outside, bool json) {
    if (outside) {
        const auto told = outside->ask("explain", to_json(w.request));
        if (!told) return refuse("this would not run", told.error(), json);
        const auto record = read_record(*told);
        return record ? show_explained(*record, *told, json) : (misunderstood(record.error()), kFailed);
    }
    const auto home = Home::of_this_person();
    if (!home) return refuse("this would not run", {{"luban's directory", home.error(), {}}}, json);
    auto choice = choose(*home, w.request, {.id = 0, .parent = nullptr, .run = [](RunId) { return nullptr; }});
    if (!choice) return refuse("this would not run", choice.error(), json);
    const auto told = explained(w.request, *choice, *home);
    return show_explained(choice->record, told, json);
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
    // A program in a machine has its streams carried to it: at a terminal it is given one of its own there, and what is
    // typed goes to it as it is.
    auto size = record->environment.kernel != subos::Kernel::outer && os::terminal::interactive(os::terminal::stream::in)
                        && os::terminal::interactive(os::terminal::stream::out)
                    ? os::terminal::size()
                    : std::nullopt;
    std::optional<os::terminal::raw_mode> raw;
    if (size) {
        with["terminal"] = {{"columns", size->columns}, {"rows", size->rows}};
        if (auto entered = os::terminal::raw_mode::enter({.keep_interrupt = false, .pass_output = true})) raw.emplace(std::move(*entered));
    }
    auto&      node = *manager.node();
    const auto what = with.dump(-1, ' ', false, Json::error_handler_t::replace);
    const auto ask_it = [&] {
        Handles streams;
        for (const kal_stream s : {kal_stdin(), kal_stdout(), kal_stderr()}) streams.push_back(Handle::lent(static_cast<std::intptr_t>(s.h), kal::kind::stream));
        return node.call_with(at(kInsideStart), what, std::move(streams), std::chrono::seconds{30});
    };
    auto said = ask_it();
    // The luban there answers a moment after its run has begun.
    for (const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{5}; !said && said.error().code == openbus::ErrorCode::not_found && std::chrono::steady_clock::now() < until; said = ask_it()) {
        const auto now = manager.ask("show", {{"run", *run}});
        if (!now || now->value("state", std::string{}) == name_of(State::ended)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds{20});
    }
    if (!said) return refuse("nothing was started", {{std::format("run {}", *run), "has no luban in its environment that answers", {}}}, json), kFailed;
    const auto started = joined(*said, nullptr);
    if (!started) return refuse("nothing was started", started.error(), json), kNotStarted;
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
    const auto went = [&] { return refuse("the program was ended", {{std::format("run {}", *run), "has ended, and what was started beside its program with it", {}}}, json), kWentWithTheRun; };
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
        if (!ended) return refuse("how it ended is not known", ended.error(), json), kFailed;
        if (ended->contains("status")) return (*ended)["status"].get<int>();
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
    return guard(*home, *post, *record, variables());
}

// The guard of a run asked for elsewhere.
int guard_of(const std::string& number) {
    const auto home = Home::of_this_person();
    if (!home) return kFailed;
    auto post = Post::open(*home);
    if (!post) return say("this guard found no manager", post.error()), kFailed;
    RunId id = 0;
    std::from_chars(number.data(), number.data() + number.size(), id);
    const auto taken = post->manager().ask("take", {{"run", id}});
    if (!taken) return say(std::format("run {} is not there", number), taken.error()), kFailed;
    const auto record = read_record(*taken);
    if (!record) return kFailed;
    return guard(*home, *post, *record, taken->value("variables", std::vector<std::string>{}));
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
        auto command = command_of(r);
        if (command.size() > 60) command = command.substr(0, 57) + "...";
        rows.push_back({std::string(depth * 2, ' ') + std::to_string(id),
                        r.state == State::ended && r.ending ? how(*r.ending) : std::string{name_of(r.state)}, who_of(r.actor), r.environment.name,
                        since(r.started ? r.started : r.asked, r.over ? r.over : now()),
                        use.empty() ? "" : std::format("{}{}", programs, maybe ? "+" : ""), use.contains("memory") ? bytes(use["memory"].get<std::uint64_t>()) : "",
                        std::move(command)});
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
    const auto shown = outside->ask("show", {{"run", *id}});
    if (!shown) return refuse("the run is not known", shown.error(), t.json());
    const auto r = read_record(*shown);
    if (!r) return misunderstood(r.error());
    if (t.json()) return give(*shown, next_of(*r));
    std::vector<std::vector<std::string>> rows {
        {"run", std::to_string(r->id)}, {"state", std::string{name_of(r->state)}}, {"command", command_of(*r)}, {"file", r->path},
        {"directory", r->work}, {"who", r->actor}, {"in", r->environment.name}};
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
        rows.push_back({"changes", r->waits() ? std::format("{0}undecided: luban diff {1}, luban take {1}, luban drop {1}", r->branches.front().changed ? std::format("{} files, ", *r->branches.front().changed) : "", r->id)
                                              : std::string{name_of(r->outcome)}});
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
        for (const auto& p : r->ending->why) std::println("  {} {}", p.where, p.what);
    for (const auto& n : r->notes) std::println("note: {} {}", n.where, n.what);
    if (r->state == State::lost)
        std::println("Its guard is gone, and its programs can neither be told of nor ended from here. Look for them by name; "
                     "`luban stop --now {}` marks the run as ended once they are gone.", r->id);
    return 0;
}

// What a run changed: looked at, taken, dropped.
int changes(const Typed& t) {
    const auto id = t.words.size() == 1 ? number(t.words.front()) : std::nullopt;
    if (!id) return misunderstood(std::format("`luban {} <run>`: its number, as `luban ps --all` lists it", t.command), t.command);
    if (t.has("--mine") && t.has("--theirs")) return misunderstood("--mine and --theirs are two answers to one question", t.command);
    auto outside = Outside::here();
    if (!outside) return refuse("nothing was done", outside.error(), t.json());
    if (t.command == "diff") return diff(*outside, *id, t.has("--names"), t.json());
    if (t.command == "drop") return drop(*outside, *id, t.has("--yes"), t.json());
    return take(*outside, *id, {.yes = t.has("--yes"), .json = t.json(), .ignored = t.has("--ignored"), .mine = t.has("--mine"), .theirs = t.has("--theirs")});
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

// ── this system ──────────────────────────────────────────────────────

struct Can {
    std::string_view what;
    bool             yes;
    std::string_view otherwise;
};

bool say_abilities() {
    const auto a = subos::abilities();
    const bool confined = a.names && a.confines && a.holds_off_programs && a.own_network;
    const Can all[] = {
        {"a branch is found at the project's own path", a.names, "a run works on it at another path"},
        {"a run has nothing but what it is given", confined, "a run that asks for it is refused; agents work on a branch"},
        {"images are started like the system's own programs", a.images, "luban run starts them"},
        {"all that a run starts stays with it", a.kept_units, "a program that makes itself a background service leaves it"},
        {"a run can be paused", a.pauses, {}},
        {"a run is held to its memory", a.memory != subos::Held::no, {}}};
    for (const auto& c : all) std::println("{}  {}{}{}", c.yes ? "yes" : "no ", c.what, c.yes || c.otherwise.empty() ? "" : ": ", c.yes ? "" : c.otherwise);
    return a.names;
}

// The loader of this image prepares its system, where that asks an administrator for it (`okrun --prepare`); it
// says itself where nothing has to be done.
int setup(const Typed& t) {
    if (subos::abilities().names || t.has("--check")) return say_abilities() || !t.has("--check") ? 0 : 1;
    const auto loader = os::env::loader();
    if (!loader) return say("nothing was prepared", {{"the loader of this program", "is not known", {}}}), kFailed;
    const auto prepare = [&](std::vector<std::string> before) {
        before.insert(before.end(), {plain(loader->string()), "--prepare"});
        os::process::spawn_options how {.program = before.front(), .args = {before.begin() + 1, before.end()}};
        how.in = how.out = how.err = os::process::stdio::inherit;
        auto started = os::process::process::spawn(how);
        const auto ended = started ? started->wait() : std::unexpected(started.error());
        return ended ? ended->shell_code() : kFailed;
    };
    constexpr int kNotAdministrator = 77;
    int status = prepare({});
    if (status == kNotAdministrator) {
        const auto sudo = os::env::find_executable("sudo");
        if (!sudo) return say("this is an administrator's to do", {{"run as one", std::format("{} --prepare", plain(loader->string())), {}}}), kFailed;
        std::println("An administrator does this once: it installs the program that starts others with the names luban gives them, "
                     "and a rule that lets it. Nothing else of the system changes.");
        std::fflush(nullptr);
        status = prepare({plain(sudo->string())});
    }
    if (status != 0) return status;
    // What can be done is found by a program that starts now.
    auto again = command_of(Part::luban, {"setup", "--check"});
    os::process::spawn_options how {.program = again.front(), .args = {again.begin() + 1, again.end()}};
    how.in = how.out = how.err = os::process::stdio::inherit;
    auto check = os::process::process::spawn(how);
    if (check) static_cast<void>(check->wait());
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

// Of luban's own commands, and then of those that are luban-native's.
int help(const Typed& t) {
    if (t.json()) return give(description());
    std::print("{}", run::help(nullptr, t.has("--all")));
    std::println("");
    std::fflush(nullptr);
    return hand_on({"--help"});
}

// Of the commands both have, whether this is the other's: `luban stop <name>` ends the sessions of a system, where
// `luban stop <number>` ends a run, and `luban run <name> [options] -- <command>` runs one in a system. Where a program
// has the name too, it is the system's if there is that system; `luban run -- <name>` always means the program.
bool of_a_system(std::string_view command, std::span<const std::string> rest) {
    if (command == "stop") return std::ranges::none_of(rest, [](const auto& w) { return number(w).has_value() || w == "--help" || w == "-h" || w == "--all"; });
    if (command != "run" || !std::ranges::contains(rest, "--")) return false;
    const auto& first = rest.front();
    if (first.starts_with('-') || plain(first).contains('/')) return false;
    const auto home = Home::of_this_person();
    return (home && Installed::of(home->person_home).system(first)) || !program_file(first);
}

}  // namespace

int luban(std::vector<std::string> words) {
    if (words.size() == 2 && words.front() == "__guard") return guard_of(words[1]);
    if (!words.empty() && words.front() == "__git") return git_of_a_run({words.begin() + 1, words.end()});

    // The command is the first word that is no option: `--as` and its like, before it, are luban-native's.
    std::size_t at = 0;
    std::vector<std::string> before;
    while (at < words.size() && words[at].starts_with('-')) {
        before.push_back(words[at]);
        at += words[at] == "--as" ? 2 : 1;
    }
    const auto said = [&](std::string_view option) { return std::ranges::contains(before, option) || (at < words.size() && std::ranges::contains(std::span{words}.subspan(at + 1), option)); };
    if ((at < words.size() && words[at] == "help" && at + (said("--json") ? 1 : 0) + (said("--all") ? 1 : 0) + 1 >= words.size()) || (at >= words.size() && (said("--help") || said("-h")))) {
        Typed t {.command = "help"};
        for (const auto option : {"--json", "--all"})
            if (said(option)) t.options.emplace_back(option, "");
        return help(t);
    }
    if (at >= words.size()) return hand_on(words);
    const auto name = words[at];
    if (!is_command(name) || of_a_system(name, std::span{words}.subspan(at + 1))) return hand_on(words);

    std::vector<std::string> rest {words.begin() + static_cast<std::ptrdiff_t>(at), words.end()};
    if (std::ranges::contains(before, "--json")) rest.insert(rest.begin() + 1, "--json");
    const auto t = read_line(rest);
    if (!t) return misunderstood(t.error().what, t.error().command), name == "run" ? kFailed : kNo;
    if (t->has("--help")) return std::print("{}", run::help(&*t, true)), 0;
    if (t->command == "skill run") return run_skill(*t);
    if (const auto status = of_the_system(*t)) return *status;
    if (name == "run") return run(*t);
    if (name == "ps") return ps(*t);
    if (name == "show") return show(*t);
    if (name == "attach") return come_to(*t);
    if (name == "setup") return setup(*t);
    if (name == "diff" || name == "take" || name == "drop") return changes(*t);
    return act(*t);
}

}  // namespace luban::run
