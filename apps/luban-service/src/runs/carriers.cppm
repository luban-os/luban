// luban.service.runs.carriers: what carries a run: a supervisor with the run's program, on a terminal where it goes on by
// itself. The run is what is written down, its environment and its branches; its carrier goes when nothing is in hand and
// comes when something is, and another one may take its place while it goes on. Each is a term of the run, counted; what
// one of an earlier term says is not heard any more, so at no moment do two act.
//
// What goes from one to the next is content: what the program saves itself (openbus 13), or what it writes anyway and goes
// on with by its own arguments. Its permissions and its directories the next one gets as they are then.
export module luban.service.runs.carriers;

import std;
export import luban.service.runs.live_runs;
export import luban.ipc.terminal;
export import luban.run.events;
import mcpplibs.os.process;
import luban.xbus.handover;

export namespace luban {

// luban again, with other words and the streams of whoever asked, as a program of its own.
std::expected<mcpplibs::os::process::process, std::string> luban_again(const Home& home, std::vector<std::string> words, const Handles& streams,
                                                                       std::vector<std::pair<std::string, std::optional<std::string>>> variables = {});

class Carriers {
public:
    // What the rest of the manager does for it.
    struct Needs {
        std::function<bool(RunId)>                                                       attended;      // a person is at its terminal
        std::function<void(RunId)>                                                       open, close;   // the run's way to luban
        std::function<void(RunId, const Ending&)>                                        finish;        // under the board's lock
        std::function<void(Weight, std::string_view kind, RunId, std::string what)>      happened;
        std::function<void(std::function<void()>)>                                       later;
    };
    Carriers(Board& board, Gate& gate, Needs needs) : board_(board), gate_(gate), needs_(std::move(needs)) {}

    // Starts one for a run that is written down. `streams`: of whoever waits for it.
    std::expected<void, Problems> start(RunId id, std::uint64_t term, TerminalSize size, const Handles& streams = {});
    // The run needs none until it is woken, with `arguments` or those it goes on with. Woken where it does not sleep, it is
    // there already.
    // `to_move`: it goes on at another node, by its session where it has one.
    std::expected<void, Problems> sleep(RunId id, bool to_move = false);
    std::expected<void, Problems> wake(RunId id, std::vector<std::string> arguments, std::vector<std::string> variables, TerminalSize size);
    // Another one takes the place of the one there is, with the program as it is now. Where that comes to nothing, the one
    // there is goes on, and nothing has happened.
    std::expected<void, Problems> renew(RunId id, std::vector<std::string> variables, TerminalSize size);

    // A supervisor says that its program has ended and the run has not.
    void left(RunId id, std::uint64_t term);
    // One ended without a word, or never began: whether the run is what it was without it. Under the board's lock.
    bool goes_on_without(RunId id, const Ending& ending);
    // By which supervisors there are: what a manager before this one was in the middle of is brought to an end.
    void look(const std::set<std::string>& supervisors);
    // Under the board's lock: whether it is of one that carries the run or is about to.
    static bool is_of(const Record& record, std::uint64_t term) { return term == record.term || (record.next != 0 && term == record.next); }
    // What its program saved goes, but for what is called so.
    void forget_saved(RunId id, const std::string& but = {}) const;

private:
    // For as long as it is there this program is in the middle of something about a run.
    class Moves {
    public:
        Moves(Carriers& of, RunId id) : of_(of), id_(id) {
            const std::scoped_lock held{of_.board_.lock};
            ++of_.moving_[id_];
        }
        ~Moves() {
            const std::scoped_lock held{of_.board_.lock};
            if (--of_.moving_[id_] == 0) of_.moving_.erase(id_);
        }
        Moves(const Moves&)            = delete;
        Moves& operator=(const Moves&) = delete;

