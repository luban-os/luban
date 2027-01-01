// luban.cli.systems: the commands of the systems a person has. Outside of every run they are done here; inside one they are asked of
// the luban outside, which judges them and starts this program there again (`luban __systems`), with the streams of whoever asked.
// Where this system is no Linux they are done in the Linux the systems are in (luban.cli.shared_linux).
export module luban.cli.systems;

import std;
export import luban.cli.command_tree;
export import luban.home.terms;
import luban.home;

export namespace luban {

// The runs that are at work in a system, by their numbers. What is done to its files as a whole waits for them.
std::expected<std::vector<std::string>, Problems> runs_in(const std::string& system);
// Of a system that has another generation now: those nobody needs any more go, and never one that a run has.
void remove_old_generations(const Home& home, const std::string& system);

// Whether they are made in an environment of luban's, for which nothing of this system has to be prepared.
bool are_made_from_inside(const Home& home);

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
import luban.home.programs;
import luban.home.version;
import luban.cli.became;
import luban.cli.output;
import luban.cli.shared_linux;
import luban.cli.telling;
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

// A word nobody sees who looks on; nothing where nobody is at a terminal.
std::optional<std::string> hidden_here(std::string_view question) {
    if (!os::terminal::interactive(os::terminal::stream::in) || !os::terminal::interactive(os::terminal::stream::err)) return std::nullopt;
    ask(question);
    auto        raw = os::terminal::raw_mode::enter({.keep_interrupt = true});
    std::string word;
    if (!raw) return std::nullopt;
    for (char c = 0; std::cin.get(c) && c != '\r' && c != '\n';)
        if (c == 0x7f || c == '\b') {
            while (!word.empty() && (word.back() & 0xc0) == 0x80) word.pop_back();
            if (!word.empty()) word.pop_back();
        } else word += c;
    put(Stream::Err, "\n");
    return word;
}

class Command {
public:
    Command(const Typed& t, Home home, For whom)
        : t_(t), home_(std::move(home)), for_(whom), systems_(home_, std::ref(telling_), os::interrupt::token()) {}

    int run() {
        const int status = does();
        return told(home_, {t_.command, t_.words.empty() ? std::string{} : name(), became_, why_}, status);
    }

private:
    int does() {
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

    const std::string& name() const { return t_.words.front(); }
    int  no(std::string_view what, const Problems& why) const { return refuse(what, why, t_.json()); }
    int  no(std::string_view what, const subos::Problem& why) const { return no(what, Problems{why}); }
    // It was begun, and did not come about: that is news for others as well.
    int  failed(std::string_view what, const Problems& why) {
        if (t_.command == "new" || System::there(systems_.xlings().directory(), name())) became_ = Became::failed, why_ = why;
        return no(what, why);
    }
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
        facts(rows);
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
            if (!*yes) return not_agreed();
        }
        if (const auto kept = systems_.agree(p); !kept) return no("nothing was made", kept.error());
        return std::nullopt;
    }
    std::string said() const {
        std::string out = name();
        for (const auto& [option, value] : t_.options)
            if (option != "--yes" && !is_for_a_program(option)) out += std::format(" {}{}{}", option, value.empty() ? "" : " ", value);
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
                tell(Stream::Err, "The two are not the same.");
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
        if (!made) return failed("nothing was made", made.error());
        became_ = Became::made;
        Steps next;
        if (!made->shell.empty()) next.push_back({"go into it", {"luban", "enter", name()}});
        const auto system = System::named(systems_.xlings().directory(), name());
        if (system && !system->settled().empty()) next.insert(next.begin(), {"say how runs are held in it, as its edition does", {"luban", "config", name(), "--write"}});
        if (t_.json()) return give(to_json(*made), next);
        did("{}  {}, {}, generation {}", made->name, plan->lineage.title(), count(made->packages.size(), "package"), made->generation);
        go_on(next);
        if (made->shell.empty()) tell("it has no shell; what it is to have: luban enter {} -- xlings install <package>", name());
        return 0;
    }

    // ── what there is ─────────────────────────────────────────────────

