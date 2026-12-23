// Runs, for real: this test program plays the agents, and the luban built beside it runs them, each case with a
// home and a manager of its own. The same image is what every system runs.
import std;
import luban.run.asking;
import luban.run.home;
import luban.run.record;
import mcpplibs.mtest;
import mcpplibs.os.env;
import mcpplibs.os.fs;
import mcpplibs.os.interrupt;
import mcpplibs.os.process;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using luban::run::Json, luban::run::Record, luban::run::RunId, luban::run::State, luban::run::How;
namespace os  = mcpplibs::os;
namespace fs  = std::filesystem;
namespace run = luban::run;
using os::process::process, os::process::spawn_options, os::process::stdio;

namespace {

bool eventually(const std::function<bool()>& holds, std::chrono::milliseconds most = 15s) {
    for (const auto end = std::chrono::steady_clock::now() + most; !holds(); std::this_thread::sleep_for(10ms))
        if (std::chrono::steady_clock::now() > end) return false;
    return true;
}

std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}
std::uintmax_t size_of(const fs::path& file) {
    std::error_code e;
    const auto n = fs::file_size(file, e);
    return e ? 0 : n;
}
bool counts(const fs::path& counter) {
    const auto from = size_of(counter);
    return eventually([&] { return size_of(counter) > from + 2; });
}
bool stays(const fs::path& counter) {
    const auto from = size_of(counter);
    return !eventually([&] { return size_of(counter) != from; }, 300ms);
}
// Whether it comes to stay: what ends or holds still does so within a moment.
bool comes_to_stay(const fs::path& counter) { return eventually([&] { return stays(counter); }); }

// The `luban` under test: the loader of images, and the image.
std::vector<std::string> luban_command() {
    const auto* given = std::getenv("MCPP_BIN_LUBAN");
    if (!given) skip("the program is given by `mcpp test`");
    std::vector<std::string> out;
    if (const auto loader = os::env::loader()) out.push_back(run::plain(loader->string()));
    out.push_back(run::plain(given));
    return out;
}

// ── the agents ───────────────────────────────────────────────────────

constexpr std::string_view kEnough = ".enough";

int count(const fs::path& file, const std::function<bool()>& over = [] { return false; }) {
    for (int i = 0; i < 12000 && !over(); ++i) {
        std::ofstream{file, std::ios::app} << '.';
        if (fs::exists(file.string() + std::string{kEnough})) return 0;
        std::this_thread::sleep_for(5ms);
    }
    return over() ? 7 : 3;
}

spawn_options again(std::string_view child, std::vector<std::string> words) {
    auto command = child_command(child, words);
    spawn_options how {.program = run::plain(command.front()), .args = {command.begin() + 1, command.end()}};
    how.in = how.out = how.err = stdio::null;
    return how;
}

// As a background service does it: a unit of its own, no terminal, nobody waits for it.
bool in_the_background(std::string_view child, std::vector<std::string> words) {
    auto how = again(child, std::move(words));
    how.own_unit = how.no_terminal = true;
    auto started = process::spawn(how);
    if (!started) return false;
    started->detach();
    return true;
}

