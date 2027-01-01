// luban.init.services: luban-init as whoever sees to luban's services: it starts them by the table (luban.home.services),
// starts again what fails, ends them, and says which there are. What they do is nothing to it. It is there for as long
// as one of them has something to do.
//
// A service reads its input, which this program holds: it is asked to end by closing it, and so ends as well when this
// program is gone, however it went. What it writes goes to a file of its own; what it does it tells whoever asks on the
// bus (openbus.telemetry).
export module luban.init.services;

import std;

export namespace luban {

// 0 as well where another one sees to them.
int keep_services();

}  // namespace luban

module :private;

import luban.ipc.client;
import luban.home;
import luban.home.programs;
import luban.home.services;
import luban.journal;
import luban.xbus.node;
import luban.xbus.raw;
import mcpplibs.os.channel;
import mcpplibs.os.file;
import mcpplibs.os.fs;
import mcpplibs.os.process;
import openkal.process;
import openkal.types;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr auto kTick   = 500ms;   // between looks at what runs
constexpr auto kSoon   = 20ms;    // where one is about to end
constexpr auto kIdle   = 1s;     // without one that has something to do, and without a wish for one
constexpr auto kGoing  = 10s;    // what a service is given to end
constexpr auto kStill  = 15s;    // a bus that has answered nobody for this long is ended, and another takes its place
constexpr auto kStart  = 2s;     // one that does not answer after it is not starting any more, but ending
constexpr auto kWell   = 2500ms; // one that ran for so long did not fail at its start: what it did before is forgotten
constexpr auto kRest   = 1s, kRests = 30s;    // of one that fails again and again, before it is tried once more: twice as long each time
constexpr std::uintmax_t kLog = 1u << 20;    // a log that is longer is put aside at the next start, and the one before it goes
constexpr int kFailures = 5;    // one after another, and it rests from then on

class Keeper {
public:
    explicit Keeper(Home home) : home_(std::move(home)) {
        for (const auto& s : kServices) kept_.push_back({.service = &s});
    }
    std::expected<void, std::string> run();

private:
    struct Kept {
        const Service*                      service;
        std::optional<os::process::process> program {};
        std::int64_t                        since { 0 };
        Clock::time_point                   began {};         // the same, by a clock that nobody sets
        int                                 again { 0 };      // how often it was started after it failed
        int                                 failed { 0 };     // how often one after another
        Clock::time_point                   last {};          // when it did last
        std::string                         why {};           // it did last
        std::uintmax_t                      log_from { 0 };   // where in its log this one began to write
        bool                                wanted { false }; // asked for at its end
        std::optional<Clock::time_point>    going {};         // since it was asked to end
        bool                                held_up { false }; // it did not, and that is written down
        std::vector<xbus::Call>             waiting {};       // whoever asked for another in its place
    };

    os::file    log_of(Kept& one) const;
    std::string last_words(const Kept& one) const;
    void        failed(Kept& one, std::string why) const;
    static bool fails(const Kept& one) { return one.failed >= kFailures; }
    static bool rests(const Kept& one);
    std::expected<void, std::string> start(Kept& one);
    void end(Kept& one);
    void ended(Kept& one, int status);
    void look();
    void listens(std::stop_token enough);
    bool idle() const;
    bool homeless() const;
    bool stays(const Kept& one) const;
    void note(const Kept& one, std::string_view what, Json more = Json::object()) const;
    void offer(std::string_view verb, std::function<std::optional<Answer>(xbus::Call&, const Json&)> answer);
    Kept* named(const Json& with);
    Json  list();

    Home                        home_;
    std::shared_ptr<xbus::Node> node_;
    std::mutex                  lock_;    // of what follows
    std::condition_variable     changed_;
    std::vector<Kept>           kept_;
    Clock::time_point           asked_ { Clock::now() };
    Clock::time_point           soon_ {};    // until then one that is asked for may be ending: it is looked at often
    bool                        over_ { false };
};

void Keeper::note(const Kept& one, std::string_view what, Json more) const {
    more["service"] = one.service->name;
    more["what"]    = what;
    luban::journal::append(home_.journal(), {.kind = luban::journal::Kind::Ops, .ts = {}, .fields = std::move(more)});
}

