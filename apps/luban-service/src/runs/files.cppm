// luban.service.runs.files: the directories runs work in, and what becomes of what they changed. The histories are the versions'
// (luban.service.versions), which is asked here and by nobody else; here it is known whose branch is meant, and that a run
// stands still while its files are looked at.
export module luban.service.runs.files;

import std;
export import luban.service.runs.admission;

export namespace luban {

class Files {
public:
    explicit Files(Board& board) : board_(board) {}

    // The directories a run works in that it does not open itself: a branch of each of its project's, made when they are
    // asked for first and, asked for in a run that has one itself, of what that holds now; all of the environment it
    // shares with another run; and whatever is given to it by a run that has no more itself.
    Answer given(RunId id, Handles& out);
    // How much there is to copy, before they are.
    Answer look(RunId id);
    // Its directories to look at, as they are or as they were when it began.
    Answer open(RunId id, const Json& with, Handles& out);
    // What changed, joined with what is there, and written.
    Answer about(std::string_view verb, RunId id, const Json& with, From from, Handles brought);
    // What becomes of a run's changes is decided once, and its branches are gone then. Said again, its answer having been lost, it
    // is so already.
    Answer decide(RunId id, const Json& with);
    bool   is_decided(RunId id, std::string_view outcome) const;
    // Whether whoever asks takes what that run changed into what is in its own hands: all that a person has, or a branch
    // of its own of the same directory.
    bool in_its_hands(RunId asks, RunId id) const;
    // Whether what it changed waits for a word and changes no more, or why not.
    std::expected<void, Problems> can_be_decided(RunId id) const;
    // Whether what of it was taken goes back when somebody asks for that, or why not.
    std::expected<void, Problems> can_be_undone(RunId id) const;
    // Of a run that moves between nodes: `knows`, `leaves` and `arrives` are the versions' to do.
    Answer moves(std::string_view verb, RunId id, Json with);
    // What nobody can ask for any more goes: the branches of runs that were decided about, where whoever was to see to that ended
    // before, and what was kept of what was taken long ago.
    void tidy();
    // Whether it is this program that holds the run still for a moment.
    bool holds_still(RunId id) const { return still_ == id; }

private:
    Answer   versions(std::string_view verb, const Json& with, Handles handles = {}, Handles* brought = nullptr);
    Answer   in_the_hands_of(RunId id, Handles& out);
    Problems from_what_is_held(const Record& above, const Record& record, Json& told, Handles& out);
    Answer   still(RunId id, const std::function<Answer()>& what);
    std::expected<Record, Problems> with_branches(RunId id, bool to_change) const;
    std::expected<Record, Problems> taken(RunId id) const;
    std::optional<RunId>            owner_of(const Record& record, const std::string& at) const;
    void                            let_go(RunId id);

    Board&             board_;
    std::atomic<RunId> still_ { 0 };
    Turns              deciding_;    // about which run
    std::set<RunId>    not_gone_;    // whose branches could not be removed, by the board's lock
};

}  // namespace luban

module :private;

import luban.provision.places;
import luban.environment.contents;
import luban.ipc.client;
import luban.subos.core.path;