    private:
        Carriers& of_;
        RunId     id_;
    };
    struct Goes {    // how its program goes on
        std::optional<xbus::Handover> itself;
    };
    std::expected<Goes, Problems> how_it_goes_on(const Record& record, bool to_move = false);
    std::expected<void, Problems> in_its_place(RunId id, const std::vector<std::string>& variables, TerminalSize size);
    std::optional<xbus::Handover> one_that(RunId id, xbus::Handover::State state, const std::string& but = {}) const;
    std::expected<void, Problems> save(RunId id, const xbus::Handover& with, std::uint64_t for_term);
    std::expected<void, Problems> leaves(RunId id, std::uint64_t term, bool asked);
    std::expected<void, Problems> tell(RunId id, std::uint64_t term, std::string_view what, bool* unheard = nullptr) const;
    std::optional<xbus::Handover::State> state_of(const xbus::Handover& it, const std::function<bool()>& holds) const;
    void                          goes_on(RunId id) const;
    void                          sleeps(RunId id);
    void                          takes_its_place(RunId id);
    void                          begins(RunId id, std::uint64_t term);
    void                          call_off(RunId id, std::uint64_t next);
    void                          stays_after_all(RunId id, std::uint64_t term);
    void                          until_settled(RunId id) const;
    bool                          is_moving(RunId id) const;
    std::optional<Record>         find(RunId id) const;

    Board&          board_;
    Gate&           gate_;
    Needs           needs_;
    Turns           turns_;     // what is done about one run is done one thing after another
    // By the board's lock: whose carriers this program is in the middle of changing. What another one before it was in the
    // middle of is nobody's, and is seen to by the look.
    std::map<RunId, int> moving_;
};

}  // namespace luban

module :private;

import luban.home.programs;
import luban.ipc.client;
import luban.run.usage;
import luban.secrets.unsaid;
import luban.subos.core;
import luban.xbus.node;
import openbus;
import openkal.types;
import mcpplibs.os.channel;
import mcpplibs.os.env;

