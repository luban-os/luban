// luban.run.record: a run as it is written down -- who, what, in which environment, how it stands -- and the
// only ways its state changes. Data: nothing is opened, started or written here.
export module luban.run.record;

import std;
export import luban.home.terms;
export import luban.run.host;
export import luban.subos.core.environment;

export namespace luban {

enum class State : std::uint8_t {
    preparing,    // its environment is put together; nothing has started
    running,      // it has a program
    paused,       // its programs are held still
    asleep,       // it is what it was, and nothing carries it: it has no program until it is woken
    stopping,     // it was asked to end, and starts nothing new
    ended,        // it has no program left
    lost          // whether it has one cannot be told; never to be taken for ended
};

enum class Happened : std::uint8_t { started, paused, resumed, slept, woken, stop_asked, ended, not_told, found };

enum class How : std::uint8_t {
    returned,      // its program ended itself, with a status
    terminated,    // its program was ended
    memory,        // it passed its limit
    time,
    refused,       // nothing was started; `why` says why not
    not_known      // it has ended, and whoever waited for its program is gone
};

// What whoever waits for a run is told where it has no status of its own: nothing was started, or how it ended is
// not known; the file cannot be started; there is none; it was ended with the run it was started in.
inline constexpr int kFailed = 125, kNotStarted = 126, kNotFound = 127, kWentWithTheRun = 137;

struct Ending {
    How      how { How::not_known };
    int      status { 0 };
    Problems why;
};

// A directory the run works on a branch of. The branch is called after the run.
struct Branch {
    std::string                  at;         // the directory
    std::string                  began;      // the version it was made from; empty: it is not made yet
    std::optional<std::uint64_t> changed;    // how many names differed when the run's program had ended
    std::vector<std::string>     marked;     // files that were given to it with marks in place of the secrets in them
    bool operator==(const Branch&) const = default;
};

// What became of the changes on a run's branches.
enum class Outcome : std::uint8_t {
    undecided,    // they wait for whoever asked for the run
    none,         // there were none, and the branches are gone
    taken,
    dropped
};

// How what was taken into a person's directory goes back: where names of git's were before it, and where it put them. What the
// directory held before and after is kept with its history, beneath names of the run's (luban.service.versions).
struct Undo {
    // A branch, a tag or `HEAD`, which is at a commit or at the name of a branch; `refs/stash`, of which `to` is one of many;
    // `.git`, where the run made the repository. `from` empty: it was not there.
    struct Name {
        std::string at;    // the repository's working tree, as whoever took finds it
        std::string name, from, to;
        bool operator==(const Name&) const = default;
    };
    std::vector<Name> names;
    std::int64_t      until { 0 };    // milliseconds since 1970; 0: what was written is not all of it yet
    // With what a second taking moves, where the first was ended on its way: what that had moved goes back to where it was before
    // both, and what its person moved between the two to where they had it.
    void add(const std::vector<Name>& more);
};

// One that starts another program: the run's, or the one before it. Or a kernel the environment has to have for that; that is
// asked for, and of a run that is there its environment says it.
struct Through {
    std::string              name;       // the runner's
    std::vector<std::string> command;    // its file, and its own arguments
    std::string              kernel {};  // or `linux`
    bool operator==(const Through&) const = default;
};
// A program as the kernel is asked for it.
struct Started {
    std::string              path;
    std::vector<std::string> arguments;    // the first is its name
};
// The program at `path` by those it is started through, its own runner first.
Started started_through(std::span<const Through> through, const std::string& path, const std::vector<std::string>& arguments);

// Where a machine is among those it is on a network with (luban.environment.links): the link, which is empty while it is on none; and
// the name and the address by which the others there find it.
struct On_a_link {
    std::string link, as, address;
    bool operator==(const On_a_link&) const = default;
};

// Of a run that is the engine of an action flow (openas 10): the flow's name, the SHA-256 of its code, and how far it goes at most.
struct Flow_of_a_run {
    std::string              name;
    std::vector<std::string> may;
    bool operator==(const Flow_of_a_run&) const = default;
};

// A run that moves between nodes of its owner (luban.service.runs.moving) is one run and has a number at each of them.
struct Moved {
    std::string node, called;         // which node, and what its owner calls it
    RunId       run { 0 };            // its number there; 0: it has none yet
    std::string way;                  // the word of this one move, which both nodes know it by
    bool        settled { false };    // which of the two goes on is known
    bool        woke { false };       // it was carried before, and goes on here where nothing comes of the move
    bool operator==(const Moved&) const = default;
};

// What the other node of a move is still to be told: that the run is its own now, or that nothing came of it.
struct Owed {
    std::string node, way;
    bool        goes { false };
    bool operator==(const Owed&) const = default;
};

struct Record {
    RunId                    id { 0 };
    std::optional<RunId>     parent;       // the run whose program asked for this one
    std::string              actor;        // who does it and for whom, as openas writes it
    std::string              once;         // the word of whoever asked, by which the same question is known again
    std::optional<RunId>     beside;       // the run that asked for it, where it is not beneath that one but beside it
    bool                     on_the_host { false };    // a command of the host's, for the run it is beside, with which it ends (luban.run.host)
    std::string              visits;       // the node it was asked for from, where that is another of the owner's (luban.service.nodes.visits)
    std::vector<std::string> may;          // what whoever started it passed on of what they may, without the actor
    bool                     stopped { false };    // somebody asked it to end
    bool                     agent { false };
    std::string              path;         // the program, named as its environment finds it
    std::vector<std::string> arguments;    // the first is the name it is told it has
    std::vector<Through>     through;      // what starts it, where this system does not; its own runner first
    std::string              work;         // the directory it starts in
    std::string              files;        // `original` or `branch`
    std::vector<std::string> hide_secrets_in;    // of its branches: files and directories whose secrets are given as marks
    bool                     detached { false };
    bool                     terminal { false };    // it has one of its own, which is left and joined again
    subos::Environment       environment;
    subos::Isolation         boundary { subos::Isolation::agreed };    // the one its programs are held by: at least what the environment asks for
    Problems                 notes;        // what of the environment is held otherwise than it reads
    std::vector<Branch>      branches;     // with `branch` files; the first is the project's top
    int                      generation { 0 };    // of the packages of the system it is in, which it has until it ends; 0: it is in none
    std::optional<RunId>     shares;       // the run whose environment this one is in: its branches, its own directories
    std::vector<std::string> copies;       // files its own home begins with
    std::vector<std::string> keys;         // variables that hold a key and are passed all the same
    std::string              proxy;        // the one its hosts are reached by; empty: as the programs of whoever starts it go
    bool                     root { false };    // its programs are root in the machine it has, where its files stay the person's
    bool                     disk { false };    // its machine has a disk for its files, by the environment's name (Home::disks)
    std::int64_t             ahead { 0 };       // seconds, of this computer's time, its machine's clock is
    std::optional<On_a_link> linked;       // its machine is on a network with others
    std::string              tools;        // where its environment's tools are started by their names; empty where it names none
    // Places its programs find at another path than their own, where the system shows a directory at no other name.
    std::map<std::string, std::string> elsewhere;
    bool                     still { false };    // its programs are held for a moment, and go on whoever ends meanwhile
    bool                     outside { false };  // it has what came from outside of this system, which may lead it: more is asked for (may.toml)
    Host_may                 host;                // what it may have of the computer that started it; of one that nothing holds it says nothing
    std::optional<Flow_of_a_run> flow;
    Outcome                  outcome { Outcome::undecided };
    std::optional<Undo>      undo;                  // of what was taken into a person's directory
    bool                     going { false };       // they were decided about, and are still to go
    bool                     uncounted { false };   // what is on them is still to be looked at, whoever was about to