    int list() const {
        std::vector<Standing> all;
        for (const auto& one : systems_.names())
            if (const auto part = t_.words.empty() ? std::string{} : t_.words.front(); one.contains(part))
                if (auto is = systems_.standing(one)) all.push_back(std::move(*is));
        if (t_.json()) return give(Json{{"systems", all | std::views::transform([](const Standing& s) { return to_json(s); }) | std::ranges::to<std::vector<Json>>()}});
        if (all.empty()) return tell("{}", t_.words.empty() ? "no systems: luban new <name> makes one" : "none of that name"), 0;
        std::vector<std::vector<Cell>> rows;
        for (const auto& s : all)
            rows.push_back(s.wrong ? std::vector<Cell>{s.name, "", "", {s.wrong->what, Tone::bad}} : std::vector<Cell>{s.name, std::to_string(s.packages.size()), std::to_string(s.generation), s.title.empty() ? s.edition : s.title});
        luban::list({{"SYSTEM"}, {"PACKAGES", 1, Holds::number}, {"GENERATION", 2, Holds::number}, {"IS", 0, Holds::words}}, rows);
        Steps next;
        for (const auto& s : all)
            if (s.wrong) next.push_back({"all that is known of it", {"luban", "status", s.name}});
        go_on(next, 3);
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
        // All that is said of it, where it is the only one.
        const auto says  = systems.size() + desktops.size() == 1 ? Holds::text : Holds::words;
        const auto shown = [&](std::string_view head, const std::vector<Offer>& of) {
            if (of.empty()) return;
            std::vector<std::vector<Cell>> rows;
            for (const auto& o : of)
                rows.push_back({o.official ? o.name : o.ref, o.version, o.official ? "luban" : o.index, !o.cannot.empty() ? Cell{o.cannot, Tone::quiet} : Cell{(o.status == "dev" ? "not finished; " : "") + (o.summary.empty() ? o.about : o.summary)}});
            luban::list({{std::string{head}}, {"VERSION", 1}, {"FROM", 2}, {"IS", 0, says}}, rows);
        };
        shown("SYSTEM", systems);
        shown("DESKTOP", desktops);
        if (systems.empty() && desktops.empty()) tell("nothing is about `{}`", word);
        return 0;
    }

    int here() const {
        const auto version = systems_.xlings().version();
        const bool elsewhere = systems_are_elsewhere();
        const auto can       = elsewhere ? can_have_them(home_) : Systems::can_be_made().transform_error([](const subos::Problem& p) { return Problems{p}; });
        const auto names     = systems_.names();
        if (t_.json()) return give(Json{{"luban", kVersion}, {"xlings", version}, {"xlings_at", systems_.xlings().program()}, {"can_make", can.has_value()}, {"systems", names}});
        facts({{"luban", std::string{kVersion}}, {"xlings", version.empty() ? "is not here" : version}, {"systems", elsewhere ? "in a Linux of their own: luban ls" : names.empty() ? "none" : joined(names)}, {"makes systems", can ? "yes" : "no: " + (elsewhere ? line_of(can.error().front()) : can.error().front().help)}});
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
        facts({{"system", is->name}, {"is", is->title}, {"made from", std::format("{}{}{}", is->edition, is->chain.empty() ? "" : ", upon ", joined(is->chain))}, {"generation", std::to_string(is->generation)},
               {"packages", std::format("{}: {}", is->packages.size(), joined(is->packages))}, {"users", is->accounts.empty() ? "root" : "root, " + joined(is->accounts)}, {"shell", is->shell.empty() ? "none" : is->shell},
               {"desktops", is->desktops.empty() ? "none" : joined(is->desktops)}, {"runs", written ? "as " + plain(definition_file(home_, name()).string()) + " says" : "as every system's: luban config " + name()}});
        if (looks && works) did("a run in it works");
        if (t_.has("--check") && !looks) tell("it has no shell, and nothing was tried in it");
        return works ? 0 : no(std::format("nothing runs in {}", name()), works.error());
    }