namespace luban {

using namespace std::chrono_literals;

namespace {

constexpr auto kUndone = std::chrono::days{7};    // as long as somebody needs to find that what they took was not what they meant

Json places_of(const Record& r) {
    Json out = Json::array();
    for (const auto& b : r.branches) {
        Json one {{"at", b.at}};
        const auto& places = r.environment.places;
        if (const auto it = std::ranges::find(places, b.at, &subos::Place::at); it != places.end())
            one.update({{"hidden", it->hidden}, {"read_only", it->read_only}});
        out.push_back(std::move(one));
    }
    return out;
}

}  // namespace

Answer Files::versions(std::string_view verb, const Json& with, Handles handles, Handles* brought) {
    // Where the runs it is about have marks in place of secrets.
    auto ask = with;
    ask["hiding"] = Json::array();
    {
        const std::scoped_lock held{board_.lock};
        for (const auto* name : {"run", "of"})
            if (const auto it = with.find(name); it != with.end() && !it->is_null())
                if (const auto* r = board_.table.find(it->get<RunId>()); r && !r->hide_secrets_in.empty()) ask["hiding"].push_back({{"run", r->id}, {"in", r->hide_secrets_in}});
    }
    return board_.ask_service("versions", verb, ask, std::move(handles), brought);
}

// The run whose branch of `at` a run works on: its own, or that of the one it shares with.
std::optional<RunId> Files::owner_of(const Record& record, const std::string& at) const {
    const auto id = record.branches.empty() ? record.shares : std::optional{record.id};
    const std::scoped_lock held{board_.lock};
    const auto* owner = id ? board_.table.find(*id) : nullptr;
    if (!owner || owner->outcome != Outcome::undecided || !std::ranges::contains(owner->branches, at, &Branch::at)) return std::nullopt;
    return id;
}

bool Files::in_its_hands(RunId asks, RunId id) const {
    std::optional<Record> who, whose;
    {
        const std::scoped_lock held{board_.lock};
        if (const auto* r = board_.table.find(asks)) who = *r;
        if (const auto* r = board_.table.find(id)) whose = *r;
    }
    if (!who || !whose || whose->branches.empty()) return false;
    return who->environment.finds == subos::Finds::all || owner_of(*who, whose->branches.front().at).has_value();
}

// Holds the programs of a run still while `what` goes on. Whatever comes of it, one that ran runs again; if this
// program ends meanwhile, the next one sees to that.
Answer Files::still(RunId id, const std::function<Answer()>& what) {
    static std::mutex one_at_a_time;
    const std::scoped_lock one{one_at_a_time};
    bool runs = false;
    {
        const std::scoped_lock held{board_.lock};
        runs = board_.table.find(id)->state == State::running;
        if (runs) {
            still_ = id;
            board_.change(id, [](Record& r) { r.still = true; });
        }
    }
    const bool held_still = runs && board_.act(id, "pause").has_value();
    auto said = what();
    bool resume = false;
    if (runs) {
        const std::scoped_lock held{board_.lock};
        resume = held_still && board_.table.find(id)->state != State::paused;    // somebody may have paused it for good
        board_.change(id, [](Record& r) { r.still = false; });
        still_ = 0;
    }
    if (resume) static_cast<void>(board_.act(id, "resume"));
    return said;
}

Answer Files::given(RunId id, Handles& out) {
    Record r;
    std::optional<Record> above, shared, earlier;
    {
        const std::scoped_lock held{board_.lock};
        r = *board_.table.find(id);
        if (r.parent) if (const auto* p = board_.table.find(*r.parent)) above = *p;
        if (r.shares) if (const auto* s = board_.table.find(*r.shares)) shared = *s;
        if (r.upon) if (const auto* e = board_.table.find(*r.upon)) earlier = *e;
    }
    if (r.shares) {
        const auto whose = std::format("run {}", *r.shares);
        if (!shared || (!shared->branches.empty() && shared->outcome != Outcome::undecided)) return refused(whose, "has no files any more");
        // Its supervisor has every one of them in its hands; without it, the branches can be opened again.
        if (auto all = in_the_hands_of(shared->id, out)) return all;
        if (shared->branches.empty()) return Json::array();
        return versions("files", {{"run", shared->id}, {"places", places_of(*shared)}}, {}, &out);
    }
    Json told = Json::array();
    if (!r.branches.empty()) {
        Json ask {{"run", id}, {"places", places_of(r)}};
        // Of a directory whoever asks has a branch of it begins from what is in that. One that is held to what it was given
        // has no other to give: that is asked here once more, where the directories are opened.
        std::optional<RunId> owner;
        Json theirs = Json::array();
        for (std::size_t i = 0; above && i < r.branches.size(); ++i) {
            const auto of = owner_of(*above, r.branches[i].at);
            if (!of && above->environment.finds == subos::Finds::given)
                return refused(r.branches[i].at, std::format("is no directory run {} has a branch of, and it is held to what it was given", above->id));
            if (of) owner = of, theirs.push_back(ask["places"][i]);
        }
        if (owner) {
            const auto now = still(*owner, [&] { return versions("commit", {{"run", *owner}, {"places", theirs}, {"label", std::format("before run {}", id)}}); });
            if (!now) return now;
            ask["of"] = *owner;
            for (auto& p : ask["places"])
                for (std::size_t i = 0; i < now->size() && i < theirs.size(); ++i)
                    if (theirs[i]["at"] == p["at"]) p["version"] = (*now)[i]["version"];
        }
        // What is a branch of a branch begins with what is on that now.
        if (earlier && !owner)
            for (auto& p : ask["places"])
                if (const auto b = std::ranges::find(earlier->branches, p["at"].get<std::string>(), &Branch::at); b != earlier->branches.end() && !b->began.empty()) p["version"] = b->began;
        auto made = versions("derive", ask, {}, &out);
        if (!made) return made;
        const std::scoped_lock held{board_.lock};
        board_.change(id, [&](Record& r) {
            for (std::size_t i = 0; i < r.branches.size() && i < made->size(); ++i) {
                r.branches[i].began  = (*made)[i].value("began", std::string{});
                r.branches[i].marked = (*made)[i].value("marked", std::vector<std::string>{});
                // With those their links led to: they are hidden from what this one asks for as well.
                for (auto& one : (*made)[i].value("hiding", std::vector<std::string>{}))
                    if (!std::ranges::contains(r.hide_secrets_in, one)) r.hide_secrets_in.push_back(std::move(one));
            }
        });
        told = std::move(*made);
    }
    if (above && above->environment.finds == subos::Finds::given)
        if (auto wrong = from_what_is_held(*above, r, told, out); !wrong.empty()) return std::unexpected(std::move(wrong));
    return told;
}

// Every directory a run's supervisor holds, by the names the run knows them by.
Answer Files::in_the_hands_of(RunId id, Handles& out) {
    auto said = board_.node->call_with(board_.supervisor(id), Json{{"do", "files"}}.dump(), {}, 10s);
    if (!said) return refused(std::format("run {}", id), "has no supervisor that answers");
    return joined(*said, &out);
}

// A run that was asked for in one that has only what it was given is given its directories by that one's: each is
// opened beneath a directory its supervisor holds, by names that are directories themselves, so that no link leads out.
Problems Files::from_what_is_held(const Record& above, const Record& r, Json& told, Handles& out) {
    Handles held;
    const auto names = in_the_hands_of(above.id, held);
    if (!names) return names.error();
    Problems wrong;
    for (const auto& p : r.environment.places) {
        const auto kind = p.from.starts_with(kHost) ? kHost : kApart;
        const auto path = source(p, kind);
        if (!path) continue;
        bool given = false;
        for (std::size_t i = 0; i < names->size() && i < held.size() && !given; ++i) {
            const auto& places = above.environment.places;
            const auto  q      = std::ranges::find(places, (*names)[i].value("at", std::string{}), &subos::Place::at);
            const auto  whole  = q == places.end() ? std::nullopt : source(*q, kind);
            const auto  rest   = whole ? subos::below(*path, *whole) : std::nullopt;
            if (!rest) continue;
            auto directory = beneath(held[i], rest->empty() ? "." : *rest);
            if (!directory.valid()) continue;
            out.push_back(std::move(directory));
            told.push_back({{"at", p.at}});
            if ((*names)[i].value("only_read", false)) told.back()["only_read"] = true;    // it cannot be written through here either
            given = true;
        }
        if (!given) wrong.push_back({p.at, std::format("is not beneath a directory run {} has: {}", above.id, *path), {}});
    }
    return wrong;
}

// A run that has branches of its own, and whose changes may still be decided about.
std::expected<Record, Problems> Files::with_branches(RunId id, bool to_change) const {
    const auto run = std::format("run {}", id);
    const std::scoped_lock held{board_.lock};
    const auto& r = *board_.table.find(id);
    if (r.shares) return refused(run, std::format("works on the files of run {}", *r.shares));
    if (r.branches.empty()) return refused(run, "works on the original files: what it changed is changed there");
    if (r.outcome == Outcome::none) return refused(run, "changed nothing");
    if (r.outcome != Outcome::undecided) return refused(run, std::format("had changes, which were {}", name_of(r.outcome)));
    if (r.is_away()) return refused(run, std::format("is at {}, with what it changed", r.away->called), std::format("luban move {}:{}", r.away->called, r.away->run));
    if (r.active() && r.branches.front().began.empty()) return refused(run, "has no files yet");
    if (to_change) {
        if (r.active()) return refused(run, std::format("is {}", name_of(r.state)), std::format("luban stop {}, or wait for its end", id));
        for (const auto& other : board_.table.all() | std::views::values)
            if (other.active() && other.shares == id) return refused(run, std::format("has files run {} still works on", other.id), std::format("luban stop {}", other.id));
    }
    return r;
}

std::expected<Record, Problems> Files::taken(RunId id) const {
    const auto run = std::format("run {}", id);
    const std::scoped_lock held{board_.lock};
    const auto& r = *board_.table.find(id);
    if (r.can_be_undone(now())) return r;
    if (r.outcome != Outcome::taken) return refused(run, r.branches.empty() ? "has no branch: what it changed is changed there" : r.outcome == Outcome::undecided ? "has changes nobody has taken" : std::format("had changes, which were {}", name_of(r.outcome)));
    return refused(run, r.undo ? std::format("was taken more than {} days ago, and what was here before is not kept any more", kUndone.count()) : "was taken, and what was here before is not kept");
}

std::expected<void, Problems> Files::can_be_undone(RunId id) const { return taken(id).transform([](const auto&) {}); }

// The branches of a run that was decided about go. Of what was taken the versions stay, for whoever asks for that back. It is
// written down before that they are to go, so that whoever ends meanwhile leaves none that waits for a word and is not whole.
void Files::let_go(RunId id) {
    Record r;
    {
        const std::scoped_lock held{board_.lock};
        const auto* there = board_.table.find(id);
        if (!there || !there->going) return;
        r = *there;
    }
    const auto gone = versions(r.undo ? "rest" : "drop", {{"run", id}, {"places", places_of(r)}});
    const std::scoped_lock held{board_.lock};
    if (!gone) {    // the next look asks again, and it is written down once
        if (not_gone_.insert(id).second) board_.note(luban::journal::Kind::Lifecycle, "not removed", r, {{"why", text_of(gone.error())}});
        return;
    }
    board_.change(id, [](Record& r) { r.going = false; });
}

void Files::tidy() {
    std::vector<RunId> going;
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& [id, r] : board_.table.all()) {
            const bool over = r.outcome == Outcome::taken && r.undo && !r.can_be_undone(now());
            if (over || r.going) going.push_back(id);
            if (over) board_.change(id, [](Record& r) { r.undo.reset(), r.going = true; });
        }
    }
    for (const auto id : going) {
        const Turns::Turn turn{deciding_, std::to_string(id)};
        let_go(id);
    }
}

