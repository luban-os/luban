// luban.cli.systems: the commands of the systems a person has. Outside of every run they are done here; inside one they are asked of
// the luban outside, which judges them and starts this program there again (`luban __systems`), with the streams of whoever asked.
export module luban.cli.systems;

import std;
export import luban.cli.command_tree;

export namespace luban {

// The status of the command; nothing where it is none of these.
std::optional<int> of_the_systems(const Typed& t);
// `luban __systems <verb> <name> <for whom> <words>`: what was judged, and for whom, before the words as they were typed.
int systems_asked_for(std::vector<std::string> words);

}  // namespace luban

module :private;

import luban.systems;
import luban.environment.choice;
import luban.environment.packages;
import luban.provision.explained;
import luban.home;
import luban.home.programs;
import luban.home.version;
import luban.cli.output;
import luban.ipc.client;
import luban.ipc.streams;
import luban.authority.verbs;
import mcpplibs.os.env;
import mcpplibs.os.interrupt;
import mcpplibs.os.process;
import mcpplibs.os.terminal;

namespace luban {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

// Whom a command is done for. What nobody can have back, and what is not luban's own, a person agrees to; where the owner was asked
// for somebody (`let`), they said yes to the command, and have not seen what it would be made of.
enum class For : std::uint8_t { person, program, let };
constexpr std::string_view kFor[] = {"person", "program", "let"};

std::string joined(const std::vector<std::string>& words) { return words | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>(); }

// What is told while something is done: a line for each step, and in one line beneath it how far that is, for whoever looks on.
class Telling {
public:
    explicit Telling(bool json) : json_(json), live_(!json && os::terminal::interactive(os::terminal::stream::err) && os::terminal::sequences(os::terminal::stream::err)) {}
    ~Telling() { clear(); }
    Telling(const Telling&) = delete;

    void operator()(const Progress& p) {
        if (json_) return;
        if (p.kind == Progress::Kind::detail) {
            const auto now = std::chrono::steady_clock::now();
            if (!live_ || now - last_ < std::chrono::milliseconds{100}) return;
            last_ = now;
            const auto width = os::terminal::size(os::terminal::stream::err).value_or(os::terminal::dimensions{80, 24}).columns;
            const auto part  = p.part >= 0 ? std::format("{:3.0f}%  ", p.part * 100) : std::string{};
            std::print(std::cerr, "\r\x1b[K    {}{}", part, in_short(legible(p.text), width > 20 ? width - 12 : 8));
            std::cerr.flush();
            begun_ = true;
            return;
        }
        clear();
        std::println(std::cerr, "{}{}", p.kind == Progress::Kind::note ? "note: " : "  ", legible(p.text));
    }

private:
    void clear() {
        if (std::exchange(begun_, false)) std::print(std::cerr, "\r\x1b[K"), std::cerr.flush();
    }
    bool                                  json_, live_, begun_ { false };
    std::chrono::steady_clock::time_point last_ {};
};

// Whether something runs in it, as every run does: with nothing else, and what it writes goes with it.
std::expected<void, Problems> tried(const Home& home, const std::string& name) {
    const auto no   = [&](std::string why) { return std::unexpected(Problems{{std::format("a run in {}", name), std::move(why), {}}}); };
    const auto file = home.systems() / std::format("trial-of-{}.toml", name);
    if (const auto done = write_file(file, std::format("[has]\nbase = \"{}\"\n[keeps]\nchanges = \"discard\"\n", name)); !done) return no(done.error());
    const auto command = command_of(Part::luban, {"run", "--in", file.string(), "--", "/bin/sh", "-c", "test -r /etc/passwd && test -d /usr/bin"});
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.cwd = home.root;
    how.env = {{std::string{kOutside}, std::nullopt}};
    const auto      ended = os::process::run(how, os::process::bounds{.hard = std::chrono::minutes{2}});
    std::error_code none;
    fs::remove(file, none);
    if (!ended) return no(ended.error().message());
    if (ended->timed_out) return no("did not end");
    if (ended->status.success()) return {};
    // What luban says of a run that did not begin is its reasons, beneath a line that says so.
    std::string said;
    for (const auto part : ended->err | std::views::split('\n')) {
        std::string_view line {part};
        line.remove_prefix(std::min(line.find_first_not_of(' '), line.size()));
        if (!line.empty() && !line.starts_with("luban: nothing was started")) said += std::format("{}{}", said.empty() ? ": " : "; ", legible(line));
    }
    return no(std::format("ended with {}{}", ended->status.shell_code(), said));
}

// A word nobody sees who looks on; nothing where nobody is at a terminal.
std::optional<std::string> hidden_here(std::string_view question) {
    if (!os::terminal::interactive(os::terminal::stream::in) || !os::terminal::interactive(os::terminal::stream::err)) return std::nullopt;
    std::print(std::cerr, "{} ", question);
    std::cerr.flush();
    auto        raw = os::terminal::raw_mode::enter({.keep_interrupt = true});
    std::string word;
    if (!raw) return std::nullopt;
    for (char c = 0; std::cin.get(c) && c != '\r' && c != '\n';)
        if (c == 0x7f || c == '\b') {
            while (!word.empty() && (word.back() & 0xc0) == 0x80) word.pop_back();
            if (!word.empty()) word.pop_back();
        } else word += c;
    std::println(std::cerr, "");
    return word;
}

class Command {
public:
    Command(const Typed& t, Home home, For whom)
        : t_(t), home_(std::move(home)), for_(whom), systems_(home_, std::ref(telling_), os::interrupt::token()) {}

