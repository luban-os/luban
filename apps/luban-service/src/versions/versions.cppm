// luban.service.versions: the program that keeps the histories of the directories runs have branches of. Looking
// through a directory and copying it is its work and nobody else's: the manager asks it and goes on with its own.
// A run holds its directories itself, so this program may end at any moment, and does when nobody asks; the next
// one goes on from what is on the disk. Whose run is meant and who may ask is settled by the manager, which is the
// only one to ask here.
//
// Of some files a branch is given marks in place of the secrets, and the versions and the person's directory keep the secrets
// (luban.service.versions.hidden_files). Such a file is never removed by taking what a run did: it did not see what goes with it.
export module luban.service.versions;

import std;
import luban.home;
import luban.ipc.service;

export namespace luban {

// Until nobody has asked for a while. 0 as well where another keeps them already; else why it cannot.
std::expected<void, std::string> keep_versions(const Home& home, Over& over);

}  // namespace luban

module :private;

import luban.service.plugins;
import luban.service.versions.git_index;
import luban.ipc.client;
import luban.service.versions.hidden_files;
import luban.service.versions.shared_look;
import luban.provision.places;
import luban.environment.project;
import luban.home.config;
import luban.run.record;
import luban.journal;
import luban.tradeoff;
import luban.subos.core.path;
import luban.xbus.node;
import luban.xfs;
import openkal.fs;
import openkal.types;

namespace luban {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr std::string_view kDirectories = "directories.json";

// What was read of a project and what was laid out of it for branches is there for the next one, which comes soon where agents
// work: made again it is most of the wait for a branch of a large project.
constexpr auto kIdle = 30s;

// And of each project the version laid out last stays, with what changed since, for the branch that is made tomorrow: where nobody
// used it for long, or all of them take much (the trade-offs `xfs.age` and `xfs.size`), or more than this part of what the volume has
// free, the least lately used goes.
constexpr std::uint32_t kOfFreePercent = 10;

// A person can have a copy of each project there beforehand (`xfs.spare`), which the next branch begins with: where the system keeps no
// changes apart, as on Windows, that is most of the wait for one. It is made when nothing was asked for a moment.
constexpr auto kQuiet = 1s;

// A directory that somebody writes into at this moment, as an editor does and `git gc`, is waited for.
constexpr auto kWritten = 10s;

// What a directory's history is called: for a person by its last name, and by a digest of all of it.
std::string history_of(std::string_view at) {
    const auto name = at.substr(at.rfind('/') + 1);
    return std::format("{}-{}", begin_of(name, 40), xfs::ContentId::of(at).text().substr(7, 16));
}

std::string branch_of(RunId run) { return std::format("run-{}", run); }

std::unexpected<Problems> wrong(const std::string& at, const xfs::Error& error) { return refused(at, error.what); }

// Another handle of a directory, to be given away.
Handle given(kal_dir directory) {
    kal_dir out {};
    if (kal_fs_open_dir(directory, ".", 1, &out) != kal_ok) return {};
    return Handle(static_cast<std::intptr_t>(out.h), kal::kind::dir);
}
xfs::Directory taken(Handle handle) { return xfs::Directory{kal_dir{static_cast<std::uintptr_t>(handle.release())}}; }

// Each link that is in a directory, by its path from the top, and what it says.
using Links = std::map<std::string, std::string>;

// Whether a path from the top of the directory `at` leads out of that, by those links; or on without an end.
bool leads_out(const std::string& at, std::string_view path, const Links& links) {
    constexpr int            kMostLinks = 40;
    std::vector<std::string> done, todo;
    const auto               next = [&](std::string_view names) {
        const auto from = todo.size();
        for (const auto part : names | std::views::split('/')) todo.emplace_back(std::string_view{part});
        std::ranges::reverse(todo | std::views::drop(from));
    };
    next(path);
    for (int followed = 0; !todo.empty();) {
        const auto part = std::move(todo.back());
        todo.pop_back();
        if (part.empty() || part == ".") continue;
        if (part == "..") {
            if (done.empty()) return true;
            done.pop_back();
            continue;
        }
        done.push_back(part);
        const auto link = links.find(done | std::views::join_with('/') | std::ranges::to<std::string>());
        if (link == links.end()) continue;
        if (++followed > kMostLinks) return true;
        done.pop_back();
        const auto to = plain(link->second);
        if (subos::root_of(to) == 0) {
            next(to);
        } else if (const auto rest = subos::below(to, at)) {
            done.clear();
            next(*rest);
        } else return true;
    }
    return false;
}

// What changed in the directory `at`, and of a link where it leads, which `says` reads. `all`: every link that is there with it.
Json to_json(const std::vector<xfs::Change>& changes, const std::string& at, const std::function<xfs::Result<std::string>(const xfs::Change&)>& says,
             const std::function<Links()>& all) {
    std::optional<Links> links;
    Json out = Json::array();
    for (const auto& c : changes) {
        Json one {{"path", c.path}, {"what", xfs::name_of(c.what)}};
        if ((c.after ? c.after : c.before)->kind == xfs::Kind::directory) one["directory"] = true;
        if (c.after && c.after->kind == xfs::Kind::link)
            if (const auto to = says(c)) {
                if (!links) links = all();
                one["link"] = *to;
                if (leads_out(at, c.path, *links)) one["leads_out"] = true;
            }
        out.push_back(std::move(one));
    }
    return out;
}

Json to_json(const std::vector<xfs::Note>& notes) {
    Json out = Json::array();
    for (const auto& n : notes) out.push_back({{"path", n.path}, {"what", n.what}});
    return out;
}

class Versions {
public:
    Versions(Home home, xfs::Store store, std::string key) : home_(std::move(home)), store_(std::move(store)), hiding_(home_, std::move(key)) {}
    void run(Over& over);

private:
    struct Place {
        std::string              at;
        std::vector<std::string> hidden, read_only;
        std::string              version;    // to branch from, of the run `of` or of what was kept with an earlier one; empty: as the directory is now
    };
    struct Question {
        RunId                run { 0 };
        std::optional<RunId> of;    // another run whose branch is meant: the one branched, or taken into
        std::vector<Place>   places;
        Json                 more;
    };
    using Working = std::shared_ptr<xfs::WorkingDirectory>;
    using Verb    = Answer (Versions::*)(const Question&, Handles& brought, Handles& out);

    // The verbs.
    Answer look(const Question& q, Handles&, Handles&);
    Answer derive(const Question& q, Handles&, Handles& out);
    Answer files(const Question& q, Handles&, Handles& out);
    Answer began(const Question& q, Handles&, Handles& out);
    Answer commit(const Question& q, Handles&, Handles&);
    Answer changes(const Question& q, Handles&, Handles&);
    Answer texts(const Question& q, Handles&, Handles&);
    Answer meet(const Question& q, Handles&, Handles&);
    Answer merge(const Question& q, Handles& brought, Handles&);
    Answer write(const Question& q, Handles&, Handles&);
    Answer keep(const Question& q, Handles&, Handles&);
    Answer rest(const Question& q, Handles&, Handles&);
    Answer restore(const Question& q, Handles&, Handles&);
    Answer undone(const Question& q, Handles&, Handles&);
    Answer drop(const Question& q, Handles&, Handles&);
    // Of a run that moves between nodes (luban.service.runs.moving).
    Answer knows(const Question& q, Handles&, Handles&);
    Answer leaves(const Question& q, Handles&, Handles&);
    Answer arrives(const Question& q, Handles&, Handles&);

    // The history of a directory as it is for a run. `as_it_is`: of the files that were to be hidden, those git has secrets of.
    xfs::Result<xfs::Scope> scope_of(const std::string& at, RunId run, std::shared_ptr<std::vector<std::string>> as_it_is = {}) {
        return store_.scope(history_of(at), hiding_.rules(run), hiding_.filter(at, run, std::move(as_it_is)));
    }
    // What a branch begins with. What is hidden in it is meant by the names somebody gave and by those their links lead to: these
    // may be files no history had before, and the version is made with them.
    struct Begin {
        xfs::Version version;
        Led          led;
        Json         notes = Json::array();
    };
    std::expected<Begin, Problems>        begin_with(const Question& q, const Place& p, const std::optional<xfs::Version>& kept, const Working& owner);
    std::expected<xfs::Version, Problems> with_carried(xfs::Scope& scope, const std::string& at, xfs::Version version, kal_dir from, RunId run);
    std::expected<Working, Problems>      working(RunId run, const std::string& at);
    std::expected<xfs::Version, Problems> began_with(xfs::Scope& scope, RunId run, const std::string& at);
    std::expected<xfs::Version, Problems> recorded(xfs::Scope& scope, RunId run, const std::string& at, std::string label, Json* notes);
    std::expected<std::vector<xfs::Change>, Problems> changed(RunId run, const std::string& at, Json* into);
    Answer repositories(const Question& q, const std::set<std::string>& changed, const std::vector<xfs::Change>& come);
    Json        named(const std::string& at, const xfs::WorkingDirectory& work) const;
    Json        of_git(const Question& q);
    std::mutex& one_at_a_time(const std::string& at);
    void over_with(xfs::Scope& scope, RunId run);
    void close(RunId run, const std::string& at);    // its branch is not open here any more
    Answer            write_it(const Question& q, bool& in_part);
    xfs::Result<void> keep_what_undoes(xfs::Scope& scope, RunId run, const xfs::Version& ours, const xfs::Version& merged, const std::array<std::optional<xfs::Version>, 2>& last);
    void attend(xbus::Call call, Verb verb);
    void collect();
    xfs::Keeping kept_now() const;    // as the person has it at this moment
    // The next branch of a directory is to find a copy of it; and what makes one, while nobody asks for anything.
    void spare_soon(const std::string& at, xfs::Scope scope, const xfs::Version& version, const Place& place);
    void make_spares(std::stop_token stop);
    bool stale();    // something is laid out that is kept no longer
    void known_as(const std::string& at);    // a person's directory by the name of its history
    void read_directories();