    State                    state { State::preparing };
    State                    before { State::preparing };    // of a lost one: what it was
    bool                     tried { false };                // a start was about to be made: only its supervisor knows whether it was
    std::string              reference;                      // of its unit; empty where none can be taken
    std::string              belonging;                      // `held`, `kept` or `grouped`
    std::int64_t             asked { 0 }, started { 0 }, over { 0 };    // milliseconds since 1970; 0: not yet
    std::optional<Ending>    ending;

    // What carries it, a supervisor with its program, goes when nothing is in hand, and another one comes: the run is the same.
    std::uint64_t            term { 1 };          // how many there were, with the one there is: who is of an earlier one says nothing any more
    std::uint64_t            next { 0 };          // the term of one that is started beside it, to go on in its place; 0: none
    std::uint64_t            given { 0 };         // the last that was given to one: of what never came about too, whose supervisor may yet come
    std::vector<std::string> again;               // the arguments its program goes on with where it was; none: it cannot, or saves what it holds itself
    std::vector<std::string> own_words;           // its arguments without what it goes on by, and of an agent without what it was asked to begin with
    std::vector<std::string> resume;              // the words by which it goes on with one session wherever that lies, `${session}` among them
    std::string              sessions;            // the directory it writes its sessions to, as its programs find it
    std::string              saved;               // what its program saved for the next one, a directory beneath `Home::door`; empty: nothing waits there
    bool                     lies_down { false }; // its program is told to end and the run is not over: from here on that is not called off
    std::int64_t             before_this { 0 };   // milliseconds it was carried for before the present term, and when that one's program
    std::int64_t             since { 0 };         // started; 0: it has not

