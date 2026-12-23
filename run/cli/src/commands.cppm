// luban.run.commands: what a person types. The commands of runs are answered here; every other one is
// `luban-native`'s and is handed to it as it was typed, with this program's streams and its status.
export module luban.run.commands;

import std;

export namespace luban::run {

// The words after the program's name; the status it ends with.
int luban(std::vector<std::string> words);

}  // namespace luban::run

module :private;

import luban.climodel;
import luban.run.asking;
import luban.run.attach;
import luban.run.choice;
import luban.run.description;
import luban.run.guard;
import luban.run.home;
import luban.run.first;
import luban.run.packages;
import luban.run.places;
import luban.run.programs;
import luban.run.record;
import luban.run.services;
import luban.run.table;
import luban.run.take;
import luban.run.through;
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

namespace os   = mcpplibs::os;
namespace spec = luban::climodel::spec;

constexpr int kWrong = 2;    // the command line was not understood

// What a person reads: a number of bytes, and rows with their columns beneath each other.
std::string bytes(std::uint64_t n);
void        table(const std::vector<std::vector<std::string>>& rows);

const spec::CommandSpec& tree() {
    static const spec::CommandSpec all {
        .name = "luban", .description = "Runs: a program and how it runs",
        .options = {{"--json", "Machine-readable output", true}, {"-h, --help", "This help"}},
        .children = {
            {.name = "run", .description = "Run a program, and know it: what it starts, how it ends",
             .arguments = {{"program", "The program and its arguments", true, true, true}},
             .options = {{"--branch", "On a branch of the project it starts in, which stays as it is"},
                         {"--agent", "It is an agent: a new one, called after the program, on a branch"},
                         {"--as <NAME>", "It is this agent"},
                         {"--in <ENVIRONMENT>", "direct, branch, confined, one you have written, or the number of a run", false, spec::Level::More},
                         {"--memory <SIZE>", "What it may use at most, as in 8G", false, spec::Level::More},
                         {"--time <TIME>", "How long it may take at most, as in 30m", false, spec::Level::More},
                         {"--detach", "It goes on by itself, without this terminal"},
                         {"--from <FILE>", "What the options say, from a file", false, spec::Level::More},
                         {"--explain", "Say what would run and what decided it, and run nothing", false, spec::Level::More}},
             .effect = "external"},
            {.name = "ps", .description = "What runs, who started it, and what it uses",
             .options = {{"--all", "What has ended too"}}, .effect = "read"},
            {.name = "show", .description = "One run: what it is, and each program in it", .arguments = {{"run", "Its number", true}}, .effect = "read"},
            {.name = "pause", .description = "Hold every program of a run still, and of those it asked for",
             .arguments = {{"run", "Its number", true}}, .effect = "reversible"},
            {.name = "resume", .description = "Let a paused run go on", .arguments = {{"run", "Its number", true}}, .effect = "reversible"},
            {.name = "stop", .description = "Ask a run to end, and end it: every program of it and of those it asked for",
             .arguments = {{"run", "Its number", true}},
             .options = {{"--now", "Without asking first"}}, .effect = "irreversible"},
            {.name = "attach", .description = "Come to the terminal of a run that goes on by itself; Ctrl-\\ leaves it",
             .arguments = {{"run", "Its number", true}}, .effect = "external"},
            {.name = "diff", .description = "What a run changed on its branch: its commits, and its files",
             .arguments = {{"run", "Its number", true}}, .options = {{"--names", "The files without their text"}}, .effect = "read"},
            {.name = "take", .description = "Take what a run changed into the project: its commits by git, the rest by file",
             .arguments = {{"run", "Its number", true}},
             .options = {{"--yes", "Without asking"},
                         {"--mine", "Where both sides changed the same, as it is here", false, spec::Level::More},
                         {"--theirs", "... as the run has it", false, spec::Level::More},
                         {"--ignored", "Also files git ignores", false, spec::Level::More}},
             .effect = "destructive"},
            {.name = "drop", .description = "Forget what a run changed on its branch",
             .arguments = {{"run", "Its number", true}}, .options = {{"--yes", "Without asking"}}, .effect = "irreversible"},
            {.name = "setup", .description = "What this system lets luban do, and what an administrator does once where it asks for that",
             .options = {{"--check", "Only say it"}}, .level = spec::Level::More, .effect = "external"},
            {.name = "agent", .description = "The agents that have a name: list them, make one, remove one",
             .arguments = {{"what", "ls (default), new or rm"}, {"name", "Its name"}}, .level = spec::Level::More, .effect = "reversible"},
            {.name = "services", .description = "Luban's own services: which run; what one does and says; or start one again",
             .arguments = {{"what", "ls (default), show or restart"}, {"name", "Its name"}}, .level = spec::Level::More, .effect = "reversible"},
        }};
    return all;
}

