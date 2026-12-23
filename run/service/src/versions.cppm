// luban.run.versions: the program that keeps the histories of the directories runs have branches of. Looking
// through a directory and copying it is its work and nobody else's: the manager asks it and goes on with its own.
// A run holds its directories itself, so this program may end at any moment, and does when nobody asks; the next
// one goes on from what is on the disk. Whose run is meant and who may ask is settled by the manager, which is the
// only one to ask here.
export module luban.run.versions;

import std;
import luban.run.home;

export namespace luban::run {

// Until nobody has asked for a while. 0 as well where another keeps them already; else why it cannot.
std::expected<void, std::string> keep_versions(const Home& home);

}  // namespace luban::run

module :private;

import luban.run.asking;
import luban.run.project;
import luban.run.record;
import luban.journal;
import luban.subos.core.path;
import luban.xbus.node;
import luban.xfs;
import openkal.fs;
import openkal.types;

namespace luban::run {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr auto kIdle = 5s;

// Keys go along into a branch and never into a history; of each line of versions the newest are kept.
xfs::Rules rules() { return {.skip = {}, .carry = {".env", ".env.local", ".env.*.local"}, .only = {}, .keep = 20}; }

// What a directory's history is called: for a person by its last name, and by a digest of all of it.
std::string history_of(std::string_view at) {
    const auto name = at.substr(at.rfind('/') + 1);
    return std::format("{}-{}", name.substr(0, 40), xfs::ContentId::of(at).text().substr(7, 16));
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

Json to_json(const std::vector<xfs::Change>& changes) {
    Json out = Json::array();
    for (const auto& c : changes) {
        Json one {{"path", c.path}, {"what", xfs::name_of(c.what)}};
        if ((c.after ? c.after : c.before)->kind == xfs::Kind::directory) one["directory"] = true;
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
    Versions(Home home, xfs::Store store) : home_(std::move(home)), store_(std::move(store)) {}
    void run();

private:
    struct Place {
        std::string              at;
        std::vector<std::string> hidden, read_only;
        std::string              version;    // to branch from; empty: as the directory is now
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
    Answer drop(const Question& q, Handles&, Handles&);

    xfs::Result<xfs::Scope> scope_of(std::string_view at) { return store_.scope(history_of(at), rules()); }
    std::expected<Working, Problems>      working(RunId run, const std::string& at);
    std::expected<xfs::Version, Problems> began_with(xfs::Scope& scope, RunId run, const std::string& at);
    std::expected<xfs::Version, Problems> recorded(xfs::Scope& scope, const std::string& at, std::string label, Json* notes);
    std::expected<std::vector<xfs::Change>, Problems> changed(RunId run, const std::string& at, Json* into);
    Json repositories(const Question& q, const std::set<std::string>& changed);
    Json        named(const std::string& at, const xfs::WorkingDirectory& work) const;
    std::mutex& one_at_a_time(const std::string& at);
    void attend(xbus::Call call, Verb verb);

    Home       home_;
    xfs::Store store_;
    std::shared_ptr<xbus::Node> node_;
    std::mutex lock_;       // of the maps
    std::mutex opening_;    // a branch is opened once
    std::map<std::string, std::mutex>                 looking_;
    std::map<std::pair<RunId, std::string>, Working>  open_;
    std::map<std::pair<RunId, std::string>, std::map<std::string, xfs::Change, std::less<>>> last_;    // changes as they were told
    std::map<std::string, xfs::Directory>             laid_;
    std::atomic<bool> dropped_ { false };
    std::atomic<int>  attending_ { 0 };
    std::atomic<Clock::rep> asked_ { Clock::now().time_since_epoch().count() };
};

std::mutex& Versions::one_at_a_time(const std::string& at) {
    const std::scoped_lock held{lock_};
    return looking_[at];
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

// The branch of a run, opened from the disk, or with its directory from whoever guards the run and has it in use.
std::expected<Versions::Working, Problems> Versions::working(RunId run, const std::string& at) {
    const std::scoped_lock one{opening_};
    const auto key = std::pair{run, at};
    if (const std::scoped_lock held{lock_}; open_.contains(key)) return open_.at(key);
    auto scope = scope_of(at);
    if (!scope) return wrong(at, scope.error());
    auto work = scope->working(branch_of(run));
    if (!work && work.error().cause == xfs::Cause::busy) {
        auto said = node_->call_with(std::format("guard/{}", run), Json{{"do", "files"}}.dump(), {}, 10s);
        if (!said) return refused(std::format("run {}", run), "still has a program that holds its files, and nobody who gives them", std::format("luban stop {}", run));
        std::string body;
        Handles     brought;
        for (auto& reply : *said) {
            body += reply.body;
            std::ranges::move(reply.handles, std::back_inserter(brought));
        }
        const auto names = answer_of(body);
        for (std::size_t i = 0; names && i < names->size() && i < brought.size(); ++i)
            if ((*names)[i] == at) work = scope->working(branch_of(run), taken(std::move(brought[i])));
    }
    if (!work) return wrong(at, work.error());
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

// The directory a person has, as a version.
std::expected<xfs::Version, Problems> Versions::recorded(xfs::Scope& scope, const std::string& at, std::string label, Json* notes) {
    const auto name = kal::fs::locate(at.data(), at.size());
    kal_dir directory {};
    if (name.base.h == 0 || kal_fs_open_dir(name.base, at.data() + name.rest, at.size() - name.rest, &directory) != kal_ok)
        return refused(at, "cannot be opened");
    const xfs::Directory from {directory};
    const std::scoped_lock one{one_at_a_time(at)};
    auto now = scope.record(from.get(), std::move(label));
    if (!now) return wrong(at, now.error());
    if (notes) *notes = to_json(now->notes);
    return std::move(now->version);
}

// ── a run begins ─────────────────────────────────────────────────────

// How much there is to copy, where nothing is known of a directory yet.
Answer Versions::look(const Question& q, Handles&, Handles&) {
    Json out = Json::array();
    for (const auto& p : q.places) {
        auto scope = scope_of(p.at);
        if (!scope) return wrong(p.at, scope.error());
        const auto last = scope->recorded();
        if (!last) return wrong(p.at, last.error());
        Json one {{"at", p.at}, {"known", last->has_value()}};
        if (!*last) {
            std::uint64_t files = 0, bytes = 0;
            const auto name = kal::fs::locate(p.at.data(), p.at.size());
            std::vector<std::string> todo {std::string{std::string_view{p.at}.substr(name.rest)}};
            while (name.base.h != 0 && !todo.empty()) {
                const auto directory = std::move(todo.back());
                todo.pop_back();
                const auto names = xfs::list(name.base, directory);
                if (!names) continue;    // recording says what cannot be read
                for (const auto& [entry, info] : *names) {
                    if (info.node == xfs::Node::directory) todo.push_back(directory + "/" + entry);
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

// A branch of each place, for the run and called after it. Asked again, after one of the programs between ended,
// the answer is the branch there is.
Answer Versions::derive(const Question& q, Handles&, Handles& out) {
    Json files = Json::array();
    for (const auto& p : q.places) {
        auto scope = scope_of(p.at);
        if (!scope) return wrong(p.at, scope.error());
        const auto name = branch_of(q.run);
        Json notes = Json::array();
        auto began = scope->kept(name);
        if (!began) return wrong(p.at, began.error());
        std::expected<Working, Problems> work = std::unexpected(Problems{});
        if (*began) work = working(q.run, p.at);
        if (!work) {
            std::expected<xfs::Version, Problems> version = std::unexpected(Problems{});
            Working                               owner;
            if (p.version.empty()) version = recorded(*scope, p.at, std::format("before run {}", q.run), &notes);
            else {
                const auto id   = xfs::ContentId::parse(p.version);
                auto       held = id ? scope->version(*id) : xfs::Result<xfs::Version>{xfs::fail(xfs::Cause::invalid, "names no version")};
                if (!held) return wrong(p.at, held.error());
                version = std::move(*held);
                auto of = working(q.of.value_or(0), p.at);
                if (!of) return std::unexpected(of.error());
                owner = std::move(*of);
            }
            if (!version) return std::unexpected(version.error());
            const auto where = kal::fs::locate(p.at.data(), p.at.size());
            auto       from  = owner ? xfs::open_directory(owner->directory(), "") : xfs::open_directory(where.base, std::string_view{p.at}.substr(where.rest));
            if (!from) return wrong(p.at, from.error());
            if (auto kept = scope->keep(name, *version); !kept) return wrong(p.at, kept.error());
            auto made = scope->derive(*version, name, {.unseen = p.hidden, .read_only = p.read_only, .only = {}}, from->get());
            if (!made) return wrong(p.at, made.error());
            work   = std::make_shared<xfs::WorkingDirectory>(std::move(*made));
            *began = std::move(*version);
            const std::scoped_lock held{lock_};
            open_.insert_or_assign({q.run, p.at}, *work);
        }
        for (const auto& path : (*work)->unplaced()) notes.push_back({{"path", path}, {"what", "cannot be held here beside another name"}});
        Json one = named(p.at, **work);
        one.update({{"began", (*began)->id.text()}, {"notes", std::move(notes)}});
        files.push_back(std::move(one));
        out.push_back(given((*work)->directory()));
    }
    return files;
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
        auto scope = scope_of(p.at);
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
    auto scope = scope_of(at);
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
        *into = {{"at", at}, {"changes", to_json(now->changes)}, {"left", std::move(left)}, {"notes", to_json(now->notes)}};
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
// branches is another now. `changed`: every name that differs, from the root.
Json Versions::repositories(const Question& q, const std::set<std::string>& changed) {
    Json out = Json::array();
    const auto text_at = [&](const std::string& name) -> std::optional<std::string> {
        for (const auto& p : q.places) {
            const auto rest = subos::below(name, p.at);
            if (!rest) continue;
            auto       scope = scope_of(p.at);
            const auto from  = scope ? scope->kept(branch_of(q.run)) : xfs::Result<std::optional<xfs::Version>>{std::nullopt};
            const auto laid  = from && *from ? scope->freeze(**from) : xfs::Result<xfs::Directory>{xfs::Directory{}};
            const auto text  = laid && *laid ? xfs::read_text(laid->get(), *rest) : xfs::Result<std::string>{""};
            if (text && !text->empty()) return *text;
        }
        return std::nullopt;
    };
    const auto& top   = q.places.front();
    auto        scope = scope_of(top.at);
    const auto  from  = scope ? scope->kept(branch_of(q.run)) : xfs::Result<std::optional<xfs::Version>>{std::nullopt};
    const auto  all   = from && *from ? scope->compare(xfs::Version{}, **from) : xfs::Result<std::vector<xfs::Change>>{};
    if (!all) return out;
    for (const auto& c : *all) {
        if (c.path != ".git" && !c.path.ends_with("/.git")) continue;
        const auto at  = c.path == ".git" ? top.at : std::format("{}/{}", top.at, c.path.substr(0, c.path.size() - 5));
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
    }
    return out;
}

Answer Versions::changes(const Question& q, Handles&, Handles&) {
    Json out {{"places", Json::array()}};
    std::set<std::string> names;
    for (const auto& p : q.places) {
        Json one;
        const auto all = changed(q.run, p.at, &one);
        if (!all) return std::unexpected(all.error());
        for (const auto& c : *all) names.insert(p.at + "/" + c.path);
        // What differs in a repository's own directory is told as that, not by name.
        if (out["places"].empty()) out["places"].push_back(std::move(one));
    }
    out["repositories"] = repositories(q, names);
    return out;
}

// How files of the project differ, in the order they are asked for.
Answer Versions::texts(const Question& q, Handles&, Handles&) {
    constexpr std::uint64_t kMost = 4 << 20;
    const auto& at = q.places.front().at;
    auto scope = scope_of(at);
    if (!scope) return wrong(at, scope.error());
    auto work = working(q.run, at);
    if (!work) return std::unexpected(work.error());
    const bool known = [&] { const std::scoped_lock held{lock_}; return last_.contains({q.run, at}); }();
    if (!known)
        if (const auto all = changed(q.run, at, nullptr); !all) return std::unexpected(all.error());
    Json out = Json::array();
    for (const auto& path : q.more.value("paths", std::vector<std::string>{})) {
        std::optional<xfs::Change> change;
        {
            const std::scoped_lock held{lock_};
            const auto& last = last_.at({q.run, at});
            if (const auto it = last.find(path); it != last.end()) change = it->second;
        }
        Json one {{"path", path}};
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
            const auto before = text_of(change->before, false), after = text_of(change->after, true);
            const auto lines  = before && after ? xfs::difference(*before, *after) : std::nullopt;
            if (lines) one.update({{"text", lines->text}, {"added", lines->added}, {"removed", lines->removed}});
            one["what"] = xfs::name_of(change->what);
        }
        out.push_back(std::move(one));
    }
    return out;
}

// ── its changes are taken, or dropped ────────────────────────────────

// Both sides as versions, and what each changed since the run began: the run's branch, and the directory of whoever
// takes, which is a person's or the branch of the run that asks (`of`).
Answer Versions::meet(const Question& q, Handles&, Handles&) {
    const auto& at = q.places.front().at;
    auto scope = scope_of(at);
    if (!scope) return wrong(at, scope.error());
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
        ours = std::move(done->version);
    } else {
        ours = recorded(*scope, at, std::format("before run {} was taken", q.run), nullptr);
        if (!ours) return std::unexpected(ours.error());
    }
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
    Json left = Json::array();
    for (const auto& r : theirs->refused) left.push_back({{"path", r.path}, {"why", xfs::name_of(r.why)}});
    return Json{{"at", at}, {"ours", ours->id.text()}, {"theirs", theirs->version.id.text()}, {"come", to_json(*come)},
                {"mine", to_json(*mine)}, {"left", std::move(left)}, {"repositories", repositories(q, names)}};
}

namespace {

std::expected<xfs::Version, Problems> version_in(xfs::Scope& scope, const std::string& at, const Json& json, const char* name) {
    const auto id = xfs::ContentId::parse(json.value(name, std::string{}));
    auto version  = id ? scope.version(*id) : xfs::Result<xfs::Version>{xfs::fail(xfs::Cause::invalid, std::format("`{}` names no version", name))};
    if (!version) return wrong(at, version.error());
    return std::move(*version);
}

}  // namespace

// One version of the two: by file, but for the names whoever takes has settled otherwise.
Answer Versions::merge(const Question& q, Handles& brought, Handles&) {
    const auto& at = q.places.front().at;
    auto scope = scope_of(at);
    if (!scope) return wrong(at, scope.error());
    const auto from = began_with(*scope, q.run, at);
    const auto ours = version_in(*scope, at, q.more, "ours"), theirs = version_in(*scope, at, q.more, "theirs");
    for (const auto* v : {&from, &ours, &theirs})
        if (!*v) return std::unexpected(v->error());
    const auto settled = q.more.value("settled", Json::object());
    const auto made    = brought.empty() ? xfs::Directory{} : taken(std::move(brought.front()));
    const auto names   = [&](const char* of) { return settled.value(of, std::vector<std::string>{}); };
    const auto merged  = scope->merge(*from, *ours, *theirs, std::format("run {} taken", q.run),
                                      {.ours = names("ours"), .theirs = names("theirs"), .made = made ? names("made") : std::vector<std::string>{}, .in = made.get()});
    if (!merged) return wrong(at, merged.error());
    const auto change = scope->compare(*ours, merged->version);
    if (!change) return wrong(at, change.error());
    Json conflicts = Json::array();
    for (const auto& c : merged->conflicts) conflicts.push_back({{"path", c.path}, {"clash", xfs::name_of(c.clash)}});
    return Json{{"merged", merged->version.id.text()}, {"conflicts", std::move(conflicts)}, {"changes", to_json(*change)}};
}

Answer Versions::write(const Question& q, Handles&, Handles&) {
    const auto& at = q.places.front().at;
    auto scope = scope_of(at);
    if (!scope) return wrong(at, scope.error());
    const auto ours = version_in(*scope, at, q.more, "ours"), merged = version_in(*scope, at, q.more, "merged");
    if (!ours) return std::unexpected(ours.error());
    if (!merged) return std::unexpected(merged.error());
    Working        own;
    xfs::Directory theirs;
    if (q.of) {
        auto work = working(*q.of, at);
        if (!work) return std::unexpected(work.error());
        own = std::move(*work);
    } else {
        const auto name = kal::fs::locate(at.data(), at.size());
        auto       to   = xfs::open_directory(name.base, std::string_view{at}.substr(name.rest));
        if (!to) return wrong(at, to.error());
        theirs = std::move(*to);
    }
    const std::scoped_lock one{one_at_a_time(at)};
    const auto written = scope->write_back(*merged, own ? own->directory() : theirs.get(), *ours,
                                           q.more.value("fresh", true) ? xfs::Time::of_the_writing : xfs::Time::of_the_version);
    if (!written) return wrong(at, written.error());
    // What was taken last can be looked at again.
    static_cast<void>(scope->keep("taken", *merged));
    return Json{{"written", written->written.size()}, {"removed", written->removed.size()}, {"before", written->before.id.text()}, {"notes", to_json(written->notes)}};
}

// Nothing of a run's branches is left, but for what else has the same contents.
Answer Versions::drop(const Question& q, Handles&, Handles&) {
    for (const auto& p : q.places) {
        auto scope = scope_of(p.at);
        if (!scope) return wrong(p.at, scope.error());
        {
            const std::scoped_lock held{lock_};
            open_.erase({q.run, p.at});
            last_.erase({q.run, p.at});
        }
        if (auto gone = scope->drop(branch_of(q.run)); !gone) return wrong(p.at, gone.error());
        if (auto gone = scope->release(branch_of(q.run)); !gone) return wrong(p.at, gone.error());
    }
    dropped_ = true;
    return Json::object();
}

// ── asked and answered ───────────────────────────────────────────────

void Versions::attend(xbus::Call call, Verb verb) {
    ++attending_;
    std::thread([this, call = std::move(call), verb]() mutable {
        auto    brought = call.take_handles();
        Handles out;
        Answer  said = refused("the question", "does not read");
        try {
            const auto json = Json::parse(call.body());
            Question q {.run = json.at("run").get<RunId>(), .of = std::nullopt, .places = {}, .more = json};
            if (const auto of = json.find("of"); of != json.end() && !of->is_null()) q.of = of->get<RunId>();
            for (const auto& p : json.at("places"))
                q.places.push_back({.at = p.at("at").get<std::string>(), .hidden = p.value("hidden", std::vector<std::string>{}),
                                    .read_only = p.value("read_only", std::vector<std::string>{}), .version = p.value("version", std::string{})});
            if (!q.places.empty()) said = (this->*verb)(q, brought, out);
        } catch (const Json::exception& e) {
            said = refused("the question", e.what());
        }
        answer_call(call, said, std::move(out));
        asked_ = Clock::now().time_since_epoch().count();
        --attending_;
    }).detach();
}

void Versions::run() {
    auto node = xbus::Node::connect({.name = "luban-versions", .router = name_in(home_.manager()), .telemetry = false, .patient = true});
    if (!node) return;
    node_ = std::move(*node);
    constexpr std::pair<std::string_view, Verb> verbs[] = {
        {"look", &Versions::look}, {"derive", &Versions::derive}, {"files", &Versions::files}, {"began", &Versions::began},
        {"commit", &Versions::commit}, {"changes", &Versions::changes}, {"texts", &Versions::texts}, {"meet", &Versions::meet},
        {"merge", &Versions::merge}, {"write", &Versions::write}, {"drop", &Versions::drop}};
    for (const auto& [name, verb] : verbs)
        static_cast<void>(node_->offer(std::format("versions/{}", name), {}, [this, verb](xbus::Call c) { attend(std::move(c), verb); }));
    // Last: who hears this may ask for the rest.
    static_cast<void>(node_->offer("versions/hello", {}, [](xbus::Call c) {
        c.reply(body_of(Json{{"protocol", kProtocol}}));
        c.end();
    }));
    static_cast<void>(write_file(home_.manager() / "versions", own_number()));
    const auto since = [&] { return Clock::now().time_since_epoch() - Clock::duration{asked_.load()}; };
    while (attending_ > 0 || since() < kIdle) std::this_thread::sleep_for(100ms);
    for (const auto& [name, verb] : verbs) node_->withdraw(std::format("versions/{}", name));
    node_->withdraw("versions/hello");
    // What was asked before the names went is answered.
    std::this_thread::sleep_for(50ms);
    while (attending_ > 0) std::this_thread::sleep_for(10ms);
    node_->close();
    open_.clear();
    laid_.clear();
    if (dropped_)
        if (const auto done = store_.collect(); !done)
            luban::journal::append(home_.journal(), {.kind = luban::journal::Kind::Ops, .ts = {},
                                                     .fields = {{"what", "versions not collected"}, {"why", done.error().what}}});
}

}  // namespace

std::expected<void, std::string> keep_versions(const Home& home) {
    const auto at = home.versions().string();
    std::error_code ec;
    std::filesystem::create_directories(home.versions(), ec);
    const auto name = kal::fs::locate(at.data(), at.size());
    auto directory  = xfs::open_directory(name.base, std::string_view{at}.substr(name.rest));
    if (!directory) return std::unexpected(directory.error().what);
    // One that ends still has the store while it clears away what is not wanted any more.
    auto store = xfs::Store::open(directory->get());
    for (const auto until = Clock::now() + 60s; !store && store.error().cause == xfs::Cause::busy && Clock::now() < until;) {
        auto node = xbus::Node::connect({.name = "luban-versions", .router = name_in(home.manager()), .telemetry = false, .patient = true});
        if (node && (*node)->call("versions/hello", "{}", 1s)) return {};
        std::this_thread::sleep_for(100ms);
        store = xfs::Store::open(directory->get());
    }
    if (!store) {
        luban::journal::append(home.journal(), {.kind = luban::journal::Kind::Ops, .ts = {},
                                                .fields = {{"what", "the versions cannot be opened"}, {"why", store.error().what}}});
        return std::unexpected(store.error().what);
    }
    Versions{home, std::move(*store)}.run();
    return {};
}

}  // namespace luban::run