const child kExit{"exit", [](std::vector<std::string> a) { return std::stoi(a.at(0)); }};
const child kCount{"count", [](std::vector<std::string> a) { return count(a.at(0)); }};
// Starts a service in the background, then works itself.
const child kFamily{"family", [](std::vector<std::string> a) { return in_the_background("count", {a.at(1)}) ? count(a.at(0)) : 9; }};
// Starts one after the other, for as long as it lives.
const child kBreed{"breed", [](std::vector<std::string> a) {
    for (int i = 0; i < 4000; ++i) {
        auto how = again("mark", {a.at(0)});
        auto started = process::spawn(how);
        if (started) started->detach();
        std::this_thread::sleep_for(2ms);
    }
    return 3;
}};
const child kMark{"mark", [](std::vector<std::string> a) {
    std::ofstream{a.at(0), std::ios::app} << '.';
    return 0;
}};
// Hears a request to end, and does as asked or does not.
const child kObey{"obey", [](std::vector<std::string> a) { return count(a.at(0), [] { return os::interrupt::requested(); }); }};
const child kDeaf{"deaf", [](std::vector<std::string> a) {
    static_cast<void>(os::interrupt::requested());
    return count(a.at(0));
}};
// Says what it is given: its words, a variable and its input.
const child kTell{"tell", [](std::vector<std::string> a) {
    for (const auto& s : a) std::println("[{}]", s);
    const auto* v = std::getenv("RUN_TEST");
    std::println("{} {}", v ? v : "nothing", std::getenv("LUBAN_OUTSIDE") ? "in a run" : "in none");
    std::string line;
    while (std::getline(std::cin, line)) std::println("<{}>", line);
    std::println(std::cerr, "said");
    return 5;
}};
// Leaves a worker behind in the same unit.
const child kLeave{"leave", [](std::vector<std::string> a) {
    auto how = again("count", {a.at(0)});
    auto started = process::spawn(how);
    if (!started) return 9;
    started->detach();
    return 4;
}};
// Asks the luban it can reach, as any program in a run may, and ends as it ended.
const child kAsk{"ask", [](std::vector<std::string> a) {
    auto command = luban_command();
    spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.args.append_range(a);
    how.in = how.out = how.err = stdio::inherit;
    auto started = process::spawn(how);
    if (!started) return 99;
    const auto ended = started->wait();
    return ended ? ended->shell_code() : 98;
}};
// The same, and works until it is ended.
const child kSend{"send", [](std::vector<std::string> a) {
    std::thread asks {[words = std::vector<std::string>{a.begin() + 1, a.end()}] {
        auto how = again("ask", words);
        if (auto started = process::spawn(how)) static_cast<void>(started->wait());
    }};
    asks.detach();
    return count(a.at(0));
}};

// This test program as one of them: the image itself, which is started as any program is.
std::vector<std::string> agent(std::string_view name, std::vector<std::string> words) {
    auto command = child_command(name, words);
    if (os::env::loader()) command.erase(command.begin());
    command.front() = run::plain(command.front());
    return command;
}

// ── a home, and the luban of it ──────────────────────────────────────

struct Said {
    int         status { -1 };
    std::string out, err;
};

class Luban {
public:
    run::Home home {run::plain(temp_dir().string()) + "/home"};
    fs::path  here {run::plain(temp_dir().string())};

    Luban() { fs::create_directories(home.root); }
    ~Luban() {
        for (const auto& [id, r] : runs(false)) static_cast<void>((*this)({"stop", "--now", std::to_string(id)}));
    }

    spawn_options how(std::vector<std::string> words) const {
        auto command = luban_command();
        spawn_options o {.program = command.front(), .args = {command.begin() + 1, command.end()}};
        o.args.append_range(words);
        o.cwd = here;
        o.env = {{"LUBAN_HOME", home.root.string()}, {"LUBAN_OUTSIDE", std::nullopt}, {"LUBAN_NATIVE", std::nullopt}, {"RUN_TEST", "given"}};
        for (const auto& [name, value] : more) o.env.emplace_back(name, value);
        return o;
    }
    Said operator()(std::vector<std::string> words, std::string_view input = {}) const {
        auto done = os::process::run(how(std::move(words)), os::process::bounds{.hard = 60s}, input);
        expect(fatal(done.has_value())) << (done ? "" : done.error().message());
        expect(fatal(!done->timed_out)) << "it did not end: " << done->out << done->err;
        return {done->status.shell_code(), done->out, done->err};
    }
    // `luban run` in the background; its number once it is known.
    process start(std::vector<std::string> options, std::vector<std::string> program, RunId& id) const {
        const auto before = runs(true);
        std::vector<std::string> words {"run"};
        words.append_range(options);
        words.push_back("--");
        words.append_range(program);
        auto o = how(std::move(words));
        o.in = o.out = o.err = stdio::null;
        o.own_unit = true;
        auto started = process::spawn(o);
        expect(fatal(started.has_value())) << (started ? "" : started.error().message());
        const bool known = eventually([&] {
            for (const auto& [n, r] : runs(true))
                if (!before.contains(n) && r.state == State::running && !r.parent) id = n;
            return id != 0;
        });
        expect(fatal(known)) << "no run was seen: " << (*this)({"ps", "--all"}).out << read(home.journal());
        return std::move(*started);
    }
    Json listed(bool all) const {
        const auto said = all ? (*this)({"ps", "--all", "--json"}) : (*this)({"ps", "--json"});
        auto json = Json::parse(said.out, nullptr, false);
        expect(fatal(json.is_array())) << said.out << said.err;
        return json;
    }
    std::map<RunId, Record> runs(bool all) const {
        std::map<RunId, Record> out;
        for (const auto& one : listed(all)) {
            const auto r = run::read_record(one);
            expect(fatal(r.has_value())) << one.dump();
            out.emplace(r->id, *r);
        }
        return out;
    }
    Record of(RunId id) const {
        const auto all = runs(true);
        expect(fatal(all.contains(id))) << id;
        return all.at(id);
    }
    // A manager this case holds in its hand, and can end as nobody asks to be ended.
    process manager() const {
        auto o = how({"__manager"});
        o.in = o.out = o.err = stdio::null;
        o.own_unit = true;
        auto started = process::spawn(o);
        expect(fatal(started.has_value()));
        expect(fatal(eventually([&] { return fs::exists(home.manager() / "program"); })));
        return std::move(*started);
    }

