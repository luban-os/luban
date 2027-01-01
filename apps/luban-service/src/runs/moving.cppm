// luban.service.runs.moving: a run that goes on at another node of its owner's (`luban move 12 study`), an experiment both nodes are
// told to try (`luban node set --try move`). What goes is what the run is: its words, what its program saved or the session it wrote,
// and its branches with what they began with. Its rights do not go: the environment of that name there holds it, as it is there.
//
// AT NO MOMENT DO TWO ACT. The run sleeps here before anything of it leaves. The other node makes it ready and starts nothing. Then it is
// written down here that it is that one's (`Record::away`, settled): that is where it changes hands. Before that it goes on here
// whatever happened; from then on it does not until it comes back. The other one begins when it is told to, and nothing before. Where
// that was lost it is told again from here (`Record::owed`), and asks here itself (`moved`): one of the two reaches the other.
//
// Whichever node reaches the other begins: the one a run leaves speaks with `luban __come` there; or the one it comes to starts `luban
// __give` at the other, which hands its streams to this service. What is said is the same.
export module luban.service.runs.moving;

import std;
export import luban.service.runs.admission;
export import luban.service.runs.carriers;
export import luban.service.runs.files;

export namespace luban {

class Moving {
public:
    struct Needs {
        std::function<Answer()>                                                     who;         // whose node this is, and which others there are
        std::function<void(RunId, const Ending&)>                                   finish;      // under the board's lock
        std::function<void(RunId)>                                                  look;        // at what one that has ended changed
        std::function<void(Weight, std::string_view kind, RunId, std::string what)> happened;
        std::function<void(std::function<void()>)>                                  later;
    };
    Moving(Board& board, Authority& authority, Carriers& carriers, Files& files, Needs needs)
        : board_(board), authority_(authority), carriers_(carriers), files_(files), needs_(std::move(needs)) {}

    // `luban move <run> <node>`: whether the run can go, before anybody is asked, and the move itself.
    std::expected<void, Problems> can_go(RunId id) const;
    // `streams`: of whoever came for it; without them the node is gone to from here.
    Answer                        go(RunId id, const std::string& node, Handles streams = {});
    // One comes: what whoever brings it says, a step at a time (luban.cli.move).
    Answer comes(const Json& with);
    // Whether the run went, for the node that was to have it.
    Answer moved(const Json& with);
    // What is not settled, by a manager before this one or since the way there was lost, is. Whether something is left that is not.
    bool look();

private:
    struct Offer;
    std::expected<Record, Problems> find(RunId id) const;
    std::expected<Json, Problems>   offer_of(const Record& r, const std::string& way) const;
    Answer                          packed(const Record& r, const Json& has, const std::filesystem::path& into);
    void                            stays(RunId id, const std::string& way);
    void                            is_told(RunId id, const std::string& way);
    Request                         asked_for(const Json& offer) const;
    std::optional<RunId>            here_before(const std::string& known_as) const;
    Answer                          ready(const Json& with);
    void                            begins(RunId id);
    void                            is_not_to_come(RunId id);
    void                            settle(RunId id);
    void                            wakes(RunId id, std::string_view what);
    void                            tell_what_is_owed(RunId id);

    Board&          board_;
    Authority&      authority_;
    Carriers&       carriers_;
    Files&          files_;
    Needs           needs_;
    Turns           turns_;
    std::mutex      lock_;            // of what follows
    std::set<RunId> going_;           // whose move this program is in the middle of
    std::set<RunId> settling_;
    std::map<RunId, std::pair<std::chrono::steady_clock::time_point, std::chrono::seconds>> next_;    // when a node that is not reached is tried again
    std::map<std::string, Record> were_;    // by the way, runs that were here before: as they were, until it is known that they are back
};

}  // namespace luban

module :private;

import luban.environment.contents;
import luban.environment.launch;
import luban.home.programs;
import luban.provision.places;
import luban.service.nodes.settings;
import luban.subos.core;
import luban.subos.core.path;
import openkal.stream;
import openkal.timeout;
import openkal.types;
import mcpplibs.os.env;
import mcpplibs.os.process;