    int run() {
        if (t_.command == "new") return make();
        if (t_.command == "ls") return list();
        if (t_.command == "search") return search();
        if (t_.command == "status") return t_.words.empty() ? here() : status();
        if (t_.command == "history") return history();
        if (t_.command == "config") return config();
        if (t_.command == "upgrade") return upgrade();
        if (t_.command == "rollback") return rollback();
        return remove();
    }

private:
    const std::string& name() const { return t_.words.front(); }
    int  no(std::string_view what, const Problems& why) const { return refuse(what, why, t_.json()); }
    int  no(std::string_view what, const subos::Problem& why) const { return no(what, Problems{why}); }
    Tried trial() const {
        return [this](const std::string& system) { return tried(home_, system); };
    }

    // ── a new one ─────────────────────────────────────────────────────

    void show(const Plan& p) const {
        std::vector<std::vector<std::string>> rows {{"system", p.name}, {"made from", std::format("{} ({})", p.lineage.title(), p.from)}};
        for (std::string_view head = "upon"; const auto& l : p.lineage.layers | std::views::drop(1)) rows.push_back({std::string{std::exchange(head, "")}, l.ref});
        rows.push_back({"packages", std::format("{}: {}", p.lineage.packages.size(), joined(p.lineage.packages))});
        for (std::string_view head = "with"; const auto& e : p.extras) rows.push_back({std::string{std::exchange(head, "")}, std::format("{}{}", e.ref, e.official() ? "" : std::format(", from the index {}", e.index))});
        if (!p.desktop.empty()) rows.push_back({"desktop", p.desktop});
        for (std::string_view head = "not luban's"; const auto& b : p.lineage.beyond()) rows.push_back({std::string{std::exchange(head, "")}, b});
        table(rows);
    }

    // What is not luban's own is made once a person has seen it and wants it.
    std::optional<int> disagreed(const Plan& p) const {
        if (!p.waits()) return std::nullopt;
        const auto waits = [&](std::string what, std::string help) { return no("nothing was made", {{p.lineage.title(), std::move(what), std::move(help)}}); };
        if (for_ == For::let) return waits("is not luban's own, and your owner has not agreed to it", std::format("they do once, outside of every run: luban new {}", said()));
        if (!t_.has("--yes")) {
            if (t_.json()) return waits("is not luban's own, and is to be agreed to", "--dry-run shows it, --yes agrees");
            show(p);
            const auto yes = agreed_here(std::format("Not all of this is luban's own. Make {} of it?", p.name));
            if (!yes) return waits("is not luban's own, and there is nobody at this terminal to agree to it", "--yes");
            if (!*yes) return kNo;
        }
        if (const auto kept = systems_.agree(p); !kept) return no("nothing was made", kept.error());
        return std::nullopt;
    }
    std::string said() const {
        std::string out = name();
        for (const auto& [option, value] : t_.options)
            if (option != "--yes" && option != "--json") out += std::format(" {}{}{}", option, value.empty() ? "" : " ", value);
        return out;
    }

