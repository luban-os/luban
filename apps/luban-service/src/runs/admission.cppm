// luban.service.runs.admission: which run a question is about, whose word it is, and what a run may be given. A program in a run
// is that run, by the door it came through; it reaches its own run and those it asked for, and what it was let; and a
// run never has more than the one that asked for it.
export module luban.service.runs.admission;

import std;
export import luban.service.runs.authority;
export import luban.service.runs.live_runs;
export import luban.environment.choice;
import openas;

export namespace luban {

// Who asks: the run's actor, or the person whose home this is.
openas::Actor asker(const Board& board, From from);
// And with what it asks: what the run, and each of those above it, was passed on by whoever started it -- another that is called
// the same has nothing of that -- and whether it read what came from outside.
Whoever       whoever(const Board& board, From from);
// What a run that goes on was started with (`luban run --may`).
std::vector<Handed> handed_to(const Record& r);
// Whether a run is the asker's own: itself, one beneath it, or one it asked for beside itself; for a person, all that
// act for them.
bool is_own(const Board& board, RunId id, From from);
// Whether it is that one, or beneath it: what it has, the asker gave it. One that was asked for beside has its owner's, though it is the asker's
// own. All are beneath a person.
bool is_beneath(const Board& board, RunId id, From from);

// The run a question is about, and whether it is the asker's own.
struct Meant {
    RunId id { 0 };
    bool  own { false };
};
std::expected<Meant, Problems> meant(const Board& board, const Json& with, From from);

// What a request comes to for whoever asks, with nothing written down and nobody asked, or every reason against it.
// `number`: the one the run will have, or would.
std::expected<Choice, Problems> chosen(const Board& board, const Request& request, From from, RunId number);

struct Admitted {
    Record record;
    bool   again { false };    // it was asked before, and the answer did not arrive: it is this one
    bool   held_unasked { false };    // it finds what it is given alone by no person's word: luban knows its program, and holds it so
};
// The record of what is asked for, written down, or every reason against it. `by_luban`: it is luban that starts it, for
// an agent that is always there, and nobody's word is needed.
std::expected<Admitted, Problems> admitted(Board& board, Authority& authority, const Request& request, From from, bool by_luban = false);

// Whether a run, with its places said by their own names, is the one that code asked for (openas 10.5). `asks`: the run the code is asked for in.
bool is_said_of_a_start(const Request& request, const Json& said, const Home& home, const Record& asks);

// A run that is there, in a line.
std::string line_of(const Record& record);

}  // namespace luban

module :private;

import luban.service.runs.links;
import luban.provision.explained;
import luban.run.shown;
import luban.environment.contents;
import luban.secrets.unsaid;
import luban.sha.sha256;
import luban.environment.launch;
import luban.home.devices;
import mcpplibs.os.env;