    std::vector<std::pair<std::string, std::string>> more;
};

bool ended(const Luban& luban, RunId id) { return eventually([&] { return luban.of(id).state == State::ended; }); }
bool whole(const Record& r) { return r.belonging != "grouped"; }

}  // namespace

UTest Run__AProgramIsRunAsItIsTyped{"Run.AProgramIsRunAsItIsTyped", tag{"run"}, clause{"RUN-START"}, [] {
    const Luban luban;
    auto words = agent("tell", {"one two", "", "--json"});
    words.insert(words.begin(), {"run", "--"});
    const auto said = luban(words, "first\nsecond\n");
    expect(eq(said.status, 5));
    expect(eq(said.out, "[one two]\n[]\n[--json]\ngiven in a run\n<first>\n<second>\n"));
    expect(eq(said.err, "said\n"));
    // Options end where the program begins.
    auto plain = agent("exit", {"0"});
    plain.insert(plain.begin(), "run");
    expect(eq(luban(plain).status, 0));

    const auto runs = luban.runs(true);
    expect(fatal(eq(runs.size(), 2uz)));
    const auto& r = runs.at(1);
    expect(eq(r.state, State::ended) && eq(r.ending->how, How::returned) && eq(r.ending->status, 5));
    expect(r.started >= r.asked && r.over >= r.started && !r.agent && !r.parent);
    expect(r.actor.starts_with("program:")) << r.actor;
}};

UTest Run__WhatDoesNotStartIsExplained{"Run.WhatDoesNotStartIsExplained", tag{"run"}, clause{"RUN-REFUSED"}, clause{"RUN-KIND"}, [] {
    const Luban luban;
    const auto none = luban({"run", "no-such-program-anywhere"});
    expect(eq(none.status, 127) && none.err.contains("no-such-program-anywhere")) << none.err;
    const auto gone = luban({"run", (luban.here / "gone").string()});
    expect(eq(gone.status, 127)) << gone.err;

    std::ofstream{luban.here / "notes"} << "some text\n";
    const auto text = luban({"run", (luban.here / "notes").string()});
    expect(eq(text.status, 126) && text.err.contains("notes")) << text.err;
    static_cast<void>(os::fs::set_executable(luban.here / "notes", true));
    const auto marked = luban({"run", (luban.here / "notes").string()});
    expect(eq(marked.status, 126) && marked.err.contains("no program that is known here")) << marked.err;
    std::string foreign {"MZ"};
    foreign.resize(60, '\0');
    foreign += std::string{"\x40\0\0\0PE\0\0\x64\xaa", 10};
    foreign.resize(512, '\0');
    std::ofstream{luban.here / "tool.bin", std::ios::binary} << foreign;
    static_cast<void>(os::fs::set_executable(luban.here / "tool.bin", true));
    const auto other = luban({"run", (luban.here / "tool.bin").string()});
    expect(ne(other.status, 0)) << other.err;
    if (std::string_view{os::env::system().value_or("")} != "windows")
        expect(eq(other.status, 126) && other.err.contains("a program for Windows (aarch64)") && other.err.contains("machine")) << other.err;

    expect(eq(luban({"run", "--agnet", "x"}).status, 2)) << "an option that is none";
    expect(eq(luban({"run"}).status, 2));
    expect(eq(luban({"run", "--as", "nobody", "x"}).status, 127));
    // What was refused after a run was asked for is written down as that.
    for (const auto& r : luban.runs(true) | std::views::values)
        expect(eq(r.ending->how, How::refused) && !r.ending->why.empty()) << run::to_json(r).dump();
}};