namespace luban {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

namespace {

constexpr auto        kSaves    = 30s;     // what a program is given to write down what it holds
constexpr auto        kRests    = 90s;     // for how long one waits for the next: then it goes on by itself (openbus 13.5)
constexpr auto        kEnds     = 10s;     // between asking a program to end and ending it
constexpr auto        kGone     = 5s;      // for the last of its programs to be gone
constexpr auto        kReads    = 30s;     // what the next one is given until it has read that
constexpr auto        kMeets    = 10s;     // what each is given until it has met a bus that took another's place
constexpr auto        kStarting = 2s;      // a run has a place among those that are started for so long
constexpr std::size_t kLast     = 4000;    // bytes of what it wrote on its terminal last

std::string of(RunId id) { return std::format("run {}", id); }
std::string saved_for(std::uint64_t term) { return std::format("saved-{}", term); }

Ending slept() { return {How::terminated, 0, {}}; }

// Nothing is left of what carried it, as far as this system tells that by a reference.
bool is_empty(const Record& r) { return !r.reference.empty() && subos::observe(r.reference).value_or(subos::Seen::unknown) == subos::Seen::empty; }

bool until(std::chrono::milliseconds most, const std::function<bool()>& holds) {
    for (const auto end = Clock::now() + most; !holds(); std::this_thread::sleep_for(5ms))
        if (Clock::now() > end) return false;
    return true;
}

}  // namespace

std::expected<os::process::process, std::string> luban_again(const Home& home, std::vector<std::string> words, const Handles& streams,
                                                             std::vector<std::pair<std::string, std::optional<std::string>>> variables) {
    const auto command = command_of(Part::luban, std::move(words));
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.cwd = home.root;
    how.in = how.out = how.err = os::process::stdio::null;
    std::vector<os::channel::stream> given;
    for (const auto& s : streams) given.push_back(os::channel::stream::view(static_cast<std::uintptr_t>(s.value())));
    const os::channel::stream** const slots[] = {&how.in_stream, &how.out_stream, &how.err_stream};
    for (std::size_t i = 0; i < given.size() && i < std::size(slots); ++i) *slots[i] = &given[i];
    how.own_unit = true;
    how.env      = std::move(variables);
    auto started = os::process::process::spawn(how);
    if (!started) return std::unexpected(started.error().message());
    return std::move(*started);
}

std::optional<Record> Carriers::find(RunId id) const {
    const std::scoped_lock held{board_.lock};
    const auto* r = board_.table.find(id);
    return r ? std::optional{*r} : std::nullopt;
}

// ── one that comes ───────────────────────────────────────────────────

std::expected<void, Problems> Carriers::start(RunId id, std::uint64_t term, TerminalSize size, const Handles& streams) {
    std::shared_ptr<std::atomic<bool>> there;
    bool detached = false;
    const auto its = [&]() -> Held& { return board_.held[id].of(term, *board_.table.find(id)); };
    {
        const std::scoped_lock held{board_.lock};
        detached = board_.table.find(id)->detached;
        there    = its().begun;
    }
    const std::vector<std::string> supervisor {"__supervise", std::to_string(id), std::to_string(term)};
    std::expected<os::process::process, std::string> started = std::unexpected(std::string{});
    if (detached) {
        started = start_on_a_terminal(board_.home, terminal_of(id, term), size, command_of(Part::luban, supervisor));
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (started) {
            if (!r->terminal) board_.change(id, [](Record& r) { r.terminal = true; });
            // Whoever comes to it later has a terminal of its own kind; one that says nothing of it is one of these.
            auto& v = its().variables;
            if (std::ranges::none_of(v, [](const std::string& one) { return one.starts_with("TERM=") && one != "TERM=dumb" && one != "TERM="; })) {
                std::erase_if(v, [](const std::string& one) { return one.starts_with("TERM="); });
                v.push_back("TERM=xterm-256color");
            }
        } else if (r->tried) {
            // Its supervisor had begun, and is told of no other. Nobody here sees whether it is there.
            its().not_seen();
            return refused("its terminal", started.error());
        } else {
            board_.change(id, [&](Record& r) { r.notes.push_back({"the terminal", std::format("is none: {}; what the run writes is not kept", started.error()), {}}); });
        }
    }
    if (!started) started = luban_again(board_.home, supervisor, streams);
    if (!started) return refused("its supervisor", std::format("cannot be started: {}", started.error()));
    // Waited for so that nothing of it is left; what it has to say it says itself.
    std::thread([there, p = std::move(*started)]() mutable {
        static_cast<void>(p.wait());
        if (there) *there = false;
    }).detach();
    return {};
}

std::expected<void, Problems> Carriers::wake(RunId id, std::vector<std::string> arguments, std::vector<std::string> variables, TerminalSize size) {
    const Turns::Turn turn{turns_, of(id)};
    {
        const auto r = find(id);
        if (!r) return refused(of(id), "is not there");
        if (r->away) return refused(of(id), r->away->settled ? std::format("goes on at {}, as run {} there", r->away->called, r->away->run) : "is on its way to another node", r->away->settled ? std::format("luban move {}:{}", r->away->called, r->away->run) : std::string{});
        if (r->came && !r->came->settled) return refused(of(id), std::format("came from {}, and that it goes on here is still to be said there", r->came->called));
        if (r->carried()) return {};
        if (r->state != State::asleep) return refused(of(id), std::format("has {}", name_of(r->state)), std::format("luban show {}", id));
    }
    const Moves   moves{*this, id};
    auto          place = gate_.enter();
    std::uint64_t term  = 0;
    {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (!r || r->state != State::asleep) return refused(of(id), "was stopped");
        if (variables.empty()) variables = os::env::variables();
        board_.change(id, [&](Record& r) {
            r.happen(Happened::woken);
            if (r.wakes != 0) --r.wakes;    // until whatever carries it says that it is there
            r.term = r.given = r.coming();
            if (r.saved.empty()) r.arguments = !arguments.empty() ? std::move(arguments) : r.again;
        });
        term    = r->term;
        auto& h = board_.held[id];
        h.anew();
        h.variables   = std::move(variables);
        h.place       = std::move(place);
        h.place_until = Clock::now() + kStarting;
    }
    needs_.open(id);
    if (auto started = start(id, term, size); !started) {
        const std::scoped_lock held{board_.lock};
        sleeps(id);
        return started;
    }
    if (const auto r = find(id); r && !r->saved.empty()) needs_.later([this, id, term] { begins(id, term); });
    return {};
}

// One that was given what was saved acts once it is told that it is the only one.
void Carriers::begins(RunId id, std::uint64_t term) {
    const Moves moves{*this, id};
    std::optional<xbus::Handover> it;
    bool acts = false;    // it was told so already
    const auto is_its = [&] {
        const auto r = find(id);
        return r && r->term == term && r->carried();
    };
    // Nobody waits for ever: what neither reads that nor ends is not the run.
    static_cast<void>(until(kUnspoken + kReads, [&] {
        return !is_its() || (it = one_that(id, xbus::Handover::State::waits)).has_value() || (acts = one_that(id, xbus::Handover::State::acts).has_value());
    }));
    if (!is_its()) return;
    std::expected<void, std::string> begun = std::unexpected(std::string{"it did not say that it has read what was saved"});
    // One whose answer was lost acts, and what was saved is not to be gone on from a second time. Of one that nobody meets again it is not
    // known: the look comes back to it.
    for (const auto end = Clock::now() + kMeets; it && !acts;) {
        if (begun = it->begin(term); begun) break;
        const auto is = state_of(*it, is_its);
        if (!is) return;
        acts = *is == xbus::Handover::State::acts;
        if (Clock::now() > end) break;
    }
    if (acts) begun = {};
    {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (!r || r->term != term || !r->carried()) return;
        if (begun) {
            board_.change(id, [](Record& r) { r.saved.clear(); });
            board_.note(luban::journal::Kind::Lifecycle, "goes on", *r, {{"term", term}});
        }
    }
    if (begun) return forget_saved(id);
    needs_.happened(Weight::soon, "wake failed", id, std::format("run {} did not go on from what it had saved, and sleeps again: {}", id, begun.error()));
    static_cast<void>(tell(id, term, "go"));
}

// ── one that goes ────────────────────────────────────────────────────

// WHAT IT WAS ASKED MAY BE DONE, AND THE ANSWER LOST WITH THE BUS. Which of the two it is it says itself, when it has met the next bus.
// Nothing: it said nothing for as long as `holds` did.
std::optional<xbus::Handover::State> Carriers::state_of(const xbus::Handover& it, const std::function<bool()>& holds) const {
    std::optional<xbus::Handover::State> is;
    static_cast<void>(until(kMeets, [&] {
        if (const auto about = it.about()) is = about->state;
        return is || !holds();
    }));
    return is;
}

// Its program, which rests, goes on. It may not have met the bus yet either, and rests for long where nobody tells it.
void Carriers::goes_on(RunId id) const {
    static_cast<void>(until(kMeets, [&] {
        const auto r = find(id);
        return !r || !r->carried() || std::ranges::any_of(xbus::Handover::among(board_.node, std::format("run/{}/**", id)), [](const xbus::Handover& it) {
            const auto about = it.about();
            return about && about->state != xbus::Handover::State::waits && it.resume();
        });
    }));
}

std::optional<xbus::Handover> Carriers::one_that(RunId id, xbus::Handover::State state, const std::string& but) const {
    for (auto& one : xbus::Handover::among(board_.node, std::format("run/{}/**", id)))
        if (one.path() != but)
            if (const auto about = one.about(); about && about->state == state) return std::move(one);
    return std::nullopt;
}

std::expected<Carriers::Goes, Problems> Carriers::how_it_goes_on(const Record& r, bool to_move) {
    if (r.state != State::running) return refused(of(r.id), std::format("is {}", name_of(r.state)), r.state == State::paused ? std::format("luban resume {}", r.id) : std::string{});
    if (!r.detached || !r.terminal) return refused(of(r.id), "is waited for where it was started, and goes with whoever waits", "luban run --detach");
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& other : board_.table.all() | std::views::values)
            if (other.carried() && (other.parent == r.id || other.shares == r.id)) return refused(of(r.id), std::format("has run {} at work in it", other.id), std::format("luban wait {}", other.id));
    }
    // In a machine what is saved is not where the next one finds it.
    if (r.environment.kernel == subos::Kernel::outer) {
        std::vector<xbus::Handover> all;
        for (auto& one : xbus::Handover::among(board_.node, std::format("run/{}/**", r.id)))
            if (const auto about = one.about(); about && about->state == xbus::Handover::State::acts) all.push_back(std::move(one));
        if (all.size() > 1) return refused(of(r.id), std::format("has {} programs that each go on by themselves, and which of them it is cannot be told", all.size()));
        if (!all.empty()) return Goes{std::move(all.front())};
    }
    if (r.again.empty() && !(to_move && !r.resume.empty() && !r.sessions.empty()))
        return refused(of(r.id), "cannot go on where it was: its program neither says how it is started again nor saves what it holds itself",
                       std::format("`again` in programs/{}.toml: the words it is started with to go on", called(r.path)));
    return Goes{};
}