std::expected<void, Problems> Files::can_be_decided(RunId id) const {
    if (const auto r = with_branches(id, true); !r) return std::unexpected(r.error());
    return {};
}

Answer Files::look(RunId id) {
    Record r;
    {
        const std::scoped_lock held{board_.lock};
        r = *board_.table.find(id);
    }
    return versions("look", {{"run", id}, {"places", places_of(r)}});
}

Answer Files::moves(std::string_view verb, RunId id, Json with) {
    Record r;
    {
        const std::scoped_lock held{board_.lock};
        r = *board_.table.find(id);
    }
    auto places = places_of(r);
    for (std::size_t i = 0; i < places.size(); ++i) places[i]["version"] = r.branches[i].began;
    with["run"] = id, with["places"] = std::move(places);
    return versions(verb, with);
}

Answer Files::open(RunId id, const Json& with, Handles& out) {
    const auto r = with_branches(id, false);
    if (!r) return std::unexpected(r.error());
    return versions(with.value("began", false) ? "began" : "files", {{"run", id}, {"places", places_of(*r)}}, {}, &out);
}

Answer Files::about(std::string_view verb, RunId id, const Json& with, From from, Handles brought) {
    const bool back = with.value("back", false);    // what was taken goes back
    const auto r = back ? taken(id) : with_branches(id, verb != "changes" && verb != "texts");
    if (!r) return std::unexpected(r.error());
    Json ask {{"run", id}, {"places", places_of(*r)}};
    for (const auto* more : {"paths", "ours", "theirs", "settled", "merged", "fresh", "back"})
        if (const auto it = with.find(more); it != with.end()) ask[more] = *it;
    // They come to whoever asks: a person's directory, or the branch of the run that asks. One that is held has no
    // other, and where it has none any more, nothing comes to it: the person's directory is not its.
    std::optional<RunId> into;
    if (from) {
        Record asks;
        {
            const std::scoped_lock held{board_.lock};
            asks = *board_.table.find(*from);
        }
        into = owner_of(asks, r->branches.front().at);
        if (into) ask["of"] = *into;
        else if (asks.environment.finds == subos::Finds::given && verb != "changes" && verb != "texts")
            return refused(std::format("run {}", *from), "has no branch any more to take into", std::format("luban take {}", id));
    }
    if (back) ask["half"] = r->half_taken();
    if (back && into) return refused(std::format("run {}", *from), std::format("works on a branch of its own, and run {} was taken into its person's directory", id));
    // Before anything is written it is known what of it goes back, and where to.
    const bool begins = verb == "write" && !into && !back;
    if (begins) {
        ask["again"] = r->undo.has_value();
        const std::scoped_lock held{board_.lock};
        board_.change(id, [names = read_names(with.value("names", Json::array()))](Record& r) {
            if (!r.undo) r.undo.emplace();
            r.undo->add(names);
        });
    }
    if (verb == "write" && back && !r->half_taken()) {
        const Turns::Turn turn{deciding_, std::to_string(id)};
        {
            const std::scoped_lock held{board_.lock};
            board_.change(id, [](Record& r) {
                r.going = false;
                // Whoever has begun to take it back is let finish.
                if (r.undo) r.undo->until = std::max<std::int64_t>(r.undo->until, now() + std::chrono::milliseconds{1h}.count());
            });
        }
        if (auto there = versions("restore", {{"run", id}, {"places", places_of(*r)}}); !there) return there;
    }
    const auto done = [&] { return versions(verb, ask, std::move(brought)); };
    auto said = into && verb == "meet" ? still(*into, done) : done();
    if (!begins || !said || !said->contains("why")) return said;
    // It did not write it. Where nothing is written nothing is to go back but what was before.
    if (!said->value("in_part", true)) {
        const std::scoped_lock held{board_.lock};
        board_.change(id, [&](Record& now) { now.undo = r->undo; });
    }
    return std::unexpected(read_problems(said->at("why")));
}