UTest Run__StoppingOneEndsAllItStartedAndNothingElse{"Run.StoppingOneEndsAllItStartedAndNothingElse", tag{"run"}, clause{"RUN-STOP"}, clause{"RUN-LIST"}, [] {
    const Luban luban;
    const auto file = [&](std::string_view name) { return (luban.here / name).string(); };
    RunId one = 0, two = 0;
    auto first  = luban.start({"--agent"}, agent("family", {file("one"), file("one-service")}), one);
    auto second = luban.start({"--agent"}, agent("family", {file("two"), file("two-service")}), two);
    for (const auto name : {"one", "one-service", "two", "two-service"}) expect(fatal(counts(file(name)))) << name;

    const auto r = luban.of(one);
    expect(r.agent && r.actor.starts_with("agent:")) << r.actor;
    const auto listed = luban.listed(false);
    expect(fatal(eq(listed.size(), 2uz)));
    if (whole(r))
        for (const auto& run : listed) expect(ge(run["use"]["programs"].size(), 2uz)) << "the service is the agent's: " << run.dump();

    expect(eq(luban({"stop", std::to_string(one)}).status, 0));
    expect(eq(luban.of(one).state, State::ended));
    expect(stays(file("one")));
    if (whole(r)) expect(stays(file("one-service")));
    expect(counts(file("two")) && counts(file("two-service"))) << "the other goes on";
    expect(ne(first.wait()->shell_code(), 0));
    expect(eq(luban({"stop", "--now", std::to_string(two)}).status, 0));
    std::ofstream{file("one-service") + std::string{kEnough}} << ".";
    std::ofstream{file("two-service") + std::string{kEnough}} << ".";
}};

UTest Run__OneThatAlwaysStartsAnotherIsStopped{"Run.OneThatAlwaysStartsAnotherIsStopped", tag{"run"}, clause{"RUN-STOP"}, [] {
    const Luban luban;
    const auto marks = luban.here / "marks";
    RunId id = 0;
    auto breeds = luban.start({}, agent("breed", {marks.string()}), id);
    expect(fatal(counts(marks)));
    expect(eq(luban({"stop", std::to_string(id)}).status, 0));
    expect(comes_to_stay(marks));
    expect(eq(luban.of(id).state, State::ended));
}};

UTest Run__ARequestIsHeardAndOneThatIsNotIsNotWaitedForForEver{"Run.ARequestIsHeardAndOneThatIsNotIsNotWaitedForForEver", tag{"run"}, clause{"RUN-STOP"}, [] {
    const Luban luban;
    RunId obeys = 0, deaf = 0;
    auto first  = luban.start({}, agent("obey", {(luban.here / "obeys").string()}), obeys);
    auto second = luban.start({}, agent("deaf", {(luban.here / "deaf").string()}), deaf);
    expect(fatal(counts(luban.here / "obeys") && counts(luban.here / "deaf")));
    expect(eq(luban({"stop", std::to_string(obeys)}).status, 0));
    const auto r = luban.of(obeys);
    // Where a program hears of a request it ends as it will; elsewhere it is ended.
    if (r.ending->how == How::returned) expect(eq(r.ending->status, 7) && eq(first.wait()->shell_code(), 7));
    else expect(eq(r.ending->how, How::terminated));

    const auto from = std::chrono::steady_clock::now();
    expect(eq(luban({"stop", std::to_string(deaf)}).status, 0));
    expect(std::chrono::steady_clock::now() - from < 12s);
    expect(eq(luban.of(deaf).ending->how, How::terminated) && stays(luban.here / "deaf"));
}};

UTest Run__PausedProgramsStandStill{"Run.PausedProgramsStandStill", tag{"run"}, clause{"RUN-PAUSE"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter", service = luban.here / "service";
    RunId id = 0;
    auto works = luban.start({}, agent("family", {counter.string(), service.string()}), id);
    expect(fatal(counts(counter) && counts(service)));
    const bool kept = whole(luban.of(id));
    expect(eq(luban({"pause", std::to_string(id)}).status, 0));
    expect(eq(luban.of(id).state, State::paused));
    expect(stays(counter));
    if (kept) expect(stays(service));
    expect(ne(luban({"pause", std::to_string(id)}).status, 0)) << "it is paused already, and that is said";
    expect(eq(luban({"resume", std::to_string(id)}).status, 0));
    expect(eq(luban.of(id).state, State::running) && counts(counter));
    expect(eq(luban({"pause", std::to_string(id)}).status, 0));
    expect(eq(luban({"stop", std::to_string(id)}).status, 0)) << "one that is paused is stopped as it is";
    expect(eq(luban.of(id).state, State::ended));
    std::ofstream{service.string() + std::string{kEnough}} << ".";
}};