namespace luban {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr int           kMoves    = 1;       // of what the two say to each other
constexpr auto          kReached  = 45s;     // until whoever is there has answered first
constexpr auto          kReady    = 30min;   // for all of it to get there and be laid out
constexpr auto          kTold     = 60s;
constexpr auto          kAgain    = 20s;     // between two questions of one that does not know whether it goes on
constexpr std::uint32_t kWakes    = 3;       // one that goes on here, where whoever wakes it ends before it is there
constexpr std::uint64_t kMost     = 64ull << 30;    // bytes of one move
constexpr std::size_t   kLine     = 1u << 20;       // bytes of one line

std::string of(RunId id) { return std::format("run {}", id); }

// Whoever takes one, as this program speaks with them: lines of JSON, and files between them.
class There {
public:
    // luban there, started for this over the way between the two nodes.
    static std::expected<There, Problems> at(const Home& home, const std::string& node, std::vector<std::string> words) {
        words.insert_range(words.begin(), std::array<std::string, 2>{"at", node});
        const auto command = command_of(Part::luban, words);
        os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
        how.cwd      = home.root;
        how.in       = os::process::stdio::pipe;
        how.own_unit = true;
        how.env      = {{std::string{kHome}, home.root.string()}};
        auto began   = os::process::process::spawn(how);
        if (!began) return refused("the way there", std::format("cannot be opened: {}", began.error().message()));
        const auto p    = std::make_shared<os::process::process>(std::move(*began));
        const auto said = std::make_shared<Said>();
        // What it says beside is why nothing came of it.
        std::thread([p, said] {
            for (;;) {
                const auto piece = p->read_error_for(200ms);
                if (!piece || (*piece && (*piece)->empty())) return;
                if (!*piece) continue;
                const std::scoped_lock held{said->lock};
                if (said->text.size() < 4000) said->text += **piece;
            }
        }).detach();
        There out;
        out.said_  = said;
        out.read_  = [p](std::chrono::milliseconds most) -> std::optional<std::string> {
            auto piece = p->read_output_for(most);
            return !piece ? std::optional<std::string>{""} : *piece ? std::optional<std::string>{std::move(**piece)} : std::nullopt;
        };
        out.write_ = [p](std::string_view bytes) { return p->write(bytes).has_value(); };
        out.end_   = std::shared_ptr<void>{nullptr, [p](void*) {
            p->close_input();
            std::thread([p] {
                if (const auto ended = p->wait_for(5s); ended && *ended) return;
                p->end_unit(), p->kill(), static_cast<void>(p->wait());
            }).detach();
        }};
        return out;
    }
    // Somebody who came here for it: what they say is read from the first of these, and they read the second.
    static There by(Handles streams) {
        const auto all = std::make_shared<Handles>(std::move(streams));
        const auto at  = [all](std::size_t i) { return kal_stream{static_cast<std::uintptr_t>((*all)[i].value())}; };
        There out;
        out.read_ = [all, at](std::chrono::milliseconds most) -> std::optional<std::string> {
            std::string piece(1 << 16, '\0');
            const auto n = kal_timeout_read(at(0), piece.data(), piece.size(), static_cast<kal_u64>(std::chrono::nanoseconds{most}.count()));
            if (n == -kal_err_again) return std::nullopt;
            piece.resize(static_cast<std::size_t>(std::max<kal_intptr>(n, 0)));
            return piece;
        };
        out.write_ = [all, at](std::string_view bytes) {
            while (!bytes.empty()) {
                const auto n = kal_stream_write(at(1), bytes.data(), bytes.size());
                if (n <= 0) return false;
                bytes.remove_prefix(static_cast<std::size_t>(n));
            }
            return true;
        };
        return out;
    }

    std::expected<void, Problems> tell(const Json& line) { return put(line.dump(-1, ' ', false, Json::error_handler_t::replace) + "\n"); }
    std::expected<void, Problems> put(std::string_view bytes) {
        if (write_(bytes)) return {};
        return std::unexpected(lost());
    }
    // Its next line, or why there is none: what it refuses is a line as well.
    std::expected<Json, Problems> hears(std::chrono::milliseconds most) {
        for (const auto until = Clock::now() + most;;) {
            if (const auto end = came_.find('\n'); end != came_.npos) {
                auto line = Json::parse(came_.substr(0, end), nullptr, false);
                came_.erase(0, end + 1);
                if (!line.is_object()) return std::unexpected(lost());
                if (line.contains("refused")) return std::unexpected(read_problems(line["refused"]));
                return line;
            }
            if (Clock::now() > until) return refused("the other node", "did not answer in time");
            const auto piece = read_(200ms);
            if ((piece && piece->empty()) || came_.size() > kLine) return std::unexpected(lost());
            if (piece) came_ += *piece;
        }
    }

private:
    struct Said {
        std::mutex  lock;
        std::string text;
    };
    Problems lost() const {
        std::string text;
        if (said_) {
            std::this_thread::sleep_for(50ms);    // for its last words
            const std::scoped_lock held{said_->lock};
            text = said_->text;
        }
        while (!text.empty() && text.back() == '\n') text.pop_back();
        return {{"the other node", text.empty() ? "is reached no more" : std::format("said: {}", text), {}}};
    }
    std::function<std::optional<std::string>(std::chrono::milliseconds)> read_;    // nothing: none came in that time; empty: its end
    std::function<bool(std::string_view)>                                write_;
    std::shared_ptr<void>                                                end_;
    std::shared_ptr<Said>                                                said_;
    std::string                                                          came_;
};

bool is_tried(const Home& home) { return node_settings(home).transform([](const Node_settings& s) { return std::ranges::contains(s.tries, kMove); }).value_or(false); }
Problems not_tried() { return {{"to move runs between nodes", "is an experiment, which this node is not told to try", "luban node set --try move"}}; }

// Where a directory its programs find is outside of the run: beneath luban's own for the run, or the person's.
std::optional<fs::path> outside_of_it(const Home& home, const Record& r, const std::string& path) {
    const subos::Place*        by = nullptr;
    std::optional<std::string> rest;
    for (const auto& p : r.environment.places)
        if (const auto more = subos::below(path, p.at); more && (!by || p.at.size() > by->at.size())) by = &p, rest = *more;
    if (!by) return r.environment.finds == subos::Finds::all ? std::optional{fs::path{path}} : std::nullopt;
    fs::path base;
    if (const auto host = source(*by, kHost)) base = *host;
    else if (const auto own = source(*by, kOwn)) base = own->starts_with(kAgents) ? home.root / *own : home.own(r.id) / *own;
    else return std::nullopt;
    return rest->empty() ? base : base / *rest;
}

// The session its program has: the last it wrote that says it is of the directory the run works in, or the one it came with; by its name
// beneath the directory of all sessions. Programs name the files as they like; which directory a session is of is in its first lines.
std::optional<std::string> last_session(const fs::path& all, const std::vector<std::string>& works, const std::string& came_with, std::int64_t since) {
    std::optional<std::string> out;
    std::error_code            none;
    fs::file_time_type         last {};
    const auto                 words = works | std::views::transform([](const auto& at) { return std::format("\"cwd\":{}", Json(at).dump()); }) | std::ranges::to<std::vector>();
    for (fs::recursive_directory_iterator it {all, fs::directory_options::skip_permission_denied, none}, end; !none && it != end; it.increment(none)) {
        if (it.depth() >= 1 && it->is_directory(none)) it.disable_recursion_pending();
        if (!it->is_regular_file(none) || it->path().extension() != ".jsonl") continue;
        const auto at = it->last_write_time(none);
        const auto name = plain(it->path().lexically_relative(all).string());
        if (none || (out && at <= last)) continue;
        if (name == came_with) {
            out = name, last = at;
            continue;
        }
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::file_clock::to_sys(at).time_since_epoch()).count();
        if (ms + 2000 < since) continue;
        std::string   head(8192, '\0');
        std::ifstream file {it->path(), std::ios::binary};
        file.read(head.data(), static_cast<std::streamsize>(head.size()));
        head.resize(static_cast<std::size_t>(file.gcount()));
        if (std::ranges::none_of(words, [&](const auto& word) { return head.contains(word); })) continue;
        out = name, last = at;
    }
    return out;
}