bool Files::is_decided(RunId id, std::string_view outcome) const {
    const std::scoped_lock held{board_.lock};
    const auto* r = board_.table.find(id);
    if (!r || r->branches.empty() || name_of(r->outcome) != outcome) return false;
    return r->outcome != Outcome::undecided || !r->undo;    // with one a taking of it was ended on its way
}

Answer Files::decide(RunId id, const Json& with) {
    const auto word    = with.value("outcome", std::string{});
    const auto outcome = word == name_of(Outcome::taken) ? Outcome::taken : word == name_of(Outcome::dropped) ? Outcome::dropped : word == name_of(Outcome::undecided) ? Outcome::undecided : Outcome::none;
    const Turns::Turn turn{deciding_, std::to_string(id)};
    if (is_decided(id, word)) return nothing();
    if (outcome == Outcome::undecided) {    // it was taken back, and its branches are there again
        const auto r = taken(id);
        if (!r) return std::unexpected(r.error());
        {
            const std::scoped_lock held{board_.lock};
            board_.change(id, [](Record& r) { r.outcome = Outcome::undecided, r.undo.reset(); });
            board_.note(luban::journal::Kind::Lifecycle, "taken back", *board_.table.find(id));
        }
        static_cast<void>(versions("undone", {{"run", id}, {"places", places_of(*r)}}));    // else it takes room until the run goes
        return nothing();
    }
    const auto r = with_branches(id, true);
    if (!r) return std::unexpected(r.error());
    // What was written of it would be nobody's then, and what was there before is known by this run alone.
    std::error_code none;
    if (outcome == Outcome::dropped && r->half_taken() && std::filesystem::exists(r->branches.front().at, none))
        return refused(std::format("run {}", id), "was taken in part, and what was written of it would stay", std::format("luban take --undo {0} takes that back, and luban take {0} does the rest", id));
    const bool undone = outcome == Outcome::taken && r->undo;
    if (undone)
        if (auto kept = versions("keep", {{"run", id}, {"places", places_of(*r)}}); !kept) return kept;
    // What a taking that was ended has left.
    std::error_code ignored;
    std::filesystem::remove_all(board_.home.taking(id), ignored);
    {
        const std::scoped_lock held{board_.lock};
        board_.change(id, [&](Record& r) {
            r.outcome = outcome, r.going = true;
            if (undone) r.undo->until = now() + std::chrono::milliseconds{kUndone}.count();
            else r.undo.reset();
        });
        board_.note(luban::journal::Kind::Lifecycle, name_of(outcome), *board_.table.find(id));
    }
    let_go(id);
    return nothing();
}

}  // namespace luban