struct Typed {
    std::string                                      command;
    std::vector<std::pair<std::string, std::string>> options;
    std::vector<std::string>                         words;
    bool        has(std::string_view name) const { return std::ranges::contains(options | std::views::keys, name); }
    std::optional<std::string> value(std::string_view name) const {
        for (const auto& [n, v] : options)
            if (n == name) return v;
        return std::nullopt;
    }
};

// Options up to the first word where a program follows, and anywhere otherwise.
std::expected<Typed, std::string> typed(const spec::CommandSpec& command, std::span<const std::string> words) {
    Typed out {.command = command.name, .options = {}, .words = {}};
    const bool trailing = std::ranges::any_of(command.arguments, &spec::ArgSpec::trailing);
    auto known = command.options;
    known.append_range(tree().options);
    for (std::size_t i = 0; i < words.size(); ++i) {
        std::string word = words[i];
        if (word == "--") {
            out.words.insert(out.words.end(), words.begin() + static_cast<std::ptrdiff_t>(i) + 1, words.end());
            break;
        }
        if (word.size() < 2 || word.front() != '-') {
            if (trailing) {
                out.words.assign(words.begin() + static_cast<std::ptrdiff_t>(i), words.end());
                break;
            }
            out.words.push_back(std::move(word));
            continue;
        }
        std::optional<std::string> given;
        if (const auto equals = word.find('='); word.starts_with("--") && equals != word.npos) {
            given = word.substr(equals + 1);
            word.resize(equals);
        }
        const auto option = std::ranges::find_if(known, [&](const auto& o) { return std::ranges::contains(spec::option_aliases(o), word); });
        if (option == known.end()) return std::unexpected(std::format("`luban {}` has no option {}", command.name, word));
        const auto name = std::string{spec::option_aliases(*option).back()};
        if (option->syntax.contains('<') && !given) {
            if (++i == words.size()) return std::unexpected(std::format("{} needs a value", word));
            given = words[i];
        }
        out.options.emplace_back(name, given.value_or(""));
    }
    return out;
}

int misunderstood(std::string_view what, std::string_view command = {}) {
    std::println(std::cerr, "luban: {}", what);
    if (!command.empty()) std::println(std::cerr, "  luban {} --help", command);
    return kWrong;
}

int refuse(std::string_view what, const Problems& why, bool json) {
    if (json) std::println("{}", body_of(std::unexpected(why)));
    else say(what, why);
    return 1;
}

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

std::expected<Outside, Problems> luban_outside() {
    if (auto run = Outside::of_this_run()) return std::move(*run);
    const auto home = Home::of_this_person();
    if (!home) return refused("luban's directory", home.error());
    return Outside::manager(*home);
}

// ── run ──────────────────────────────────────────────────────────────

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
    if (!text || !*text) return std::unexpected(misunderstood(std::format("{}: {}", name, text ? "there is no such file" : text.error())));
    return Text{name, std::move(**text)};
}