    int history() const {
        const auto said = systems_.history(name());
        if (!said) return no("nothing is known of it", said.error());
        const auto* all = &said->all;
        if (t_.json()) return give(Json{{"system", name()}, {"generations", *all | std::views::transform([](const Generation& g) { return to_json(g); }) | std::ranges::to<std::vector<Json>>()}});
        std::vector<std::vector<Cell>> rows;
        for (const auto& g : *all) rows.push_back({std::to_string(g.number), g.made, {g.in_effect ? "in effect" : g.prepared ? "prepared, and never in effect" : g.kept ? "kept" : "", g.in_effect ? Tone::good : Tone::plain}, g.why});
        luban::list({{"GENERATION"}, {"MADE"}, {"STANDS"}, {"MADE FOR", 1}}, rows);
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
            return t_.json() ? give(Json{{"system", name()}, {"written", plain(file.string())}}) : (did("{} says how runs are in {}, and is yours to change", plain(file.string()), name()), 0);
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
        tell("{}", defined ? std::format("as {} says:", plain(file.string())) : std::format("nobody has written how runs are in {}, and they are as in every system; luban config {} --write begins {}", name(), name(), plain(file.string())));
        if (choice) static_cast<void>(show_explained(choice->record, said));
        if (!defined && before.any()) {
            tell("what was settled of it before, in the words of that file; --write takes them over:");
            for (const auto& l : lines) put("  {}", l);
            for (const auto& l : before.lost) tell("nothing a run has: {}", l);
        }
        return choice ? 0 : no("nothing runs in it as it is", choice.error());
    }

    // ── another generation, and none ──────────────────────────────────

    int upgrade() {
        const auto to = t_.value("--to").value_or("");
        const auto moved = t_.has("--dry-run") ? systems_.would_move(name(), to) : systems_.upgrade(name(), to, trial());
        if (!moved) return t_.has("--dry-run") ? no("what would move is not known", moved.error()) : failed("nothing was upgraded", moved.error());
        if (moved->any && !t_.has("--dry-run")) became_ = Became::changed, remove_old_generations(home_, name());
        Steps next;
        if (moved->any && t_.has("--dry-run")) next.push_back({"move it", {"luban", "upgrade", name()}});
        if (moved->goes_back) next.push_back({"go back", {"luban", "rollback", name()}});
        if (t_.json()) return give(to_json(*moved), next);
        if (!moved->any) return did("{} is the newest there is: {}", name(), moved->to), 0;
        std::vector<std::vector<std::string>> rows {{t_.has("--dry-run") ? "would move" : "moved", std::format("{} to {}", moved->from, moved->to)}};
        for (std::string_view head = "upgraded"; const auto& [package, versions] : moved->upgraded) rows.push_back({std::string{std::exchange(head, "")}, std::format("{} {}", package, versions)});
        if (!moved->added.empty()) rows.push_back({"added", joined(moved->added)});
        if (!moved->kept.empty()) rows.push_back({"stay as they are", joined(moved->kept)});
        facts(rows);
        go_on(next);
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
        const auto went = systems_.go_back(name(), to, trial());
        if (!went) return failed("nothing has changed", went.error());
        became_ = Became::changed;
        remove_old_generations(home_, name());
        if (t_.json()) return give(Json{{"system", name()}, {"from", went->first}, {"to", went->second}});
        did("{} is on generation {}, and was on {}; what runs there already goes on as it was", name(), went->second, went->first);
        tell("what its programs wrote in /etc, /var and /home stays, also where a newer one wrote it in a form of its own");
        return 0;
    }

    int remove() {
        const auto there = System::there(systems_.xlings().directory(), name());
        // Those that are at work in it would lose the ground they stand on.
        const auto runs  = runs_in(name());
        if (!runs) return no("nothing was removed", runs.error());
        if (!runs->empty()) return no("nothing was removed", {{std::format("run {}", joined(*runs)), std::format("is at work in {}", name()), std::format("luban stop {}", name())}});
        // The owner let an agent do it, by a question that said what it is. In one that was not finished nobody has worked.
        if (there && !not_finished(home_.systems(), name()) && !t_.has("--yes") && for_ != For::let) {
            const auto [files, size] = systems_.holds(name());
            if (t_.json()) return no("nothing was removed", {{std::format("the system {}", name()), std::format("holds {} ({}) nobody can have again", count(files, "file"), bytes(size)), "--yes"}});
            const auto yes = agreed_here(std::format("{} and all in it is removed, with {} ({}) of whoever worked there. Remove it?", name(), count(files, "file"), bytes(size)));
            if (!yes) return no("nothing was removed", {{"this", "is for a person to agree to, and there is none at this terminal", "--yes"}});
            if (!*yes) return not_agreed();
        }
        if (const auto gone = systems_.remove(name()); !gone) return failed("nothing was removed", gone.error());
        became_ = Became::removed;
        if (t_.json()) return give(Json{{"removed", name()}});
        did("{} is removed", name());
        std::error_code none;
        if (fs::exists(definition_file(home_, name()), none)) tell("{} says how runs were in it, and stays: it is yours", plain(definition_file(home_, name()).string()));
        return 0;
    }