    Home       home_;
    xfs::Store store_;
    Hiding     hiding_;
    xfs::Join  joins_ { joined_by_plugins(home_) };    // whoever knows a file by what it says
    std::shared_ptr<xbus::Node> node_;
    mutable std::mutex lock_;       // of the maps
    std::shared_mutex using_;    // of the store: every question shares it, and collecting has it alone
    std::mutex opening_;    // a branch is opened once
    // Of the runs whose branches are made, taken or dropped: whoever asked for a part of that may have ended, and the next one begins
    // while it is still done.
    Turns      turns_;
    std::map<std::string, std::mutex>                 looking_;
    Shared_look<xfs::Result<xfs::Recorded>>           looks_;     // at the directories persons have
    std::map<std::pair<RunId, std::string>, Working>  open_;
    std::map<std::pair<RunId, std::string>, std::map<std::string, xfs::Change, std::less<>>> last_;    // changes as they were told
    std::map<std::string, xfs::Directory>             laid_;
    std::map<std::string, std::string>                directories_;    // of persons, by the names of their histories
    struct Spare {
        xfs::Scope   scope;
        xfs::Version version;
        xfs::Hidden  hidden;
    };
    std::map<std::string, Spare> spares_;    // that are to be made, by the directory
    std::atomic<bool> sparing_ { false };
    std::atomic<bool> dropped_ { false };
    std::atomic<int>  attending_ { 0 };
    std::atomic<Clock::rep> asked_ { Clock::now().time_since_epoch().count() };
};

std::mutex& Versions::one_at_a_time(const std::string& at) {
    const std::scoped_lock held{lock_};
    return looking_[at];
}

// The directory of that name in the system, as the system finds it: a person said it.
xfs::Result<xfs::Directory> named_directory(std::string_view name) {
    const auto at = kal::fs::locate(name.data(), name.size());
    return xfs::open_directory(xfs::trusted(at.base), name.substr(at.rest));
}

// The name a directory has in the system; none where the handle is all there is of it.
std::optional<std::string> own_name(kal_dir directory) {
    std::string name(32 * 1024, '\0');
    const auto  n = kal_fs_resolved_name(directory, ".", 1, name.data(), name.size());
    if (n <= 0 || n > static_cast<kal_intptr>(name.size())) return std::nullopt;
    name.resize(static_cast<std::size_t>(n));
    const auto at = kal::fs::locate(name.data(), name.size());
    if (at.base.h == 0) return std::nullopt;
    const auto node = [](kal_dir base, std::string_view beneath) {
        auto info = kal::fs::info_for_caller();
        const bool known = kal_fs_info(base, beneath.data(), beneath.size(), 0, kal::fs::field::identity, &info) == kal_ok;
        return known && (info.identity[0] != 0 || info.identity[1] != 0) ? std::optional{std::pair{info.identity[0], info.identity[1]}} : std::nullopt;
    };
    const auto rest = std::string_view{name}.substr(at.rest);
    const auto there = node(at.base, rest.empty() ? "." : rest), given = node(directory, ".");
    return there && there == given ? std::optional{plain(name)} : std::nullopt;
}

// A branch by the name it stands for, and by its own where it has one: a copy is a directory like any other, and so is
// what some systems keep changes apart in.
Json Versions::named(const std::string& at, const xfs::WorkingDirectory& work) const {
    Json out {{"at", at}};
    if (auto own = own_name(work.directory())) out["path"] = std::move(*own);
    return out;
}

// The branch of a run, opened from the disk, or with its directory from whoever supervises the run and has it in use.
std::expected<Versions::Working, Problems> Versions::working(RunId run, const std::string& at) {
    const std::scoped_lock one{opening_};
    const auto key = std::pair{run, at};
    if (const std::scoped_lock held{lock_}; open_.contains(key)) return open_.at(key);
    auto scope = scope_of(at, run);
    if (!scope) return wrong(at, scope.error());
    auto work = scope->working(branch_of(run));
    if (!work && work.error().cause == xfs::Cause::busy) {
        auto said = node_->call_with(std::format("supervisor/{}", run), Json{{"do", "files"}}.dump(), {}, 10s);
        if (!said) return refused(std::format("run {}", run), "still has a program that holds its files, and nobody who gives them", std::format("luban stop {}", run));
        std::string body;
        Handles     brought;
        for (auto& reply : *said) {
            body += reply.body;
            std::ranges::move(reply.handles, std::back_inserter(brought));
        }
        const auto names = answer_of(body);
        for (std::size_t i = 0; names && i < names->size() && i < brought.size(); ++i)
            if ((*names)[i].value("at", std::string{}) == at) work = scope->working(branch_of(run), taken(std::move(brought[i])));
    }
    if (!work) return wrong(at, work.error());
    const auto kept = hiding_.given(*scope, at, *work);
    if (!kept) return std::unexpected(kept.error());
    hiding_.keep(run, at, *kept);
    auto shared = std::make_shared<xfs::WorkingDirectory>(std::move(*work));
    const std::scoped_lock held{lock_};
    return open_.emplace(key, std::move(shared)).first->second;
}

std::expected<xfs::Version, Problems> Versions::began_with(xfs::Scope& scope, RunId run, const std::string& at) {
    auto version = scope.kept(branch_of(run));
    if (!version) return wrong(at, version.error());
    if (!*version) return refused(std::format("run {}", run), std::format("has no branch of {}", at));
    return std::move(**version);
}

// The history of a directory says nothing of where that is, and one of a directory that is gone is of use to nobody: it is written
// down beside the histories, which one is whose.
void Versions::known_as(const std::string& at) {
    const std::scoped_lock held{lock_};
    if (!directories_.emplace(history_of(at), at).second) return;
    static_cast<void>(write_file(home_.versions() / kDirectories, Json(directories_).dump(1)));
}

void Versions::read_directories() {
    const auto text = read_file(home_.versions() / kDirectories);
    const auto json = text && *text ? read_json(**text) : Json{};
    const std::scoped_lock held{lock_};
    if (json.is_object())
        for (const auto& one : json.items())
            if (one.value().is_string()) directories_.emplace(one.key(), one.value().get<std::string>());
    std::error_code none;
    if (std::ranges::any_of(directories_ | std::views::values, [&](const std::string& at) { return !std::filesystem::exists(at, none) && !none; })) dropped_ = true;
}

// The directory a person has, as a version.
std::expected<xfs::Version, Problems> Versions::recorded(xfs::Scope& scope, RunId run, const std::string& at, std::string label, Json* notes) {
    const auto rules = hiding_.names_of(run) | std::views::join_with('\n') | std::ranges::to<std::string>();
    const auto from = named_directory(at);
    if (!from) return wrong(at, from.error());
    // Many agents begin at once on one project: one look tells all of them who have the same rules.
    const auto now = looks_.at(at + "\n" + rules, [&]() -> xfs::Result<xfs::Recorded> {
        const std::scoped_lock one{one_at_a_time(at)};
        for (const auto until = Clock::now() + kWritten;; std::this_thread::sleep_for(100ms))
            if (auto found = scope.record(from->get(), label); found || found.error().cause != xfs::Cause::changing || Clock::now() > until) return found;
    });
    if (!now) return wrong(at, now.error());
    known_as(at);
    if (notes) *notes = to_json(now->notes);
    return now->version;
}

// ── a run begins ─────────────────────────────────────────────────────

// How much there is to copy, where nothing is known of a directory yet.
Answer Versions::look(const Question& q, Handles&, Handles&) {
    Json out = Json::array();
    for (const auto& p : q.places) {
        auto scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        const auto last = scope->recorded();
        if (!last) return wrong(p.at, last.error());
        Json one {{"at", p.at}, {"known", last->has_value()}};
        if (!*last) {
            std::uint64_t files = 0, bytes = 0;
            const auto top = named_directory(p.at);
            std::vector<std::string> todo(top ? 1 : 0);
            while (!todo.empty()) {
                const auto directory = std::move(todo.back());
                todo.pop_back();
                const auto names = xfs::list(top->get(), directory);
                if (!names) continue;    // recording says what cannot be read
                for (const auto& [entry, info] : *names) {
                    if (info.node == xfs::Node::directory) todo.push_back(directory.empty() ? entry : directory + "/" + entry);
                    else ++files, bytes += info.size;
                }
            }
            one["files"] = files;
            one["bytes"] = bytes;
        }
        out.push_back(std::move(one));
    }
    return out;
}

// The links of a version and what they say.
std::expected<Links, Problems> links_in(xfs::Scope& scope, const std::string& at, const xfs::Version& version) {
    const auto all = scope.compare(xfs::Version{}, version);
    if (!all) return wrong(at, all.error());
    Links out;
    for (const auto& c : *all) {
        if (c.after->kind != xfs::Kind::link) continue;
        auto says = contents_of(scope, c.after->content);
        if (!says) return wrong(at, says.error());
        out.emplace(c.path, std::move(*says));
    }
    return out;
}

// Files that go along beside the histories and are hidden from this run: whoever asked for it has them in its directory and in no
// version, and what is turned back has to be in one.
std::expected<xfs::Version, Problems> Versions::with_carried(xfs::Scope& scope, const std::string& at, xfs::Version version, kal_dir from, RunId run) {
    auto names = carried_beneath(from, hiding_.names_of(run));
    if (names.empty()) return version;
    const auto all = scope.compare(xfs::Version{}, version);
    if (!all) return wrong(at, all.error());
    for (const auto& c : *all) std::erase(names, c.path);    // hidden from that one as well: it is in the version as it is, and there with marks
    if (names.empty()) return version;
    auto with = scope.merge(version, version, version, version.label, {.ours = {}, .theirs = {}, .made = std::move(names), .in = from});
    if (!with) return wrong(at, with.error());
    return std::move(with->version);
}

std::expected<Versions::Begin, Problems> Versions::begin_with(const Question& q, const Place& p, const std::optional<xfs::Version>& kept, const Working& owner) {
    std::error_code   none;
    const std::vector tops {p.at, plain(std::filesystem::weakly_canonical(p.at, none).string())};
    Begin             out;
    while (true) {
        auto scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        std::expected<xfs::Version, Problems> version = std::unexpected(Problems{});
        if (kept) version = *kept;
        else if (!owner && p.version.empty()) version = recorded(*scope, q.run, p.at, std::format("before run {}", q.run), &out.notes);
        else {
            const auto id = xfs::ContentId::parse(p.version);
            auto       of = id ? scope->version(*id) : xfs::Result<xfs::Version>{xfs::fail(xfs::Cause::invalid, "names no version")};
            if (!of && !owner) return std::unexpected(Problems{{p.at, "what it was when the earlier run began is kept no more", "luban run --branch --temp -- <the same command>"}});
            if (!of) return wrong(p.at, of.error());
            xfs::Directory here;
            if (!owner) {
                auto named = named_directory(p.at);
                if (!named) return wrong(p.at, named.error());
                here = std::move(*named);
            }
            version = with_carried(*scope, p.at, std::move(*of), owner ? owner->directory() : here.get(), q.run);
        }
        if (!version) return std::unexpected(version.error());
        out.version = std::move(*version);
        auto names = hiding_.names_of(q.run);
        if (names.empty()) return out;
        const auto links = links_in(*scope, p.at, out.version);
        if (!links) return std::unexpected(links.error());
        // What somebody typed, for what they are told; and all there is by now, of which there may be more with each version.
        const auto typed = names | std::views::filter([](const std::string& n) { return !n.starts_with('/'); }) | std::ranges::to<std::vector>();
        out.led          = led(typed, *links, tops);
        const auto more  = led(names, *links, tops).to;
        if (more.empty()) return out;
        names.append_range(more | std::views::keys);
        hiding_.name(q.run, std::move(names));
        if (kept) return out;    // it was made with them
    }
}

// A branch of each place, for the run and called after it. Asked again, after one of the programs between ended,
// the answer is the branch there is.
Answer Versions::derive(const Question& q, Handles&, Handles& out) {
    const Turns::Turn turn{turns_, std::to_string(q.run)};
    if (auto read = hiding_.read_rules(); !read) return std::unexpected(read.error());
    Json files = Json::array();
    bool made_now = false;
    for (const auto& p : q.places) {
        const auto name = branch_of(q.run);
        auto       scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        auto began = scope->kept(name);
        if (!began) return wrong(p.at, began.error());
        std::expected<Working, Problems> work = std::unexpected(Problems{});
        if (*began) work = working(q.run, p.at);
        Working owner;
        if (!work && !p.version.empty() && q.of) {
            auto of = working(q.of.value_or(0), p.at);
            if (!of) return std::unexpected(of.error());
            owner = std::move(*of);
            // What was hidden from whoever asked is hidden from this one, whatever has become of it there.
            hiding_.keep(q.run, p.at, hiding_.kept(q.of.value_or(0), p.at));
        }
        auto begin = begin_with(q, p, work ? *began : std::nullopt, owner);
        if (!begin) return std::unexpected(begin.error());
        const auto as_it_is = std::make_shared<std::vector<std::string>>();
        scope = scope_of(p.at, q.run, as_it_is);
        if (!scope) return wrong(p.at, scope.error());
        if (!work) {
            const auto from = owner ? xfs::open_directory(owner->directory(), "") : named_directory(p.at);
            if (!from) return wrong(p.at, from.error());
            if (auto kept = scope->keep(name, begin->version); !kept) return wrong(p.at, kept.error());
            auto made = scope->derive(begin->version, name, {.unseen = p.hidden, .read_only = p.read_only, .only = {}}, from->get());
            if (!made) return wrong(p.at, made.error());
            work = std::make_shared<xfs::WorkingDirectory>(std::move(*made));
            made_now = true;
            spare_soon(p.at, *scope, begin->version, p);
            const std::scoped_lock held{lock_};
            open_.insert_or_assign({q.run, p.at}, *work);
        }
        const auto given_marks = hiding_.given(*scope, p.at, **work);
        if (!given_marks) return std::unexpected(given_marks.error());
        hiding_.keep(q.run, p.at, *given_marks);
        for (const auto& path : (*work)->unplaced()) begin->notes.push_back({{"path", path}, {"what", "cannot be held here beside another name"}});
        auto notes = hiding_.told_first(q.run, p.at, *given_marks, *as_it_is, begin->led);
        notes.insert(notes.end(), begin->notes.begin(), begin->notes.end());
        Json one = named(p.at, **work);
        one.update({{"began", begin->version.id.text()}, {"marked", *given_marks | std::views::keys | std::ranges::to<std::vector>()}, {"hiding", hiding_.names_of(q.run)}, {"notes", std::move(notes)}});
        files.push_back(std::move(one));
        out.push_back(given((*work)->directory()));
    }
    if (made_now)
        for (auto& note : of_git(q)) files.front()["notes"].push_back(std::move(note));
    return files;
}

// Of the files that are hidden and that git tracks in the repository at the project's top: git is told that they are not there,
// and whoever started the run that git has them.
Json Versions::of_git(const Question& q) {
    const auto& top  = q.places.front();
    const auto  work = top.hidden.empty() ? std::unexpected(Problems{}) : working(q.run, top.at);
    if (!work) return Json::array();
    // The repository is in the project, or in another directory that is branched, which a file or a link there names.
    const auto                 here = (*work)->directory();
    const auto                 info = xfs::look(here, ".git");
    std::optional<std::string> named;
    if (info && info->node == xfs::Node::link) named = xfs::read_link(here, ".git").transform([&](std::string to) { return beneath(std::move(to), top.at); }).value_or("");
    if (info && info->node == xfs::Node::file && info->size < 4096) named = named_in(xfs::read_text(here, ".git").value_or(""), top.at).value_or("");
    auto git = beneath(given(here), ".git");
    if (named) {
        const auto in    = std::ranges::find_if(q.places, [&](const Place& p) { return subos::below(*named, p.at).has_value(); });
        const auto other = in == q.places.end() ? std::unexpected(Problems{}) : working(q.run, in->at);
        if (!other) return Json::array();
        const auto rest = *subos::below(*named, in->at);
        git = beneath(given((*other)->directory()), rest.empty() ? "." : rest);
    }
    if (!git.valid()) return Json::array();
    const auto absent = tell_git((*work)->directory(), kal_dir{static_cast<std::uintptr_t>(git.value())}, top.hidden, home_.versions());
    if (absent.names.empty()) return Json::array();
    const auto more = absent.names.size() - 1;
    return Json::array({{{"path", absent.names.front()},
                         {"what", std::format("{}not there for the run, which finds what was committed of {} in the repository{}", more == 0 ? "is " : std::format("and {} more are ", more), more == 0 ? "it" : "them",
                                              absent.known ? "" : "; git there takes them for removed")}}});
}

// The directories themselves, for another program that is to work where the run does.
Answer Versions::files(const Question& q, Handles&, Handles& out) {
    Json names = Json::array();
    for (const auto& p : q.places) {
        auto work = working(q.run, p.at);
        if (!work) return std::unexpected(work.error());
        names.push_back(named(p.at, **work));
        out.push_back(given((*work)->directory()));
    }
    return names;
}

// The same as they were when the run began: to be read.
Answer Versions::began(const Question& q, Handles&, Handles& out) {
    Json names = Json::array();
    for (const auto& p : q.places) {
        // With what was hidden from the run then: its branch says that.
        if (auto work = working(q.run, p.at); !work) return std::unexpected(work.error());
        auto scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        const auto version = began_with(*scope, q.run, p.at);
        if (!version) return std::unexpected(version.error());
        auto laid = scope->freeze(*version);
        if (!laid) return wrong(p.at, laid.error());
        names.push_back({{"at", p.at}});
        out.push_back(given(laid->get()));
        const std::scoped_lock held{lock_};
        laid_.insert_or_assign(history_of(p.at) + version->id.text(), std::move(*laid));
    }
    return names;
}

Answer Versions::commit(const Question& q, Handles&, Handles&) {
    Json out = Json::array();
    for (const auto& p : q.places) {
        auto work = working(q.run, p.at);
        if (!work) return std::unexpected(work.error());
        const auto done = (*work)->commit(q.more.value("label", std::string{}));
        if (!done) return wrong(p.at, done.error());
        out.push_back({{"at", p.at}, {"version", done->version.id.text()}});
    }
    return out;
}

// ── what a run changed ───────────────────────────────────────────────

std::expected<std::vector<xfs::Change>, Problems> Versions::changed(RunId run, const std::string& at, Json* into) {
    auto scope = scope_of(at, run);
    if (!scope) return wrong(at, scope.error());
    const auto from = began_with(*scope, run, at);
    if (!from) return std::unexpected(from.error());
    auto work = working(run, at);
    if (!work) return std::unexpected(work.error());
    auto now = (*work)->changes(*from);
    if (!now) return wrong(at, now.error());
    if (into) {
        Json left = Json::array();
        for (const auto& r : now->refused) left.push_back({{"path", r.path}, {"why", xfs::name_of(r.why)}});
        const auto says  = [&](const xfs::Change& c) { return xfs::read_link((*work)->directory(), c.path); };
        const auto links = [&] {
            auto out = links_in(*scope, at, *from).value_or(Links{});
            for (const auto& c : now->changes) {
                out.erase(c.path);
                if (c.after && c.after->kind == xfs::Kind::link) out.emplace(c.path, says(c).value_or(""));
            }
            return out;
        };
        *into = {{"at", at}, {"changes", to_json(now->changes, at, says, links)}, {"left", std::move(left)}, {"notes", to_json(now->notes)}};
    }
    {
        auto by_path = now->changes | std::views::transform([](const auto& c) { return std::pair{c.path, c}; })
                     | std::ranges::to<std::map<std::string, xfs::Change, std::less<>>>();
        const std::scoped_lock held{lock_};
        last_.insert_or_assign({run, at}, std::move(by_path));
    }
    return std::move(now->changes);
}

// The repositories the run's directories held when it began, and of each whether what it says of its commits and
// branches is another now; and those the run made. `changed`: every name that differs, from the root; `come`: what differs in
// the project. What cannot be found out is no answer that there is none: its files would come as any others.
Answer Versions::repositories(const Question& q, const std::set<std::string>& changed, const std::vector<xfs::Change>& come) {
    Json out = Json::array();
    std::set<std::string> known;
    // A place as it was when the run began, laid out where a file of it is asked for.
    const auto laid_out = [&](const std::string& at) -> std::expected<xfs::Directory, Problems> {
        auto scope = scope_of(at, q.run);
        if (!scope) return wrong(at, scope.error());
        const auto from = began_with(*scope, q.run, at);
        if (!from) return std::unexpected(from.error());
        auto laid = scope->freeze(*from);
        if (!laid) return wrong(at, laid.error());
        return std::move(*laid);
    };
    std::map<std::string, std::expected<xfs::Directory, Problems>> laid;
    const auto text_at = [&](const std::string& name) -> std::optional<std::string> {
        for (const auto& p : q.places) {
            const auto rest = subos::below(name, p.at);
            if (!rest) continue;
            if (!laid.contains(p.at)) laid.emplace(p.at, laid_out(p.at));
            const auto& in   = laid.at(p.at);
            const auto  text = in ? xfs::read_text(in->get(), *rest) : xfs::Result<std::string>{""};
            if (text && !text->empty()) return *text;
        }
        return std::nullopt;
    };
    const auto& top   = q.places.front();
    auto        scope = scope_of(top.at, q.run);
    if (!scope) return wrong(top.at, scope.error());
    const auto from = began_with(*scope, q.run, top.at);
    if (!from) return std::unexpected(from.error());
    const auto all = scope->compare(xfs::Version{}, *from);
    if (!all) return wrong(top.at, all.error());
    for (const auto& c : *all) {
        if (c.path != ".git" && !c.path.ends_with("/.git")) continue;
        const auto at  = c.path == ".git" ? top.at : std::format("{}/{}", top.at, c.path.substr(0, c.path.size() - 5));
        known.insert(at);
        std::string own = at + "/.git";
        if (c.after->kind == xfs::Kind::file)
            if (const auto text = text_at(own))
                if (const auto named = named_in(*text, at)) own = *named;
        std::string shared = own;
        if (const auto common = text_at(own + "/commondir")) shared = beneath(common->substr(0, common->find_first_of("\r\n")), own);
        const auto beneath_it = [&](const std::string& directory) {
            const auto it = changed.lower_bound(directory + "/");
            return it != changed.end() && it->starts_with(directory + "/");
        };
        const bool moved = std::ranges::any_of(std::array{own, shared}, [&](const auto& git) {
            return changed.contains(git + "/HEAD") || changed.contains(git + "/packed-refs") || beneath_it(git + "/refs") || beneath_it(git + "/reftable");
        });
        out.push_back({{"at", at}, {"git", own}, {"moved", moved}});
        constexpr std::string_view kBranch = "ref: refs/heads/";
        if (const auto head = text_at(own + "/HEAD"); head && head->starts_with(kBranch)) out.back()["on"] = head->substr(kBranch.size(), head->find_first_of("\r\n") - kBranch.size());
    }
    for (const auto& [_, one] : laid)
        if (!one) return std::unexpected(one.error());
    // One the run made is a directory with a HEAD in it. Where `.git` is a file the repository lies elsewhere, as that of a
    // submodule does: git makes it again from what is committed.
    for (const auto& c : come) {
        const auto at = c.path == ".git" ? top.at : c.path.ends_with("/.git") ? std::format("{}/{}", top.at, c.path.substr(0, c.path.size() - 5)) : std::string{};
        if (at.empty() || known.contains(at) || !c.after || c.after->kind != xfs::Kind::directory || !changed.contains(at + "/.git/HEAD")) continue;
        if (c.path != ".git" && of_a_repository(c.path.substr(0, c.path.size() - 5))) continue;    // within another's own
        out.push_back({{"at", at}, {"git", at + "/.git"}, {"moved", true}, {"new", true}});
    }
    return out;
}

Answer Versions::changes(const Question& q, Handles&, Handles&) {
    Json out {{"places", Json::array()}};
    std::set<std::string>    names;
    std::vector<xfs::Change> of_the_project;
    for (const auto& p : q.places) {
        Json one;
        auto all = changed(q.run, p.at, &one);
        if (!all) return std::unexpected(all.error());
        for (const auto& c : *all) names.insert(p.at + "/" + c.path);
        // What differs in a repository's own directory is told as that, not by name.
        if (out["places"].empty()) {
            out["places"].push_back(std::move(one));
            of_the_project = std::move(*all);
        }
    }
    auto of_git = repositories(q, names, of_the_project);
    if (!of_git) return of_git;
    out["repositories"] = std::move(*of_git);
    return out;
}

// How files of the project differ, in the order they are asked for.
Answer Versions::texts(const Question& q, Handles&, Handles&) {
    constexpr std::uint64_t kMost = 4 << 20;
    const auto& at = q.places.front().at;
    auto scope = scope_of(at, q.run);
    if (!scope) return wrong(at, scope.error());
    auto work = working(q.run, at);
    if (!work) return std::unexpected(work.error());
    const bool known = [&] { const std::scoped_lock held{lock_}; return last_.contains({q.run, at}); }();
    if (!known)
        if (const auto all = changed(q.run, at, nullptr); !all) return std::unexpected(all.error());
    const auto kept = hiding_.kept(q.run, at);
    Json out = Json::array();
    for (const auto& path : q.more.value("paths", std::vector<std::string>{})) {
        std::optional<xfs::Change> change;
        {
            const std::scoped_lock held{lock_};
            const auto& last = last_.at({q.run, at});
            if (const auto it = last.find(path); it != last.end()) change = it->second;
        }
        Json one {{"path", path}};
        const bool secret = kept.contains(path);
        const auto text_of = [&](const std::optional<xfs::Entry>& entry, bool now) -> std::optional<std::string> {
            if (!entry || entry->kind == xfs::Kind::directory) return "";
            if (entry->size > kMost) return std::nullopt;
            if (now && entry->kind == xfs::Kind::link) return xfs::read_link((*work)->directory(), path).transform([](auto t) { return t + "\n"; }).value_or("");
            if (now) return xfs::read_text((*work)->directory(), path).value_or("");
            auto source = scope->content(entry->content);
            std::string all;
            std::vector<std::byte> piece(1 << 16);
            for (std::size_t n = 1; source && n != 0;) {
                n = (*source)->read(piece).value_or(0);
                all.append(reinterpret_cast<const char*>(piece.data()), n);
            }
            return entry->kind == xfs::Kind::link ? all + "\n" : all;
        };
        if (change) {
            auto before = text_of(change->before, false), after = text_of(change->after, true);
            // Of a file the run has with marks, marks are shown on both sides.
            for (auto* side : {&before, &after})
                if (secret && *side) *side = hiding_.shown(q.run, at, path, **side);
            const auto lines  = before && after ? xfs::difference(*before, *after) : std::nullopt;
            if (lines) one.update({{"text", lines->text}, {"added", lines->added}, {"removed", lines->removed}});
            one["what"] = xfs::name_of(change->what);
        }
        out.push_back(std::move(one));
    }
    return out;
}

// ── its changes are taken, or dropped ────────────────────────────────

// A taking that is under way: into whose branch, or a person's directory (0), and the versions that were made for it. What is
// written is one of these and nothing else, whoever asks. It is on the disk, for this program ends while a person thinks, and it
// may end in the middle of the writing or before anybody has heard of it: whoever asks again is told what came of it.
struct Under_way {
    RunId       into { 0 };
    std::string ours, theirs, merged;
    std::string from;               // what both are compared with, where that is not what the run began with
    bool        begun { false };    // some of it may be written
    Json        said {};            // it is written, and this is the answer