std::expected<Wanted, int> wanted(const Typed& t) {
    Request r {.path = {}, .arguments = t.words, .work = here(), .person = person(), .line = {}, .file = {}, .environment = {}};
    if (t.has("--branch")) r.line.files = "branch";
    r.line.in = t.value("--in");
    if (t.has("--agent")) r.line.agent = true;
    r.line.as = t.value("--as");
    if (t.has("--detach")) r.line.detached = true;
    if (const auto size = t.value("--memory"); size && !(r.line.memory = read_bytes(*size))) return std::unexpected(misunderstood(std::format("`{}` is no size, as in 512M or 8G", *size), "run"));
    if (const auto time = t.value("--time"); time && !(r.line.time = read_time(*time))) return std::unexpected(misunderstood(std::format("`{}` is no time, as in 30m or 2h", *time), "run"));
    bool detached = r.line.detached.value_or(false);
    if (const auto file = t.value("--from")) {
        auto text = text_of(*file);
        if (!text) return std::unexpected(text.error());
        const auto asked = read_asked(text->text);
        if (!asked) return say(*file, asked.error()), std::unexpected(kWrong);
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
    if (r.arguments.empty()) return std::unexpected(misunderstood("which program is to run is not said", "run"));
    // One that is not found here may be of the environment's tools.
    r.path = program_file(r.arguments.front()).value_or("");
    if (!r.path.empty()) {
        const auto home = Home::of_this_person();
        auto       by   = through_here(r.path, home ? std::optional{*home} : std::nullopt);
        if (!by) return say("nothing was started", by.error()), std::unexpected(kWrong);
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

// The status where nothing was started: a shell's own for a program that is nowhere.
int of_none(const Wanted& w) { return w.request.path.empty() ? kNotFound : kFailed; }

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
    if (!started) return refuse("nothing was started", started.error(), json), of_none(w);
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

int explain(const Wanted& w, const Home& home, bool json) {
    auto choice = choose(home, w.request, {.id = 0, .parent = nullptr, .run = [](RunId) { return nullptr; }});
    if (!choice) return refuse("this would not run", choice.error(), json);
    if (auto unknown = not_known_to_start(w.request.path, home); unknown && !w.request.path.empty()) choice->record.notes.push_back(std::move(*unknown));
    const auto& d = choice->from;
    const auto& e = choice->record.environment;
    const auto  plan = subos::plan(e, subos::abilities());
    if (json) {
        Json out = to_json(choice->record);
        out["by"] = {{"in", d.in.by}, {"files", d.files.by}, {"agent", d.agent.by}, {"detached", d.detached.by}};
        if (!plan) out["missing"] = to_json(plan.error());
        std::println("{}", out.dump());
        return plan ? 0 : 1;
    }
    std::vector<std::vector<std::string>> rows {{"program", choice->record.path}, {"in", std::format("{}  ({})", e.name, d.in.by)},
                                                {"files", std::format("{}  ({})", d.files.value, d.files.by)}};
    if (!choice->record.through.empty()) rows.insert(rows.begin() + 1, {"through", by_names(choice->record.through)});
    if (d.as) rows.push_back({"as", std::format("{}  ({})", d.as->value, d.as->by)});
    else rows.push_back({"agent", std::format("{}  ({})", d.agent.value ? "a new one" : "no", d.agent.by)});
    if (d.memory) rows.push_back({"memory", std::format("{}  ({})", bytes(d.memory->value), d.memory->by)});
    if (d.time) rows.push_back({"time", std::format("{} s  ({})", d.time->value.count(), d.time->by)});
    for (std::string_view head = "finds"; const auto& p : e.places) {
        const auto from = from_where(p);
        rows.push_back({std::string{std::exchange(head, "")}, std::format("{}  {}{}", p.at, p.write ? "read and written" : "read", from.empty() ? "" : ": " + from)});
    }
    if (e.isolation != subos::Isolation::agreed) rows.push_back({"", "nothing else"});
    rows.push_back({"network", e.network == subos::Network::all ? "all of it" : e.network == subos::Network::none ? "none"
                                                                              : e.hosts | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()});
    table(rows);
    if (!plan) return refuse("this would not run", plan.error(), false);
    for (const auto& notes : {choice->record.notes, notes_of(*plan)})
        for (const auto& n : notes) std::println("note: {} {}{}{}", n.where, n.what, n.help.empty() ? "" : ": ", n.help);
    return 0;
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

int run(const Typed& t) {
    const auto w = wanted(t);
    if (!w) return w.error();
    if (auto outside = Outside::of_this_run()) {
        if (!*outside) return refuse("nothing was started", outside->error(), t.has("--json")), kFailed;
        return run_elsewhere(**outside, *w, t.has("--json"));
    }
    const auto home = Home::of_this_person();
    if (!home) return refuse("nothing was started", {{"luban's directory", home.error(), {}}}, t.has("--json")), kFailed;
    if (t.has("--explain")) return explain(*w, *home, t.has("--json"));
    auto post = Post::open(*home);
    if (!post) return refuse("nothing was started", post.error(), t.has("--json")), kFailed;
    if (const auto status = join(post->manager(), *w, t.has("--json"))) return *status;
    if (w->detached) return run_elsewhere(post->manager(), *w, t.has("--json"));
    const auto begun = post->manager().ask("begin", to_json(w->request));
    if (!begun) return refuse("nothing was started", begun.error(), t.has("--json")), of_none(*w);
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

std::string since(std::int64_t from, std::int64_t to) {
    const auto s = std::max<std::int64_t>(0, (to - from) / 1000);
    if (s < 60) return std::format("{}s", s);
    if (s < 3600) return std::format("{}m", s / 60);
    if (s < 48 * 3600) return std::format("{}h", s / 3600);
    return std::format("{}d", s / 86400);
}

std::string bytes(std::uint64_t n) {
    constexpr std::string_view unit = "BKMGT";
    double value = static_cast<double>(n);
    std::size_t i = 0;
    for (; value >= 1000 && i + 1 < unit.size(); ++i) value /= 1024;
    return i == 0 ? std::format("{}B", n) : value < 10 ? std::format("{:.1f}{}", value, unit[i]) : std::format("{:.0f}{}", value, unit[i]);
}

std::string who(const Record& r) {
    const auto actor = openas::parse(r.actor);
    if (!actor) return r.actor;
    return actor->kind == openas::Kind::agent ? "agent " + actor->name : std::string{openas::name(actor->kind)};
}

std::string how(const Ending& e) {
    switch (e.how) {
        case How::returned: return std::format("returned {}", e.status);
        case How::refused: return "not started";
        case How::memory: return "ended: past its memory";
        case How::time: return "ended: past its time";
        case How::terminated: return "ended";
        case How::not_known: break;
    }
    return "ended, how is not known";
}

void table(const std::vector<std::vector<std::string>>& rows) {
    std::vector<std::size_t> width;
    for (const auto& row : rows)
        for (std::size_t c = 0; c < row.size(); ++c) {
            if (c == width.size()) width.push_back(0);
            width[c] = std::max(width[c], row[c].size());
        }
    for (const auto& row : rows) {
        std::string line;
        for (std::size_t c = 0; c < row.size(); ++c) line += std::format("{:<{}}", row[c], c + 1 == row.size() ? 0 : width[c] + 2);
        while (line.ends_with(' ')) line.pop_back();
        std::println("{}", line);
    }
}

std::string command_of(const Record& r) {
    std::string out = called(r.arguments.empty() ? r.path : r.arguments.front());
    for (const auto& a : r.arguments | std::views::drop(1)) out += " " + a;
    return out;
}

int ps(const Typed& t) {
    auto outside = luban_outside();
    if (!outside) return refuse("what runs is not known", outside.error(), t.has("--json"));
    const auto listed = outside->ask("list", {{"all", t.has("--all")}});
    if (!listed) return refuse("what runs is not known", listed.error(), t.has("--json"));
    if (t.has("--json")) {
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
                        r.state == State::ended && r.ending ? how(*r.ending) : std::string{name_of(r.state)}, who(r), r.environment.name,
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

// What a service tells of itself, and the end of what it wrote.
int show_service(const Home& home, xbus::Node* node, const Service& service, bool json) {
    constexpr std::size_t kLast = 20;
    Json out {{"name", service.name}, {"called", service.called}, {"answers_at", std::string{service.path} + "/"}, {"log", plain(home.log(service.name).string())}};
    if (node)
        for (const auto& one : node->resolve("node/*/telemetry", "openbus.telemetry@0.1").value_or(std::vector<xbus::Resolved>{}))
            if (one.name == std::format("luban-{}", service.name))
                if (const auto said = node->call(one.path, "dump", std::chrono::seconds{10})) out["telemetry"] = Json::parse(*said | std::views::join | std::ranges::to<std::string>(), nullptr, false);
    std::deque<std::string> last;
    std::ifstream log {home.log(service.name)};
    for (std::string line; std::getline(log, line);) {
        last.push_back(std::move(line));
        if (last.size() > kLast) last.pop_front();
    }
    out["said"] = last;
    if (json) return std::println("{}", out.dump(-1, ' ', false, Json::error_handler_t::replace)), 0;
    const auto told = out.value("telemetry", Json::object());
    std::vector<std::vector<std::string>> rows {{"service", std::string{service.called}}, {"answers at", out["answers_at"]}, {"log", out["log"]}};
    rows.push_back({"running", told.is_object() && told.contains("uptime_ns") ? since(0, static_cast<std::int64_t>(told["uptime_ns"].get<double>() / 1e6)) : "not needed now"});
    const auto metrics = told.is_object() ? told.value("metrics", Json::object()) : Json::object();
    for (const auto& [name, n] : metrics.value("counters", Json::object()).get<std::map<std::string, Json>>())
        if (n != 0) rows.push_back({name, n.dump()});
    for (const auto& [name, h] : metrics.value("histograms", Json::object()).get<std::map<std::string, Json>>())
        if (h.is_object() && h.value("count", 0) != 0) rows.push_back({name, std::format("{}: half within {:.3f} ms, 99 of 100 within {:.3f} ms", h["count"].dump(), h.value("p50", 0.0) / 1e6, h.value("p99", 0.0) / 1e6)});
    table(rows);
    for (const auto& line : last) std::println("  {}", line);
    return 0;
}

// Of luban-init, which sees to them; it is not started for the question.
int services(const Typed& t) {
    if (os::env::get(kOutside)) return refuse("luban's services", {{"they", "are a person's to see to, and this is in a run", {}}}, t.has("--json"));
    const auto what = t.words.empty() ? std::string{"ls"} : t.words[0];
    const bool of_one = what == "show" || what == "restart";
    if ((!of_one && what != "ls") || t.words.size() != (of_one ? 2 : std::min<std::size_t>(t.words.size(), 1)))
        return misunderstood("`luban services`, `luban services show <name>` or `luban services restart <name>`", "services");
    if (of_one && !service(t.words[1])) return misunderstood(std::format("`{}` is none of luban's services: `luban services` lists them", t.words[1]), "services");
    const auto home = Home::of_this_person();
    if (!home) return refuse("luban's services", {{"luban's directory", home.error(), {}}}, t.has("--json"));
    const auto node = xbus::Node::connect({.name = "luban", .router = name_in(home->bus()), .telemetry = false});
    const auto ask  = [&](std::string_view verb, const Json& with) {
        const auto said = (*node)->call(std::format("init/{}", verb), with.dump(), std::chrono::seconds{30});
        // The bus itself goes with the question.
        if (!said && said.error().code == openbus::ErrorCode::gone && with.value("name", std::string{}) == "bus") return Answer{nothing()};
        return said ? answer_of(*said | std::views::join | std::ranges::to<std::string>()) : Answer{refused("luban-init", said.error().message)};
    };
    if (what == "show") return show_service(*home, node ? node->get() : nullptr, *service(t.words[1]), t.has("--json"));
    if (what == "restart") {
        const auto done = node ? ask("restart", {{"name", t.words[1]}}) : Answer{refused("luban's services", "do not run: they are started where they are needed")};
        return done ? 0 : refuse(std::format("{} was not started again", t.words[1]), done.error(), t.has("--json"));
    }
    const auto listed = node ? ask("list", Json::object()) : Answer{Json::array()};
    if (!listed) return refuse("which run is not known", listed.error(), t.has("--json"));
    if (t.has("--json")) {
        std::println("{}", listed->dump());
        return 0;
    }
    if (listed->empty()) {
        std::println("none runs: they are started where they are needed, and end when nothing is asked of them");
        return 0;
    }
    std::vector<std::vector<std::string>> rows {{"SERVICE", "STATE", "SINCE", "PROGRAM", "STARTED AGAIN", "WHAT"}};
    for (const auto& one : *listed) {
        const bool runs = one.value("running", false);
        rows.push_back({one.value("name", std::string{}), runs ? "running" : "not needed", runs ? since(one.value("since", std::int64_t{0}), now()) : "",
                        runs ? std::to_string(one.value("program", std::uint64_t{0})) : "", std::to_string(one.value("again", 0)), one.value("called", std::string{})});
    }
    table(rows);
    return 0;
}

std::optional<RunId> number(std::string_view text) {
    RunId id = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id);
    return error == std::errc{} && end == text.data() + text.size() && id != 0 ? std::optional{id} : std::nullopt;
}

int show(const Typed& t) {
    const auto id = t.words.size() == 1 ? number(t.words.front()) : std::nullopt;
    if (!id) return misunderstood("`luban show <run>`: its number, as `luban ps --all` lists it", "show");
    auto outside = luban_outside();
    if (!outside) return refuse("the run is not known", outside.error(), t.has("--json"));
    const auto shown = outside->ask("show", {{"run", *id}});
    if (!shown) return refuse("the run is not known", shown.error(), t.has("--json"));
    if (t.has("--json")) {
        std::println("{}", shown->dump());
        return 0;
    }
    const auto r = read_record(*shown);
    if (!r) return misunderstood(r.error());
    std::vector<std::vector<std::string>> rows {
        {"run", std::to_string(r->id)}, {"state", std::string{name_of(r->state)}}, {"command", command_of(*r)}, {"file", r->path},
        {"directory", r->work}, {"who", r->actor}, {"in", r->environment.name}};
    if (!r->through.empty()) rows.push_back({"through", by_names(r->through)});
    if (r->parent) rows.push_back({"asked for by", std::format("run {}", *r->parent)});
    for (std::string_view head = "branch of"; const auto& b : r->branches) rows.push_back({std::string{std::exchange(head, "")}, b.at});
    if (r->shares) rows.push_back({"on the files of", std::format("run {}", *r->shares)});
    if (r->terminal && r->active()) rows.push_back({"terminal", std::format("luban attach {}", r->id)});
    if (!r->branches.empty() && !r->active())
        rows.push_back({"changes", r->waits() ? std::format("{0}undecided: luban diff {1}, luban take {1}, luban drop {1}", r->branches.front().changed ? std::format("{} files, ", *r->branches.front().changed) : "", r->id)
                                              : std::string{name_of(r->outcome)}});
    if (r->ending) rows.push_back({"ending", how(*r->ending)});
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
    auto outside = luban_outside();
    if (!outside) return refuse("nothing was done", outside.error(), t.has("--json"));
    if (t.command == "diff") return diff(*outside, *id, t.has("--names"), t.has("--json"));
    if (t.command == "drop") return drop(*outside, *id, t.has("--yes"), t.has("--json"));
    return take(*outside, *id, {.yes = t.has("--yes"), .json = t.has("--json"), .ignored = t.has("--ignored"), .mine = t.has("--mine"), .theirs = t.has("--theirs")});
}

int come_to(const Typed& t) {
    const auto id = t.words.size() == 1 ? number(t.words.front()) : std::nullopt;
    if (!id) return misunderstood("`luban attach <run>`: its number, as `luban ps` lists it", "attach");
    if (Outside::of_this_run()) return refuse("this is not at its terminal", {{std::format("run {}", *id), "has a terminal for a person, and this is asked in a run", {}}}, t.has("--json"));
    auto outside = luban_outside();
    if (!outside) return refuse("the run is not known", outside.error(), t.has("--json"));
    return attach(*outside, *id, t.has("--json"));
}

int act(const Typed& t) {
    const auto id = t.words.size() == 1 ? number(t.words.front()) : std::nullopt;
    if (!id) return misunderstood(std::format("`luban {} <run>`: its number, as `luban ps` lists it", t.command), t.command);
    auto outside = luban_outside();
    if (!outside) return refuse("nothing was done", outside.error(), t.has("--json"));
    Json with {{"run", *id}};
    if (t.has("--now")) with["grace"] = 0;
    const auto done = outside->ask(t.command, with);
    if (!done) return refuse(t.command == "stop" ? "not everything has ended" : "not everything was done", done.error(), t.has("--json"));
    if (t.has("--json")) std::println("{}", body_of(done));
    return 0;
}

// An agent that has a name is a directory with it.
int agent(const Typed& t) {
    const auto home = Home::of_this_person();
    if (!home) return misunderstood(home.error());
    const auto what = t.words.empty() ? std::string{"ls"} : t.words.front();
    std::error_code ec;
    if (what == "ls" && t.words.size() <= 1) {
        std::vector<std::string> names;
        for (std::filesystem::directory_iterator it {home->agents(), ec}, end; !ec && it != end; it.increment(ec)) names.push_back(it->path().filename().string());
        std::ranges::sort(names);
        if (t.has("--json")) std::println("{}", Json(names).dump());
        else for (const auto& n : names) std::println("{}", n);
        return 0;
    }
    const bool named = t.words.size() == 2 && !t.words[1].empty()
                    && std::ranges::all_of(t.words[1], [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'; });
    if (what == "new" || what == "rm") {
        if (!named) return misunderstood(std::format("`luban agent {} <name>`: small letters, digits, `-` and `_`", what), "agent");
        const auto at = home->agents() / t.words[1];
        const bool there = std::filesystem::exists(at, ec);
        if (there == (what == "new"))
            return refuse("nothing was done", {{std::format("agent {}", t.words[1]), there ? "is there already" : "is not there", {}}}, t.has("--json"));
        if (what == "new") std::filesystem::create_directories(at, ec);
        else std::filesystem::remove_all(at, ec);
        if (ec) return refuse("nothing was done", {{at.string(), ec.message(), {}}}, t.has("--json"));
        return 0;
    }
    return misunderstood(std::format("`luban agent` does not know `{}`: ls, new, rm", what), "agent");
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

int help(const spec::CommandSpec* command) {
    if (command) {
        std::print("{}", spec::render_help(tree(), *command, "luban " + command->name, spec::Level::Expert));
        return 0;
    }
    std::print("{}", spec::render_help(tree(), tree(), "luban", spec::Level::Common));
    std::println("");
    std::fflush(nullptr);
    return hand_on({"--help"});
}

// Of the commands both have, whether this is the other's: `luban stop <name>` ends the sessions of a system, where
// `luban stop <number>` ends a run, and `luban run <name> [options] -- <command>` runs one in a system. Where a program
// has the name too, it is the system's if there is that system; `luban run -- <name>` always means the program.
bool of_a_system(std::string_view command, std::span<const std::string> rest) {
    if (command == "stop") return std::ranges::none_of(rest, [](const auto& w) { return number(w).has_value() || w == "--help" || w == "-h"; });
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
    if (at == 0 && words.size() == 1 && words[0] == "help") return help(nullptr);
    if (at >= words.size()) {
        if (std::ranges::contains(before, "--help") || std::ranges::contains(before, "-h")) return help(nullptr);
        return hand_on(words);
    }
    const auto name = words[at];
    const auto command = std::ranges::find(tree().children, name, &spec::CommandSpec::name);
    if (command == tree().children.end() || of_a_system(name, std::span{words}.subspan(at + 1))) return hand_on(words);

    std::vector<std::string> rest {words.begin() + static_cast<std::ptrdiff_t>(at) + 1, words.end()};
    if (std::ranges::contains(before, "--json")) rest.insert(rest.begin(), "--json");
    const auto t = typed(*command, rest);
    if (!t) return misunderstood(t.error(), command->name);
    if (t->has("--help")) return help(&*command);
    if (name == "run") return run(*t);
    if (name == "ps") return ps(*t);
    if (name == "show") return show(*t);
    if (name == "attach") return come_to(*t);
    if (name == "agent") return agent(*t);
    if (name == "services") return services(*t);
    if (name == "setup") return setup(*t);
    if (name == "diff" || name == "take" || name == "drop") return changes(*t);
    return act(*t);
}

}  // namespace luban::run