// The session a run would go on with.
struct Session {
    fs::path    all;     // where all of them are
    std::string name;    // beneath that; empty: it has written none
};
Session session_of(const Home& home, const Record& r) {
    Session out {.all = outside_of_it(home, r, r.sessions).value_or(fs::path{}), .name = {}};
    // A branch may lie at another name than its project's: a program of this system knows the directory by that, an image by the project's.
    std::vector works {r.work};
    for (const auto& [at, there] : r.elsewhere)
        if (const auto rest = subos::below(r.work, at)) works.push_back(rest->empty() ? there : std::format("{}/{}", there, *rest));
    if (!out.all.empty()) out.name = last_session(out.all, works, r.session, r.asked).value_or("");
    return out;
}
// The words by which its program goes on with that: by its name in the run, or, where this system shows a directory at no other name, by
// where it lies.
std::vector<std::string> words_with(const Home& home, const Record& r, const std::string& session) {
    auto       out = r.own_words;
    const auto all = subos::abilities().names ? r.sessions : outside_of_it(home, r, r.sessions).transform([](const fs::path& p) { return plain(p.string()); }).value_or(r.sessions);
    for (const auto& word : r.resume) out.push_back(word == "${session}" ? std::format("{}/{}", all, session) : word);
    return out;
}

// Every file beneath one, by its name from there.
std::vector<std::string> files_beneath(const fs::path& top) {
    std::vector<std::string> out;
    std::error_code          none;
    for (fs::recursive_directory_iterator it {top, none}, end; !none && it != end; it.increment(none))
        if (it->is_regular_file(none) && !it->is_symlink(none)) out.push_back(plain(it->path().lexically_relative(top).string()));
    std::ranges::sort(out);
    return out;
}

// Whether all of the first file is how the second one begins.
bool is_the_begin_of(const fs::path& first, const fs::path& second) {
    std::error_code none;
    if (fs::file_size(first, none) > fs::file_size(second, none) || none) return false;
    std::ifstream a {first, std::ios::binary}, b {second, std::ios::binary};
    std::string   one(1 << 16, '\0'), two(1 << 16, '\0');
    while (a.read(one.data(), static_cast<std::streamsize>(one.size())), a.gcount() > 0) {
        b.read(two.data(), a.gcount());
        if (b.gcount() != a.gcount() || !std::equal(one.begin(), one.begin() + a.gcount(), two.begin())) return false;
    }
    return true;
}

Ending ending_in(const Json& said) {
    Ending out {.how = How::returned, .status = said.value("status", 0), .why = {}};
    for (const auto one : {How::returned, How::terminated, How::memory, How::time, How::not_known})
        if (name_of(one) == said.value("how", std::string{})) out.how = one;
    return out;
}

// A name another node says for a file here: beneath the directory that is meant, whatever it is.
bool stays_beneath(std::string_view name) { return !name.empty() && subos::plain_path(name); }

}  // namespace

std::expected<Record, Problems> Moving::find(RunId id) const {
    const std::scoped_lock held{board_.lock};
    const auto* r = board_.table.find(id);
    return r ? std::expected<Record, Problems>{*r} : refused(of(id), "is not there");
}

// ── one that goes ────────────────────────────────────────────────────