std::expected<void, Problems> Carriers::save(RunId id, const xbus::Handover& with, std::uint64_t for_term) {
    const auto name = saved_for(for_term);
    const auto into = board_.home.door(id) / name;
    std::error_code ec;
    std::filesystem::remove_all(into, ec);
    std::filesystem::create_directories(into, ec);
    if (ec) return refused(into.string(), std::format("cannot be made: {}", ec.message()));
    std::string seen;
    {
        const std::scoped_lock held{board_.lock};
        const auto& places = board_.table.find(id)->environment.places;
        const auto  door   = std::ranges::find(places, std::string_view{"luban:door"}, &subos::Place::from);
        const auto* r      = board_.table.find(id);
        const auto  at     = door == places.end() ? plain(board_.home.door(id).string()) : door->at;
        const auto  where  = r->elsewhere.find(at);
        seen = where == r->elsewhere.end() ? at : where->second;
    }
    const auto now   = std::chrono::system_clock::now();
    const auto saved = with.save(std::filesystem::path{seen} / name, now + kSaves, now + kRests);
    const auto there = [&] { const auto r = find(id); return r && r->carried(); };
    if (saved || state_of(with, there) == xbus::Handover::State::rests) return {};    // it rests once it has saved
    std::filesystem::remove_all(into, ec);
    return refused(of(id), std::format("does not stop now: {}", saved.error()));
}