    // At another node of its owner's. Settled, it goes on there and not here; else it is about to, and nobody here wakes it.
    std::optional<Moved>     away;
    std::optional<Moved>     came;                // it came from there; not settled: that it goes on here is still to be said there
    std::vector<Owed>        owed;
    std::uint32_t            wakes { 0 };    // it goes on here, which is settled, and does not yet: how often it is still woken for that
    std::string              known_as;            // of one that ever moved: `<node>/<run>` of where it began, the same at every node
    std::string              session;             // the one its program had when it moved last, beneath `sessions`

    bool active() const { return state != State::ended; }
    // The term of the one that comes next, which no other ever had.
    std::uint64_t coming() const { return std::max(term, given) + 1; }
    // Whether something carries it, or is about to.
    bool carried() const { return active() && state != State::asleep; }
    // For how long it had a program, in milliseconds: that counts for its limit of time.
    std::int64_t carried(std::int64_t now) const { return before_this + (since && carried() ? std::max<std::int64_t>(0, now - since) : 0); }
    // Whether something is still to become of its branches; and whether that is somebody's to say.
    bool undecided() const { return !active() && !branches.empty() && outcome == Outcome::undecided && !is_away(); }
    // It is another node's now, with what it changed.
    bool is_away() const { return away && away->settled; }
    bool waits() const { return undecided() && !decided_already(); }
    // A taking of it was ended on its way, or failed there: some of it may be written.
    bool half_taken() const { return outcome == Outcome::undecided && undo; }
    bool can_be_undone(std::int64_t now) const { return half_taken() || (outcome == Outcome::taken && undo && undo->until > now); }
    // What becomes of them where nobody has to say so: none could be made, or all of them were to be forgotten.
    std::optional<Outcome> decided_already() const;
    // Changes the state, and says whether that may happen to it now.
    bool happen(Happened what);
};

// What a machine that has a disk is given to end once it was asked to: what its programs wrote goes there first.
inline constexpr std::chrono::milliseconds kOntoADisk = std::chrono::minutes{2};

// Whether luban makes each connection to a host for its programs: where hosts are named, and in a machine, which has no
// network of this system's.
bool asks_for_hosts(const subos::Environment& environment);
// Whether a host's name is one by which a program means the computer it is on.
bool is_this_computer(std::string_view host);
// Whether they ask by a proxy at their own loopback, and in no other way. In a machine they need not: it has a network card,
// and any program's connection comes to luban by the name of its host.
bool by_a_proxy(const subos::Environment& environment);

// The source of the places a system of the person's is made of: `system:box/usr` is what its programs find at `/usr`.
inline constexpr std::string_view kOfSystem = "system:";
// The system that is the root of an environment; empty where it is none.
std::string system_in(const subos::Environment& environment);

// Whether an environment or a system may be called so: files here have its name too, and a person reads it in one line.
bool may_be_a_name(std::string_view name);

// Its beginning in at most so many bytes, cut between letters; and in one line, with what says that there is more.
std::string_view begin_of(std::string_view text, std::size_t most);
std::string      in_short(std::string_view text, std::size_t most);
// Whether it is text (UTF-8), as all is that is asked for and written down.
bool is_text(std::string_view text);

// The name a person calls a program by: its file's, without what a system or an image adds at the end. And with its arguments.
std::string called(std::string_view path);
std::string command_line(const Record& record);

// What a shell would say of a program that ended so.
int status_of(const Ending& ending);

std::string_view name_of(State state);
std::string_view name_of(How how);
std::string_view name_of(Outcome outcome);

Json                               to_json(const Record& record);
// Of many, what a person reads of each in one line: a record all the same, whose `command` stands for the program and its
// arguments, and which says itself whether it `waits` for a word. `command`: all of it, as whoever is told may have it.
Json in_a_line(const Record& record, std::string_view command);
std::expected<Record, std::string> read_record(const Json& json);

Json                 to_json(std::span<const Through> through);
std::vector<Through> read_through(const Json& json);

Json                    to_json(const std::vector<Undo::Name>& names);
std::vector<Undo::Name> read_names(const Json& json);

Json     to_json(const Problems& problems);
Problems read_problems(const Json& json);

Json                                          to_json(const subos::Environment& environment);
std::expected<subos::Environment, std::string> read_environment(const Json& json);

}  // namespace luban

module :private;