std::expected<void, Problems> Moving::can_go(RunId id) const {
    if (!is_tried(board_.home)) return std::unexpected(not_tried());
    const auto r = find(id);
    if (!r) return std::unexpected(r.error());
    const auto no = [&](std::string what, std::string help = {}) { return refused(of(id), std::move(what), std::move(help)); };
    if (r->away) return r->away->settled ? no(std::format("is at {} already, as run {} there", r->away->called, r->away->run), std::format("luban move {}:{}", r->away->called, r->away->run)) : no("is on its way to another node");
    if (r->came && !r->came->settled) return no(std::format("came from {}, and whether it goes on here is still being settled", r->came->called));
    if (r->state != State::running && r->state != State::asleep && !r->waits())
        return no(r->active() ? std::format("is {}", name_of(r->state)) : "has ended, and nothing of it waits for a word", r->state == State::paused ? std::format("luban resume {}", id) : std::string{});
    if (r->parent || r->beside) return no(std::format("belongs to run {}, which asked for it", r->parent.value_or(r->beside.value_or(0))));
    if (r->shares) return no(std::format("works on the files of run {}", *r->shares));
    if (r->flow) return no("is an action flow, which is over soon");
    const auto& e = r->environment;
    if (e.kernel != subos::Kernel::outer) return no("is a machine, and a machine stays where it is");
    if (const auto name = system_in(e); !name.empty()) return no(std::format("is in the system {}, which stays here", name));
    if (std::ranges::any_of(e.places, [](const auto& p) { return p.from.starts_with(std::string{kOwn} + std::string{kAgents}); })) return no("is an agent that has a name, whose home and memory stay here", "luban node set --admin   has one agent look after all your nodes");
    if (r->branches.empty()) return no("works on the original files, which stay here", "luban run --branch   gives a run files that go with it");
    if (r->branches.front().began.empty()) return no("has no files yet");
    if (!r->hide_secrets_in.empty()) return no("has marks in place of secrets, which are known here alone");
    if (r->undo) return no("was taken into the project in part", std::format("luban take {}", id));
    const std::scoped_lock held{board_.lock};
    for (const auto& other : board_.table.all() | std::views::values)
        if (other.active() && (other.parent == id || other.shares == id || other.beside == id)) return no(std::format("has run {} at work in it", other.id), std::format("luban wait {}", other.id));
    return {};
}

std::expected<Json, Problems> Moving::offer_of(const Record& r, const std::string& way) const {
    const auto who = needs_.who();
    if (!who) return std::unexpected(who.error());
    const auto node    = who->value("node", std::string{});
    const auto called_ = node_settings(board_.home).transform([](const Node_settings& s) { return s.called; }).value_or("");
    Json       places  = Json::array();
    for (const auto& b : r.branches) places.push_back({{"at", b.at}, {"began", b.began}});
    Json out {{"move", kMoves}, {"way", way}, {"node", node}, {"called", called_.empty() ? node.substr(0, 12) : called_}, {"run", r.id}, {"term", r.coming()},
              {"known_as", r.known_as.empty() ? std::format("{}/{}", node, r.id) : r.known_as}, {"path", r.path}, {"arguments", r.own_words}, {"agent", r.agent}, {"in", r.environment.name},
              {"work", r.work}, {"places", std::move(places)}, {"outside", r.outside}};
    if (r.environment.limits.memory_bytes) out["memory"] = *r.environment.limits.memory_bytes;
    if (!r.active() && r.ending) out["ending"] = to_json(r)["ending"], out["started"] = r.started, out["over"] = r.over;
    return out;
}

// All that goes, in one directory: `files` says what each of them is.
Answer Moving::packed(const Record& r, const Json& has, const fs::path& into) {
    std::error_code ec;
    fs::remove_all(into, ec);
    fs::create_directories(into, ec);
    if (ec) return refused(into.string(), std::format("cannot be made: {}", ec.message()));
    Json       files = Json::array();
    const auto add   = [&](std::string_view kind, const std::string& name, const fs::path& at) {
        files.push_back({{"kind", kind}, {"name", name}, {"at", at.string()}, {"bytes", fs::file_size(at, ec)}});
    };
    const auto branches = files_.moves("leaves", r.id, {{"into", into.string()}, {"has", has}});
    if (!branches) return branches;
    Json stay = Json::array();
    for (const auto& one : *branches) {
        add("branch", one.value("at", std::string{}), one.value("file", std::string{}));
        for (const auto& name : one.value("stay", std::vector<std::string>{})) stay.push_back(std::format("{}/{}", one.value("at", std::string{}), name));
    }
    if (!r.saved.empty())
        for (const auto top = board_.home.door(r.id) / r.saved; const auto& name : files_beneath(top)) add("saved", name, top / name);
    Json out {{"itself", !r.saved.empty()}, {"stay", std::move(stay)}};
    // One that goes on by a session has it with it, and what the program keeps beside that under the same name.
    if (r.active() && r.saved.empty() && !r.resume.empty()) {
        const auto [all, one] = session_of(board_.home, r);
        if (one.empty()) return refused(of(r.id), "has written no session yet, by which it would go on", "let it do something first");
        const auto beside = one.substr(0, one.size() - fs::path{one}.extension().string().size());
        add("session", one, all / one);
        for (const auto& name : files_beneath(all / beside)) add("session", std::format("{}/{}", beside, name), all / beside / name);
        out["session"] = one;
    } else if (r.active() && r.saved.empty() && r.agent) {
        return refused(of(r.id), "cannot go on elsewhere: luban does not know by which words its program goes on with one session", std::format("`sessions` and `resume` in programs/{}.toml", called(r.path)));
    } else if (r.active() && r.saved.empty() && r.again.empty()) {
        return refused(of(r.id), "cannot go on elsewhere: its program neither says how it is started again nor saves what it holds itself", std::format("`again` in programs/{}.toml", called(r.path)));
    }
    out["files"] = std::move(files);
    return out;
}