UTest Run__TheManagerMayEndAtAnyTime{"Run.TheManagerMayEndAtAnyTime", tag{"run"}, clause{"RUN-MANAGER"}, clause{"RUN-ENDING"}, [] {
    const Luban luban;
    auto manager = luban.manager();
    const auto a = luban.here / "a", b = luban.here / "b";
    RunId one = 0, two = 0;
    auto first  = luban.start({}, agent("count", {a.string()}), one);
    auto second = luban.start({"--agent"}, agent("count", {b.string()}), two);
    manager.kill();
    expect(counts(a) && counts(b)) << "nothing of it is the runs'";
    // The first ends while there is no manager, or while a guard starts one: its status is not lost.
    std::ofstream{a.string() + std::string{kEnough}} << ".";
    expect(eq(first.wait()->shell_code(), 0));
    expect(fatal(ended(luban, one)));
    expect(eq(luban.of(one).ending->how, How::returned) && eq(luban.of(one).ending->status, 0));
    // The other is held again by whoever manages now.
    expect(eventually([&] { return luban.of(two).state == State::running; }));
    expect(eq(luban({"pause", std::to_string(two)}).status, 0) && stays(b));
    expect(eq(luban({"stop", std::to_string(two)}).status, 0) && stays(b));
    expect(eq(luban.of(two).state, State::ended));
}};

UTest Run__ARunWithoutItsGuardIsStillStopped{"Run.ARunWithoutItsGuardIsStillStopped", tag{"run"}, clause{"RUN-GUARD"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {counter.string()}), id);
    expect(fatal(counts(counter)));
    const bool kept = whole(luban.of(id));
    works.kill();
    if (kept) {
        expect(counts(counter)) << "the run goes on";
        expect(eq(luban.of(id).state, State::running));
        expect(eq(luban({"stop", std::to_string(id)}).status, 0));
        expect(stays(counter));
        expect(eq(luban.of(id).ending->how, How::not_known)) << "whoever waited for the program is gone";
    } else {
        // Nothing else had a hand on it: this is said, and it is not taken for ended while it may run.
        const auto stopped = luban({"stop", std::to_string(id)});
        expect(ne(stopped.status, 0) || stays(counter)) << stopped.err;
        std::ofstream{counter.string() + std::string{kEnough}} << ".";
        expect(comes_to_stay(counter));
    }
}};

UTest Run__BothMayBeGoneAndNothingIsClaimed{"Run.BothMayBeGoneAndNothingIsClaimed", tag{"run"}, clause{"RUN-LOST"}, [] {
    const Luban luban;
    auto manager = luban.manager();
    const auto counter = luban.here / "counter";
    RunId id = 0;
    auto works = luban.start({}, agent("count", {counter.string()}), id);
    expect(fatal(counts(counter)));
    manager.kill();
    works.kill();
    expect(counts(counter));
    // Whoever manages now has only the reference: it says that a program runs, or that this cannot be told.
    const bool told = eventually([&] { return luban.listed(false).size() == 1; });
    expect(fatal(told));
    std::this_thread::sleep_for(3s);
    const auto r = luban.of(id);
    expect(r.state == State::running || r.state == State::lost) << run::name_of(r.state);
    std::ofstream{counter.string() + std::string{kEnough}} << ".";
    expect(comes_to_stay(counter));
    if (r.state == State::running) expect(ended(luban, id) && eq(luban.of(id).ending->how, How::not_known));
}};