// `unheard`: there is no such supervisor, or it has not met this bus yet. Of any other failure nobody knows whether it heard it.
std::expected<void, Problems> Carriers::tell(RunId id, std::uint64_t term, std::string_view what, bool* unheard) const {
    const auto said = board_.node->call(supervisor_of(id, term), Json{{"do", what}}.dump(), 10s);
    if (unheard) *unheard = !said && said.error().code == openbus::ErrorCode::not_found;
    if (!said) return refused(of(id), "has no supervisor that answers");
    return answer_of(*said | std::views::join | std::ranges::to<std::string>()).transform([](const Json&) {});
}

// What a manager before this one was in the middle of is brought to an end by the look, before anything else is begun.
void Carriers::until_settled(RunId id) const {
    static_cast<void>(until(kReads, [&] {
        const auto r = find(id);
        return !r || !r->carried() || (r->next == 0 && !r->lies_down && r->saved.empty() && !is_moving(id));
    }));
}

bool Carriers::is_moving(RunId id) const {
    const std::scoped_lock held{board_.lock};
    return moving_.contains(id);
}

// Its program ends, by itself where it is `asked`, and the run goes on. That it does is written down before it is told: whoever
// comes after this manager then sees to it that it goes, and does not call that off.
std::expected<void, Problems> Carriers::leaves(RunId id, std::uint64_t term, bool asked) {
    const auto gone = [&] {
        const auto r = find(id);
        return !r || !r->carried() || r->term != term;
    };
    // One that ended by itself meanwhile answers nobody. A program is asked to leave once: a second time may mean more to it.
    std::expected<void, Problems> told;
    bool                          unheard = false;
    static_cast<void>(until(kGone, [&] { return (told = tell(id, term, asked ? "leave" : "go", &unheard)).has_value() || (asked && !unheard) || gone(); }));
    if (!told && (unheard || !asked)) return gone() ? std::expected<void, Problems>{} : told;
    if (asked && !until(kEnds, gone)) static_cast<void>(tell(id, term, "go"));
    if (until(kGone + 2s, gone)) return {};
    return refused(of(id), "still has a program, or cannot be told to have none");
}

std::expected<void, Problems> Carriers::sleep(RunId id, bool to_move) {
    const Turns::Turn turn{turns_, of(id)};
    until_settled(id);
    const Moves moves{*this, id};
    const auto r = find(id);
    if (!r) return refused(of(id), "is not there");
    if (r->state == State::asleep) return {};
    if (needs_.attended(id)) return refused(of(id), "has somebody at its terminal", "Ctrl-\\ leaves it");
    const auto how = how_it_goes_on(*r, to_move);
    if (!how) return std::unexpected(how.error());
    if (how->itself)
        if (auto saved = save(id, *how->itself, r->coming()); !saved) return saved;
    {
        const std::scoped_lock held{board_.lock};
        const auto* is = board_.table.find(id);
        if (!is || is->state != State::running || is->term != r->term) return refused(of(id), "was stopped meanwhile");
        board_.change(id, [&](Record& r) {
            r.lies_down = true;
            if (how->itself) r.saved = saved_for(r.coming());
        });
    }
    if (auto left = leaves(id, r->term, !how->itself); !left) return stays_after_all(id, r->term), left;
    const auto is = find(id);
    if (is && is->state == State::asleep) return {};
    return refused(of(id), "was stopped meanwhile");
}