namespace luban {

namespace {

using namespace subos;

template <class E>
struct Word { E value; std::string_view word; };

constexpr Word<State>     kStates[]    = {{State::preparing, "preparing"}, {State::running, "running"}, {State::paused, "paused"}, {State::asleep, "asleep"},
                                          {State::stopping, "stopping"}, {State::ended, "ended"}, {State::lost, "lost"}};
constexpr Word<How>       kHows[]      = {{How::returned, "returned"}, {How::terminated, "terminated"}, {How::memory, "memory"},
                                          {How::time, "time"}, {How::refused, "refused"}, {How::not_known, "not known"}};
constexpr Word<Outcome>   kOutcomes[]  = {{Outcome::undecided, "undecided"}, {Outcome::none, "none"}, {Outcome::taken, "taken"},
                                          {Outcome::dropped, "dropped"}};
constexpr Word<Isolation> kIsolation[] = {{Isolation::agreed, "agreed"}, {Isolation::kernel, "kernel"}, {Isolation::separate, "separate"}};
constexpr Word<Finds>     kFinds[]     = {{Finds::given, "given"}, {Finds::all, "all"}};
constexpr Word<Network>   kNetwork[]   = {{Network::none, "none"}, {Network::named, "named"}, {Network::all, "all"}};
constexpr Word<Changes>   kChanges[]   = {{Changes::discard, "discard"}, {Changes::branch, "branch"}, {Changes::keep, "keep"}};
constexpr Word<Life>      kLife[]      = {{Life::run, "run"}, {Life::task, "task"}, {Life::agent, "agent"}};
constexpr Word<Kernel>    kKernel[]    = {{Kernel::outer, "outer"}, {Kernel::own_linux, "linux"}};

template <class E, std::size_t N>
std::string_view word(const Word<E> (&words)[N], E value) { return std::ranges::find(words, value, &Word<E>::value)->word; }

// Reads one object, and says the first thing that does not read.
class Reading {
public:
    explicit Reading(const Json& json) : json_(json) {
        if (!json.is_object()) wrong_ = "it is not an object";
    }
    template <class T>
    void take(const char* name, T& into) {
        if (const Json* v = at(name)) {
            try { into = v->get<T>(); } catch (const Json::exception&) { wrong(name); }
        }
    }
    template <class T>
    void take(const char* name, std::optional<T>& into) {
        T value {};
        if (!at(name)) return;
        take(name, value);
        into = std::move(value);
    }
    template <class E, std::size_t N>
    void take(const char* name, const Word<E> (&words)[N], E& into) {
        std::string text;
        if (!at(name)) return;
        take(name, text);
        const auto it = std::ranges::find(words, text, &Word<E>::word);
        if (it == std::end(words)) wrong(name);
        else into = it->value;
    }
    const Json* at(const char* name) const {
        if (!wrong_.empty()) return nullptr;
        const auto it = json_.find(name);
        return it == json_.end() || it->is_null() ? nullptr : &*it;
    }
    void wrong(std::string_view name) { if (wrong_.empty()) wrong_ = std::format("`{}` does not read", name); }
    const std::string& wrong() const { return wrong_; }
private:
    const Json& json_;
    std::string wrong_;
};

}  // namespace

void Undo::add(const std::vector<Name>& more) {
    const auto known = [&](const Name& one) {
        return std::ranges::find_if(names, [&](const Name& n) { return n.at == one.at && n.name == one.name && (n.name != "refs/stash" || n.to == one.to); });
    };
    // Where the first one moved nothing, what was staged then is not what goes back either.
    std::set<std::string> begun;
    for (const auto& one : more)
        if (const auto was = known(one); was != names.end() && !was->to.empty() && was->to == one.from) begun.insert(one.at);
    for (const auto& one : more) {
        const auto was = known(one);
        if (was == names.end()) names.push_back(one);
        else {
            if (one.name.starts_with("refs/") || one.name == "HEAD" ? was->to != one.from : !begun.contains(one.at)) was->from = one.from;
            was->to = one.to;
        }
    }
}

Started started_through(std::span<const Through> through, const std::string& path, const std::vector<std::string>& arguments) {
    if (through.empty()) return {path, arguments};
    Started out;
    for (const auto& one : through | std::views::reverse) out.arguments.append_range(one.command);
    out.path = out.arguments.front();
    out.arguments.push_back(path);
    out.arguments.append_range(arguments | std::views::drop(1));
    return out;
}

std::string system_in(const subos::Environment& environment) {
    const auto it = std::ranges::find(environment.places, std::string_view{"/"}, &subos::Place::at);
    if (it == environment.places.end() || !it->from.starts_with(kOfSystem)) return {};
    return it->from.substr(kOfSystem.size());
}

bool asks_for_hosts(const subos::Environment& e) {
    return e.network == Network::named || (e.network == Network::all && e.kernel != Kernel::outer);
}
bool is_this_computer(std::string_view host) {
    if (host.starts_with('[') && host.ends_with(']')) host = host.substr(1, host.size() - 2);
    while (host.ends_with('.')) host.remove_suffix(1);
    return host == "localhost" || host.ends_with(".localhost") || host == "::1" || host == "::" || host == "0.0.0.0" || host.starts_with("127.") || host.starts_with("::ffff:127.");
}
bool by_a_proxy(const subos::Environment& e) { return asks_for_hosts(e) && e.kernel == Kernel::outer; }

std::string_view begin_of(std::string_view text, std::size_t most) {
    if (text.size() <= most) return text;
    while (most > 0 && (static_cast<unsigned char>(text[most]) & 0xc0) == 0x80) --most;
    return text.substr(0, most);
}

bool may_be_a_name(std::string_view name) {
    constexpr std::size_t kLongest = 100;
    return !name.empty() && name.size() <= kLongest && is_text(name) && !name.starts_with('.') && !name.starts_with('-')
        && std::ranges::none_of(name, [](unsigned char c) { return c < 0x20 || c == 0x7f || c == '/' || c == '\\' || c == ':'; });
}

std::string in_short(std::string_view text, std::size_t most) {
    const auto line = text.substr(0, text.find_first_of("\r\n"));
    if (line.size() == text.size() && line.size() <= most) return std::string{line};
    return std::string{begin_of(line, most > 3 ? most - 3 : 0)} + "...";
}

bool is_text(std::string_view text) {
    const Json one(std::string{text});
    return one.dump(-1, ' ', false, Json::error_handler_t::ignore) == one.dump(-1, ' ', false, Json::error_handler_t::replace);
}

std::string called(std::string_view path) {
    if (const auto slash = path.rfind('/'); slash != path.npos) path.remove_prefix(slash + 1);
    for (const std::string_view end : {".oke", ".okb", ".exe", ".toml"})
        if (path.size() > end.size() && path.ends_with(end)) path.remove_suffix(end.size());
    return std::string{path};
}

int status_of(const Ending& ending) {
    switch (ending.how) {
        case How::returned: return ending.status;
        case How::refused: return ending.status ? ending.status : kFailed;
        case How::terminated:
        case How::memory:
        case How::time: return 128 + (ending.status > 0 && ending.status < 128 ? ending.status : 9);
        case How::not_known: break;
    }
    return kFailed;
}

std::string_view name_of(State state) { return word(kStates, state); }
std::string_view name_of(How how) { return word(kHows, how); }
std::string_view name_of(Outcome outcome) { return word(kOutcomes, outcome); }

std::optional<Outcome> Record::decided_already() const {
    if (!undecided()) return std::nullopt;
    if ((branches.front().began.empty() && !started) || (ending && ending->how == How::refused)) return Outcome::none;
    return environment.changes == Changes::discard ? std::optional{Outcome::dropped} : std::nullopt;
}

bool Record::happen(Happened what) {
    const auto to = [&](State next) { state = next; return true; };
    // One that was lost is what it was, once its supervisor or its unit is found again.
    if (state == State::lost && what != Happened::not_told && what != Happened::ended && what != Happened::slept) state = before;
    switch (what) {
        case Happened::started:
            if (state == State::preparing) return to(State::running);
            return carried();    // said again by a supervisor that found the manager again
        case Happened::found: return carried();
        case Happened::paused: return state == State::running && to(State::paused);
        case Happened::resumed: return state == State::paused && to(State::running);
        case Happened::slept: return carried() && to(State::asleep);
        case Happened::woken: return state == State::asleep && to(State::preparing);
        case Happened::stop_asked: return state != State::ended && to(State::stopping);
        case Happened::ended: return state != State::ended && to(State::ended);
        case Happened::not_told:
            if (!carried()) return false;
            if (state != State::lost) before = state;
            return to(State::lost);
    }
    return false;
}

Json to_json(std::span<const Through> through) {
    Json out = Json::array();
    for (const auto& one : through) {
        out.push_back({{"name", one.name}, {"command", one.command}});
        if (!one.kernel.empty()) out.back()["kernel"] = one.kernel;
    }
    return out;
}

std::vector<Through> read_through(const Json& json) {
    std::vector<Through> out;
    if (json.is_array())
        for (const auto& one : json) {
            Through t;
            Reading r {one};
            r.take("name", t.name);
            r.take("command", t.command);
            r.take("kernel", t.kernel);
            if (t.command.empty() != t.kernel.empty()) out.push_back(std::move(t));
        }
    return out;
}

Json to_json(const std::vector<Undo::Name>& names) {
    Json out = Json::array();
    for (const auto& n : names) out.push_back({{"at", n.at}, {"name", n.name}, {"from", n.from}, {"to", n.to}});
    return out;
}

std::vector<Undo::Name> read_names(const Json& json) {
    std::vector<Undo::Name> out;
    if (json.is_array())
        for (const auto& one : json) {
            Undo::Name n;
            Reading r {one};
            r.take("at", n.at);
            r.take("name", n.name);
            r.take("from", n.from);
            r.take("to", n.to);
            if (!n.at.empty() && !n.name.empty()) out.push_back(std::move(n));
        }
    return out;
}

Json to_json(const Problems& problems) {
    Json out = Json::array();
    for (const auto& p : problems) {
        Json one {{"where", p.where}, {"what", p.what}};
        if (!p.help.empty()) one["help"] = p.help;
        out.push_back(std::move(one));
    }
    return out;
}

Problems read_problems(const Json& json) {
    Problems out;
    if (json.is_array())
        for (const auto& one : json) {
            Problem p;
            Reading r {one};
            r.take("where", p.where);
            r.take("what", p.what);
            r.take("help", p.help);
            out.push_back(std::move(p));
        }
    return out;
}

Json to_json(const Environment& e) {
    Json out {{"name", e.name}, {"kernel", word(kKernel, e.kernel)}, {"network", word(kNetwork, e.network)},
              {"finds", word(kFinds, e.finds)}, {"isolation", word(kIsolation, e.isolation)}, {"changes", word(kChanges, e.changes)}, {"life", word(kLife, e.life)}};
    Json places = Json::array();
    for (const auto& p : e.places) {
        Json one {{"at", p.at}, {"from", p.from}, {"write", p.write}};
        if (!p.hidden.empty()) one["hidden"] = p.hidden;
        if (!p.read_only.empty()) one["read_only"] = p.read_only;
        places.push_back(std::move(one));
    }
    if (!places.empty()) out["places"] = std::move(places);
    if (!e.tools.empty()) out["tools"] = e.tools;
    if (!e.devices.empty()) out["devices"] = e.devices;
    if (!e.hosts.empty()) out["hosts"] = e.hosts;
    if (e.limits.memory_bytes) out["memory"] = *e.limits.memory_bytes;
    if (e.limits.processors) out["processors"] = *e.limits.processors;
    if (e.limits.time) out["seconds"] = e.limits.time->count();
    return out;
}

std::expected<Environment, std::string> read_environment(const Json& json) {
    Environment e;
    Reading r {json};
    r.take("name", e.name);
    r.take("kernel", kKernel, e.kernel);
    r.take("network", kNetwork, e.network);
    r.take("isolation", kIsolation, e.isolation);
    // One written before the two were told apart: what nothing held found all.
    e.finds = e.isolation == Isolation::agreed ? Finds::all : Finds::given;
    r.take("finds", kFinds, e.finds);
    r.take("changes", kChanges, e.changes);
    r.take("life", kLife, e.life);
    r.take("tools", e.tools);
    r.take("devices", e.devices);
    r.take("hosts", e.hosts);
    r.take("memory", e.limits.memory_bytes);
    r.take("processors", e.limits.processors);
    std::optional<std::int64_t> seconds;
    r.take("seconds", seconds);
    if (seconds) e.limits.time = std::chrono::seconds{*seconds};
    if (const auto* places = r.at("places"); places && places->is_array())
        for (const auto& one : *places) {
            Place p;
            Reading of {one};
            of.take("at", p.at);
            of.take("from", p.from);
            of.take("write", p.write);
            of.take("hidden", p.hidden);
            of.take("read_only", p.read_only);
            if (!of.wrong().empty()) r.wrong("places");
            e.places.push_back(std::move(p));
        }
    if (!r.wrong().empty()) return std::unexpected(r.wrong());
    return e;
}

static Json to_json(const Moved& m) {
    Json out {{"node", m.node}, {"called", m.called}, {"run", m.run}, {"way", m.way}, {"settled", m.settled}};
    if (m.woke) out["woke"] = true;
    return out;
}

Json to_json(const Record& r) {
    Json out {{"run", r.id}, {"actor", r.actor}, {"agent", r.agent}, {"path", r.path}, {"arguments", r.arguments},
              {"work", r.work}, {"files", r.files}, {"detached", r.detached}, {"environment", to_json(r.environment)}, {"boundary", word(kIsolation, r.boundary)},
              {"state", word(kStates, r.state)}, {"asked", r.asked}};
    if (r.parent) out["parent"] = *r.parent;
    if (!r.through.empty()) out["through"] = to_json(r.through);
    if (!r.notes.empty()) out["notes"] = to_json(r.notes);
    if (r.state == State::lost) out["before"] = word(kStates, r.before);
    if (r.tried) out["tried"] = true;
    if (!r.once.empty()) out["once"] = r.once;
    if (r.beside) out["beside"] = *r.beside;
    if (r.on_the_host) out["on_the_host"] = true;
    if (!r.visits.empty()) out["visits"] = r.visits;
    if (!r.may.empty()) out["may"] = r.may;
    if (r.stopped) out["stopped"] = true;
    if (!r.hide_secrets_in.empty()) out["hide_secrets_in"] = r.hide_secrets_in;
    if (r.terminal) out["terminal"] = true;
    if (!r.reference.empty()) out["reference"] = r.reference;
    if (!r.belonging.empty()) out["belonging"] = r.belonging;
    if (r.started) out["started"] = r.started;
    if (r.over) out["over"] = r.over;
    if (r.generation) out["generation"] = r.generation;
    if (r.flow) out["flow"] = {{"name", r.flow->name}, {"may", r.flow->may}};
    if (r.shares) out["shares"] = *r.shares;
    if (!r.copies.empty()) out["copies"] = r.copies;
    if (!r.keys.empty()) out["keys"] = r.keys;
    if (!r.proxy.empty()) out["proxy"] = r.proxy;
    if (r.root) out["root"] = true;
    if (r.disk) out["disk"] = true;
    if (r.ahead) out["ahead"] = r.ahead;
    if (r.linked) out["linked"] = {{"link", r.linked->link}, {"as", r.linked->as}, {"address", r.linked->address}};
    if (!r.tools.empty()) out["tools"] = r.tools;
    if (!r.elsewhere.empty()) out["elsewhere"] = r.elsewhere;
    if (r.still) out["still"] = true;
    if (r.outside) out["outside"] = true;
    if (r.host != Host_may{}) out["host"] = to_json(r.host);
    if (r.term > 1) out["term"] = r.term;
    if (r.next) out["next"] = r.next;
    if (r.given) out["given"] = r.given;
    if (!r.again.empty()) out["again"] = r.again;
    if (!r.own_words.empty()) out["own_words"] = r.own_words;
    if (!r.resume.empty()) out["resume"] = r.resume;
    if (!r.sessions.empty()) out["sessions"] = r.sessions;
    if (!r.saved.empty()) out["saved"] = r.saved;
    if (r.lies_down) out["lies_down"] = true;
    if (r.before_this) out["before_this"] = r.before_this;
    if (r.since) out["since"] = r.since;
    for (const auto& [name, one] : {std::pair{"away", &r.away}, {"came", &r.came}})
        if (*one) out[name] = to_json(**one);
    if (r.wakes != 0) out["wakes"] = r.wakes;
    for (const auto& one : r.owed) out["owed"].push_back({{"node", one.node}, {"way", one.way}, {"goes", one.goes}});
    if (!r.known_as.empty()) out["known_as"] = r.known_as;
    if (!r.session.empty()) out["session"] = r.session;
    if (!r.branches.empty()) {
        Json branches = Json::array();
        for (const auto& b : r.branches) {
            Json one {{"at", b.at}, {"began", b.began}};
            if (b.changed) one["changed"] = *b.changed;
            if (!b.marked.empty()) one["marked"] = b.marked;
            branches.push_back(std::move(one));
        }
        out["branches"] = std::move(branches);
        out["outcome"]  = word(kOutcomes, r.outcome);
    }
    if (r.undo) out["undo"] = {{"names", to_json(r.undo->names)}, {"until", r.undo->until}};
    if (r.going) out["going"] = true;
    if (r.uncounted) out["uncounted"] = true;
    if (r.ending) {
        Json ending {{"how", word(kHows, r.ending->how)}, {"status", r.ending->status}};
        if (!r.ending->why.empty()) ending["why"] = to_json(r.ending->why);
        out["ending"] = std::move(ending);
    }
    return out;
}

std::string command_line(const Record& r) {
    std::string out = called(r.arguments.empty() ? r.path : r.arguments.front());
    for (const auto& a : r.arguments | std::views::drop(1)) out += " " + a;
    return out;
}

Json in_a_line(const Record& r, std::string_view command) {
    Json out {{"run", r.id}, {"actor", r.actor}, {"state", word(kStates, r.state)}, {"asked", r.asked}, {"environment", {{"name", r.environment.name}}}, {"command", in_short(command, 60)}};
    if (r.parent) out["parent"] = *r.parent;
    if (!r.belonging.empty()) out["belonging"] = r.belonging;
    if (r.started) out["started"] = r.started;
    if (r.over) out["over"] = r.over;
    if (r.ending) out["ending"] = {{"how", word(kHows, r.ending->how)}, {"status", r.ending->status}};
    if (r.waits()) out["waits"] = true;
    if (r.away) out["away"] = to_json(*r.away);
    return out;
}

std::expected<Record, std::string> read_record(const Json& json) {
    Record out;
    Reading r {json};
    r.take("run", out.id);
    r.take("parent", out.parent);
    r.take("actor", out.actor);
    r.take("agent", out.agent);
    r.take("path", out.path);
    r.take("arguments", out.arguments);
    if (const auto* through = r.at("through")) out.through = read_through(*through);
    r.take("work", out.work);
    r.take("files", out.files);
    r.take("hide_secrets_in", out.hide_secrets_in);
    r.take("detached", out.detached);
    r.take("state", kStates, out.state);
    r.take("before", kStates, out.before);
    r.take("tried", out.tried);
    r.take("once", out.once);
    r.take("may", out.may);
    r.take("stopped", out.stopped);
    r.take("beside", out.beside);
    r.take("on_the_host", out.on_the_host);
    r.take("visits", out.visits);
    r.take("reference", out.reference);
    r.take("belonging", out.belonging);
    r.take("asked", out.asked);
    r.take("started", out.started);
    r.take("over", out.over);
    r.take("terminal", out.terminal);
    r.take("generation", out.generation);
    r.take("shares", out.shares);
    r.take("copies", out.copies);
    r.take("keys", out.keys);
    r.take("proxy", out.proxy);
    r.take("root", out.root);
    r.take("disk", out.disk);
    r.take("ahead", out.ahead);
    if (const auto* flow = r.at("flow")) {
        Reading of {*flow};
        auto&   is = out.flow.emplace();
        of.take("name", is.name);
        of.take("may", is.may);
        if (!of.wrong().empty()) r.wrong("flow");
    }
    if (const auto* linked = r.at("linked")) {
        Reading of {*linked};
        auto&   is = out.linked.emplace();
        of.take("link", is.link);
        of.take("as", is.as);
        of.take("address", is.address);
        if (!of.wrong().empty()) r.wrong("linked");
    }
    r.take("tools", out.tools);
    r.take("elsewhere", out.elsewhere);
    r.take("still", out.still);
    r.take("outside", out.outside);
    if (const auto* host = r.at("host")) {
        if (auto may = read_host_may(*host)) out.host = std::move(*may);
        else r.wrong("host");
    }
    r.take("term", out.term);
    r.take("next", out.next);
    r.take("given", out.given);
    r.take("again", out.again);
    r.take("own_words", out.own_words);
    r.take("resume", out.resume);
    r.take("sessions", out.sessions);
    r.take("saved", out.saved);
    r.take("lies_down", out.lies_down);
    r.take("before_this", out.before_this);
    r.take("since", out.since);
    for (const auto& [name, into] : {std::pair{"away", &out.away}, {"came", &out.came}})
        if (const auto* one = r.at(name)) {
            Moved   m;
            Reading of {*one};
            of.take("node", m.node);
            of.take("called", m.called);
            of.take("run", m.run);
            of.take("way", m.way);
            of.take("settled", m.settled);
            of.take("woke", m.woke);
            if (!of.wrong().empty()) r.wrong(name);
            *into = std::move(m);
        }
    r.take("wakes", out.wakes);
    if (const auto* owed = r.at("owed"); owed && owed->is_array())
        for (const auto& one : *owed) {
            Owed    o;
            Reading of {one};
            of.take("node", o.node);
            of.take("way", o.way);
            of.take("goes", o.goes);
            if (!of.wrong().empty()) r.wrong("owed");
            out.owed.push_back(std::move(o));
        }
    r.take("known_as", out.known_as);
    r.take("session", out.session);
    r.take("outcome", kOutcomes, out.outcome);
    if (const auto* branches = r.at("branches"); branches && branches->is_array())
        for (const auto& one : *branches) {
            Branch b;
            Reading of {one};
            of.take("at", b.at);
            of.take("began", b.began);
            of.take("marked", b.marked);
            of.take("changed", b.changed);
            if (!of.wrong().empty()) r.wrong("branches");
            out.branches.push_back(std::move(b));
        }
    r.take("going", out.going);
    r.take("uncounted", out.uncounted);
    if (const auto* undo = r.at("undo")) {
        out.undo.emplace();
        Reading of {*undo};
        of.take("until", out.undo->until);
        if (const auto* names = of.at("names")) out.undo->names = read_names(*names);
        if (!of.wrong().empty()) r.wrong("undo");
    }
    if (const auto* notes = r.at("notes")) out.notes = read_problems(*notes);
    if (const auto* environment = r.at("environment")) {
        auto read = read_environment(*environment);
        if (!read) return std::unexpected(std::format("`environment`: {}", read.error()));
        out.environment = std::move(*read);
        out.boundary    = out.environment.isolation;    // one written before the two were told apart
    }
    r.take("boundary", kIsolation, out.boundary);
    if (const auto* ending = r.at("ending")) {
        out.ending.emplace();
        Reading of {*ending};
        of.take("how", kHows, out.ending->how);
        of.take("status", out.ending->status);
        if (const auto* why = of.at("why")) out.ending->why = read_problems(*why);
        if (!of.wrong().empty()) r.wrong("ending");
    }
    if (out.id == 0) r.wrong("run");
    if (!r.wrong().empty()) return std::unexpected(r.wrong());
    return out;
}

}  // namespace luban