// Closed where there is none: a service serves without it.
os::file Keeper::log_of(Kept& one) const {
    const auto at = home_.log(one.service->name);
    std::error_code none, ignored;
    std::filesystem::create_directories(at.parent_path(), ignored);
    const auto n = std::filesystem::file_size(at, none);
    one.log_from = none ? 0 : n;
    if (one.log_from > kLog) {
        std::filesystem::rename(at, at.string() + ".1", ignored);
        one.log_from = 0;
    }
    return os::file::open(at, {.write = true, .create = true, .append = true}).value_or(os::file{});
}

// The last line the program that has ended wrote.
std::string Keeper::last_words(const Kept& one) const {
    std::ifstream log {home_.log(one.service->name), std::ios::binary};
    log.seekg(static_cast<std::streamoff>(one.log_from));
    std::string last;
    for (std::string line; std::getline(log, line);)
        if (!line.empty()) last = std::move(line);
    return last;
}

// It ended by itself, or could not be started at all: where there is no memory for it, trying at once would take what the others need.
void Keeper::failed(Kept& one, std::string why) const {
    one.why  = std::move(why);
    one.last = Clock::now();
    if (++one.failed == kFailures) note(one, "fails again and again: it is tried seldom from now on", {{"why", one.why}});
}
bool Keeper::rests(const Kept& one) {
    return fails(one) && Clock::now() - one.last < std::min<std::chrono::seconds>(kRests, kRest * (1 << std::min(one.failed - kFailures, 8)));
}

std::expected<void, std::string> Keeper::start(Kept& one) {
    const auto command = command_of(one.service->part, {std::string{one.service->name}});
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.cwd = home_.root;
    how.in  = os::process::stdio::pipe;
    how.out = how.err = os::process::stdio::null;
    // A unit is ended whatever state it is in, paused as well. The other services start programs that are to outlive them.
    how.own_unit      = one.service->when == When::first;
    const auto log    = log_of(one);
    const auto stream = log.stream();
    if (log) how.out_stream = how.err_stream = &stream;
    auto started = os::process::process::spawn(how);
    one.wanted = one.held_up = false;
    one.going.reset();
    if (!started) {
        if (!fails(one)) note(one, "was not started", {{"why", started.error().message()}});
        failed(one, started.error().message());
        return std::unexpected(started.error().message());
    }
    one.program = std::move(*started);
    one.since   = now();
    one.began   = Clock::now();
    return {};
}

void Keeper::end(Kept& one) {
    if (!one.program || one.going) return;
    one.program->close_input();
    one.going = Clock::now();
}

void Keeper::ended(Kept& one, int status) {
    const bool well = status == 0 || one.going;
    one.program.reset();
    one.going.reset();
    if (!well) {
        auto why = last_words(one);
        if (why.empty()) why = std::format("it ended with {}", status);
        if (!fails(one)) note(one, "failed", {{"status", status}, {"why", why}, {"log", home_.log(one.service->name).string()}});
        failed(one, std::move(why));
    }
    if (!over_ && !rests(one) && (!one.waiting.empty() || one.wanted || (!well && stays(one)))) {
        if (!well) ++one.again;
        static_cast<void>(start(one));
    }
    for (auto& call : std::exchange(one.waiting, {}))
        answer_call(call, one.program ? Answer{nothing()} : refused(std::string{one.service->called}, "was not started again"));
}

// What has ended, and what was to and has not.
void Keeper::look() {
    for (auto& one : kept_) {
        if (!one.program) {
            if (fails(one) && !rests(one) && !over_ && stays(one)) ++one.again, static_cast<void>(start(one));
            continue;
        }
        if (one.failed && Clock::now() - one.began > kWell) one.failed = 0;
        const auto status = one.program->try_wait();
        if (!status || *status) ended(one, status ? (*status)->shell_code() : -1);
        else if (one.going && Clock::now() - *one.going > kGoing) {
            // Said once: it may take long, or for ever.
            if (!std::exchange(one.held_up, true)) note(one, "did not end when it was asked to");
            one.program->kill();
        }
    }
}