    std::expected<std::optional<Account>, Problems> account() const {
        const auto user = t_.value("--user");
        const auto no   = [](std::string what, std::string help = {}) { return std::unexpected(Problems{{"--user", std::move(what), std::move(help)}}); };
        if (!user) {
            if (t_.has("--password-stdin") || t_.has("--no-password")) return no("is not said, and a password is somebody's");
            return std::nullopt;
        }
        if (!is_a_users_name(*user)) return no(std::format("is `{}`: small letters, digits, `_` and `-`, a letter first", *user));
        if (t_.has("--password-stdin") && t_.has("--no-password")) return no("has a password or none");
        Account out {.name = *user, .open = t_.has("--no-password")};
        if (t_.has("--password-stdin")) {
            std::string word;
            std::getline(std::cin, word);
            if (word.ends_with('\r')) word.pop_back();
            if (word.empty()) return no("is to have a password, and the input has none", "--no-password");
            out.password = std::move(word);
        } else if (!out.open && !t_.json()) {
            for (;;) {
                const auto word = hidden_here(std::format("A password for {} (nothing: none, and nobody logs in as {}; a run needs none):", *user, *user));
                if (!word || word->empty()) break;
                if (hidden_here("Again:") == word) {
                    out.password = *word;
                    break;
                }
                std::println(std::cerr, "The two are not the same.");
            }
        }
        return out;
    }

    int make() {
        Wanted_system wanted {.name = name(), .edition = t_.value("--edition").value_or(""), .desktop = t_.value("--desktop").value_or("")};
        for (const auto& [option, value] : t_.options)
            if (option == "--xpkg") wanted.packages.push_back(value);
        const auto who = account();
        if (!who) return no("nothing was made", who.error());
        const auto plan = systems_.plan(wanted);
        if (!plan) return no("nothing was made", plan.error());
        if (t_.has("--dry-run")) return t_.json() ? give(to_json(*plan)) : (show(*plan), 0);
        if (const auto status = disagreed(*plan)) return *status;
        auto agreed   = *plan;
        agreed.agreed = true;
        const auto made = systems_.make(agreed, *who, trial());
        if (!made) return no("nothing was made", made.error());
        Steps next;
        if (!made->shell.empty()) next.push_back({"go into it", {"luban", "enter", name()}});
        const auto system = System::named(systems_.xlings().directory(), name());
        if (system && !system->settled().empty()) next.insert(next.begin(), {"say how runs are held in it, as its edition does", {"luban", "config", name(), "--write"}});
        if (t_.json()) return give(to_json(*made), next);
        std::println("{}  {}, {}, generation {}", made->name, plan->lineage.title(), count(made->packages.size(), "package"), made->generation);
        for (const auto& step : next) std::println("  {}: {}", step.why, line_of(step));
        if (made->shell.empty()) std::println("  it has no shell: xlings install <package> --subos {}", name());
        return 0;
    }

    // ── what there is ─────────────────────────────────────────────────

    int list() const {
        std::vector<Standing> all;
        for (const auto& one : systems_.names())
            if (const auto part = t_.words.empty() ? std::string{} : t_.words.front(); one.contains(part))
                if (auto is = systems_.standing(one)) all.push_back(std::move(*is));
        if (t_.json()) return give(Json{{"systems", all | std::views::transform([](const Standing& s) { return to_json(s); }) | std::ranges::to<std::vector<Json>>()}});
        if (all.empty()) return std::println("{}", t_.words.empty() ? "no systems: luban new <name> makes one" : "none of that name"), 0;
        std::vector<std::vector<std::string>> rows {{"SYSTEM", "IS", "PACKAGES", "GENERATION", ""}};
        for (const auto& s : all)
            rows.push_back(s.wrong ? std::vector<std::string>{s.name, "-", "-", "-", s.wrong->what} : std::vector<std::string>{s.name, s.title.empty() ? s.edition : s.title, std::to_string(s.packages.size()), std::to_string(s.generation), ""});
        table(rows);
        return 0;
    }