    const Typed&    t_;
    Home            home_;
    For             for_;
    Telling         telling_;
    Systems         systems_;
    Became          became_ { Became::nothing };
    Problems        why_;
};

int done_here(const Typed& t, For whom) {
    const auto home = Home::of_this_person();
    if (!home) return refuse("nothing was done", {{"luban's directory", home.error(), {}}}, t.json());
    if (systems_are_elsewhere() && (t.command != "status" || !t.words.empty())) {
        auto words = t.again();
        if (whom != For::person) words.insert_range(words.begin(), std::vector<std::string>{"__systems", std::string{t.verb()}, t.words.empty() ? std::string{} : t.words.front(), std::string{kFor[static_cast<std::size_t>(whom)]}});
        if (const auto status = in_their_linux(*home, std::move(words), t.command == "new" ? Needs::nothing : Needs::systems, t.json())) return told_from_there(*home, {t.command, t.words.empty() ? std::string{} : t.words.front()}, *status);
    }
    return Command{t, *home, whom}.run();
}

// As it is asked outside: `system-new`.
std::string asked_as(std::string_view verb) {
    std::string out {verb};
    std::ranges::replace(out, '.', '-');
    return out;
}

}  // namespace

std::expected<std::vector<std::string>, Problems> runs_in(const std::string& system) {
    auto outside = Outside::here();
    if (!outside) return std::unexpected(outside.error());
    const auto all = outside->ask("list", {{"all", false}});
    if (!all) return std::unexpected(all.error());
    std::vector<std::string> out;
    for (const auto& one : *all)
        if (const auto r = read_record(one); r && system_in(r->environment) == system) out.push_back(std::to_string(r->id));
    return out;
}

void remove_old_generations(const Home& home, const std::string& system) {
    auto       outside = Outside::here();
    const auto all     = outside ? outside->ask("list", {{"all", false}}) : std::unexpected(Problems{});
    if (!all) return;
    std::set<int> in_use;
    for (const auto& one : *all) {
        const auto r = read_record(one);
        if (!r) return;
        if (system_in(r->environment) == system) in_use.insert(r->generation);
    }
    // One that an older luban started does not say which it has.
    if (!in_use.contains(0)) Systems{home}.collect(system, in_use);
}

bool are_made_from_inside(const Home& home) {
    const auto xlings = Systems{home}.at_work();
    return xlings && xlings->is_elsewhere();
}

std::optional<int> of_the_systems(const Typed& t) {
    const auto verb = t.verb();
    if (!verb.starts_with("system.") || verb == "system.enter") return std::nullopt;
    auto outside = Outside::of_this_run();
    if (!outside) return done_here(t, For::person);
    if (!*outside) return refuse("nothing was done", outside->error(), t.json());
    const auto name = t.words.empty() || verb == "system.list" || verb == "system.search" ? std::string{} : t.words.front();
    Lent       streams;
    const auto said = (*outside)->ask(asked_as(verb), {{"name", name}, {"words", t.again()}}, streams.handles(), nullptr, kLong);
    streams.over();
    if (!said) return refuse("nothing was done", said.error(), t.json());
    return said->value("status", kFailed);
}

int systems_asked_for(std::vector<std::string> words) {
    if (words.size() < 4) return 2;
    const auto whom = std::ranges::find(kFor, words[2]);
    const auto t    = read_line(std::span{words}.subspan(3));
    if (const auto by = std::ranges::find_if(words, is_for_a_program); by != words.end()) begin_to_speak(*by == "--steps" ? Reader::each_step : Reader::program);
    if (!t || whom == std::end(kFor)) return misunderstood(t ? "for whom this is asked is not said" : t.error().what, t ? std::string{} : t.error().command);
    // What was judged is what is done.
    const bool named = words[1].empty() ? t->words.empty() || t->verb() == "system.list" || t->verb() == "system.search" : !t->words.empty() && t->words.front() == words[1];
    if (t->verb() != words[0] || !named) return refuse("nothing was done", {{words[0], "is what was asked for, and the words say another thing", {}}}, t->json());
    return end_with(done_here(*t, static_cast<For>(whom - std::begin(kFor))));
}

}  // namespace luban