namespace luban {

namespace {

// What a run may use, those it asks for use of it. Under the lock. It is looked at when the run is chosen and again when
// it is let: a limit that nobody stated is taken both times from what is left then.
Problems within_its_parents(const Board& board, const Record& parent, Choice& choice) {
    Problems wrong;
    auto& limits = choice.record.environment.limits;
    // What a definition states is asked for as what is typed is; an environment that is another run's states nothing.
    const bool defined = !choice.defined.empty();
    if (const auto all = parent.environment.limits.memory_bytes) {
        const auto left = *all - std::min(*all, board.given(parent.id));
        const bool said = !choice.derived_memory && limits.memory_bytes && (choice.from.memory || defined);
        if (!said) limits.memory_bytes = left / 2, choice.derived_memory = true;
        if (*limits.memory_bytes == 0 || *limits.memory_bytes >= left)
            wrong.push_back({"limits.memory", std::format("is no less than what is left of run {}'s: {} bytes", parent.id, left), "state less, or wait for another of its runs to end"});
    }
    if (const auto all = parent.environment.limits.time) {
        const auto spent = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::milliseconds{parent.carried(now())});
        const auto left  = *all - std::min(*all, spent);
        const bool said  = !choice.derived_time && limits.time && (choice.from.time || defined);
        if (!said) limits.time = left, choice.derived_time = true;
        if (left.count() <= 0 || *limits.time > left)
            wrong.push_back({"limits.time", std::format("is more than what is left of run {}'s: {} s", parent.id, left.count()), {}});
    }
    return wrong;
}

// A word as whoever answers a question reads it: between quotes where it is not plain, with nothing in it that moves what
// stands beside it.
std::string word_of(std::string_view word) {
    if (!word.empty() && word.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_./:=@%+,~") == word.npos) return std::string{word};
    return Json(word).dump(-1, ' ', false, Json::error_handler_t::replace);
}
std::string words_of(std::span<const std::string> words) {
    return words | std::views::transform([](const std::string& w) { return word_of(w); }) | std::views::join_with(' ') | std::ranges::to<std::string>();
}

// Of an environment whose definition came with the request, that whoever asks has written it, and what it gives beyond
// the one it is like: its name alone reads as one the owner knows.
std::string written_by_whoever_asks(const Choice& choice) {
    constexpr std::size_t kShort = 100;    // bytes: more is not read in passing
    if (!choice.brought) return {};
    const std::string out  = ", which whoever asks has written";
    const auto        more = beyond(*choice.brought);
    if (choice.record.boundary == subos::Isolation::agreed || more.empty()) return out;
    std::string listed;
    for (std::size_t i = 0; i < more.size(); ++i)
        listed += std::format("{}{} {}", i == 0 ? "" : i + 1 == more.size() ? " and " : ", ", more[i].first,
                              more[i].second | std::views::transform(word_of) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
    if (listed.size() > kShort) return out + std::format(", and which gives more than `{}` (`luban may {}` shows what)", choice.brought->like, kItsNumber);
    return out + std::format(" and which, beyond `{}`, {}", choice.brought->like, listed);
}

// Of memory and of time: so much, what is left of the run it is asked for in, which is another every time, or no limit.
std::string limits_of(const Choice& choice) {
    const auto&              limits = choice.record.environment.limits;
    std::vector<std::string> stated;
    std::string              left;
    const auto add = [&](std::string_view of, bool derived, std::string so_much) {
        if (derived) left += std::format("{}{}", left.empty() ? "" : " and ", of);
        else if (!so_much.empty()) stated.push_back(std::move(so_much));
    };
    add("time", choice.derived_time, limits.time ? std::format("{} s of time", limits.time->count()) : std::string{});
    add("memory", choice.derived_memory, limits.memory_bytes ? std::format("{} of memory", bytes(*limits.memory_bytes)) : std::string{});
    if (!left.empty()) stated.push_back(std::format("what is left of run {}'s {}", *choice.record.parent, left));
    std::string out;
    for (const auto& one : stated) out += (out.empty() ? ", with " : " and ") + one;
    return out;
}

// What would be started, all of it: whoever lets it lets this.
std::string all_of(const Choice& choice, bool beside) {
    const auto& r = choice.record;
    auto out = std::format("start {}{}{}", word_of(r.path.empty() ? r.arguments.front() : r.path), r.arguments.size() > 1 ? " " : "", words_of(std::span{r.arguments}.subspan(std::min(r.arguments.size(), 1uz))));
    if (!r.path.empty() && called(r.arguments.front()) != called(r.path)) out += std::format(", called {}", word_of(r.arguments.front()));
    for (const auto& one : r.through) out += std::format(", through {}", words_of(one.command));
    if (r.again.size() > 1 && r.again != r.arguments) out += std::format(", and with {} where it is woken", words_of(std::span{r.again}.subspan(1)));
    out += std::format(", in {}", word_of(r.work));
    if (choice.agent) out += std::format(", as agent {}", *choice.agent);
    if (beside) out += ", beside what asks for it and not within that";
    if (r.linked) out += std::format(", on a network with the machines on the link {}", r.linked->link);
    const auto name = word_of(r.environment.name);
    out += r.boundary == subos::Isolation::agreed ? std::format(", in `{}`, where it may do all that its owner may", name)
                                                               : std::format(", in `{}`, held to what that gives it", name);
    return out + limits_of(choice) + written_by_whoever_asks(choice);
}

// Of what was asked and of what it comes to: whoever asks may write files that are read here, as those that say where a
// project's repository is. What is made for the run alone gives nothing that is there, and is called by its number. What
// nobody stated of what is left changes from one moment to the next, so that it is said to be that and no number.
std::string print_of(const Choice& choice) {
    const auto& r = choice.record;
    auto environment = r.environment;
    std::erase_if(environment.places, made_for_the_run);
    const auto limit = [](bool derived, auto&& so_much) { return derived ? Json("left") : so_much ? Json(*so_much) : Json(nullptr); };
    const Json limits {{"memory", limit(choice.derived_memory, environment.limits.memory_bytes)},
                       {"time", limit(choice.derived_time, environment.limits.time.transform([](std::chrono::seconds s) { return s.count(); }))}};
    environment.limits.memory_bytes.reset();
    environment.limits.time.reset();
    Json all {{"asked", to_json(choice.asked)}, {"environment", to_json(environment)}, {"limits", limits}, {"files", r.files}, {"agent", r.agent}, {"keys", r.keys}, {"copies", r.copies}, {"hide_secrets_in", r.hide_secrets_in}};
    // Where whoever asks finds programs leads to directories, which are in the environment here.
    for (const auto* word : {"once", "finds"}) all["asked"].erase(word);
    return luban::sha256::hex(all.dump(-1, ' ', false, Json::error_handler_t::replace)).substr(0, 32);
}

}  // namespace

openas::Actor asker(const Board& board, From from) {
    if (from) {
        const std::scoped_lock held{board.lock};
        if (const auto* r = board.table.find(*from))
            if (auto who = openas::parse(r->actor)) return std::move(*who);
        return {};
    }
    return {openas::Kind::person, as_actors_name(persons_name()), {}};
}

bool is_own(const Board& board, RunId id, From from) {
    const std::scoped_lock held{board.lock};
    if (!from) {
        const auto* r   = board.table.find(id);
        const auto  who = r ? openas::parse(r->actor) : std::nullopt;
        return who && !who->via.empty() && openas::parse(who->via.front())->kind == openas::Kind::person;
    }
    for (const auto* r = board.table.find(id); r;) {
        if (r->id == *from) return true;
        const auto above = r->parent ? r->parent : r->beside;
        r = above ? board.table.find(*above) : nullptr;
    }
    return false;
}

bool is_beneath(const Board& board, RunId id, From from) {
    const std::scoped_lock held{board.lock};
    return !from || std::ranges::contains(board.table.family(*from), id);
}

std::vector<Handed> handed_to(const Record& r) {
    std::vector<Handed> out;
    const auto who = r.active() ? openas::parse(r.actor) : std::nullopt;
    for (const auto& text : r.may)
        if (auto grant = who ? openas::parse_grant("agent:it=" + text) : std::nullopt) {
            grant->actor = *who;
            out.push_back({std::move(*grant), r.id, r.asked});
        }
    return out;
}

Whoever whoever(const Board& board, From from) {
    Whoever out {.who = asker(board, from)};
    const std::scoped_lock held{board.lock};
    if (const auto* r = from ? board.table.find(*from) : nullptr) out.outside = r->outside;
    for (const auto* r = from ? board.table.find(*from) : nullptr; r;) {
        for (auto& one : handed_to(*r)) out.passed.push_back({std::move(one.grant), Given::By::passed, 0});
        const auto above = r->parent ? r->parent : r->beside;
        r = above ? board.table.find(*above) : nullptr;
    }
    return out;
}

std::expected<Meant, Problems> meant(const Board& board, const Json& with, From from) {
    const auto it = with.find("run");
    if (it == with.end() || !it->is_number_unsigned()) return refused("the question", "names no run");
    const auto id = it->get<RunId>();
    {
        const std::scoped_lock held{board.lock};
        if (!board.table.find(id)) return refused(std::format("run {}", id), from ? std::string{kNotThere} : "is not there");
    }
    return Meant{id, is_own(board, id, from)};
}

std::string line_of(const Record& r) {
    std::string out = called(r.arguments.empty() ? r.path : r.arguments.front());
    for (const auto& a : r.arguments | std::views::drop(1)) out += " " + (a.contains('\n') || a.size() > 80 ? in_short(a, 63) : a);
    return in_short(out, 160);
}

std::expected<Choice, Problems> chosen(const Board& board, const Request& request, From from, RunId number) {
    // Beside the one that asks, or for a person: in no other's environment.
    const bool beside = !from || request.beside;
    // Choosing reads files, and what whoever asks has written: it holds nothing that others wait for. It is of the runs
    // as each was when it was first looked at.
    std::optional<Record>   asks;
    std::vector<RunId>      mine;
    std::map<RunId, Record> seen;
    {
        const std::scoped_lock held{board.lock};
        if (const auto* r = from ? board.table.find(*from) : nullptr) asks = *r;
        if (from) mine = board.table.family(*from);
    }
    if (!beside && !asks) return refused(std::format("run {}", *from), "is ending, and starts nothing new");
    const Record* asked_in = asks ? &*asks : nullptr;
    auto choice = choose(board.home, request, {.id = number, .parent = beside ? nullptr : asked_in, .asker = beside ? asked_in : nullptr, .run = [&](RunId other) -> const Record* {
        if (from && !std::ranges::contains(mine, other)) return nullptr;
        const std::scoped_lock held{board.lock};
        const auto* r = board.table.find(other);
        return r ? &seen.try_emplace(other, *r).first->second : nullptr;
    }});
    // A device of another computer: which of the owner's that is, is known here; whether it is reached now is found when it is used.
    std::error_code none;
    if (choice)
        for (const auto& one : choice->record.environment.devices | std::views::filter([](const auto& d) { return !node_of(d).empty(); }))
            if (const auto known = std::filesystem::exists(board.home.stays("nodes"), none) ? board.ask_service("nodes", "node-meant", {{"node", node_of(one)}}) : refused("this computer", "has to do with no other"); !known)
                return refused(std::format("devices[{}]", one), std::format("is of another computer, and {} {}", known.error().front().where, known.error().front().what), "luban node   which there are; luban node pair, at both, for one more");
    if (choice && !beside) {
        const std::scoped_lock held{board.lock};
        if (auto more = within_its_parents(board, *asks, *choice); !more.empty()) return std::unexpected(std::move(more));
    }
    return choice;
}

bool is_said_of_a_start(const Request& request, const Json& said, const Home& home, const Record& asks) {
    if (request.file || request.environment || request.definition || !request.otherwise.empty() || !request.again.empty() || request.arguments.empty()) return false;
    // Beneath whoever asks a program has the variables they give it, and is the one they find: what they may passed on with it is no more
    // the program's the code named than theirs.
    if (!request.beside && !request.may.empty()) return false;
    if (request.work != said.value("work", std::string{})) return false;
    // Which file its program is, and what starts that. By a name alone it is the one that is found here where it is given what is its
    // owner's; and beneath whoever asks, the one of that name they find: those are their own programs, in their own environment.
    const auto& name  = request.arguments.front();
    const auto  found = name.contains('/')  ? std::optional{at_its_name(asks, beneath(plain(name), request.work))}
                      : request.beside      ? mcpplibs::os::env::find_executable(name).transform([](const auto& p) { return plain(p.string()); })
                      : called(request.path) == called(name) ? std::optional{request.path} : std::nullopt;
    if (!found || request.path != *found) return false;
    if (request.beside || !request.through.empty())
        if (const auto by = through_here(*found, home); !by || request.through != *by) return false;
    const auto texts = [](const Json& of) {
        std::vector<std::string> out;
        for (const auto& one : of.is_array() ? of : Json::array({of})) out.push_back(one.is_string() ? one.get<std::string>() : one.dump());
        return out;
    };
    Asked                    line;
    std::vector<std::string> may;
    for (const auto& option : said.value("options", Json::object()).items()) {
        const auto& name = option.key();
        const auto& with = option.value();
        if (with.is_null() || with == false) continue;
        const auto text = with.is_string() ? with.get<std::string>() : with.dump();
        if (name == "in") line.in = text;
        else if (name == "branch") line.files = "branch";
        else if (name == "agent") line.agent = true;
        else if (name == "temp") line.temp = true;
        else if (name == "detach") line.detached = true;
        else if (name == "link") line.link = text;
        else if (name == "memory") line.memory = read_bytes(text);
        else if (name == "time") line.time = read_time(text);
        else if (name == "may") may = texts(with);
        else if (name == "hideSecretsIn" || name == "hide-secrets-in") line.hide_secrets_in = texts(with);
        else return false;
    }
    return request.arguments == texts(said.value("args", Json::array())) && request.line == line && request.may == may;
}

std::expected<Admitted, Problems> admitted(Board& board, Authority& authority, const Request& request, From from, bool by_luban) {
    const auto by     = whoever(board, from);
    const bool beside = !from || request.beside;
    for (const auto& text : request.may)
        if (!openas::parse_grant("agent:it=" + text)) return refused("may", std::format("`{}` does not read", text), "<effect>[@<verb>,...][#<place>,...], as in reversible@run.*#runs");
    // Its one number: it is chosen, let and written under it, so that the way to luban it is given is its own.
    RunId  number = 0;
    Record asking;
    {
        const std::scoped_lock held{board.lock};
        if (!request.once.empty())
            for (const auto& r : board.table.all() | std::views::values)
                if (r.once == request.once && (r.parent == from || r.beside == from)) return Admitted{r, true};
        const Record* asks = from ? board.table.find(*from) : nullptr;
        if (from && (!asks || asks->state == State::stopping || !asks->active())) return refused(std::format("run {}", *from), "is ending, and starts nothing new");
        const auto taken = board.table.take();
        if (!taken) return refused("the table of runs", taken.error());
        number = *taken;
        if (asks) asking = *asks;
    }

    auto choice = chosen(board, request, from, number);
    if (!choice) return std::unexpected(std::move(choice.error()));

    if (from && !request.visits.empty()) return refused("a visit", "comes from another node, and not from a run");

    // Nobody begins as an agent they do not know of: what is kept under its name would be theirs.
    if (from && choice->agent && !authority.sees(std::format("{}/{}", at::agents, *choice->agent), by))
        return refused(std::format("agent {}", *choice->agent), std::string{kNotThere});

    // One beside has what the owner could give it, so it is a thing of its own to ask. What is let is this one and no
    // other: its print is in the place.
    const bool beside_it = from && request.beside;
    const Act  act {.verb = verb(beside_it ? "run.beside" : "run.start"), .place = std::format("{}/new/{}", at::runs, print_of(*choice)), .own = !beside_it, .known = true};
    // What runs beside one that is held runs on the host: the word that one was started with is stronger than any other. One that is a
    // command of the host's was judged by it already (Manager::of_the_host).
    const auto* held_by = beside_it && asking.environment.finds == subos::Finds::given ? &asking.host : nullptr;
    const auto  lets_it = held_by ? lets(*held_by, Of_host::run) : Lets::ask;
    if (lets_it == Lets::no && !request.on_the_host)
        return refused("--beside", std::format("starts something on the host, which is not let here: `{}`, said by {}", in_words((*held_by)[Of_host::run]), held_by->by.empty() ? kDefault : std::string_view{held_by->by}),
                       "luban host   what is let, and by which file");
    const bool is_let = by_luban || request.on_the_host || lets_it == Lets::yes;
    const auto would = [&] { return all_without_secrets(board.home, explained(request, *choice, board.home)); };
    if (auto may = is_let ? std::expected<void, Problems>{} : authority.judge(act, by, all_of(*choice, beside_it), from, would, [&](const Json& said) { return is_said_of_a_start(choice->asked, said, board.home, asking); }); !may) return std::unexpected(std::move(may.error()));

    const std::scoped_lock held{board.lock};
    const Record* asks = from ? board.table.find(*from) : nullptr;
    if (choice->agent && request.visits.empty()) {
        // One that has a name does one thing at a time; what the admin of another node does here in its place is none of its own.
        for (const auto& r : board.table.all() | std::views::values) {
            const auto one = openas::parse(r.actor);
            if (!r.active() || !r.visits.empty() || !one || one->kind != openas::Kind::agent || one->name != *choice->agent) continue;
            const auto called = std::format("agent {}", *choice->agent);
            return r.state == State::asleep ? refused(called, std::format("sleeps, in run {}", r.id), std::format("luban wake {}", r.id)) : refused(called, std::format("is at work already, in run {}", r.id));
        }
    }
    if (!beside)
        if (auto more = within_its_parents(board, *asks, *choice); !more.empty()) return std::unexpected(std::move(more));
    // Whose system it is acts for nobody.
    const auto owner = read_may(board.home).transform([](const May& m) { return m.owner; }).value_or(openas::Actor{openas::Kind::person, {}, {}});
    const bool itself = !from && choice->agent && owner.kind == openas::Kind::agent && owner.name == *choice->agent;
    const bool held_unasked = choice->from.in.by == kKnown && choice->from.in.value == "confined";
    choice->record.actor  = itself ? openas::format(owner) : actor_of(*choice, request, asks);
    choice->record.asked  = now();
    choice->record.once   = request.once;
    choice->record.beside = request.beside ? from : std::nullopt;
    choice->record.on_the_host = request.on_the_host;
    choice->record.visits = request.visits.substr(request.visits.find(':') + 1);
    // What it is started with may be what was read.
    choice->record.outside = choice->record.outside || (asks && asks->outside);
    if (auto put = put_on_its_link(board, choice->record); !put) return std::unexpected(std::move(put.error()));
    if (const auto added = board.table.add(std::move(choice->record)); !added) return refused("the table of runs", added.error());
    board.held[number].begun = std::make_shared<std::atomic<bool>>(true);
    const auto record = *board.table.find(number);
    board.note(luban::journal::Kind::Lifecycle, "asked", record, {{"program", record.arguments}, {"in", record.environment.name}});
    return Admitted{record, false, held_unasked};
}

}  // namespace luban