    int search() const {
        if (t_.has("--systems") && t_.has("--desktops")) return misunderstood("--systems and --desktops: without either, both are shown", t_.command);
        const auto all = offers(systems_.xlings());
        if (!all) return no("what there is is not known", all.error());
        const auto word  = t_.words.empty() ? std::string{} : t_.words.front();
        const auto those = [&](const std::vector<Offer>& of) { return of | std::views::filter([&](const Offer& o) { return about(o, word); }) | std::ranges::to<std::vector<Offer>>(); };
        const auto systems  = t_.has("--desktops") ? std::vector<Offer>{} : those(all->systems);
        const auto desktops = t_.has("--systems") ? std::vector<Offer>{} : those(all->desktops);
        if (t_.json()) {
            const auto list_of = [](const std::vector<Offer>& of) { return of | std::views::transform([](const Offer& o) { return to_json(o); }) | std::ranges::to<std::vector<Json>>(); };
            return give(Json{{"systems", list_of(systems)}, {"desktops", list_of(desktops)}});
        }
        const auto shown = [](std::string_view head, const std::vector<Offer>& of) {
            if (of.empty()) return;
            std::vector<std::vector<std::string>> rows {{std::string{head}, "VERSION", "FROM", ""}};
            for (const auto& o : of)
                rows.push_back({o.official ? o.name : o.ref, o.version.empty() ? "-" : o.version, o.official ? "luban" : o.index, !o.cannot.empty() ? o.cannot : std::format("{}{}", o.status == "dev" ? "not finished; " : "", in_short(o.summary.empty() ? o.about : o.summary, 90))});
            table(rows);
        };
        shown("SYSTEM", systems);
        if (!systems.empty() && !desktops.empty()) std::println("");
        shown("DESKTOP", desktops);
        if (systems.empty() && desktops.empty()) std::println("nothing is about `{}`", word);
        return 0;
    }

    int here() const {
        const auto version = systems_.xlings().version();
        const auto can     = Systems::can_be_made();
        const auto names   = systems_.names();
        if (t_.json()) return give(Json{{"luban", kVersion}, {"xlings", version}, {"xlings_at", systems_.xlings().program()}, {"can_make", can.has_value()}, {"systems", names}});
        table({{"luban", std::string{kVersion}}, {"xlings", version.empty() ? "is not here" : version}, {"systems", names.empty() ? "none" : joined(names)}, {"makes systems", can ? "yes" : "no: " + can.error().help}});
        return 0;
    }

    int status() const {
        auto is = systems_.standing(name());
        if (!is) return no("nothing is known of it", is.error());
        std::expected<void, Problems> works;
        const bool looks = t_.has("--check") && !is->wrong && !is->shell.empty();
        if (looks) works = tried(home_, name());
        if (t_.json()) {
            auto out = to_json(*is);
            if (looks) out["works"] = works.has_value();
            if (!works) out["why"] = to_json(works.error());
            give(std::move(out));
            return is->wrong || !works ? kNo : 0;
        }
        if (is->wrong) return no(std::format("the system {} is not as it should be", name()), *is->wrong);
        const auto written = is_defined(home_, name());
        table({{"system", is->name}, {"is", is->title}, {"made from", std::format("{}{}{}", is->edition, is->chain.empty() ? "" : ", upon ", joined(is->chain))}, {"generation", std::to_string(is->generation)},
               {"packages", std::format("{}: {}", is->packages.size(), joined(is->packages))}, {"users", is->accounts.empty() ? "root" : "root, " + joined(is->accounts)}, {"shell", is->shell.empty() ? "none" : is->shell},
               {"desktops", is->desktops.empty() ? "none" : joined(is->desktops)}, {"runs", written ? "as " + plain(definition_file(home_, name()).string()) + " says" : "as every system's: luban config " + name()}});
        if (looks && works) std::println("a run in it works");
        if (t_.has("--check") && !looks) std::println("it has no shell, and nothing was tried in it");
        return works ? 0 : no(std::format("nothing runs in {}", name()), works.error());
    }

    int history() const {
        const auto all = systems_.history(name());
        if (!all) return no("nothing is known of it", all.error());
        if (t_.json()) return give(Json{{"system", name()}, {"generations", *all | std::views::transform([](const Generation& g) { return to_json(g); }) | std::ranges::to<std::vector<Json>>()}});
        std::vector<std::vector<std::string>> rows {{"GENERATION", "MADE", "LINKS", ""}};
        for (const auto& g : *all) rows.push_back({std::to_string(g.number), g.made, std::to_string(g.links), g.in_effect ? "in effect" : ""});
        table(rows);
        return 0;
    }

    // ── how runs are in it ────────────────────────────────────────────