// Nothing came of it: the run goes on here, as if nothing had happened.
void Moving::stays(RunId id, const std::string& way) {
    bool woke = false;
    {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (!r || !r->away || r->away->settled || r->away->way != way) return;
        woke = r->away->woke && r->state == State::asleep;
        const auto session = woke && r->saved.empty() && !r->resume.empty() ? session_of(board_.home, *r).name : std::string{};
        board_.change(id, [&](Record& r) {
            r.owed.push_back({r.away->node, way, false}), r.away.reset();
            r.wakes = woke ? kWakes : 0;
            // By that it goes on with what it was in the middle of.
            if (!session.empty()) r.session = session, r.again = words_with(board_.home, r, session);
        });
    }
    needs_.later([this, id] { tell_what_is_owed(id); });
    if (woke) wakes(id, "did not move, and could not be woken here");
}

// That it goes on here is written down before it is woken, so one whose manager ended in between is woken by the next (`look`).
void Moving::wakes(RunId id, std::string_view what) {
    const auto done = carriers_.wake(id, {}, {}, {});
    if (done) return;
    {
        const std::scoped_lock held{board_.lock};
        if (const auto* r = board_.table.find(id); !r || r->wakes == 0) return;    // it was, or was stopped
        board_.change(id, [](Record& r) { r.wakes = 0; });
    }
    needs_.happened(Weight::soon, "wake failed", id, std::format("run {} {}: {}", id, what, text_of(done.error())));
}

Answer Moving::go(RunId id, const std::string& node, Handles streams) {
    const Turns::Turn turn{turns_, of(id)};
    if (const auto can = can_go(id); !can) return std::unexpected(can.error());
    const auto before = *find(id);
    const auto way    = std::format("{:08x}{:08x}", std::random_device{}(), std::random_device{}());
    const auto into   = board_.home.run(id) / "moving";
    struct Going {
        Moving& of;
        RunId   id;
        Going(Moving& m, RunId i) : of(m), id(i) { const std::scoped_lock held{of.lock_}; of.going_.insert(id); }
        ~Going() { const std::scoped_lock held{of.lock_}; of.going_.erase(id); }
    };
    std::optional<Going> going {std::in_place, *this, id};

    const auto offer = offer_of(before, way);
    if (!offer) return std::unexpected(offer.error());
    auto there = streams.size() > 1 ? There::by(std::move(streams)) : There::at(board_.home, node, {"__come"});
    if (!there) return std::unexpected(there.error());
    if (auto told = there->tell(*offer); !told) return std::unexpected(told.error());
    const auto takes = there->hears(kReached);
    if (!takes) return std::unexpected(takes.error());

    // From here on nobody wakes it, whatever comes of the move, until that is known.
    {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (!r || r->state != before.state || r->term != before.term) return refused(of(id), "was stopped, or woken, meanwhile");
        board_.change(id, [&](Record& r) {
            r.away = Moved{.node = takes->value("node", std::string{}), .called = takes->value("called", std::string{}), .run = 0, .way = way, .settled = false, .woke = r.carried() || r.wakes != 0};
            r.wakes = 0;
            if (r.known_as.empty()) r.known_as = (*offer)["known_as"].get<std::string>();
        });
    }
    const auto back = [&](Problems why) -> Answer {
        going.reset();
        stays(id, way);
        std::error_code none;
        fs::remove_all(into, none);
        return std::unexpected(std::move(why));
    };
    if (before.carried())
        if (auto slept = carriers_.sleep(id, true); !slept) return back(slept.error());
    const auto r = find(id);
    if (!r) return std::unexpected(r.error());
    const auto what = packed(*r, takes->value("has", Json::array()), into);
    if (!what) return back(what.error());
    auto told = there->tell({{"itself", (*what)["itself"]}, {"session", what->value("session", std::string{})}, {"files", (*what)["files"]}});
    std::uint64_t bytes = 0;
    for (const auto& one : (*what)["files"]) {
        if (!told) break;
        std::ifstream file {fs::path{one["at"].get<std::string>()}, std::ios::binary};
        std::string   piece(1 << 16, '\0');
        for (auto left = one["bytes"].get<std::uint64_t>(); left != 0 && told;) {
            file.read(piece.data(), static_cast<std::streamsize>(std::min<std::uint64_t>(left, piece.size())));
            const auto n = static_cast<std::size_t>(file.gcount());
            if (n == 0) return back({{one["at"].get<std::string>(), "cannot be read", {}}});
            told = there->put(std::string_view{piece}.substr(0, n));
            left -= n, bytes += n;
        }
    }
    if (!told) return back(told.error());
    const auto is_ready = there->hears(kReady);
    if (!is_ready) return back(is_ready.error());
    const auto number = is_ready->value("run", RunId{0});
    {
        const std::scoped_lock held{board_.lock};
        const auto* now = board_.table.find(id);
        if (!now || !now->away || now->away->way != way || (now->active() ? now->state != State::asleep : before.active())) {
            // Somebody stopped it. The other is told so by the end of the way, or asks.
        } else {
            board_.change(id, [&](Record& r) {
                r.away->run = number, r.away->settled = true;
                r.saved.clear();
                r.owed.push_back({r.away->node, way, true});
                if (what->contains("session")) r.session = (*what)["session"].get<std::string>();
            });
            board_.note(luban::journal::Kind::Lifecycle, "moved", *board_.table.find(id), {{"to", r->away->node}, {"as", number}, {"bytes", bytes}});
        }
    }
    const auto now = find(id);
    if (!now || !now->is_away()) return back({{of(id), "was stopped meanwhile", {}}});
    static_cast<void>(make_lasting(board_.home.record(id)));    // before the other one is told: it begins by that word
    going.reset();
    std::error_code none;
    fs::remove_all(into, none);
    carriers_.forget_saved(id);
    auto out = to_json(*now);
    out["bytes"] = bytes, out["stay"] = (*what)["stay"];
    // It is that one's now, whether this reaches it or not: it asks.
    const auto begun = there->tell({{"go", true}}).and_then([&] { return there->hears(kTold); });
    if (begun) is_told(id, way);
    else out["not_told"] = to_json(begun.error());
    return out;
}