// Under the board's lock: nothing carries it any more, and it is what it was.
void Carriers::sleeps(RunId id) {
    const auto* r = board_.table.find(id);
    if (!r || !r->carried()) return;
    const auto term = r->term;
    board_.change(id, [&](Record& r) {
        r.before_this = r.carried(now());
        r.happen(Happened::slept);
        r.since = 0, r.next = 0;
        r.lies_down = r.tried = r.still = false;
        r.reference.clear(), r.belonging.clear();
        r.ending.reset();
    });
    std::error_code ignored;
    std::filesystem::remove(board_.home.ending(id), ignored);
    if (const auto it = board_.held.find(id); it != board_.held.end()) {
        auto& h = it->second;
        h.anew();
        h.begun.reset();
        for (auto& call : std::exchange(h.starting, {})) answer_call(call, to_json(*r));
        std::erase_if(h.waiting, [](const xbus::Call& c) { return c.cancelled(); });
        if (h.waiting.empty()) board_.held.erase(it);
    }
    board_.note(luban::journal::Kind::Lifecycle, "sleeps", *r, {{"term", term}});
    needs_.later([this, id, term, terminal = r->terminal] {
        if (terminal) static_cast<void>(write_passing(board_.home.last(id), without_secrets(board_.home, written_last(*board_.node, terminal_of(id, term), kLast))));
        const auto r = find(id);
        if (r && r->state == State::asleep) needs_.close(id);
    });
}

// It was told to go and did not: it goes on with what it holds, and nobody comes in its place.
void Carriers::stays_after_all(RunId id, std::uint64_t term) {
    std::uint64_t next  = 0;
    bool          rests = false;
    {
        const std::scoped_lock held{board_.lock};
        const auto* is = board_.table.find(id);
        if (!is || !is->carried() || is->term != term) return;
        next  = is->next;
        rests = !is->saved.empty();
        board_.change(id, [&](Record& r) {
            r.lies_down = false;
            if (next == 0) r.saved.clear();
        });
    }
    if (next != 0) call_off(id, next);
    if (rests) goes_on(id);
}

void Carriers::left(RunId id, std::uint64_t term) {
    std::optional<subos::Unit> unit;
    {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (!r || !r->carried() || r->term != term) return;
        if (const auto it = board_.held.find(id); it != board_.held.end()) unit = it->second.unit;
    }
    // Before anybody else begins, nothing of it is left. A program that will not go is not taken for one that did.
    if (unit && !until(kGone, [&] { return unit->empty(); })) {
        const std::scoped_lock held{board_.lock};
        board_.change(id, [](Record& r) { r.happen(Happened::not_told); });
        return needs_.happened(Weight::now, "run lost", id, std::format("run {} did not go: a program of it is left", id));
    }
    bool next = false;
    {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (!r || !r->carried() || r->term != term) return;
        if (r->stopped) return needs_.finish(id, slept());
        next = r->next != 0;
        if (next) takes_its_place(id);
        else sleeps(id);
    }
    if (next) needs_.later([this, id, term = find(id)->term] { begins(id, term); });
}

bool Carriers::goes_on_without(RunId id, const Ending& ending) {
    const auto* r = board_.table.find(id);
    if (!r || r->stopped || !r->carried()) return false;
    // It was lying down; or it was woken and did not come to where it was.
    const bool woken = (r->term > 1 && ending.how == How::refused) || !r->saved.empty();
    if (!r->lies_down && !woken) return false;
    const auto it    = board_.held.find(id);
    const bool begun = it != board_.held.end() && it->second.next;
    // The next one is there already, and has read what was saved or is about to.
    if (r->next != 0 && begun && it->second.next->supervised) {
        takes_its_place(id);
        needs_.later([this, id, term = board_.table.find(id)->term] { begins(id, term); });
        return true;
    }
    // Whoever renews it here wakes it then. The one another manager began has not come, and nobody does.
    // So does one that is woken again, for whoever woke it was gone before it was there (luban.service.runs.moving).
    if ((!r->lies_down || (r->next != 0 && !begun)) && r->wakes == 0) {
        std::string why = ending.how == How::returned ? std::format("its program returned {}", ending.status) : std::string{name_of(ending.how)};
        for (const auto& p : ending.why) why += std::format("; {} {}", p.where, p.what);
        needs_.happened(Weight::soon, "wake failed", id, std::format("run {} could not be woken, and sleeps still: {}", id, why));
    }
    sleeps(id);
    return true;
}

// ── one in the place of another ──────────────────────────────────────