UTest Run__ARunAskedForInARunIsBeneathIt{"Run.ARunAskedForInARunIsBeneathIt", tag{"run"}, clause{"RUN-PARENT"}, [] {
    const Luban luban;
    // The one inside has the streams of whoever asked for it, and its status comes back through both.
    auto words = agent("tell", {"inside"});
    words.insert(words.begin(), {"run", "--agent", "--"});
    auto outer = agent("ask", words);
    outer.insert(outer.begin(), {"run", "--agent", "--"});
    const auto said = luban(outer, "to the inner one\n");
    expect(eq(said.status, 5)) << said.err;
    expect(eq(said.out, "[inside]\ngiven in a run\n<to the inner one>\n"));
    const auto done = luban.runs(true);
    expect(fatal(eq(done.size(), 2uz)));
    expect(eq(done.at(2).parent.value_or(0), 1ull) && eq(done.at(2).ending->status, 5));
    expect(done.at(2).actor.contains("agent:") && done.at(2).actor.contains("via=") && done.at(2).actor.contains(done.at(1).actor.substr(0, done.at(1).actor.find(';'))))
        << done.at(2).actor << " is for " << done.at(1).actor;

    // Stopping the one that asked stops what it asked for, and nothing new is started meanwhile.
    const auto parent = luban.here / "parent", child = luban.here / "child";
    auto below = agent("count", {child.string()});
    below.insert(below.begin(), {parent.string(), "run", "--"});
    RunId id = 0;
    auto works = luban.start({"--agent"}, agent("send", below), id);
    expect(fatal(counts(parent) && counts(child)));
    const auto now = luban.runs(false);
    expect(fatal(eq(now.size(), 2uz)));
    expect(eq(now.rbegin()->second.parent.value_or(0), id));
    const auto table = luban({"ps"}).out;
    expect(table.contains(std::format("\n  {} ", now.rbegin()->first))) << "beneath the one that asked:\n" << table;
    expect(eq(luban({"pause", std::to_string(id)}).status, 0));
    expect(stays(parent) && stays(child));
    expect(eq(luban({"resume", std::to_string(id)}).status, 0) && counts(child));
    expect(eq(luban({"stop", std::to_string(id)}).status, 0));
    expect(stays(parent) && stays(child));
    expect(luban.runs(false).empty());
}};

UTest Run__NobodyPassesForAnother{"Run.NobodyPassesForAnother", tag{"run"}, clause{"RUN-IDENTITY"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    RunId other = 0;
    auto works = luban.start({"--agent"}, agent("count", {counter.string()}), other);
    expect(fatal(counts(counter)));
    // From inside a run only that run and those beneath it are there, whatever number is said.
    for (const auto verb : {"stop", "pause", "show"}) {
        auto words = agent("ask", {verb, std::to_string(other)});
        words.insert(words.begin(), {"run", "--"});
        const auto said = luban(words);
        expect(ne(said.status, 0)) << verb;
        expect(said.err.contains("not one of this run's")) << said.err;
    }
    auto words = agent("ask", {"ps", "--json"});
    words.insert(words.begin(), {"run", "--"});
    const auto seen = Json::parse(luban(words).out, nullptr, false);
    expect(fatal(seen.is_array() && eq(seen.size(), 1uz))) << seen.dump();
    expect(ne(seen[0]["run"].get<RunId>(), other));
    expect(counts(counter) && eq(luban.of(other).state, State::running));

    // At the bus itself a name of one run's reaches nothing of another's or of the person's.
    auto node = luban::xbus::Node::connect({.name = "impostor", .router = run::name_in(luban.home.door(other)), .telemetry = false});
    expect(fatal(node.has_value())) << (node ? "" : node.error());
    expect((*node)->call("outside/hello", "{}").has_value());
    const auto root = (*node)->root();
    const auto host = root.substr(0, root.find("/run/"));
    for (const auto& path : {host + "/runs/list", host + "/runs/stop", host + std::format("/run/{}/outside/list", other + 1), host + std::format("/guard/{}", other)})
        expect(!(*node)->call(path, std::format("{{\"run\": {}}}", other)).has_value()) << path;
}};

UTest Run__AnAgentThatHasANameDoesOneThingAtATime{"Run.AnAgentThatHasANameDoesOneThingAtATime", tag{"run"}, clause{"RUN-IDENTITY"}, [] {
    const Luban luban;
    const auto counter = (luban.here / "counter").string();
    auto words = agent("exit", {"0"});
    words.insert(words.begin(), {"run", "--as", "dev", "--"});
    const auto unknown = luban(words);
    expect(eq(unknown.status, 125) && unknown.err.contains("luban agent new dev")) << unknown.err;
    expect(eq(luban({"agent", "new", "dev"}).status, 0) && eq(luban({"agent"}).out, "dev\n"));
    expect(ne(luban({"agent", "new", "dev"}).status, 0) && eq(luban({"agent", "new", "a/b"}).status, 2));
    RunId id = 0;
    auto works = luban.start({"--as", "dev"}, agent("count", {counter}), id);
    expect(luban.of(id).agent && luban.of(id).actor.starts_with("agent:dev")) << luban.of(id).actor;
    const auto busy = luban(words);
    expect(eq(busy.status, 125) && busy.err.contains(std::format("run {}", id))) << busy.err;
    expect(eq(luban({"stop", "--now", std::to_string(id)}).status, 0));
    expect(eq(luban(words).status, 0)) << "it is free again";
    expect(eq(luban({"agent", "rm", "dev"}).status, 0) && luban({"agent"}).out.empty());
}};

