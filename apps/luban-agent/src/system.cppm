// luban.agent.system: luban as the system its agents are in (luban.agentsys.system): every question of theirs is one
// to the manager of runs, asked as any program outside of every run asks it, or in the place of a run, which may do less.
export module luban.agent.system;

import std;
export import luban.agentsys.system;
import luban.home;
import luban.xbus.node;

export namespace luban {

namespace agents = luban::agentsys;

class Agents_system final : public agents::System {
public:
    Agents_system(Home home, std::shared_ptr<xbus::Node> node) : home_(std::move(home)), node_(std::move(node)) {}
    // Who says that an agent is not to act here (luban.agent.standbys): before anything else is asked.
    void keeps_back(std::function<std::string(std::string_view agent)> says) { says_ = std::move(says); }

    // One question to the manager, as any program asks it, or in the place of a run.
    agents::Answer       ask(std::string_view asked, agents::Json with, agents::As as = {}) const;

    agents::Result<void> judge(const agents::Asker& who, const agents::Would& would) override;
    bool                 sees(const agents::Asker& who, std::string_view place) override;
    // Whether whoever asks may come to the terminals of the runs, as `luban attach` does.
    bool                 comes_to_terminals(const agents::Asker& who);

    agents::Result<std::vector<agents::Run>> runs(bool ended, agents::As as) override;
    agents::Result<agents::RunId>     start(const agents::Start& start) override;
    agents::Result<void>              sleep(agents::RunId run) override;
    agents::Result<void>              wake(agents::RunId run, const agents::Start& as) override;
    std::string                       kept_back(std::string_view agent) override { return says_ ? says_(agent) : std::string{}; }
    bool                              attended(agents::RunId run) override;
    std::shared_ptr<agents::Terminal> terminal(agents::RunId run) override;
    agents::Result<agents::RunId>     run_skill(const std::filesystem::path& program, const std::filesystem::path& work, agents::As as) override;
    agents::Result<int>               try_apart(const std::filesystem::path& program, const agents::Json& with, agents::As as) override;

    std::map<std::string, agents::Manner> manners() override;
    agents::State    state() override;
    agents::Happened events(std::uint64_t since, agents::As as) override;
    void             told_up_to(std::uint64_t id) override;
    void             happened(agents::Weight weight, std::string_view kind, std::string place, std::string what) override;
    void             note(agents::Json what) override;
    std::optional<agents::Tail> end_of(const std::filesystem::path& directory, std::string_view beneath, std::size_t most) override;
    std::string      without_secrets(std::string_view text) override;

    agents::Result<std::string>            new_subject(openself::Subject subject, std::string_view called, const agents::Json& more) override;
    void                                   forget_subject(std::string_view subject) override;
    agents::Result<std::string>            next_key(std::string_view keys, std::span<const std::string> holds) override;
    std::optional<luban::oself::Statement> sign(std::string_view subject, luban::oself::Statement what) override;

private:
    void carried(const agents::Json& record);    // by which of its terms a run is reached

    Home                        home_;
    std::shared_ptr<xbus::Node> node_;
    std::function<std::string(std::string_view)> says_;
    std::mutex                             lock_;
    std::map<agents::RunId, std::uint64_t> terms_;    // of the runs that were told of last
    std::map<agents::RunId, agents::Run>   runs_;     // every one, as it was at the mark
    std::string                            mark_;
};

// Who asked, as the manager says it with each question it hands on.
agents::Asker asker_in(const agents::Json& with);

}  // namespace luban

module :private;

import luban.ipc.client;
import luban.environment.catalog;
import luban.environment.choice;
import luban.environment.request;
import luban.run.events;
import luban.provision.places;
import luban.run.record;
import luban.environment.contents;
import luban.ipc.terminal;
import luban.environment.launch;
import luban.secrets.unsaid;
import luban.ipc.signing;
import luban.journal;
import luban.subos.core;
import mcpplibs.os.env;
import openas;