std::expected<void, Problems> Carriers::renew(RunId id, std::vector<std::string> variables, TerminalSize size) {
    auto done = in_its_place(id, variables, size);
    // The first ended by itself with what it holds saved: the run is there without it.
    if (const auto r = done ? std::nullopt : find(id); r && r->state == State::asleep && !r->saved.empty()) return wake(id, {}, std::move(variables), size);
    return done;
}

std::expected<void, Problems> Carriers::in_its_place(RunId id, const std::vector<std::string>& variables, TerminalSize size) {
    {
        until_settled(id);
        const auto r = find(id);
        if (!r) return refused(of(id), "is not there");
        const auto how = how_it_goes_on(*r);
        if (!how) return std::unexpected(how.error());
        // One that goes on by its arguments writes to one place: the first has ended before the next begins.
        if (!how->itself) return sleep(id).and_then([&] { return wake(id, {}, variables, size); });
    }
    const Turns::Turn turn{turns_, of(id)};
    until_settled(id);
    const Moves moves{*this, id};
    const auto r = find(id);
    const auto how = r ? how_it_goes_on(*r) : std::unexpected(Problems{{of(id), "is not there", {}}});
    if (!how) return std::unexpected(how.error());
    if (!how->itself) return refused(of(id), "does not go on by itself any more");
    const auto next = r->coming();
    if (auto saved = save(id, *how->itself, next); !saved) return saved;
    {
        const std::scoped_lock held{board_.lock};
        const auto* is = board_.table.find(id);
        if (!is || is->state != State::running || is->term != r->term) return refused(of(id), "was stopped meanwhile");
        board_.change(id, [&](Record& r) { r.next = r.given = next, r.saved = saved_for(next); });
        auto& h = board_.held[id].next = std::make_shared<Held>();
        h->anew();
        h->variables = variables.empty() ? os::env::variables() : variables;
    }
    const auto back = [&](Problems why) -> std::expected<void, Problems> {
        call_off(id, next);
        goes_on(id);
        return std::unexpected(std::move(why));
    };
    if (auto started = start(id, next, size); !started) return back(started.error());
    // It has read what was saved, or has ended, or takes too long.
    std::optional<xbus::Handover> reads;
    std::optional<Problems>       refused_;
    bool                          has_it = false;    // the first ended by itself, and the run is the next one's already
    until(kUnspoken + kReads, [&] {
        {
            const std::scoped_lock held{board_.lock};
            if (const auto* is = board_.table.find(id); is && is->carried() && is->term == next) return has_it = true;
            const auto it = board_.held.find(id);
            if (it == board_.held.end() || !it->second.next) return refused_ = Problems{{of(id), "was stopped meanwhile", {}}}, true;
            if (const auto& h = *it->second.next; !h.refused.empty() || (h.begun && !*h.begun))
                return refused_ = !h.refused.empty() ? h.refused : Problems{{"the next one", "ended before it had read what was saved", {}}}, true;
        }
        reads = one_that(id, xbus::Handover::State::waits, how->itself->path());
        return reads.has_value();
    });
    if (refused_) return back(std::move(*refused_));
    if (!reads && !has_it) return back({{"the next one", "did not say that it has read what was saved", {}}});
    // From here on nothing goes back: the first one ends, and the next is told so.
    {
        const std::scoped_lock held{board_.lock};
        if (const auto* is = board_.table.find(id); is && is->carried() && is->term == r->term && is->next == next) board_.change(id, [](Record& r) { r.lies_down = true; });
    }
    if (auto left = has_it ? std::expected<void, Problems>{} : leaves(id, r->term, false); !left) return stays_after_all(id, r->term), left;
    until(kReads, [&] { const auto is = find(id); return !is || !is->carried() || is->saved.empty(); });
    const auto is = find(id);
    if (is && is->term == next && is->carried() && is->saved.empty()) return {};
    return refused(of(id), is && is->state == State::asleep ? "did not go on from what it had saved, and sleeps" : "was stopped meanwhile", std::format("luban show {}", id));
}