void Moving::is_told(RunId id, const std::string& way) {
    const std::scoped_lock held{board_.lock};
    if (board_.table.find(id)) board_.change(id, [&](Record& r) { std::erase_if(r.owed, [&](const Owed& one) { return one.way == way; }); });
}

// What became of a move is said until the other node has heard it, ever less often where it is not reached.
void Moving::tell_what_is_owed(RunId id) {
    {
        const std::scoped_lock held{lock_};
        const auto now = Clock::now();
        auto& [at, rest] = next_[id];
        if (now < at || !settling_.insert(id).second) return;
        rest = std::clamp<std::chrono::seconds>(rest * 2, kAgain, 10min), at = now + rest;
    }
    if (const auto r = find(id))
        for (const auto& one : r->owed) {
            auto there = There::at(board_.home, one.node, {"__moved", one.goes ? "goes" : "stays", one.way});
            if (there && there->hears(kReached)) is_told(id, one.way);
        }
    const auto r = find(id);
    const std::scoped_lock held{lock_};
    settling_.erase(id);
    if (!r || r->owed.empty()) next_.erase(id);
}

Answer Moving::moved(const Json& with) {
    const auto id  = with.value("run", RunId{0});
    const auto way = with.value("way", std::string{});
    {
        const std::scoped_lock held{lock_};
        if (going_.contains(id)) return Json{{"busy", true}};
    }
    const auto r = find(id);
    // Also where it was stopped here since: that it goes on there was settled, and is still to be told.
    if (r && ((r->is_away() && r->away->way == way) || std::ranges::any_of(r->owed, [&](const Owed& one) { return one.goes && one.way == way; }))) return Json{{"gone", true}};
    // Whoever was in the middle of it is no more, and it is settled now that it stays.
    if (r && r->away && r->away->way == way) stays(id, way);
    return Json{{"gone", false}};
}

// ── one that comes ───────────────────────────────────────────────────

std::optional<RunId> Moving::here_before(const std::string& known_as) const {
    const auto who  = needs_.who();
    const auto self = who ? who->value("node", std::string{}) : std::string{};
    const std::scoped_lock held{board_.lock};
    for (const auto& [id, r] : board_.table.all())
        if ((r.active() || r.away) && (r.known_as == known_as || std::format("{}/{}", self, id) == known_as)) return id;
    return std::nullopt;
}

// As its owner would start it here: the program by its name, the environment by its name, each as it is here.
Request Moving::asked_for(const Json& offer) const {
    Request r;
    r.arguments = offer.at("arguments").get<std::vector<std::string>>();
    if (r.arguments.empty()) r.arguments = {called(offer.value("path", std::string{}))};
    const auto variables = os::env::variables();
    const auto named     = r.arguments.front();
    std::error_code none;
    const auto found = [](const std::string& name) { return os::env::find_executable(name).transform([](const auto& p) { return plain(p.string()); }); };
    if (named.contains('/') && fs::is_regular_file(named, none)) r.path = plain(named);
    else if (const auto it = found(called(named))) r.path = *it;
    if (!r.path.empty())
        if (auto by = through_here(r.path, board_.home)) r.through = std::move(*by);
    r.work   = offer.value("work", std::string{});
    r.finds  = finds_in(variables);
    r.person = persons_name();
    r.line.in = offer.value("in", std::string{});
    r.line.agent    = offer.value("agent", false);
    r.line.detached = true;
    r.line.files    = "branch";
    if (offer.contains("memory")) r.line.memory = offer["memory"].get<std::uint64_t>();
    r.comes = offer.at("places") | std::views::transform([](const Json& p) { return p.at("at").get<std::string>(); }) | std::ranges::to<std::vector>();
    return r;
}