// Of any other service that stands still somebody says so on the bus, and may have it started again. Where the bus does, nobody can.
void Keeper::listens(std::stop_token enough) {
    std::mutex                  resting;
    std::condition_variable_any over;
    for (auto answered = Clock::now(); !enough.stop_requested();) {
        if (node_->ping(kGoing / 5)) answered = Clock::now();
        else if (Clock::now() - answered > kStill) {
            const std::scoped_lock held{lock_};
            auto& bus = *std::ranges::find_if(kept_, [](const Kept& k) { return k.service->when == When::first; });
            if (over_ || !bus.program) return;
            note(bus, "answered nobody, and is ended");
            bus.program->kill();
            answered = Clock::now();
        }
        std::unique_lock rest{resting};
        over.wait_for(rest, enough, kStill / 5, [] { return false; });
    }
}

// Whether it is to be there without being asked for.
bool Keeper::stays(const Kept& one) const {
    std::error_code none;
    return one.service->when != When::asked || std::filesystem::exists(home_.stays(one.service->name), none);
}

bool Keeper::idle() const {
    return Clock::now() - asked_ > kIdle && std::ranges::none_of(kept_, [](const Kept& k) { return k.program && k.service->when != When::first; });
}

// Whether the file it holds is gone, and with it the home, and every name it could be reached by.
bool Keeper::homeless() const {
    std::error_code none;
    return !std::filesystem::exists(home_.held(), none);
}

Json Keeper::list() {
    Json out = Json::array();
    for (auto& one : kept_) {
        Json row {{"name", one.service->name}, {"called", one.service->called}, {"running", one.program.has_value()}, {"again", one.again}};
        if (one.program) row.update({{"program", one.program->id()}, {"since", one.since}});
        else if (fails(one)) row["fails"] = one.why;
        out.push_back(std::move(row));
    }
    return out;
}

Keeper::Kept* Keeper::named(const Json& with) {
    const auto one = std::ranges::find_if(kept_, [name = with.value("name", std::string{})](const Kept& k) { return k.service->name == name; });
    return one == kept_.end() ? nullptr : &*one;
}

// Answers on the bus's thread; nothing where the answer comes later.
void Keeper::offer(std::string_view verb, std::function<std::optional<Answer>(xbus::Call&, const Json&)> answer) {
    static_cast<void>(node_->offer(std::format("init/{}", verb), {}, [this, answer = std::move(answer)](xbus::Call call) {
        std::optional<Answer> said;
        {
            const std::scoped_lock held{lock_};
            const auto done = answered(call.body(), [&](const Json& with) -> Answer {
                said = answer(call, with);
                return said ? *said : nothing();
            });
            if (!done && !said) said = done;
        }
        if (said) answer_call(call, *said);
        changed_.notify_all();
    }));
}