    static std::optional<Under_way> read(const std::filesystem::path& file) {
        const auto text = read_file(file);
        const auto json = text && *text ? read_json(**text) : Json{};
        if (!json.is_object()) return std::nullopt;
        return Under_way{json.value("into", RunId{0}), json.value("ours", std::string{}), json.value("theirs", std::string{}), json.value("merged", std::string{}), json.value("from", std::string{}),
                         json.value("begun", false), json.value("said", Json{})};
    }
    std::expected<void, std::string> write(const std::filesystem::path& file) const {
        std::error_code ignored;
        std::filesystem::create_directories(file.parent_path(), ignored);
        return write_file(file, Json{{"into", into}, {"ours", ours}, {"theirs", theirs}, {"merged", merged}, {"from", from}, {"begun", begun}, {"said", said}}.dump());
    }
};

// The name what was merged is kept under until it is written.
std::string merged_for(RunId run) { return std::format("merged-{}", run); }

// What a person's directory held before and after a taking, and what the run had: by these it goes back. They are kept for as
// long as somebody may ask for that.
constexpr std::string_view kBefore = "before-";
std::string before_taking(RunId run) { return std::format("{}{}", kBefore, run); }
std::string after_taking(RunId run) { return std::format("after-{}", run); }
std::string left_by(RunId run) { return std::format("left-{}", run); }

std::unexpected<Problems> no_taking(RunId run) {
    return refused(std::format("run {}", run), "is taken by nobody now, or another taking of it began since", std::format("luban take {}", run));
}

// Both sides as versions, and what each changed since the run began: the run's branch, and the directory of whoever
// takes, which is a person's or the branch of the run that asks (`of`). To take it back the same is asked the other way round: what
// the directory held before it is brought there, against what it held after.
Answer Versions::meet(const Question& q, Handles&, Handles&) {
    const Turns::Turn turn{turns_, std::to_string(q.run)};
    const auto& at = q.places.front().at;
    auto scope = scope_of(at, q.run);
    if (!scope) return wrong(at, scope.error());
    if (q.more.value("back", false)) {
        const auto now = recorded(*scope, q.run, at, std::format("before run {} was taken back", q.run), nullptr);
        if (!now) return std::unexpected(now.error());
        auto after = scope->kept(after_taking(q.run)), before = scope->kept(before_taking(q.run));
        for (auto* v : {&after, &before}) {
            if (!*v) return wrong(at, v->error());
            if (**v) continue;
            // One that was ended before it wrote anything has kept nothing, and nothing goes back.
            if (!q.more.value("half", false)) return refused(std::format("run {}", q.run), "was taken, and what was here before is not kept any more");
            *v = *now;
        }
        const Under_way under_way {.into = 0, .ours = now->id.text(), .theirs = (*before)->id.text(), .merged = {}, .from = (*after)->id.text(), .said = {}};
        if (const auto kept = under_way.write(home_.under_way(q.run)); !kept) return refused(std::format("run {}", q.run), std::format("cannot be taken back: {}", kept.error()));
        return Json{{"at", at}, {"ours", under_way.ours}, {"theirs", under_way.theirs}};
    }
    const auto from = began_with(*scope, q.run, at);
    if (!from) return std::unexpected(from.error());
    auto work = working(q.run, at);
    if (!work) return std::unexpected(work.error());
    const auto theirs = (*work)->commit(std::format("run {}", q.run));
    if (!theirs) return wrong(at, theirs.error());
    std::expected<xfs::Version, Problems> ours = std::unexpected(Problems{});
    if (q.of) {
        auto own = working(*q.of, at);
        if (!own) return std::unexpected(own.error());
        auto done = (*own)->commit(std::format("before run {} was taken", q.run));
        if (!done) return wrong(at, done.error());
        ours = with_carried(*scope, at, std::move(done->version), (*own)->directory(), q.run);
    } else {
        ours = recorded(*scope, q.run, at, std::format("before run {} was taken", q.run), nullptr);
    }
    if (!ours) return std::unexpected(ours.error());
    const auto come = scope->compare(*from, theirs->version), mine = scope->compare(*from, *ours);
    if (!come) return wrong(at, come.error());
    if (!mine) return wrong(at, mine.error());
    std::set<std::string> names;
    for (const auto& c : *come) names.insert(at + "/" + c.path);
    for (const auto& p : q.places | std::views::drop(1)) {
        const auto all = changed(q.run, p.at, nullptr);
        if (!all) return std::unexpected(all.error());
        for (const auto& c : *all) names.insert(p.at + "/" + c.path);
    }
    auto of_git = repositories(q, names, *come);
    if (!of_git) return of_git;
    Json left = Json::array();
    for (const auto& r : theirs->refused) left.push_back({{"path", r.path}, {"why", xfs::name_of(r.why)}});
    const auto secrets = hiding_.kept(q.run, at);
    const Under_way under_way {.into = q.of.value_or(0), .ours = ours->id.text(), .theirs = theirs->version.id.text(), .merged = {}, .from = {}, .said = {}};
    if (const auto kept = under_way.write(home_.under_way(q.run)); !kept) return refused(std::format("run {}", q.run), std::format("cannot be taken: {}", kept.error()));
    const auto says  = [&](const xfs::Change& c) { return contents_of(*scope, c.after->content); };
    const auto links_of = [&](const xfs::Version& v) { return [&] { return links_in(*scope, at, v).value_or(Links{}); }; };
    const auto marks = secrets | std::views::values | std::views::join | std::views::transform(&Secret::mark) | std::ranges::to<std::set<std::string>>();
    return Json{{"notes", of_marks(*scope, secrets, *come, *mine)}, {"marks", marks}, {"at", at}, {"ours", ours->id.text()}, {"theirs", theirs->version.id.text()}, {"come", to_json(*come, at, says, links_of(theirs->version))},
                {"mine", to_json(*mine, at, says, links_of(*ours))}, {"left", std::move(left)}, {"repositories", std::move(*of_git)}};
}

std::expected<xfs::Version, Problems> version_in(xfs::Scope& scope, const std::string& at, const std::string& text) {
    const auto id = xfs::ContentId::parse(text);
    auto version  = id ? scope.version(*id) : xfs::Result<xfs::Version>{xfs::fail(xfs::Cause::invalid, std::format("`{}` names no version", text))};
    if (!version) return wrong(at, version.error());
    return std::move(*version);
}

// One version of the two: by file, but for the names whoever takes has settled otherwise.
Answer Versions::merge(const Question& q, Handles& brought, Handles&) {
    const Turns::Turn turn{turns_, std::to_string(q.run)};
    const auto& at = q.places.front().at;
    auto scope = scope_of(at, q.run);
    if (!scope) return wrong(at, scope.error());
    auto under_way = Under_way::read(home_.under_way(q.run));
    if (!under_way || !under_way->said.is_null() || under_way->into != q.of.value_or(0) || under_way->ours != q.more.value("ours", std::string{}) || under_way->theirs != q.more.value("theirs", std::string{})) return no_taking(q.run);
    const bool back = !under_way->from.empty();
    const auto from = back ? version_in(*scope, at, under_way->from) : began_with(*scope, q.run, at);
    const auto ours = version_in(*scope, at, under_way->ours), theirs = version_in(*scope, at, under_way->theirs);
    for (const auto* v : {&from, &ours, &theirs})
        if (!*v) return std::unexpected(v->error());
    const auto settled = q.more.value("settled", Json::object());
    const auto prefer  = settled.value("prefer", std::string{});
    const auto made    = brought.empty() ? xfs::Directory{} : taken(std::move(brought.front()));
    const auto names   = [&](const char* of) { return settled.value(of, std::vector<std::string>{}); };
    auto       here = names("ours"), of_git = made ? names("made") : std::vector<std::string>{};
    // A file the run had with marks is not removed, and is not what git has of it either: that would be the marks.
    std::set<std::string> marked;
    if (!back) {
        const auto work = working(q.run, at);
        if (!work) return std::unexpected(work.error());
        marked = (*work)->given() | std::views::transform(&xfs::GivenFile::path) | std::ranges::to<std::set<std::string>>();
    }
    std::vector<std::string> stay, replaced;    // of those that stay, those where the run has a directory now
    if (!marked.empty()) {
        const auto come = scope->compare(*from, *theirs);
        if (!come) return wrong(at, come.error());
        for (const auto& c : *come) {
            if (!is_gone(c) || !marked.contains(c.path)) continue;
            if (c.after && c.after->kind == xfs::Kind::directory && prefer != "ours" && !std::ranges::contains(here, c.path)) replaced.push_back(c.path);
            stay.push_back(c.path);
        }
        here.append_range(stay);
        std::erase_if(of_git, [&](const std::string& name) { return marked.contains(name); });
    }
    const auto merged = scope->merge(*from, *ours, *theirs, std::format("run {} taken{}", q.run, back ? " back" : ""),
                                     {.ours = std::move(here), .theirs = names("theirs"), .made = std::move(of_git), .in = made.get(),
                                      .prefer = prefer == "ours" ? xfs::Prefer::ours : prefer == "theirs" ? xfs::Prefer::theirs : xfs::Prefer::neither, .join = joins_});
    if (!merged) return wrong(at, merged.error());
    const auto change = scope->compare(*ours, merged->version);
    if (!change) return wrong(at, change.error());
    Json conflicts = Json::array();
    for (const auto& c : merged->conflicts) {
        Json one {{"path", c.path}, {"clash", xfs::name_of(c.clash)}};
        // The directory of one that stays cannot become something else, whichever side is chosen.
        if (const auto it = std::ranges::find_if(stay, [&](const std::string& s) { return s.starts_with(c.path + "/"); }); it != stay.end()) one["holds"] = *it;
        conflicts.push_back(std::move(one));
    }
    // What the run made beneath the name of a file that stays has no place here: it is left by whoever says so, and not unsaid.
    for (const auto& path : replaced) conflicts.push_back({{"path", path}, {"clash", xfs::name_of(xfs::Clash::kinds)}, {"holds", path}});
    // It is held by its name until it is written: nothing else holds it.
    if (const auto kept = scope->keep(merged_for(q.run), merged->version); !kept) return wrong(at, kept.error());
    under_way->merged = merged->version.id.text();
    if (const auto kept = under_way->write(home_.under_way(q.run)); !kept) return refused(std::format("run {}", q.run), std::format("cannot be taken: {}", kept.error()));
    return Json{{"merged", merged->version.id.text()}, {"conflicts", std::move(conflicts)}, {"changes", to_json(*change, at, [&](const xfs::Change& c) { return contents_of(*scope, c.after->content); }, [&] { return links_in(*scope, at, merged->version).value_or(Links{}); })}};
}

// Where it comes into a person's directory the answer to one that failed says whether some of it is written: `why`, `in_part`.
Answer Versions::write(const Question& q, Handles&, Handles&) {
    const Turns::Turn turn{turns_, std::to_string(q.run)};
    bool in_part = false;
    auto done    = write_it(q, in_part);
    if (done || q.of || q.more.value("back", false)) return done;
    return Json{{"why", luban::to_json(done.error())}, {"in_part", in_part}};
}

Answer Versions::write_it(const Question& q, bool& in_part) {
    const auto& at = q.places.front().at;
    auto scope = scope_of(at, q.run);
    if (!scope) return wrong(at, scope.error());
    auto under_way = Under_way::read(home_.under_way(q.run));
    if (!under_way || under_way->merged.empty() || under_way->into != q.of.value_or(0) || under_way->ours != q.more.value("ours", std::string{}) || under_way->merged != q.more.value("merged", std::string{})) return no_taking(q.run);
    if (!under_way->said.is_null()) return under_way->said;
    in_part = under_way->begun;
    const auto ours = version_in(*scope, at, under_way->ours), merged = version_in(*scope, at, under_way->merged);
    if (!ours) return std::unexpected(ours.error());
    if (!merged) return std::unexpected(merged.error());
    Working        own;
    xfs::Directory theirs;
    if (q.of) {
        auto work = working(*q.of, at);
        if (!work) return std::unexpected(work.error());
        own = std::move(*work);
        hiding_.hand_on(q.run, *q.of, at, [&](const std::string& path) { return xfs::read_text(own->directory(), path).value_or(""); });
    } else {
        auto to = named_directory(at);
        if (!to) return wrong(at, to.error());
        theirs = std::move(*to);
    }
    const std::scoped_lock one{one_at_a_time(at)};
    const bool undone = !q.of && under_way->from.empty();
    // What is kept of an earlier one says something where that was not taken back meanwhile, and nothing else.
    std::array<std::optional<xfs::Version>, 2> was;
    if (undone) {
        for (std::size_t i = 0; q.more.value("again", false) && i < was.size(); ++i) {
            auto kept = scope->kept(i == 0 ? before_taking(q.run) : after_taking(q.run));
            if (!kept) return wrong(at, kept.error());
            was[i] = std::move(*kept);
        }
        if (const auto kept = keep_what_undoes(*scope, q.run, *ours, *merged, was); !kept) return wrong(at, kept.error());
    }
    under_way->begun = true;
    if (const auto kept = under_way->write(home_.under_way(q.run)); !kept) return refused(std::format("run {}", q.run), std::format("cannot be taken: {}", kept.error()));
    const auto time = q.more.value("fresh", true) ? xfs::Time::of_the_writing : xfs::Time::of_the_version;
    const auto written = own ? scope->write_back(*merged, *own, *ours, time) : scope->write_back(*merged, theirs.get(), *ours, time);
    if (own) {
        // What came with marks is hidden from now on from all that comes of the run it was written to, wherever it goes there.
        const auto now = hiding_.given(*scope, at, *own);
        if (!now) return std::unexpected(now.error());
        hiding_.keep(*q.of, at, *now);
    }
    if (!written) {
        in_part = in_part || written.error().in_part;
        if (undone && !in_part)
            for (std::size_t i = 0; i < was.size(); ++i) {
                const auto name = i == 0 ? before_taking(q.run) : after_taking(q.run);
                static_cast<void>(was[i] ? scope->keep(name, *was[i]) : scope->release(name));
            }
        return wrong(at, written.error());
    }
    // What was taken last can be looked at again. It is written once.
    static_cast<void>(scope->keep("taken", *merged));
    under_way->said = {{"written", written->written.size()}, {"removed", written->removed.size()}, {"before", written->before.id.text()}, {"notes", to_json(written->notes)}, {"undone", undone}};
    // Where there is no room for the answer the writing has gone well all the same.
    if (under_way->write(home_.under_way(q.run))) static_cast<void>(scope->release(merged_for(q.run)));
    else over_with(*scope, q.run);
    return under_way->said;
}

// By what a taking goes back: what was here, and what is here after it. One that was ended may have written some of it, `last`: what was
// here is then as if it had not, with whatever its person changed since.
xfs::Result<void> Versions::keep_what_undoes(xfs::Scope& scope, RunId run, const xfs::Version& ours, const xfs::Version& merged, const std::array<std::optional<xfs::Version>, 2>& last) {
    auto was = ours;
    if (const auto& [before, after] = last; before && after) {
        auto as_if = scope.merge(*after, ours, *before, ours.label, {.ours = {}, .theirs = {}, .made = {}, .in = {}, .prefer = xfs::Prefer::ours});
        if (!as_if) return std::unexpected(as_if.error());
        was = std::move(as_if->version);
    }
    // In this order: ended between the two, what was here is right with either.
    if (auto kept = scope.keep(before_taking(run), was); !kept) return kept;
    return scope.keep(after_taking(run), merged);
}

// It is taken back, and what was kept for that goes.
Answer Versions::undone(const Question& q, Handles&, Handles&) {
    const Turns::Turn turn{turns_, std::to_string(q.run)};
    for (const auto& p : q.places) {
        auto scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        for (const auto& name : {before_taking(q.run), after_taking(q.run), left_by(q.run)})
            if (auto gone = scope->release(name); !gone) return wrong(p.at, gone.error());
        over_with(*scope, q.run);
    }
    return Json::object();
}

// What the run's branches hold is kept as versions, which take the room of what the run changed: the branches may go then.
Answer Versions::keep(const Question& q, Handles&, Handles&) {
    const Turns::Turn turn{turns_, std::to_string(q.run)};
    for (const auto& p : q.places) {
        auto scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        const auto work = working(q.run, p.at);
        if (!work) return std::unexpected(work.error());
        const auto has = (*work)->commit(std::format("run {}", q.run));
        if (!has) return wrong(p.at, has.error());
        if (const auto kept = scope->keep(left_by(q.run), has->version); !kept) return wrong(p.at, kept.error());
        over_with(*scope, q.run);
    }
    return Json::object();
}

// They go, and the versions stay.
Answer Versions::rest(const Question& q, Handles&, Handles&) {
    const Turns::Turn turn{turns_, std::to_string(q.run)};
    for (const auto& p : q.places) {
        auto scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        close(q.run, p.at);
        if (auto gone = scope->drop(branch_of(q.run)); !gone) return wrong(p.at, gone.error());
    }
    hiding_.forget(q.run);
    dropped_ = true;
    return Json::object();
}

// They are there again, as the run left them: laid out of the versions, whatever is there of them. Whoever let them go may have
// ended on its way, and what is missing in such a one was not removed by the run.
Answer Versions::restore(const Question& q, Handles&, Handles&) {
    const Turns::Turn turn{turns_, std::to_string(q.run)};
    for (const auto& p : q.places) {
        auto scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        const auto left = scope->kept(left_by(q.run));
        if (!left) return wrong(p.at, left.error());
        if (!*left) return refused(std::format("run {}", q.run), "was taken, and what it changed is not kept any more");
        const auto from = named_directory(p.at);
        if (!from) return wrong(p.at, from.error());
        close(q.run, p.at);
        if (auto gone = scope->drop(branch_of(q.run)); !gone) return wrong(p.at, gone.error());
        auto made = scope->derive(**left, branch_of(q.run), {.unseen = p.hidden, .read_only = p.read_only, .only = {}}, from->get());
        if (!made) return wrong(p.at, made.error());
        spare_soon(p.at, *scope, **left, p);
        const auto marks = hiding_.given(*scope, p.at, *made);
        if (!marks) return std::unexpected(marks.error());
        hiding_.keep(q.run, p.at, *marks);
        const std::scoped_lock held{lock_};
        open_.insert_or_assign({q.run, p.at}, std::make_shared<xfs::WorkingDirectory>(std::move(*made)));
    }
    return Json::object();
}

void Versions::close(RunId run, const std::string& at) {
    const std::scoped_lock held{lock_};
    open_.erase({run, at});
    last_.erase({run, at});
}

// Nothing is under way of a run's changes any more.
void Versions::over_with(xfs::Scope& scope, RunId run) {
    std::error_code ignored;
    std::filesystem::remove(home_.under_way(run), ignored);
    static_cast<void>(scope.release(merged_for(run)));
}

// Nothing of a run's branches is left, but for what else has the same contents.
Answer Versions::drop(const Question& q, Handles&, Handles&) {
    const Turns::Turn turn{turns_, std::to_string(q.run)};
    for (const auto& p : q.places) {
        auto scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        close(q.run, p.at);
        if (auto gone = scope->drop(branch_of(q.run)); !gone) return wrong(p.at, gone.error());
        for (const auto& name : {branch_of(q.run), before_taking(q.run), after_taking(q.run), left_by(q.run)})
            if (auto gone = scope->release(name); !gone) return wrong(p.at, gone.error());
        over_with(*scope, q.run);
    }
    hiding_.forget(q.run);
    dropped_ = true;
    return Json::object();
}

// ── a run that moves to another node ─────────────────────────────────

// A file as the store reads and writes it, a piece at a time.
class File_of_bytes final : public xfs::Source {
public:
    explicit File_of_bytes(const std::string& at) : in_(std::filesystem::path{at}, std::ios::binary) {}
    xfs::Result<std::size_t> read(std::span<std::byte> into) override {
        in_.read(reinterpret_cast<char*>(into.data()), static_cast<std::streamsize>(into.size()));
        if (in_.bad() || (in_.fail() && !in_.eof())) return xfs::fail(xfs::Cause::io, "what came cannot be read");
        return static_cast<std::size_t>(in_.gcount());
    }

private:
    std::ifstream in_;
};

// Which versions of these directories are here, so that they need not come: those that are asked for, and the last of the run's branch.
Answer Versions::knows(const Question& q, Handles&, Handles&) {
    Json out = Json::array();
    for (const auto& p : q.places) {
        auto scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        std::vector<std::string> has;
        if (const auto id = xfs::ContentId::parse(p.version); id && scope->version(*id)) has.push_back(p.version);
        if (const auto last = scope->head(branch_of(q.run)); last && *last) has.push_back((*last)->id.text());
        out.push_back({{"at", p.at}, {"has", std::move(has)}});
    }
    return out;
}

// What a run began with and what it has made of it, each directory as one file (`into`, by its place in the list), without what is
// there already.
Answer Versions::leaves(const Question& q, Handles&, Handles&) {
    const Turns::Turn turn{turns_, std::to_string(q.run)};
    const auto into = q.more.value("into", std::string{});
    const auto has  = q.more.value("has", std::vector<std::vector<std::string>>{});
    Json out = Json::array();
    for (std::size_t i = 0; i < q.places.size(); ++i) {
        const auto& p     = q.places[i];
        auto        scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        const auto began = began_with(*scope, q.run, p.at);
        if (!began) return std::unexpected(began.error());
        auto work = working(q.run, p.at);
        if (!work) return std::unexpected(work.error());
        const auto now = (*work)->commit(std::format("run {} moves", q.run));
        if (!now) return wrong(p.at, now.error());
        std::vector<xfs::ContentId> known;
        if (i < has.size())
            for (const auto& one : has[i])
                if (const auto id = xfs::ContentId::parse(one)) known.push_back(*id);
        const auto     name = std::format("{}/{}", into, i);
        std::ofstream  file {std::filesystem::path{name}, std::ios::binary | std::ios::trunc};
        const std::array holds {began->id, now->version.id};
        const auto     sent = scope->bundle(holds, known, [&](std::span<const std::byte> bytes) -> xfs::Result<void> {
            file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            return file ? xfs::Result<void>{} : xfs::fail(xfs::Cause::no_space, "what goes along cannot be written");
        }, true);
        if (!sent) return wrong(p.at, sent.error());
        file.close();
        if (!file) return refused(name, "cannot be written");
        // Files that hold keys are in no version, and so they stay.
        out.push_back({{"at", p.at}, {"began", began->id.text()}, {"now", now->version.id.text()}, {"file", name}, {"bytes", sent->bytes}, {"stay", carried_in((*work)->directory())}});
    }
    return out;
}

// What came from there, as this run's branches: they are as they were, and what they began with is known. Where the run was here before
// its branches are made anew.
Answer Versions::arrives(const Question& q, Handles&, Handles&) {
    const Turns::Turn turn{turns_, std::to_string(q.run)};
    const auto files = q.more.value("files", std::vector<std::string>{});
    if (files.size() != q.places.size()) return refused("what came", "does not have each of its directories");
    struct Came { xfs::Scope scope; xfs::Version began, now; };
    std::vector<Came> all;
    for (std::size_t i = 0; i < files.size(); ++i) {
        const auto& p     = q.places[i];
        auto        scope = scope_of(p.at, q.run);
        if (!scope) return wrong(p.at, scope.error());
        File_of_bytes from {files[i]};
        auto held = scope->unbundle(from, q.more.value("most", std::uint64_t{0}));
        if (!held) return wrong(p.at, held.error());
        if (held->holds.size() != 2 || held->holds.front().id.text() != p.version) return refused(p.at, "came as another directory than was said");
        all.push_back({std::move(*scope), std::move(held->holds[0]), std::move(held->holds[1])});
    }
    Json out = Json::array();
    for (std::size_t i = 0; i < all.size(); ++i) {
        auto& [scope, began, now] = all[i];
        const auto& p    = q.places[i];
        const auto  name = branch_of(q.run);
        close(q.run, p.at);
        if (auto gone = scope.drop(name); !gone) return wrong(p.at, gone.error());
        if (auto kept = scope.keep(name, began); !kept) return wrong(p.at, kept.error());
        // What goes along beside the versions is that of the directory here, where there is one.
        std::error_code none;
        std::filesystem::create_directories(home_.empty(), none);
        auto from = named_directory(p.at);
        if (!from) from = named_directory(plain(home_.empty().string()));
        if (!from) return wrong(p.at, from.error());
        if (auto made = scope.derive(now, name, {.unseen = p.hidden, .read_only = p.read_only, .only = {}}, from->get()); !made) return wrong(p.at, made.error());
        out.push_back({{"at", p.at}, {"began", began.id.text()}});
    }
    return out;
}

// ── asked and answered ───────────────────────────────────────────────

void Versions::attend(xbus::Call call, Verb verb) {
    ++attending_;
    std::thread([this, call = std::move(call), verb]() mutable {
        auto    brought = call.take_handles();
        Handles out;
        Answer  said = refused("the question", "does not read");
        try {
            const auto json = read_json(call.body());
            Question q {.run = json.at("run").get<RunId>(), .of = std::nullopt, .places = {}, .more = json};
            if (const auto of = json.find("of"); of != json.end() && !of->is_null()) q.of = of->get<RunId>();
            for (const auto& p : json.at("places"))
                q.places.push_back({.at = p.at("at").get<std::string>(), .hidden = p.value("hidden", std::vector<std::string>{}),
                                    .read_only = p.value("read_only", std::vector<std::string>{}), .version = p.value("version", std::string{})});
            for (const auto& one : json.value("hiding", Json::array())) hiding_.name(one.at("run").get<RunId>(), one.at("in").get<std::vector<std::string>>());
            const std::shared_lock use{using_};
            if (!q.places.empty()) said = (this->*verb)(q, brought, out);
        } catch (const Json::exception& e) {
            said = refused("the question", e.what());
        }
        answer_call(call, said, std::move(out));
        asked_ = Clock::now().time_since_epoch().count();
        --attending_;
    }).detach();
}

void Versions::run(Over& over) {
    read_directories();
    auto node = xbus::Node::connect({.name = "luban-versions", .router = name_in(home_.bus()), .patient = true});
    if (!node) return;
    node_ = std::move(*node);
    constexpr std::pair<std::string_view, Verb> verbs[] = {
        {"look", &Versions::look}, {"derive", &Versions::derive}, {"files", &Versions::files}, {"began", &Versions::began},
        {"commit", &Versions::commit}, {"changes", &Versions::changes}, {"texts", &Versions::texts}, {"meet", &Versions::meet},
        {"merge", &Versions::merge}, {"write", &Versions::write}, {"keep", &Versions::keep}, {"rest", &Versions::rest}, {"restore", &Versions::restore}, {"undone", &Versions::undone}, {"drop", &Versions::drop},
        {"knows", &Versions::knows}, {"leaves", &Versions::leaves}, {"arrives", &Versions::arrives}};
    for (const auto& [name, verb] : verbs)
        static_cast<void>(node_->offer(std::format("versions/{}", name), {}, [this, verb](xbus::Call c) { attend(std::move(c), verb); }));
    // Last: who hears this may ask for the rest.
    static_cast<void>(node_->offer("versions/hello", {}, [](xbus::Call c) {
        c.reply(body_of(Json{{"protocol", kProtocol}}));
        c.end();
    }));
    std::jthread sparing {[this](std::stop_token stop) { make_spares(std::move(stop)); }};    // ends with this, and what it began is no more then
    const auto since = [&] { return Clock::now().time_since_epoch() - Clock::duration{asked_.load()}; };
    for (bool looked = false; !over.within(100ms);) {
        if (attending_ > 0 || sparing_ || since() < kIdle) {
            looked = false;
            continue;
        }
        if (!dropped_ && (std::exchange(looked, true) || !stale())) break;
        collect();    // what is asked meanwhile waits for it
    }
    for (const auto& [name, verb] : verbs) node_->withdraw(std::format("versions/{}", name));
    node_->withdraw("versions/hello");
    // What was asked before the names went is answered.
    std::this_thread::sleep_for(50ms);
    while (attending_ > 0) std::this_thread::sleep_for(10ms);
    node_->close();
}

xfs::Keeping Versions::kept_now() const {
    const Chosen now {home_};
    return {.age = now.time("xfs.age"), .bytes = now.bytes("xfs.size"), .of_free_percent = kOfFreePercent, .spares = now.on("xfs.spare")};
}

void Versions::spare_soon(const std::string& at, xfs::Scope scope, const xfs::Version& version, const Place& place) {
    if (!kept_now().spares) return;
    // A branch of another run's holds what that one did: the next is more likely of the directory itself.
    const auto last = scope.recorded();
    const std::scoped_lock held{lock_};
    sparing_ = true;
    spares_.insert_or_assign(at, Spare{std::move(scope), last && *last ? **last : version, {.unseen = place.hidden, .read_only = place.read_only, .only = {}}});
}

void Versions::make_spares(std::stop_token stop) {
    for (; !stop.stop_requested(); std::this_thread::sleep_for(100ms)) {
        if (attending_ > 0 || Clock::now().time_since_epoch() - Clock::duration{asked_.load()} < kQuiet) continue;
        std::optional<Spare> next;
        {
            const std::scoped_lock held{lock_};
            if (spares_.empty()) continue;
            next = std::move(spares_.extract(spares_.begin()).mapped());
        }
        {
            const std::shared_lock use{using_};
            if (const auto made = next->scope.prepare(next->version, next->hidden, stop, kept_now()); !made)
                luban::journal::append(home_.journal(), {.kind = luban::journal::Kind::Ops, .ts = {}, .fields = {{"what", "no spare copy was made"}, {"why", made.error().what}}});
        }
        const std::scoped_lock held{lock_};
        sparing_ = !spares_.empty();
    }
}

bool Versions::stale() {
    const std::shared_lock held{using_};
    const auto all = store_.laid_out(kept_now());
    return all && std::ranges::any_of(*all, [](const xfs::LaidOut& one) { return !one.stays; });
}

// What no version holds any more. One that ends before it was done leaves it to the next that drops something.
void Versions::collect() {
    const std::unique_lock alone{using_};
    dropped_ = false;
    {
        const std::scoped_lock held{lock_};
        open_.clear();
        laid_.clear();
        // Of a directory that is gone, with nothing of a run's that waits for a word or can be taken back: it may be on a drive that is
        // away.
        std::error_code none;
        const auto awaited = [&](const std::string& scope) {
            const auto keeps = store_.scope(scope).and_then([](xfs::Scope s) { return s.keeps(); });
            return !keeps || std::ranges::any_of(*keeps, [](const auto& name) { return name.starts_with(kBefore); });
        };
        const auto gone = std::erase_if(directories_, [&](const auto& one) { return !std::filesystem::exists(one.second, none) && !none && !awaited(one.first) && store_.forget(one.first).value_or(false); });
        if (gone != 0) static_cast<void>(write_file(home_.versions() / kDirectories, Json(directories_).dump(1)));
    }
    if (const auto done = store_.collect(kept_now()); !done)
        luban::journal::append(home_.journal(), {.kind = luban::journal::Kind::Ops, .ts = {},
                                                 .fields = {{"what", "versions not collected"}, {"why", done.error().what}}});
}

}  // namespace

std::expected<void, std::string> keep_versions(const Home& home, Over& over) {
    const auto at = home.versions().string();
    std::error_code ec;
    std::filesystem::create_directories(home.versions(), ec);
    const auto directory = named_directory(at);
    if (!directory) return std::unexpected(std::format("{} cannot be opened: {}", at, directory.error().what));
    auto store = xfs::Store::open(directory->get());
    if (!store) return std::unexpected(std::format("{} cannot be opened: {}", at, store.error().what));
    auto key = secrets_key(home);
    if (!key) return std::unexpected(std::format("the key of the marks cannot be had: {}", key.error()));
    Versions{home, std::move(*store), std::move(*key)}.run(over);
    return {};
}

}  // namespace luban