UTest Run__ARunGoesOnWithWhatItStarted{"Run.ARunGoesOnWithWhatItStarted", tag{"run"}, clause{"RUN-LEFT"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    auto words = agent("leave", {counter.string()});
    words.insert(words.begin(), {"run", "--"});
    const auto said = luban(words);
    expect(eq(said.status, 4)) << "the program's status, at once: " << said.err;
    const auto r = luban.of(1);
    if (r.state == State::ended) {
        // Nothing could keep it: it was ended, and this was said.
        expect(said.err.contains("was ended")) << said.err;
        expect(comes_to_stay(counter));
        return;
    }
    expect(said.err.contains("luban stop 1")) << said.err;
    expect(eq(r.state, State::running) && eq(r.ending->status, 4) && counts(counter));
    expect(eq(luban({"stop", "1"}).status, 0) && stays(counter));
    expect(eq(luban.of(1).state, State::ended) && eq(luban.of(1).ending->status, 4)) << "how its program ended stays known";
}};

UTest Run__ADetachedRunGoesOnByItself{"Run.ADetachedRunGoesOnByItself", tag{"run"}, clause{"RUN-DETACHED"}, [] {
    const Luban luban;
    const auto counter = luban.here / "counter";
    auto words = agent("count", {counter.string()});
    words.insert(words.begin(), {"run", "--detach", "--"});
    const auto said = luban(words);
    expect(eq(said.status, 0) && eq(said.out, "1\n")) << said.err;
    expect(fatal(counts(counter)));
    expect(luban.of(1).detached && eq(luban.of(1).state, State::running));
    std::ofstream{counter.string() + std::string{kEnough}} << ".";
    expect(ended(luban, 1) && eq(luban.of(1).ending->status, 0));
}};

UTest Run__WhatDecidedIsSaid{"Run.WhatDecidedIsSaid", tag{"run"}, clause{"RUN-DESCRIPTION"}, [] {
    const Luban luban;
    const auto name = fs::path{agent("exit", {}).front()}.stem().string();
    fs::create_directories(luban.home.programs());
    std::ofstream{luban.home.programs() / (name + ".toml")} << "agent = true\n";
    auto words = agent("exit", {"0"});
    words.insert(words.begin(), {"run", "--explain", "--"});
    const auto said = luban(words);
    expect(eq(said.status, 0) && said.out.contains(std::format("a new one  (programs/{}.toml)", name))) << said.out << said.err;
    expect(luban.runs(true).empty()) << "nothing was started";
    std::ofstream{luban.home.programs() / (name + ".toml")} << "agnet = true\n";
    words.erase(words.begin() + 1);
    const auto wrong = luban(words);
    expect(eq(wrong.status, 125) && wrong.err.contains("agnet")) << wrong.err;
    fs::remove(luban.home.programs() / (name + ".toml"));

    std::ofstream{luban.here / "work.toml"} << std::format("program = [\"{}\", \"--mtest-no-such\"]\nagent = true\n", agent("exit", {}).front());
    expect(eq(luban({"run", "--explain", "--from", "work.toml"}).status, 0));
}};

UTest Run__AManagerEndsWhenNothingIsLeft{"Run.AManagerEndsWhenNothingIsLeft", tag{"run"}, clause{"RUN-MANAGER"}, [] {
    const Luban luban;
    auto manager = luban.manager();
    expect(luban.runs(true).empty());
    const auto over = manager.wait_for(20s);
    expect(fatal(over.has_value() && over->has_value())) << "it still waits";
    expect(eq((*over)->shell_code(), 0));
    // A second one at the same name goes at once; the first goes on.
    auto one = luban.manager();
    const auto two = luban({"__manager"});
    expect(eq(two.status, 1));
    expect(luban.runs(true).empty());
}};