Answer Moving::comes(const Json& with) {
    const auto  step  = with.value("do", std::string{});
    const auto& offer = with.at("offer");
    if (step == "offer") {
        if (!is_tried(board_.home)) return std::unexpected(Problems{{"the other node", "does not try to move runs, which is an experiment", "there: luban node set --try move"}});
        if (offer.value("move", 0) != kMoves) return refused("the other node", "moves runs in a way this one does not know", "bring both to the same version: xlings update luban");
        const auto who = needs_.who();
        if (!who) return std::unexpected(who.error());
        const auto from = offer.value("node", std::string{});
        if (!std::ranges::contains(who->value("domain", Json::object()).value("nodes", std::vector<std::string>{}), from)) return refused("the other node", "is none of the owner's");
        const auto called_ = node_settings(board_.home).transform([](const Node_settings& s) { return s.called; }).value_or("");
        const auto node    = who->value("node", std::string{});
        Json out {{"node", node}, {"called", called_.empty() ? node.substr(0, 12) : called_}, {"has", Json::array()}};
        for (const auto& p : offer.at("places"))
            if (const auto at = p.at("at").get<std::string>(); subos::root_of(at) == 0 || plain(at) != at || !subos::plain_path(std::string_view{at}.substr(subos::root_of(at)))) return refused("the other node", "names a directory that is none");
        const auto id = here_before(offer.value("known_as", std::string{}));
        if (id) {
            const auto r = find(*id);
            if (!r) return std::unexpected(r.error());
            if (!r->is_away()) return refused(of(*id), "is that run, and it is here already");
            const auto knows = files_.moves("knows", *id, Json::object());
            if (knows) for (const auto& one : *knows) out["has"].push_back(one["has"]);
            return out;
        }
        RunId number = 0;
        {
            const std::scoped_lock held{board_.lock};
            number = board_.table.next();
        }
        const auto request = asked_for(offer);
        if (request.path.empty()) return refused(request.arguments.front(), std::format("is not here, and the run at {} is one of it", offer.value("called", std::string{})), "install it here first");
        if (auto choice = chosen(board_, request, std::nullopt, number); !choice) return std::unexpected(std::move(choice.error()));
        return out;
    }
    if (step == "ready") return ready(with);
    const auto way = offer.value("way", std::string{});
    RunId      id  = 0;
    {
        const std::scoped_lock held{board_.lock};
        for (const auto& [n, r] : board_.table.all())
            if (r.came && r.came->way == way && !r.came->settled) id = n;
    }
    if (id == 0) return nothing();    // it was settled meanwhile
    if (step == "stays") return is_not_to_come(id), nothing();    // by the word of the node it was to leave
    if (step == "go") {
        begins(id);
        const auto r = find(id);
        return r ? Answer{to_json(*r)} : std::unexpected(r.error());
    }
    // Whoever brought it says nothing any more. That it stays there is said by that node, and by nobody else.
    needs_.later([this, id] { settle(id); });
    return nothing();
}

Answer Moving::ready(const Json& with) {
    const auto& offer = with.at("offer");
    const auto& last  = with.at("last");
    const auto  from  = fs::path{with.at("from").get<std::string>()};    // where each of its files is, by its place in the list
    const auto  way   = offer.value("way", std::string{});
    const Moved came {.node = offer.value("node", std::string{}), .called = offer.value("called", std::string{}), .run = offer.value("run", RunId{0}), .way = way, .settled = false, .woke = !offer.contains("ending")};
    const auto  known_as = offer.value("known_as", std::string{});
    const Turns::Turn turn{turns_, known_as};
    auto        id       = here_before(known_as);
    if (id) {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(*id);
        if (!r || !r->is_away()) return refused(of(*id), "is that run, and it is here already");
        {
            const std::scoped_lock its{lock_};
            were_[way] = *r;
        }
        board_.change(*id, [&](Record& r) {
            r.came = came;
            std::erase_if(r.owed, [](const Owed& one) { return one.goes; });    // it comes from there: that it was to go on there was heard
            for (std::size_t i = 0; i < r.branches.size() && i < offer["places"].size(); ++i) r.branches[i].began = offer["places"][i].value("began", std::string{});
        });
    } else {
        auto admitted = luban::admitted(board_, authority_, asked_for(offer), std::nullopt);
        if (!admitted) return std::unexpected(admitted.error());
        id = admitted->record.id;
        const std::scoped_lock held{board_.lock};
        board_.change(*id, [&](Record& r) {
            r.happen(Happened::slept);
            r.started = offer.value("started", std::int64_t{0});
            r.came = came, r.known_as = known_as, r.detached = true;
            r.outside = r.outside || offer.value("outside", false);
            for (std::size_t i = 0; i < r.branches.size() && i < offer["places"].size(); ++i) r.branches[i].began = offer["places"][i].value("began", std::string{});
        });
        board_.held.erase(*id);
    }
    const auto no = [&](Problems why) -> Answer {
        is_not_to_come(*id);
        return std::unexpected(std::move(why));
    };
    auto r = *find(*id);
    if (r.branches.size() != offer["places"].size()) return no({{"its directories", "are others here than there", {}}});
    // Its files, each where it belongs.
    std::vector<std::string> branches;
    const auto               saved = std::format("saved-{}", std::max(r.coming(), offer.value("term", std::uint64_t{1})));
    const auto               all   = r.sessions.empty() ? std::nullopt : outside_of_it(board_.home, r, r.sessions);
    std::error_code          ec;
    std::size_t              n = 0;
    for (const auto& one : last.at("files")) {
        const auto kind = one.value("kind", std::string{}), name = one.value("name", std::string{});
        const auto at   = from / std::to_string(n++);
        if (kind == "branch") {
            branches.push_back(at.string());
            continue;
        }
        if (!stays_beneath(name)) return no({{name, "is no name of a file of its", {}}});
        if (kind == "session" && !all) return no({{"its session", "has no place here: luban does not know where the program keeps such", std::format("`sessions` in programs/{}.toml", called(r.path))}});
        const auto to = kind == "saved" ? board_.home.door(*id) / saved / name : *all / name;
        // A session grows and is never written anew: what is here has to be how it began. Else somebody went on with it here meanwhile.
        if (kind == "session" && name == last.value("session", std::string{}) && fs::exists(to, ec) && !is_the_begin_of(to, at)) return no({{to.string(), "was gone on with here meanwhile, and would be lost", {}}});
        fs::create_directories(to.parent_path(), ec);
        fs::remove(to, ec);
        fs::copy_file(at, to, ec);
        if (ec) return no({{to.string(), std::format("cannot be written: {}", ec.message()), {}}});
    }
    if (const auto laid = files_.moves("arrives", *id, {{"files", branches}, {"most", kMost}}); !laid) return no(laid.error());
    const auto session = last.value("session", std::string{});
    {
        const std::scoped_lock held{board_.lock};
        board_.change(*id, [&](Record& r) {
            r.given = std::max(r.given, offer.value("term", std::uint64_t{1}) - 1);
            for (auto& b : r.branches) b.changed.reset();
            r.outcome = Outcome::undecided;
            // One that has ended there ends here as it did.
            if (offer.contains("ending")) r.ending = ending_in(offer["ending"]);
            else r.ending.reset();
            r.saved   = last.value("itself", false) ? std::format("saved-{}", r.coming()) : "";
            if (!session.empty()) {
                r.session = session;
                r.again   = words_with(board_.home, r, session);
            }
        });
    }
    return Json{{"run", *id}};
}