// Under the board's lock: the first has ended.
void Carriers::takes_its_place(RunId id) {
    auto& h    = board_.held[id];
    auto  next = std::exchange(h.next, nullptr);
    const auto* r = board_.table.find(id);
    if (r->terminal) needs_.later([this, id, term = r->term] { static_cast<void>(write_passing(board_.home.last(id), without_secrets(board_.home, written_last(*board_.node, terminal_of(id, term), kLast)))); });
    board_.change(id, [&](Record& r) {
        r.before_this = r.carried(now());
        r.term        = std::exchange(r.next, 0);
        r.since       = next ? next->started : now();
        // Of one that a manager before this one began, and that has not said yet what it holds, nothing is known: it says so.
        r.reference = next ? next->reference : "";
        r.belonging = next ? next->belonging : "";
        r.lies_down = false;
        r.ending.reset();    // it was that of the first
    });
    h.unit.reset();
    if (next) {
        if (next->unit) h.unit.emplace(std::move(*next->unit));
        h.begun      = std::move(next->begun);
        h.supervised = next->supervised;
        h.patience   = next->patience;
        h.variables.clear();
    }
    board_.note(luban::journal::Kind::Lifecycle, "carried on", *r, {{"term", r->term}});
}

// The next one is ended, and what was saved for it dropped. That it is not to come is written down before it is told: one that has
// the run already, for the first ended by itself, is not the next any more, and is let be.
void Carriers::call_off(RunId id, std::uint64_t next) {
    std::shared_ptr<Held> it;
    {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (!r || r->next != next) return;
        board_.change(id, [](Record& r) { r.next = 0, r.saved.clear(); });
        if (const auto h = board_.held.find(id); h != board_.held.end()) it = std::exchange(h->second.next, nullptr);
    }
    static_cast<void>(tell(id, next, "end"));
    if (it && it->unit) static_cast<void>(it->unit->stop());
    forget_saved(id);
}

void Carriers::forget_saved(RunId id, const std::string& but) const {
    std::error_code ignored;
    for (std::filesystem::directory_iterator it {board_.home.door(id), ignored}, end; !ignored && it != end; it.increment(ignored))
        if (const auto name = it->path().filename().string(); name.starts_with("saved-") && name != but) {
            std::error_code none;
            std::filesystem::remove_all(it->path(), none);
        }
}

void Carriers::look(const std::set<std::string>& supervisors) {
    struct Between { RunId id; std::uint64_t term, next; bool first, second, goes, asked; };
    std::vector<Between> all;
    {
        const std::scoped_lock held{board_.lock};
        const auto there = [&](RunId id, std::uint64_t term) { return supervisors.contains(std::format("{}/{}", board_.node->root(), supervisor_of(id, term))); };
        for (const auto& [id, r] : board_.table.all())
            if (r.carried() && (r.next != 0 || r.lies_down || !r.saved.empty()) && !moving_.contains(id)) all.push_back({id, r.term, r.next, there(id, r.term), there(id, r.next), r.lies_down, r.saved.empty()});
    }
    for (const auto& one : all) {
        // Whether it was told to go, nobody knows; that it goes was settled. Its supervisor says when it did.
        if (one.first && one.goes) {
            needs_.later([this, one] {
                const Moves moves{*this, one.id};
                if (const auto r = find(one.id); !r || !r->carried() || r->term != one.term || !r->lies_down) return;
                if (!leaves(one.id, one.term, one.asked)) stays_after_all(one.id, one.term);
            });
            continue;
        }
        if (one.next == 0) {
            if (!one.first || one.goes) continue;
            {
                const std::scoped_lock held{board_.lock};
                const auto* r = board_.table.find(one.id);
                if (!r || !r->carried() || r->term != one.term || r->state == State::preparing) continue;
            }
            needs_.later([this, one] { begins(one.id, one.term); });    // it was given what was saved, and nobody told it to begin
            continue;
        }
        // The first one is there: it goes on, by itself where nobody tells it. One whose supervisor is about to say that it ended does not.
        if (one.first) {
            needs_.later([this, one] {
                const Moves moves{*this, one.id};
                {
                    const std::scoped_lock held{board_.lock};
                    const auto* r = board_.table.find(one.id);
                    if (!r || r->term != one.term || r->next != one.next || is_empty(*r)) return;
                }
                call_off(one.id, one.next);
                goes_on(one.id);
            });
            continue;
        }
        if (!one.second) continue;    // neither: what is found of it is found by the look at the runs
        {
            const std::scoped_lock held{board_.lock};
            const auto* r = board_.table.find(one.id);
            if (!r || !r->carried() || r->term != one.term || r->next != one.next) continue;
            if (!r->reference.empty() && !is_empty(*r)) continue;    // something of it is left, or that cannot be told
            takes_its_place(one.id);
        }
        begins(one.id, one.next);
    }
}

}  // namespace luban