std::expected<void, std::string> Keeper::run() {
    auto& first = *std::ranges::find_if(kept_, [](const Kept& k) { return k.service->when == When::first; });
    if (const auto s = start(first); !s) return s;
    const auto at = name_in(home_.bus());
    for (const auto until = Clock::now() + 10s; !xbus::RawConnection::connect(at); std::this_thread::sleep_for(2ms)) {
        const auto gone = first.program->try_wait();
        if (!gone || *gone) {
            const auto why = last_words(first);
            return std::unexpected(why.empty() ? "the bus ended before anybody met it" : "the bus " + why);
        }
        if (Clock::now() > until) return std::unexpected("the bus does not answer");
    }
    auto node = xbus::Node::connect({.name = "luban-init", .router = at, .patient = true});
    if (!node) return std::unexpected(node.error());
    node_ = std::move(*node);
    const auto unknown = [](const Json& with) { return refused("the question", std::format("`{}` is no service", with.value("name", std::string{}))); };
    offer("start", [&](xbus::Call&, const Json& with) -> std::optional<Answer> {
        auto* one = named(with);
        if (!one) return unknown(with);
        asked_ = Clock::now();
        look();    // it may have gone since
        if (one->program) one->wanted = one->wanted || now() - one->since > std::chrono::milliseconds{kStart}.count(), soon_ = asked_ + 1s;
        else if (over_) return refused("luban-init", "is ending");
        else if (rests(*one)) return Json{{"fails", one->why}};
        else if (const auto s = start(*one); !s) return refused(std::string{one->service->called}, s.error());
        return nothing();
    });
    offer("restart", [&](xbus::Call& call, const Json& with) -> std::optional<Answer> {
        auto* one = named(with);
        if (!one) return unknown(with);
        asked_ = Clock::now();
        if (!one->program && fails(*one)) {    // whoever asks may have mended what kept it from starting
            one->failed = 0;
            if (const auto s = start(*one); !s) return refused(std::string{one->service->called}, s.error());
            return nothing();
        }
        if (!one->program) return refused(std::string{one->service->called}, "does not run: it is started where it is needed");
        one->waiting.push_back(call);
        end(*one);
        return std::nullopt;
    });
    offer("list", [&](xbus::Call&, const Json&) -> std::optional<Answer> { return list(); });
    offer("leave", [&](xbus::Call&, const Json&) -> std::optional<Answer> {
        over_ = true;
        return nothing();
    });
    // One that is ending is not enough for whoever would start another.
    offer("hello", [&](xbus::Call&, const Json&) -> std::optional<Answer> { return over_ ? Answer{refused("luban-init", "is ending")} : nothing(); });

    // For whoever looks for this program: a person, a test.
    kal_process itself {};
    kal_program_info self {.self_size = sizeof(kal_program_info)};
    if (kal_process_self(&itself) == kal_ok && kal_process_info(itself, kal::process::info::id, &self) == kal_ok)
        static_cast<void>(write_passing(home_.bus() / "init", std::to_string(self.id)));

    const std::jthread listening{[this](std::stop_token enough) { listens(enough); }};
    std::unique_lock   held{lock_};
    for (auto& one : kept_)
        if (!one.program && stays(one)) static_cast<void>(start(one));
    while (!over_ && !idle() && !homeless()) {
        changed_.wait_for(held, Clock::now() < soon_ || std::ranges::any_of(kept_, [](const Kept& k) { return k.going.has_value(); }) ? kSoon : kTick);
        look();
        if (!first.program) return std::unexpected("there is no bus");
    }
    over_ = true;
    // The bus last: the others say on it that they go.
    for (const bool last : {false, true}) {
        const auto of_these = [&](const Kept& k) { return k.program && (k.service->when == When::first) == last; };
        for (auto& one : kept_)
            if (of_these(one)) end(one);
        if (last) {
            held.unlock();
            node_->close();
            held.lock();
        }
        for (; std::ranges::any_of(kept_, of_these); changed_.wait_for(held, 5ms)) look();
    }
    return {};
}

}  // namespace

int keep_services() {
    const auto home = Home::of_this_person();
    if (!home) return 1;
    std::error_code ignored;
    std::filesystem::create_directories(home->bus(), ignored);
    const auto file = home->held();
    using os::fs::lock;
    auto alone = lock::acquire(file, lock::kind::exclusive, false);
    if (!alone) {
        // Another that is ending makes room for this one; one that goes on is enough. One waits for that, however many are started
        // by whoever finds nobody: a bus that comes back is not to meet a crowd.
        const auto next = lock::acquire(file.string() + ".next", lock::kind::exclusive, false);
        if (!next) return 0;
        const auto node = xbus::Node::connect({.name = "luban-init", .router = name_in(home->bus()), .telemetry = false, .connect_wait = 100ms, .patient = true});
        for (const auto until = Clock::now() + 15s; !alone && Clock::now() < until; std::this_thread::sleep_for(10ms)) {
            if (const auto met = node && (*node)->connected() ? (*node)->call("init/hello", "{}", 1s) : std::unexpected(xbus::CallError{}); met && answer_of(met->front())) return 0;
            alone = lock::acquire(file, lock::kind::exclusive, false);
        }
    }
    if (!alone) return 0;
    const auto kept = Keeper{*home}.run();
    if (!kept)
        luban::journal::append(home->journal(), {.kind = luban::journal::Kind::Ops, .ts = {}, .fields = {{"what", "luban-init ended"}, {"why", kept.error()}}});
    return kept ? 0 : 1;
}

}  // namespace luban