// It is this node's now.
void Moving::begins(RunId id) {
    bool ended = false, goes = false, was = false;
    {
        const std::scoped_lock held{board_.lock};
        const auto* r = board_.table.find(id);
        if (!r || !r->came || r->came->settled) return;
        const auto way = r->came->way;
        was   = !r->active();    // it was here before, and had ended then
        goes  = r->came->woke && !was;
        ended = !goes && !was;
        board_.change(id, [&](Record& r) {
            r.came->settled = true, r.away.reset();
            r.wakes = goes ? kWakes : 0;
            if (was) r.uncounted = true;
        });
        board_.note(luban::journal::Kind::Lifecycle, "came", *board_.table.find(id), {{"from", r->came->node}, {"as", r->came->run}});
        const std::scoped_lock its{lock_};
        were_.erase(way);
    }
    if (ended) {
        const std::scoped_lock held{board_.lock};
        needs_.finish(id, {How::not_known, 0, {}});
    } else if (was) needs_.look(id);
    else if (goes) wakes(id, "came here, and could not be woken");
}

void Moving::is_not_to_come(RunId id) {
    const std::scoped_lock held{board_.lock};
    const auto* r = board_.table.find(id);
    if (!r || !r->came || r->came->settled) return;
    std::optional<Record> was;
    {
        const std::scoped_lock its{lock_};
        if (const auto it = were_.find(r->came->way); it != were_.end()) was = std::move(it->second), were_.erase(it);
    }
    // One that was here before is at the other node, as it was.
    if (was || r->is_away()) return board_.change(id, [&](Record& r) { if (was) r = *was; else r.came.reset(); });
    board_.change(id, [](Record& r) { r.stopped = true, r.came.reset(); });
    needs_.finish(id, {How::refused, 0, {{"the move", "was called off", {}}}});
}

// Whether one that came is to go on here is asked where it came from, until that is known.
void Moving::settle(RunId id) {
    {
        const std::scoped_lock held{lock_};
        if (!settling_.insert(id).second) return;
    }
    const auto r = find(id);
    if (r && r->came && !r->came->settled) {
        auto there = There::at(board_.home, r->came->node, {"__moved", "asks", r->came->way, std::to_string(r->came->run)});
        if (const auto said = there ? there->hears(kReached) : std::unexpected(there.error()); said && said->contains("gone")) said->value("gone", false) ? begins(id) : is_not_to_come(id);
    }
    const std::scoped_lock held{lock_};
    settling_.erase(id);
}

bool Moving::look() {
    std::vector<std::pair<RunId, std::string>> here;
    std::vector<RunId>                         there, owes, asleep;
    bool                                       waits = false;    // somebody for a word from here
    {
        const std::scoped_lock held{board_.lock};
        const std::scoped_lock its{lock_};
        for (const auto& [id, r] : board_.table.all()) {
            if (r.away && !r.away->settled && !going_.contains(id)) here.emplace_back(id, r.away->way);
            if (r.came && !r.came->settled && !settling_.contains(id)) there.push_back(id);
            if (r.wakes != 0 && r.state == State::asleep) asleep.push_back(id);
            if (!r.owed.empty() && !going_.contains(id)) owes.push_back(id), waits = waits || std::ranges::any_of(r.owed, &Owed::goes);
        }
    }
    for (const auto& [id, way] : here) stays(id, way);
    for (const auto id : there) needs_.later([this, id] { settle(id); });
    for (const auto id : asleep) needs_.later([this, id] { wakes(id, "goes on here, and could not be woken"); });
    for (const auto id : owes) needs_.later([this, id] { tell_what_is_owed(id); });
    return !here.empty() || !there.empty() || !asleep.empty() || waits;
}

}  // namespace luban