namespace luban {

namespace {

using namespace std::chrono_literals;
namespace os = mcpplibs::os;

class At final : public agents::Terminal {
public:
    explicit At(xbus::Stream stream) : stream_(std::move(stream)) {}
    bool wrote() override {
        bool any = false;
        while (const auto written = stream_.read(0ms)) any = any || !written->bytes.empty();
        return any;
    }
    bool write(std::string_view text) override { return stream_.write(text); }
    bool ended() const override { return stream_.ended(); }

private:
    xbus::Stream stream_;
};

agents::Problems theirs(const Problems& problems) {
    return problems | std::views::transform([](const subos::Problem& p) { return agents::Problem{p.where, p.what, p.help}; }) | std::ranges::to<std::vector>();
}

agents::Run theirs(const Record& r) {
    return {.id = r.id, .who = openas::parse(r.actor).value_or(openas::Actor{openas::Kind::program, {}, {}}), .path = r.path, .arguments = r.arguments, .in = r.environment.name,
            .state = std::string{name_of(r.state)}, .active = r.active(), .paused = r.state == State::paused, .asleep = r.state == State::asleep, .beside = r.shares.has_value() || !r.visits.empty(), .terminal = r.terminal, .stopped = r.stopped,
            .status = r.ending && r.ending->how == How::returned ? std::optional{r.ending->status} : std::nullopt, .began = r.started, .ended = r.over};
}

// A program as the system finds and starts it.
std::expected<Request, Problems> found(Request request, const Home& home) {
    const auto& program = request.arguments.front();
    if (plain(program).contains('/')) request.path = beneath(plain(program), home.person_home);
    else if (const auto file = os::env::find_executable(program)) request.path = plain(file->string());
    if (request.path.empty()) return request;    // it may be of the environment's tools
    auto by = through_here(request.path, home);
    if (!by) return std::unexpected(by.error());
    request.through = std::move(*by);
    return request;
}

}  // namespace

agents::Asker asker_in(const agents::Json& with) {
    const auto& asks = with.at("asks");
    const auto  who  = [&](const char* name) { return openas::parse(asks.at(name).get<std::string>()).value_or(openas::Actor{openas::Kind::program, {}, {}}); };
    return {.run = asks.contains("run") ? agents::As{asks["run"].get<RunId>()} : agents::As{}, .who = who("who"), .owner = who("owner"), .owns = asks.value("owns", false)};
}

agents::Answer Agents_system::ask(std::string_view asked, agents::Json with, agents::As as) const {
    if (as) with["for"] = *as;
    return ask_service(*node_, home_, "runs", asked, with).transform_error([](const Problems& p) { return theirs(p); });
}

agents::Result<void> Agents_system::judge(const agents::Asker& who, const agents::Would& w) {
    agents::Json with {{"verb", w.verb}, {"place", w.place}, {"own", w.own}, {"named", w.named}, {"what", w.what}};
    if (w.of) with["of"] = *w.of;
    if (w.within) with["within"] = true;
    return ask("judge", std::move(with), who.run).transform([](const Json&) {});
}

bool Agents_system::comes_to_terminals(const agents::Asker& who) {
    const auto said = ask("comes", agents::Json::object(), who.run);
    return said && said->value("comes", false);
}

bool Agents_system::sees(const agents::Asker& who, std::string_view place) {
    agents::Json with {{"place", place}};
    // An agent that is not there now is asked about by its name.
    if (!who.run && !who.owns && who.who.kind == openas::Kind::agent) with["who"] = openas::format(who.who);
    const auto said = ask("sees", std::move(with), who.run);
    return said && said->value("sees", false);
}

agents::Result<std::vector<agents::Run>> Agents_system::runs(bool ended, agents::As as) {
    if (as)
        return ask("list", {{"all", ended}, {"use", false}}, as).transform([&](const Json& said) {
            std::vector<agents::Run> out;
            for (const auto& one : said)
                if (const auto record = read_record(one)) out.push_back(theirs(*record));
            return out;
        });
    // They are asked for again and again: only what is another is told again.
    const std::scoped_lock held{lock_};
    const auto all = [&] { return runs_ | std::views::values | std::views::filter([&](const agents::Run& r) { return ended || r.active; }) | std::ranges::to<std::vector>(); };
    // Where nothing runs the manager goes, and nothing happens by then: it is not started for a look around.
    if (!mark_.empty() && !is_there(*node_, "runs")) return all();
    std::string mark;    // of the first answer
    for (agents::RunId after = 0;;) {
        const auto said = ask("list", {{"since", mark_}, {"after", after}});
        if (!said) return std::unexpected(said.error());
        if (after == 0) {
            mark = said->at("mark").get<std::string>();
            if (said->value("whole", true)) runs_.clear(), terms_.clear();
        }
        for (const auto& id : said->value("gone", std::vector<agents::RunId>{})) runs_.erase(id), terms_.erase(id);
        for (const auto& one : said->at("runs"))
            if (const auto record = read_record(one)) runs_.insert_or_assign(record->id, theirs(*record)), terms_[record->id] = record->term;
        if (!said->contains("more")) break;
        after = said->at("more").get<agents::RunId>();
    }
    mark_ = std::move(mark);
    return all();
}


void Agents_system::carried(const agents::Json& record) {
    const std::scoped_lock held{lock_};
    terms_[record.value("run", RunId{0})] = record.value("term", std::uint64_t{1});
}

agents::Result<void> Agents_system::sleep(agents::RunId run) { return ask("sleep", {{"run", run}}).transform([](const Json&) {}); }

agents::Result<void> Agents_system::wake(agents::RunId run, const agents::Start& as) {
    return ask("wake", {{"run", run}, {"arguments", as.arguments}, {"variables", as.variables.empty() ? os::env::variables() : as.variables}}).transform([&](const Json& said) { carried(said); });
}

agents::Result<agents::RunId> Agents_system::start(const agents::Start& s) {
    auto       variables = s.variables.empty() ? os::env::variables() : s.variables;
    Request asks {.path = {}, .arguments = s.arguments, .work = s.work, .finds = finds_in(variables), .person = persons_name(), .line = {},
                  .definition = Text{std::format("agents/{}/agent.toml", s.agent), s.description}, .otherwise = s.otherwise, .again = s.again};
    asks.line.as       = s.agent;
    asks.line.detached = true;
    const auto request = found(std::move(asks), home_);
    if (!request) return std::unexpected(theirs(request.error()));
    auto with = to_json(*request);
    with["variables"] = std::move(variables);
    with["by_itself"] = true;
    return ask("start", std::move(with)).transform([](const Json& said) { return said.at("run").get<RunId>(); });
}

bool Agents_system::attended(agents::RunId run) {
    const auto said = ask("attended", {{"run", run}});
    return said && said->value("attended", false);
}

std::shared_ptr<agents::Terminal> Agents_system::terminal(agents::RunId run) {
    std::uint64_t term = 1;
    {
        const std::scoped_lock held{lock_};
        if (const auto it = terms_.find(run); it != terms_.end()) term = it->second;
    }
    auto met = node_->open(terminal_of(run, term), {}, {}, 1s);
    return met ? std::make_shared<At>(std::move(*met)) : nullptr;
}

agents::Result<agents::RunId> Agents_system::run_skill(const std::filesystem::path& program, const std::filesystem::path& work, agents::As as) {
    const auto file = program.string();
    auto       variables = os::env::variables();
    auto       with = to_json(Request{.path = file, .arguments = {file}, .work = plain(work.string()), .finds = finds_in(variables), .line = {}});
    with["variables"] = std::move(variables);
    return ask("start", std::move(with), as).transform([](const Json& said) { return said.at("run").get<RunId>(); });
}

// It gets nothing whoever asks has not, and leaves nothing.
agents::Result<int> Agents_system::try_apart(const std::filesystem::path& program, const agents::Json& with, agents::As as) {
    bool held_in = false;
    auto work    = with.value("work", std::string{});
    if (as) {
        const auto said   = ask("show", {{"run", *as}});
        const auto record = said ? read_record(*said) : std::unexpected(std::string{});
        if (!record) return agents::refused(std::format("run {}", *as), std::string{agents::kNotThere});
        held_in = record->environment.finds == subos::Finds::given;
        work    = record->work;
    }
    const auto file = program.string();
    const auto variables = with.value("variables", std::vector<std::string>{});
    Request asks {.path = file, .arguments = {file}, .work = work, .finds = finds_in(variables), .person = with.value("person", std::string{}), .line = {},
                  .environment = Text{"check.toml", std::format("like = \"{}\"\n[bounds]\ntime = \"10m\"\n[keeps]\nchanges = \"discard\"\n", held_in ? "confined" : "branch")}};
    asks.line.in = asks.environment->name;
    auto request = to_json(asks);
    request["variables"] = variables;
    const auto began = ask("start", std::move(request), as);
    if (!began) return std::unexpected(began.error());
    const auto ended  = ask("wait", {{"run", began->at("run")}}, as);
    if (!ended) return std::unexpected(ended.error());
    const auto record = read_record(*ended);
    if (!record || !record->ending) return agents::refused("its end", "is not known");
    if (record->ending->how == How::refused) return std::unexpected(theirs(record->ending->why));
    return record->ending->how == How::returned ? record->ending->status : 1;
}

std::map<std::string, agents::Manner> Agents_system::manners() {
    std::map<std::string, agents::Manner> out;
    for (const auto& name : known_programs())
        if (const auto known = known_of(name); known && !known->again.empty()) out[name].again = known->again;
    std::error_code none;
    for (const auto& one : std::filesystem::directory_iterator{home_.programs(), none}) {
        const auto text = one.path().extension() == ".toml" ? read_file(one.path()) : std::expected<std::optional<std::string>, std::string>{std::nullopt};
        if (const auto asked = text && *text ? read_asked(**text) : std::expected<Asked, Problems>{Asked{}}; asked) {
            auto& is = out[one.path().stem().string()];
            is.told = asked->told, is.sessions = asked->sessions.value_or("");
            if (!asked->again.empty()) is.again = asked->again;
        }
    }
    return out;
}

agents::State Agents_system::state() {
    const auto said = ask("system", agents::Json::object());
    const auto is   = said ? read_snapshot(*said) : Snapshot{};
    agents::State out {.line = line_of(is), .facts = {}};
    for (const auto& [name, count] : {std::pair{"runs", is.running}, {"paused", is.paused}, {"lost", is.lost}, {"undecided", is.undecided}, {"questions", is.questions}})
        out.facts.emplace_back(name, std::to_string(count));
    for (const auto& service : is.services) out.facts.emplace_back("the service " + service, "runs");
    // In tenths: a few bytes are no change.
    if (is.room && is.whole && *is.whole != 0) out.facts.emplace_back("room on the disk", little_room(is) ? size_of(*is.room) : std::format("{}0%", *is.room * 10 / *is.whole));
    return out;
}

agents::Happened Agents_system::events(std::uint64_t since, agents::As as) {
    agents::Happened out {.last = since, .events = {}};
    if (since != 0 && !is_there(*node_, "runs")) return out;
    const auto said = ask("events", {{"since", since}}, as);
    if (!said) return out;
    out.last = said->value("last", since);
    for (const auto& one : said->value("events", Json::array()))
        if (const auto e = read_event(one)) out.events.push_back({.id = e->id, .weight = static_cast<agents::Weight>(e->weight), .kind = e->kind, .place = e->place, .what = e->what, .times = e->times, .problem = e->problem});
    return out;
}

void Agents_system::told_up_to(std::uint64_t id) { static_cast<void>(ask("told", {{"up_to", id}})); }

void Agents_system::happened(agents::Weight weight, std::string_view kind, std::string place, std::string what) {
    static_cast<void>(ask("happened", luban::to_json(Event{.weight = static_cast<Weight>(weight), .kind = std::string{kind}, .place = std::move(place), .what = std::move(what)})));
}

void Agents_system::note(agents::Json what) { luban::journal::append(home_.journal(), {.kind = luban::journal::Kind::Perm, .ts = {}, .fields = std::move(what)}); }

std::optional<agents::Tail> Agents_system::end_of(const std::filesystem::path& directory, std::string_view beneath, std::size_t most) {
    return luban::end_of(plain(directory.string()), beneath, most).transform([](End end) { return agents::Tail{std::move(end.text), end.whole}; });
}
std::string Agents_system::without_secrets(std::string_view text) { return luban::without_secrets(home_, text); }

// The keys are with whoever decides who may what.
void Agents_system::forget_subject(std::string_view subject) { static_cast<void>(ask("subject-gone", {{"subject", subject}})); }

agents::Result<std::string> Agents_system::new_subject(openself::Subject subject, std::string_view called, const agents::Json& more) {
    return ask("subject-new", {{"subject", openself::name_of(subject)}, {"called", called}, {"more", more}}).transform([](const Json& said) { return said.at("keys").get<std::string>(); });
}

agents::Result<std::string> Agents_system::next_key(std::string_view keys, std::span<const std::string> holds) {
    return ask("subject-next", {{"keys", keys}, {"holds", std::vector(holds.begin(), holds.end())}}).transform([](const Json& said) { return said.at("keys").get<std::string>(); });
}

std::optional<oself::Statement> Agents_system::sign(std::string_view subject, oself::Statement what) { return oself::signed_by(std::move(what), signer_of(*node_, home_, subject)); }

}  // namespace luban