    int config() const {
        const auto system = System::named(systems_.xlings().directory(), name());
        if (!system) return no("nothing is known of it", system.error());
        const auto file    = definition_file(home_, name());
        const bool defined = is_defined(home_, name());
        const auto before  = settled_before(systems_.xlings().directory(), *system);
        std::error_code none;
        if (t_.has("--write")) {
            if (for_ != For::person) return no("nothing was written", {{plain(file.string()), "is a person's to write", {}}});
            if (fs::exists(file, none)) return no("nothing was written", {{plain(file.string()), "is there, and is yours to change", {}}});
            fs::create_directories(file.parent_path(), none);
            if (const auto done = write_file(file, as_definition(name(), before)); !done) return no("nothing was written", {{plain(file.string()), done.error(), {}}});
            return t_.json() ? give(Json{{"system", name()}, {"written", plain(file.string())}}) : (std::println("{} says how runs are in {}, and is yours to change", plain(file.string()), name()), 0);
        }
        Request request {.path = {}, .arguments = {}, .work = home_.person_home, .finds = finds_in(os::env::variables()), .person = persons_name(), .line = {}, .file = {}, .environment = {}};
        request.line.in = defined ? name() : std::string{kOfSystem} + name();
        auto choice = choose(home_, request, {.id = 0, .parent = nullptr, .run = [](RunId) { return nullptr; }});
        const auto said = choice ? explained(request, *choice, home_) : Json{};
        std::vector<std::string> lines;
        lines.append_range(before.has);
        lines.append_range(before.files | std::views::transform([](const auto& f) { return std::format("files = [{}]", f); }));
        lines.append_range(before.keeps | std::views::transform([](const auto& k) { return std::format("{}     under [keeps]", k); }));
        if (t_.json()) {
            Json out {{"system", name()}, {"file", plain(file.string())}, {"written", defined}, {"before", lines}, {"lost", before.lost}};
            if (choice) out["is"] = said;
            else out["why"] = to_json(choice.error());
            return give(std::move(out));
        }
        std::println("{}", defined ? std::format("as {} says:", plain(file.string())) : std::format("nobody has written how runs are in {}, and they are as in every system; luban config {} --write begins {}", name(), name(), plain(file.string())));
        if (choice) static_cast<void>(show_explained(choice->record, said));
        if (!defined && before.any()) {
            std::println("what was settled of it before, in the words of that file; --write takes them over:");
            for (const auto& l : lines) std::println("  {}", l);
            for (const auto& l : before.lost) std::println("  nothing a run has: {}", l);
        }
        return choice ? 0 : no("nothing runs in it as it is", choice.error());
    }

    // ── another generation, and none ──────────────────────────────────

    int upgrade() {
        const auto to = t_.value("--to").value_or("");
        const auto moved = t_.has("--dry-run") ? systems_.would_move(name(), to) : systems_.upgrade(name(), to, trial());
        if (!moved) return no(t_.has("--dry-run") ? "what would move is not known" : "nothing was upgraded", moved.error());
        Steps next;
        if (moved->any && t_.has("--dry-run")) next.push_back({"move it", {"luban", "upgrade", name()}});
        if (moved->goes_back) next.push_back({"go back", {"luban", "rollback", name()}});
        if (t_.json()) return give(to_json(*moved), next);
        if (!moved->any) return std::println("{} is the newest there is: {}", name(), moved->to), 0;
        std::vector<std::vector<std::string>> rows {{t_.has("--dry-run") ? "would move" : "moved", std::format("{} to {}", moved->from, moved->to)}};
        for (std::string_view head = "upgraded"; const auto& [package, versions] : moved->upgraded) rows.push_back({std::string{std::exchange(head, "")}, std::format("{} {}", package, versions)});
        if (!moved->added.empty()) rows.push_back({"added", joined(moved->added)});
        if (!moved->kept.empty()) rows.push_back({"stay as they are", joined(moved->kept)});
        table(rows);
        for (const auto& step : next) std::println("  {}: {}", step.why, line_of(step));
        return 0;
    }

    int rollback() {
        std::optional<int> to;
        if (const auto said = t_.value("--to")) {
            int  n = 0;
            const auto [end, wrong] = std::from_chars(said->data(), said->data() + said->size(), n);
            if (wrong != std::errc{} || end != said->data() + said->size() || n < 1) return misunderstood(std::format("`{}` is no generation's number: luban history {}", *said, name()), t_.command);
            to = n;
        }
        const auto went = systems_.go_back(name(), to);
        if (!went) return no("nothing has changed", went.error());
        if (t_.json()) return give(Json{{"system", name()}, {"from", went->first}, {"to", went->second}});
        std::println("{} is on generation {}, and was on {}; what runs there already goes on as it was", name(), went->second, went->first);
        return 0;
    }

    // Those that are at work in it, which would lose the ground they stand on.
    std::expected<std::vector<std::string>, Problems> at_work() const {
        auto outside = Outside::here();
        if (!outside) return std::unexpected(outside.error());
        const auto all = outside->ask("list", {{"all", false}});
        if (!all) return std::unexpected(all.error());
        std::vector<std::string> out;
        for (const auto& one : *all)
            if (const auto r = read_record(one); r && system_in(r->environment) == name()) out.push_back(std::to_string(r->id));
        return out;
    }

    int remove() {
        const auto there = System::there(systems_.xlings().directory(), name());
        const auto runs  = at_work();
        if (!runs) return no("nothing was removed", runs.error());
        if (!runs->empty()) return no("nothing was removed", {{std::format("run {}", joined(*runs)), std::format("is at work in {}", name()), std::format("luban stop {}", name())}});
        // The owner let an agent do it, by a question that said what it is.
        if (there && !t_.has("--yes") && for_ != For::let) {
            const auto [files, size] = systems_.holds(name());
            if (t_.json()) return no("nothing was removed", {{std::format("the system {}", name()), std::format("holds {} ({}) nobody can have again", count(files, "file"), bytes(size)), "--yes"}});
            const auto yes = agreed_here(std::format("{} and all in it is removed, with {} ({}) of whoever worked there. Remove it?", name(), count(files, "file"), bytes(size)));
            if (!yes) return no("nothing was removed", {{"this", "is for a person to agree to, and there is none at this terminal", "--yes"}});
            if (!*yes) return kNo;
        }
        if (const auto gone = systems_.remove(name()); !gone) return no("nothing was removed", gone.error());
        if (t_.json()) return give(Json{{"removed", name()}});
        std::println("{} is removed", name());
        std::error_code none;
        if (fs::exists(definition_file(home_, name()), none)) std::println("  {} says how runs were in it, and stays: it is yours", plain(definition_file(home_, name()).string()));
        return 0;
    }

    const Typed&    t_;
    Home            home_;
    For             for_;
    Telling         telling_ {t_.json()};
    Systems         systems_;
};

int done_here(const Typed& t, For whom) {
    const auto home = Home::of_this_person();
    if (!home) return refuse("nothing was done", {{"luban's directory", home.error(), {}}}, t.json());
    return Command{t, *home, whom}.run();
}

// As it is asked outside: `system-new`.
std::string asked_as(std::string_view verb) {
    std::string out {verb};
    std::ranges::replace(out, '.', '-');
    return out;
}

// The words again, options before the rest.
std::vector<std::string> words_of(const Typed& t) {
    std::vector<std::string> out {t.command};
    for (const auto& [option, value] : t.options) {
        out.push_back(option);
        if (!value.empty()) out.push_back(value);
    }
    out.append_range(t.words);
    return out;
}

}  // namespace

std::optional<int> of_the_systems(const Typed& t) {
    const auto verb = t.verb();
    if (!verb.starts_with("system.") || verb == "system.enter") return std::nullopt;
    auto outside = Outside::of_this_run();
    if (!outside) return done_here(t, For::person);
    if (!*outside) return refuse("nothing was done", outside->error(), t.json());
    const auto name = t.words.empty() || verb == "system.list" || verb == "system.search" ? std::string{} : t.words.front();
    Lent       streams;
    const auto said = (*outside)->ask(asked_as(verb), {{"name", name}, {"words", words_of(t)}}, streams.handles(), nullptr, kLong);
    streams.over();
    if (!said) return refuse("nothing was done", said.error(), t.json());
    return said->value("status", kFailed);
}

int systems_asked_for(std::vector<std::string> words) {
    if (words.size() < 4) return 2;
    const auto whom = std::ranges::find(kFor, words[2]);
    const auto t    = read_line(std::span{words}.subspan(3));
    if (!t || whom == std::end(kFor)) return misunderstood(t ? "for whom this is asked is not said" : t.error().what, t ? std::string{} : t.error().command);
    // What was judged is what is done.
    const bool named = words[1].empty() ? t->words.empty() || t->verb() == "system.list" || t->verb() == "system.search" : !t->words.empty() && t->words.front() == words[1];
    if (t->verb() != words[0] || !named) return refuse("nothing was done", {{words[0], "is what was asked for, and the words say another thing", {}}}, t->json());
    return done_here(*t, static_cast<For>(whom - std::begin(kFor)));
}

}  // namespace luban
