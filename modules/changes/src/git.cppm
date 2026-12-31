// luban.changes.git: what a run committed, brought into the repository of whoever takes its changes. Each repository is
// asked by a git of its own, in its own place: the person's git fetches, and the run's side is answered where the
// run worked, by `git upload-pack`, which git holds to be safe to ask of a repository one does not trust. Commits,
// branches and tags come this way; settings and hooks, which git would run, do not.
//
// What happens to the names is what happens to files: changed on one side, that side has it; changed on both, git
// merges the commits of the branch that is checked out, and says of any other that both changed it. All of it is
// found out before any of it is done. A repository the run made comes the same way, into one that git makes here.
export module luban.changes.git;

import std;
export import luban.run.record;

export namespace luban {

class Git {
public:
    struct Ran {
        int         status { -1 };
        std::string out, err;
        bool        ok() const { return status == 0; }
        std::string why() const;    // the last line it said, for a person
    };
    // The one on the person's path; nothing where there is none.
    static std::optional<Git> found();
    // It works in the person's repository, as that says it is to; and it is asked something, for which it starts nothing that the
    // repository names (luban.environment.project).
    Ran operator()(const std::string& at, std::vector<std::string> words, std::string_view input = {}) const;
    Ran asked(const std::string& at, std::vector<std::string> words, std::string_view input = {}) const;
    // Another program that answers as git does.
    static Ran run(const std::string& at, const std::vector<std::string>& command, std::string_view input = {}, std::span<const std::pair<std::string, std::string>> variables = {});

private:
    std::string program_;
};

struct Repository {
    std::string at;      // its working tree, as the run finds it
    std::string git;     // where the repository itself is, as the run finds that
    std::string here;    // the working tree as whoever takes finds it
    bool        anew { false };    // the run made it: whoever takes has none there
    std::string began_on {};       // the branch that was checked out when the run began; empty: a commit, or not known
};

// How git is started where the run worked: as that is now, or as it was when the run began.
enum class When : std::uint8_t { began, now };
using Theirs = std::function<std::vector<std::string>(When when, const std::string& directory, std::vector<std::string> words)>;
// Whether these are words of git's that are asked there by what is below, and no others: whoever asks may be any program in a
// run, and what git can be told to do is anything.
bool is_asked_there(When when, std::span<const std::string> words);

// What was put away with `git stash`, and what was said of it.
struct Stash { std::string commit, says; };

struct Joining {
    struct Move { std::string name, to, from; };    // of a branch or a tag; `from` empty: it is new

    Repository        repository;
    std::string       from, head;      // the commit HEAD was at and the one it comes to; `head` empty: it stays
    std::string       was;             // what HEAD named; empty: a commit
    std::string       began_on;        // the branch the run began on, where another is checked out here
    std::string       branch;          // what HEAD names; empty: a commit
    bool              switched { false };    // ... which is another than it did
    std::vector<Move> moves;
    std::vector<Move> left_behind;     // names of luban's for commits a branch was at, which the new ones do not go on from
    std::vector<Stash> stashes;        // the run's, the oldest first
    std::size_t       commits { 0 };
    std::vector<std::string> notes;    // what whoever takes is told
    bool              kept { false };  // something of the run's is left beneath refs/luban/ for them
    std::vector<std::string> left;     // ... and the commits and tags those names are at
    // Files git has settled, from the working tree's top: as whoever takes has them, or as they lie in `room`.
    std::vector<std::string> ours, made;
    std::string       room;            // a working tree of git's with the merged commit; empty: none was needed. Of a
                                       // repository that is new here: a bare one with all that comes

    bool changes_anything() const { return !head.empty() || !moves.empty() || !stashes.empty() || repository.anew; }
};

// Brings the commits, beneath refs/luban/run-<n>/, and says what is to become of them. A refusal says what both
// sides changed and git cannot join; the commits stay for the person to join. `room`: a name nothing has yet.
std::expected<Joining, Problems> join(const Git& git, const Repository& repository, RunId run, const Theirs& theirs, const std::string& room);
// Which names it moves, and what is staged, as they are written down before it is done.
std::vector<Undo::Name> moved_by(const Git& git, const Joining& joining);
// Does it, once the files are written.
Problems settle(const Git& git, Joining& joining, RunId run);
// Removes what join() made, and what it brought unless something of it is kept.
void clear_away(const Git& git, const Joining& joining, RunId run);

// Where one of these texts stands in the commits that come, every one of them: what one adds and the next takes out is in the
// history all the same. Files from the working tree's top, and commits that say it of themselves.
struct Said {
    std::vector<std::string> files, messages;    // the latter by what says it: `commit 1a2b…`, `tag v1`
};
Said committed_with(const Git& git, const Joining& joining, const std::vector<std::string>& texts);
// The files those commits change, from the working tree's top.
std::vector<std::string> changed_by_commits(const Git& git, const Joining& joining);

// Of files that are in no commit here, or not as a commit has them, what becomes of them with what comes: they are in a commit of
// the run's; they are as HEAD has them again; the run removed them, and no commit has them.
struct Uncommitted {
    std::vector<std::string> committed, taken_back, removed;
};
// `changed`: what comes of the files of this repository, by the names from its top, and whether it is gone. `joining`: where commits come.
std::expected<Uncommitted, std::string> uncommitted(const Git& git, const Repository& repository, const Theirs& theirs, const Joining* joining, const std::map<std::string, bool>& changed);
// The branch that is checked out, by its short name; empty where that is a commit.
std::string checked_out(const Git& git, const std::string& at);

// What a taking moved goes back to where it was. Refused where a name is no longer where that put it, or where what is checked out
// here goes on from the commits that came.
Problems cannot_go_back(const Git& git, const std::vector<Undo::Name>& names);
Problems go_back(const Git& git, const std::vector<Undo::Name>& names, RunId run);

// Of these paths, from a working tree's top, those its repository ignores: here, or where the run worked, which may have said
// so itself or made the repository. An answer that did not come is none that nothing is ignored.
std::expected<std::set<std::string>, std::string> ignored_by(const Git& git, const Repository& repository, const Theirs& theirs, const std::vector<std::string>& paths);

// What a run committed on the branch it was on, and what it put away: a line for each, the newest first. And how many commits the
// branch had, and has not any more.
struct Committed {
    std::vector<std::string> commits, stashes;
    std::size_t              gone { 0 };
};
std::expected<Committed, std::string> commits_of(const Repository& repository, const Theirs& theirs, const Git& git);

// Words as one that a shell reads as them again.
std::string for_a_shell(const std::vector<std::string>& words);

}  // namespace luban

module :private;

import luban.environment.project;
import mcpplibs.os.env;
import mcpplibs.os.process;

namespace luban {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

namespace {

constexpr std::string_view kHeads = "refs/heads/", kTags = "refs/tags/", kStash = "refs/stash";
constexpr std::string_view kIndex = "index";    // of what goes back with the names: what was staged, as a tree

// A repository's settings may name another place for each of these; here it is the directory that says.
constexpr std::string_view kElsewhere[] = {"GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE", "GIT_COMMON_DIR", "GIT_OBJECT_DIRECTORY",
                                           "GIT_ALTERNATE_OBJECT_DIRECTORIES", "GIT_NAMESPACE", "GIT_PREFIX"};

struct Refs {
    std::string                                     branch, head;    // what HEAD names, and the commit it is at
    std::string                                     stash;           // the last one
    std::map<std::string, std::string, std::less<>> names;
    std::string of(std::string_view name) const {
        const auto it = names.find(name);
        return it == names.end() ? std::string{} : it->second;
    }
    bool operator==(const Refs&) const = default;
};

std::vector<std::string> parts(std::string_view text, char end) {
    std::vector<std::string> out;
    for (const auto part : text | std::views::split(end))
        if (!std::ranges::empty(part)) out.emplace_back(std::string_view{part});
    return out;
}

std::expected<Refs, std::string> refs_in(const Git::Ran& ran) {
    if (!ran.ok()) return std::unexpected(ran.why());
    Refs out;
    for (const auto& line : parts(ran.out, '\n')) {
        const auto tab = line.find('\t');
        if (tab == line.npos) continue;
        const auto value = line.substr(0, tab), name = line.substr(tab + 1);
        if (value.starts_with("ref: ")) {
            if (name == "HEAD") out.branch = value.substr(5);
        } else if (name == "HEAD") out.head = value;
        else if (name == kStash) out.stash = value;
        else if ((name.starts_with(kHeads) || name.starts_with(kTags)) && !name.ends_with("^{}")) out.names.emplace(name, value);
    }
    return out;
}

std::string kept_before(RunId run) { return std::format("refs/luban/before-run-{}/", run); }
std::string brought(RunId run, std::string_view name) { return std::format("refs/luban/run-{}/{}", run, name.substr(name.find('/') + 1)); }

std::string_view short_name(std::string_view name) {
    for (const auto prefix : {kHeads, kTags})
        if (name.starts_with(prefix)) return name.substr(prefix.size());
    return name;
}

// The files a working tree has otherwise than its HEAD, and those git does not have.
const std::array<std::vector<std::string>, 2> kNotCommitted {{{"diff", "--name-only", "-z", "--no-renames", "--no-ext-diff", "HEAD"}, {"ls-files", "-o", "-z"}}};
constexpr int kFatal = 128;    // git's own word that it does not say it: there is no commit yet, no such log. Any other is that it was not asked.
template <class Run>
std::expected<std::set<std::string>, std::string> not_committed(Run&& run) {
    std::set<std::string> out;
    for (const auto& words : kNotCommitted) {
        const auto said = run(words);
        if (!said.ok() && said.status != kFatal) return std::unexpected(said.why());
        for (auto& name : parts(said.out, '\0')) out.insert(std::move(name));
    }
    return out;
}

const std::vector<std::string> kIgnored {"check-ignore", "-z", "--stdin"};

// What was put away, the last first: git keeps all but that one in a log alone.
const std::vector<std::string> kStashes {"log", "-g", "--no-show-signature", "--no-color", "--format=%H %gs", "refs/stash", "--"};
std::expected<std::vector<Stash>, std::string> stashes_in(const Git::Ran& ran) {
    std::vector<Stash> out;
    if (!ran.ok() && ran.status != kFatal) return std::unexpected(ran.why());
    for (const auto& line : parts(ran.out, '\n'))
        if (const auto space = line.find(' '); space != line.npos && !std::ranges::contains(out, line.substr(0, space), &Stash::commit)) out.push_back({line.substr(0, space), line.substr(space + 1)});
    return out;
}

// The commits a head has and another has not, a line for each.
const std::vector<std::string> kLog {"log", "--no-show-signature", "--no-color", "--format=%h %s"};
bool is_a_commit(std::string_view word) { return word.size() >= 40 && word.size() <= 64 && word.find_first_not_of("0123456789abcdef") == word.npos; }

}  // namespace

bool is_asked_there(When when, std::span<const std::string> words) {
    if (words.size() == 2 && words[0] == "upload-pack") return true;    // the second is the repository's name, which it is started in
    if (std::ranges::equal(kStashes, words)) return true;
    if (when == When::began) return false;
    if (std::ranges::equal(kIgnored, words) || std::ranges::any_of(kNotCommitted, [&](const auto& known) { return std::ranges::equal(known, words); })) return true;
    if (words.size() < kLog.size() + 2 || !std::ranges::equal(words.first(kLog.size()), kLog)) return false;
    auto rest = words.subspan(kLog.size());
    if (!is_a_commit(rest.front()) || rest.back() != "--") return false;
    return rest.size() == 2 || (rest.size() == 3 && rest[1].starts_with('^') && is_a_commit(std::string_view{rest[1]}.substr(1)));
}

std::string Git::Ran::why() const {
    const auto said = parts(err, '\n');
    const auto it   = std::ranges::find_if(said, [](const auto& l) { return l.starts_with("fatal:") || l.starts_with("error:"); });
    return it != said.end() ? *it : !said.empty() ? said.back() : std::format("git ended with {}", status);
}

std::optional<Git> Git::found() {
    const auto program = os::env::find_executable("git");
    if (!program) return std::nullopt;
    Git out;
    out.program_ = program->string();
    return out;
}

Git::Ran Git::run(const std::string& at, const std::vector<std::string>& command, std::string_view input, std::span<const std::pair<std::string, std::string>> variables) {
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.cwd = at;
    for (const auto name : kElsewhere) how.env.emplace_back(name, std::nullopt);
    how.env.emplace_back("GIT_TERMINAL_PROMPT", "0");
    how.env.append_range(variables);
    auto done = os::process::run(how, os::process::bounds{.hard = 1h}, input);
    if (!done) return {-1, {}, done.error().message()};
    return {done->status.shell_code(), std::move(done->out), std::move(done->err)};
}

Git::Ran Git::operator()(const std::string& at, std::vector<std::string> words, std::string_view input) const {
    words.insert_range(words.begin(), kGit);
    words.insert(words.begin(), program_);
    return run(at, words, input);
}

Git::Ran Git::asked(const std::string& at, std::vector<std::string> words, std::string_view input) const {
    words.insert_range(words.begin(), kGit);
    words.insert(words.begin(), program_);
    return run(at, words, input, kGitAsked);
}

std::string for_a_shell(const std::vector<std::string>& words) {
    std::string out;
    for (const auto& w : words) {
        out += out.empty() ? "'" : " '";
        for (const char c : w) {
            if (c == '\'') out += "'\\''";
            else out += c;
        }
        out += '\'';
    }
    return out;
}

namespace {

// Every name of the run's repository, asked as any other git's.
std::vector<std::string> through(const Theirs& theirs, When when, const Repository& r) {
    return {std::format("--upload-pack={}", for_a_shell(theirs(when, r.git, {"upload-pack"})))};
}

// A directory that is there, to start git in: of a repository that is new here its own may not be yet.
std::string started_in(const Repository& r) {
    std::error_code none;
    std::filesystem::path at {r.here};
    while (at.has_relative_path() && !std::filesystem::is_directory(at, none)) at = at.parent_path();
    return at.string();
}

std::expected<Refs, std::string> refs_of(const Git& git, const Repository& r, std::vector<std::string> how = {}) {
    how.insert(how.begin(), {"ls-remote", "--symref"});
    how.push_back(r.here);
    return refs_in(git.asked(started_in(r), std::move(how)));
}

// The commit a name is at, and the name HEAD is at, or its commit where it is at none.
std::string commit_at(const Git& git, const std::string& at, const std::string& name) {
    const auto said = git.asked(at, {"rev-parse", "-q", "--verify", name});
    return said.ok() ? parts(said.out, '\n').front() : std::string{};
}
std::string head_at(const Git& git, const std::string& at) {
    const auto said = git.asked(at, {"symbolic-ref", "-q", "HEAD"});
    return said.ok() ? parts(said.out, '\n').front() : commit_at(git, at, "HEAD");
}

// What the run's side began with; of a repository it made nothing.
std::expected<Refs, std::string> began_of(const Git& git, const Repository& r, const Theirs& theirs) {
    return r.anew ? std::expected<Refs, std::string>{Refs{}} : refs_of(git, r, through(theirs, When::began, r));
}

// What the run put away and whoever takes has not: the newest first.
std::expected<std::vector<Stash>, std::string> stashed_by(const Git& git, const Repository& r, const Refs& began, const Refs& now, const Theirs& theirs) {
    if (r.anew || now.stash.empty() || now.stash == began.stash) return std::vector<Stash>{};
    auto       out   = stashes_in(Git::run(started_in(r), theirs(When::now, r.at, kStashes)));
    const auto had   = began.stash.empty() ? std::expected<std::vector<Stash>, std::string>{std::vector<Stash>{}} : stashes_in(Git::run(started_in(r), theirs(When::began, r.at, kStashes)));
    std::error_code none;
    const auto known = std::filesystem::is_directory(r.here, none) ? stashes_in(git.asked(r.here, kStashes)) : std::expected<std::vector<Stash>, std::string>{std::vector<Stash>{}};
    for (const auto* those : {&had, &known}) {
        if (!*those) return std::unexpected(those->error());
        if (out) std::erase_if(*out, [&](const Stash& s) { return std::ranges::contains(**those, s.commit, &Stash::commit); });
    }
    return out;
}

// A repository the run made: git makes one in `room` and brings into it the commits, branches and tags.
std::expected<Joining, Problems> joined_anew(const Git& git, const Repository& r, const Refs& now, const Theirs& theirs, const std::string& room) {
    const auto refuse = [&](const Git::Ran& ran) { return std::unexpected(Problems{{r.here, std::format("the run made a repository, which did not come: {}", ran.why()), {}}}); };
    Joining out {.repository = r, .head = now.head, .branch = now.branch, .room = room};
    std::error_code ignored;
    std::filesystem::create_directories(room, ignored);
    std::vector<std::string> init {"init", "-q", "--bare", "--template="};
    const auto& any = now.names.empty() ? now.head : now.names.begin()->second;
    if (any.size() == 64) init.push_back("--object-format=sha256");
    if (const auto made = git(room, std::move(init)); !made.ok()) return refuse(made);
    if (any.empty()) return out;    // nothing was committed in it
    std::vector<std::string> fetch {"-c", "gc.auto=0", "-c", "maintenance.auto=false", "fetch", "-q", "--no-tags", "--update-head-ok"};
    fetch.append_range(through(theirs, When::now, r));
    fetch.append_range(std::vector<std::string>{r.here, "+refs/heads/*:refs/heads/*", "+refs/tags/*:refs/tags/*"});
    if (now.branch.empty()) fetch.push_back("+HEAD:refs/luban/HEAD");
    if (const auto done = git.asked(room, std::move(fetch)); !done.ok()) return refuse(done);
    const auto said = git(room, {"rev-list", "--count", "--all"}).out;
    std::from_chars(said.data(), said.data() + said.size(), out.commits);
    out.notes.push_back(std::format("{} is a repository the run made: its commits came, and not its settings and hooks", r.here));
    return out;
}

// Whether the repository that is here is what comes, as far as that has come: one whose taking was ended. Nothing else is in it.
bool is_what_comes(const Git& git, const Repository& r, const Refs& now) {
    const auto here = refs_of(git, r);
    if (!here || !here->stash.empty() || (!here->head.empty() && here->head != now.head)) return false;
    if (std::ranges::any_of(here->names, [&](const auto& n) { return now.of(n.first) != n.second; })) return false;
    const auto staged = git.asked(r.here, {"ls-files", "--stage"});
    return staged.ok() && (staged.out.empty() || (!here->head.empty() && git.asked(r.here, {"diff", "--cached", "--quiet", "--no-ext-diff", here->head}).ok()));
}

// The one in the room becomes that of the working tree, whose files are written: made there by git, with the settings and
// hooks of whoever takes and none of the run's.
Problems settled_anew(const Git& git, const Joining& j) {
    const auto& at    = j.repository.here;
    const auto  wrong = [&](const Git::Ran& ran) { return Problems{{at, std::format("the files are written, and git did not make the repository: {}", ran.why()), {}}}; };
    std::error_code ignored;
    std::filesystem::create_directories(at, ignored);
    std::vector<std::string> init {"init", "-q"};
    if (j.head.size() == 64) init.push_back("--object-format=sha256");
    if (const auto done = git(at, std::move(init)); !done.ok()) return wrong(done);
    if (const auto done = git(at, {"-c", "gc.auto=0", "fetch", "-q", "--no-tags", "--update-head-ok", j.room, "refs/heads/*:refs/heads/*", "refs/tags/*:refs/tags/*", "+refs/luban/*:refs/luban/*"}); !done.ok()) return wrong(done);
    if (!j.branch.empty())
        if (const auto done = git(at, {"symbolic-ref", "HEAD", j.branch}); !done.ok()) return wrong(done);
    if (j.head.empty()) return {};
    if (j.branch.empty()) {
        if (const auto done = git(at, {"update-ref", "--no-deref", "HEAD", j.head}); !done.ok()) return wrong(done);
        static_cast<void>(git(at, {"update-ref", "-d", "refs/luban/HEAD"}));
    }
    if (const auto done = git(at, {"read-tree", j.head}); !done.ok()) return wrong(done);
    static_cast<void>(git(at, {"update-index", "-q", "--refresh"}));
    return {};
}

// What whoever takes has begun with git, and would lose where HEAD comes to another commit meanwhile. Empty: nothing.
std::string begun_in(const Git& git, const std::string& at) {
    for (const auto& [name, what] : {std::pair{"MERGE_HEAD", "a merge"}, {"CHERRY_PICK_HEAD", "a cherry-pick"}, {"REVERT_HEAD", "a revert"}})
        if (!commit_at(git, at, name).empty()) return what;
    std::error_code none;
    for (const auto* name : {"rebase-merge", "rebase-apply"})
        if (const auto where = git.asked(at, {"rev-parse", "--git-path", name}); where.ok() && std::filesystem::exists(std::filesystem::path{at} / parts(where.out, '\n').front(), none)) return "a rebase";
    return git.asked(at, {"ls-files", "-u"}).out.empty() ? "" : "a merge";
}

// Files that are staged otherwise than they are in the working tree, and otherwise than the commit has them HEAD comes to: what is
// staged is nowhere else, and git cannot keep it.
std::vector<std::string> staged_alone(const Git& git, const std::string& at, const std::string& from, const std::string& to) {
    const auto was = from.empty() ? parts(git(at, {"hash-object", "-w", "-t", "tree", "--stdin"}).out, '\n').front() : from;
    if (git(at, {"read-tree", "-n", "-i", "-m", was, to}).ok()) return {};
    const auto differ = [&](std::vector<std::string> how) {
        how.insert(how.begin(), {"diff", "--name-only", "-z", "--no-renames", "--no-ext-diff"});
        return parts(git(at, std::move(how)).out, '\0') | std::ranges::to<std::set<std::string>>();
    };
    auto       out = differ({"--cached", was});
    const auto in_the_files = differ({}), in_that = differ({"--cached", to});
    std::erase_if(out, [&](const std::string& file) { return !in_the_files.contains(file) || !in_that.contains(file); });
    return {out.begin(), out.end()};
}

std::string many(std::size_t n, std::string_view one, std::string_view more) { return n == 1 ? std::string{one} : std::string{more}; }

}  // namespace

std::expected<Joining, Problems> join(const Git& git, const Repository& r, RunId run, const Theirs& theirs, const std::string& room) {
    const auto refuse = [&](std::string what, std::string help = {}) { return std::unexpected(Problems{{r.here, std::move(what), std::move(help)}}); };
    const auto began = began_of(git, r, theirs), now = refs_of(git, r, through(theirs, When::now, r));
    if (!began || !now) return refuse(std::format("what the run committed cannot be read: {}", !began ? began.error() : now.error()));
    std::error_code none;
    const auto alone = std::format("its files without the commits: luban take --files {}", run);
    if (r.anew && std::filesystem::exists(std::filesystem::symlink_status(std::filesystem::path{r.here} / ".git", none)) && !is_what_comes(git, r, *now))
        return refuse("has a repository, and the run made another in its place", alone);
    if (r.anew) return joined_anew(git, r, *now, theirs, room);
    Joining out {.repository = r};
    if (*began == *now) return out;
    if (!std::filesystem::is_directory(r.here, none)) return refuse("is not here any more, and the run committed something in it", std::format("luban take --files {}", run));
    if (!began->head.empty() && !git.asked(r.here, {"cat-file", "-e", began->head + "^{commit}"}).ok())
        return refuse("is another repository than the one the run began with", alone);

    const auto prefix = std::format("refs/luban/run-{}/", run);
    std::vector<std::string> fetch {"-c", "gc.auto=0", "-c", "maintenance.auto=false", "fetch", "-q", "--no-tags", "--no-recurse-submodules"};
    fetch.append_range(through(theirs, When::now, r));
    fetch.append_range(std::vector<std::string>{r.here, std::format("+refs/heads/*:{}heads/*", prefix), std::format("+refs/tags/*:{}tags/*", prefix)});
    if (now->branch.empty() && !now->head.empty()) fetch.push_back(std::format("+HEAD:{}HEAD", prefix));
    auto stashes = stashed_by(git, r, *began, *now, theirs);
    if (!stashes) return refuse(std::format("what the run put away cannot be read: {}", stashes.error()));
    out.stashes = std::move(*stashes);
    std::ranges::reverse(out.stashes);
    for (const auto& s : out.stashes) fetch.push_back(std::format("+{}:{}stash/{}", s.commit, prefix, s.commit));
    if (const auto done = git.asked(r.here, std::move(fetch)); !done.ok()) return refuse(std::format("the run's commits did not come: {}", done.why()));
    const auto mine = refs_of(git, r);
    if (!mine) return refuse(mine.error());
    out.from   = mine->head;
    out.branch = mine->branch;
    out.was    = mine->branch.empty() && mine->head.empty() ? head_at(git, r.here) : mine->branch;    // where there is no commit yet git does not say it with its names
    if (mine->branch != began->branch) out.began_on = short_name(began->branch);

    const auto ancestor = [&](const std::string& a, const std::string& b) {
        return a == b || (!a.empty() && !b.empty() && git(r.here, {"merge-base", "--is-ancestor", a, b}).ok());
    };

    std::set<std::string> elsewhere;    // branches another working tree has checked out
    for (const auto& line : parts(git(r.here, {"worktree", "list", "--porcelain"}).out, '\n'))
        if (line.starts_with("branch ") && line.substr(7) != out.was) elsewhere.insert(line.substr(7));
    // Whether a name can come to where the run has it, with nothing of whoever takes lost.
    const auto comes = [&](const std::string& name) {
        const auto is = now->of(name), own = mine->of(name);
        return own == is || (!elsewhere.contains(name) && (own == began->of(name) || (name.starts_with(kHeads) && ancestor(own, is))));
    };

    // The branch that is checked out, with the files.
    bool aside = false;    // the run's commits come, and not to where whoever takes is
    if (now->branch != began->branch || now->head != began->head) {
        if (const auto what = begun_in(git, r.here); !what.empty()) return refuse(std::format("is in the middle of {}, and the run committed something", what), std::format("finish that first, or give it up; or {}", alone));
        const bool untouched = mine->branch == began->branch && mine->head == began->head
                            && (now->branch.empty() || now->branch == mine->branch || comes(now->branch));
        const bool together  = now->branch == began->branch && mine->branch == began->branch;
        if (untouched || (together && ancestor(mine->head, now->head))) {
            out.head     = now->head;
            out.branch   = now->branch;
            out.switched = now->branch != mine->branch;
        } else if (together && !ancestor(now->head, mine->head)) {
            const auto word = std::format("Merge what run {} committed", run);
            const auto made = git(r.here, {"worktree", "add", "-q", "--detach", room, mine->head});
            if (!made.ok()) return refuse(std::format("there is no room to join the commits: {}", made.why()));
            out.room = room;
            const auto merged = git(room, {"merge", "-q", "--no-edit", "-m", word, now->head});
            if (!merged.ok()) {
                Problems both;
                for (const auto& file : parts(git(room, {"diff", "--name-only", "--diff-filter=U", "-z"}).out, '\0'))
                    both.push_back({r.here + "/" + file, "was committed differently on both sides", {}});
                if (both.empty()) both.push_back({r.here, std::format("the commits of both sides cannot be joined: {}", merged.why()), {}});
                both.back().help = std::format("join them yourself, and take the rest after that: git merge {}", brought(run, now->branch));
                static_cast<void>(git(r.here, {"worktree", "remove", "--force", room}));
                return std::unexpected(std::move(both));
            }
            out.head = parts(git(room, {"rev-parse", "HEAD"}).out, '\n').front();
        } else {
            aside = true;
            if (now->branch.empty()) {    // no name of theirs has them
                out.kept = true;
                out.left.push_back(now->head);
                out.notes.push_back(std::format("the run's commits are on no branch: git merge {}HEAD", prefix));
            } else if (now->branch != mine->branch && out.began_on.empty()) {
                out.notes.push_back(std::format("the run's commits are on {}, and {} is checked out here", short_name(now->branch), mine->branch.empty() ? "a commit" : short_name(mine->branch)));
            }
        }
    }

    if (!out.head.empty())
        if (const auto staged = staged_alone(git, r.here, mine->head, out.head); !staged.empty()) {
            if (!out.room.empty()) static_cast<void>(git(r.here, {"worktree", "remove", "--force", out.room}));
            Problems why;
            for (const auto& file : staged) why.push_back({r.here + "/" + file, "is staged otherwise than the file is, and the run committed it", {}});
            why.back().help = std::format("commit what is staged, or take it out (git restore --staged); or {}", alone);
            return std::unexpected(std::move(why));
        }
    // Commits a name was at stay where the new ones do not go on from them, by a name of luban's.
    const auto comes_to = [&](const std::string& name, const std::string& from, const std::string& to) {
        if (from.empty() || ancestor(from, to)) return;
        std::size_t n = 0;
        const auto  said = git(r.here, {"rev-list", "--count", from, "^" + to}).out;
        std::from_chars(said.data(), said.data() + said.size(), n);
        out.left_behind.push_back({kept_before(run) + (name == "HEAD" ? name : name.substr(name.find('/') + 1)), from, {}});
        out.notes.push_back(std::format("the run gave {} another history: {} it had {} not in that, and {} kept at {}", name == "HEAD" ? "what is checked out" : short_name(name),
                                        many(n, "1 commit", std::format("{} commits", n)), many(n, "is", "are"), many(n, "is", "are"), out.left_behind.back().name));
    };
    if (!out.head.empty() && !out.switched) comes_to(out.branch.empty() ? "HEAD" : out.branch, mine->head, out.head);

    // Files that are git's to settle: those the run committed, and wrote nothing into since. Where its commits do
    // not come to where whoever takes is, nothing of them is to appear there as if it were not committed.
    if (aside || !out.room.empty()) {
        const auto committed = [&](const std::string& a, const std::string& b) {
            const auto none = [&] { return parts(git(r.here, {"hash-object", "-t", "tree", "--stdin"}).out, '\n').front(); };
            return parts(git(r.here, {"diff", "--name-only", "-z", "--no-renames", "--no-ext-diff", a.empty() ? none() : a, b.empty() ? none() : b}).out, '\0');
        };
        const auto written = not_committed([&](std::vector<std::string> words) { return Git::run(r.here, theirs(When::now, r.at, std::move(words))); });
        if (!written) return clear_away(git, out, run), refuse(std::format("what the run wrote beside its commits is not known: {}", written.error()));
        std::set<std::string> files;
        files.insert_range(committed(began->head, now->head));
        if (aside) {
            for (const auto& f : files)
                if (!written->contains(f)) out.ours.push_back(f);
        } else {
            files.insert_range(committed(mine->head, out.head));
            const auto own = not_committed([&](std::vector<std::string> words) { return git(r.here, std::move(words)); });
            if (!own) return clear_away(git, out, run), refuse(std::format("what is not committed here is not known: {}", own.error()));
            for (const auto& f : files)
                if (!written->contains(f) && !own->contains(f)) out.made.push_back(f);
        }
    }

    // Every other name.
    std::set<std::string> names;
    for (const auto* side : {&*began, &*now})
        for (const auto& name : side->names | std::views::keys) names.insert(name);
    std::vector<std::string> tips;
    if (now->head != began->head) tips.push_back(now->head);
    for (const auto& name : names) {
        const auto was = began->of(name), is = now->of(name), own = mine->of(name);
        if (is == was || is == own) continue;
        if (is.empty()) {
            out.notes.push_back(std::format("the run removed {}, which is left: git branch -D {}", short_name(name), short_name(name)));
            continue;
        }
        tips.push_back(is);
        if (name == mine->branch) {
            if (!aside) continue;    // it comes with HEAD
        } else if (comes(name)) {
            out.moves.push_back({name, is, own});
            if (name.starts_with(kHeads)) comes_to(name, own, is);
            continue;
        }
        if (name.starts_with(kHeads) && ancestor(is, own)) continue;
        out.kept = true;
        out.left.push_back(is);
        out.notes.push_back(std::format("{} is another on both sides: the run's is {}", short_name(name), brought(run, name)));
    }
    if (!tips.empty()) {
        std::vector<std::string> count {"rev-list", "--count"};
        count.append_range(tips);
        count.append_range(std::vector<std::string>{"--not", "--branches", "--tags"});
        if (!mine->head.empty()) count.push_back(mine->head);
        const auto said = git(r.here, std::move(count)).out;
        std::from_chars(said.data(), said.data() + said.size(), out.commits);
    }
    return out;
}

std::vector<Undo::Name> moved_by(const Git& git, const Joining& j) {
    const auto& at = j.repository.here;
    if (j.repository.anew) return {{at, ".git", {}, {}}};
    std::vector<Undo::Name> out;
    if (!j.head.empty())
        if (const auto staged = git(at, {"write-tree"}); staged.ok()) out.push_back({at, std::string{kIndex}, parts(staged.out, '\n').front(), {}});
    for (const auto& m : j.moves) out.push_back({at, m.name, m.from, m.to});
    for (const auto& s : j.stashes) out.push_back({at, std::string{kStash}, {}, s.commit});
    if (j.head.empty()) return out;
    if (!j.switched && !j.branch.empty()) {
        out.push_back({at, j.branch, j.from, j.head});
        if (j.from.empty()) out.push_back({at, "HEAD", j.branch, j.branch});    // which had no commit, and has none again
    } else out.push_back({at, "HEAD", j.was.empty() ? j.from : j.was, j.branch.empty() ? j.head : j.branch});
    return out;
}

namespace {

// The index follows HEAD from one commit to another, of which either may be none; what was staged stays staged, where it is of files
// that are the same in both. `whole`: it is that tree, whatever it was.
std::expected<bool, Git::Ran> index_from(const Git& git, const std::string& at, const std::string& from, const std::string& to, bool whole = false) {
    const auto none = [&] { return parts(git(at, {"hash-object", "-w", "-t", "tree", "--stdin"}).out, '\n').front(); };
    const auto was = from.empty() ? none() : from, is = to.empty() ? none() : to;
    const bool kept = !whole && git(at, {"read-tree", "-i", "-m", was, is}).ok();
    if (!kept)
        if (auto done = git(at, {"read-tree", is}); !done.ok()) return std::unexpected(std::move(done));
    static_cast<void>(git(at, {"update-index", "-q", "--refresh"}));
    return kept;
}

}  // namespace

Problems settle(const Git& git, Joining& j, RunId run) {
    if (j.repository.anew) return settled_anew(git, j);
    const auto& at   = j.repository.here;
    const auto  word = std::format("luban: run {} taken", run);
    const auto  wrong = [&](const Git::Ran& ran) {
        j.kept = true;
        return Problems{{at, std::format("the files are written, and git did not take the commits: {}", ran.why()),
                         std::format("they are beneath refs/luban/run-{}", run)}};
    };
    std::string updates;
    const auto update = [&](const std::string& name, const std::string& to, const std::string& from) {
        updates += std::format("update {} {} {}\n", name, to, from.empty() ? std::string(to.size(), '0') : from);
    };
    for (const auto& m : j.left_behind) updates += std::format("update {} {}\n", m.name, m.to);
    for (const auto& m : j.moves) update(m.name, m.to, m.from);
    if (!j.head.empty() && !j.switched && !j.branch.empty()) update(j.branch, j.head, j.from);
    if (!updates.empty())
        if (const auto done = git(at, {"update-ref", "-m", word, "--stdin"}, updates); !done.ok()) return wrong(done);
    if (!j.head.empty() && j.switched && !j.branch.empty())
        if (const auto done = git(at, {"symbolic-ref", "-m", word, "HEAD", j.branch}); !done.ok()) return wrong(done);
    if (!j.head.empty() && j.branch.empty())
        if (const auto done = git(at, {"update-ref", "--no-deref", "-m", word, "HEAD", j.head}); !done.ok()) return wrong(done);
    if (!j.head.empty()) {
        const auto staged = index_from(git, at, j.from, j.head);
        if (!staged) return wrong(staged.error());
        if (!*staged) j.notes.push_back("what was staged is not staged any more, and is in the files: the commits that came have the same ones");
    }
    for (const auto& s : j.stashes) {
        if (const auto done = git(at, {"stash", "store", "-q", "-m", s.says, s.commit}); !done.ok()) return wrong(done);
        j.notes.push_back(std::format("what the run put away is with your own (git stash list): {}", s.says));
    }
    return {};
}

void clear_away(const Git& git, const Joining& j, RunId run) {
    if (j.repository.anew) return;    // it lies in the room of whoever takes alone
    const auto& at = j.repository.here;
    if (!j.room.empty()) static_cast<void>(git(at, {"worktree", "remove", "--force", j.room}));
    if (j.kept) return;
    const auto names = git(at, {"for-each-ref", "--format=delete %(refname)", std::format("refs/luban/run-{}", run)});
    if (names.ok() && !names.out.empty()) static_cast<void>(git(at, {"update-ref", "--stdin"}, names.out));
}

std::string checked_out(const Git& git, const std::string& at) {
    const auto said = git.asked(at, {"symbolic-ref", "-q", "HEAD"});
    return said.ok() ? std::string{short_name(parts(said.out, '\n').front())} : std::string{};
}

namespace {

// Names by the repository they are of.
std::map<std::string, std::vector<Undo::Name>> by_repository(const std::vector<Undo::Name>& names) {
    std::map<std::string, std::vector<Undo::Name>> out;
    for (const auto& n : names) out[n.at].push_back(n);
    return out;
}
std::string value_of(const Git& git, const Undo::Name& n) { return n.name == "HEAD" ? head_at(git, n.at) : commit_at(git, n.at, n.name); }
bool is_moved(const Undo::Name& n) { return n.name == "HEAD" || (n.name.starts_with("refs/") && n.name != kStash); }

}  // namespace

Problems cannot_go_back(const Git& git, const std::vector<Undo::Name>& all) {
    Problems out;
    for (const auto& [at, names] : by_repository(all)) {
        const auto head = head_at(git, at), commit = commit_at(git, at, "HEAD");
        const auto moved = [&](const std::string& name) { return std::ranges::contains(names, name, &Undo::Name::name); };
        for (const auto& n : names | std::views::filter(is_moved)) {
            const auto is = value_of(git, n);
            if (is == n.from) continue;    // it is back already
            const auto called = std::string{short_name(n.name)};
            if (is != n.to) out.push_back({at, std::format("{} has gone on since: it is at {}", called, is.empty() ? "nothing" : short_name(is).substr(0, 12)), {}});
            else if (n.from.empty() && n.name == head && !moved("HEAD")) out.push_back({at, std::format("{}, which came with it, is checked out here", called), {}});
        }
        // On a branch of their own that holds what came nothing of it can be taken back by moving another.
        if (out.empty() && !moved("HEAD") && !moved(head))
            for (const auto& n : names | std::views::filter([](const auto& n) { return n.name.starts_with(kHeads) && !n.from.empty(); }))
                if (value_of(git, n) == n.to && !commit.empty() && git.asked(at, {"merge-base", "--is-ancestor", n.to, commit}).ok())
                    out.push_back({at, std::format("{}, which is checked out here, holds the commits that came to {}", short_name(head).substr(0, 60), short_name(n.name)), {}});
    }
    return out;
}

Problems go_back(const Git& git, const std::vector<Undo::Name>& all, RunId run) {
    const auto word = std::format("luban: run {} taken back", run);
    for (const auto& [at, names] : by_repository(all)) {
        const auto wrong = [&](const Git::Ran& ran) { return Problems{{at, std::format("the files are as they were, and git did not take its names back: {}", ran.why()), {}}}; };
        const auto was = commit_at(git, at, "HEAD");
        // What was staged before is staged again, where nothing was since.
        const auto staged = std::ranges::find(names, kIndex, &Undo::Name::name);
        const bool as_it_was = staged != names.end() && !was.empty() && git.asked(at, {"diff", "--cached", "--quiet", "--no-ext-diff", was}).ok();
        std::string updates;
        for (const auto& n : names | std::views::filter(is_moved)) {
            if (value_of(git, n) != n.to) continue;
            if (n.name != "HEAD") updates += n.from.empty() ? std::format("delete {} {}\n", n.name, n.to) : std::format("update {} {} {}\n", n.name, n.from, n.to);
            else if (const auto done = git(at, n.from.starts_with("refs/") ? std::vector<std::string>{"symbolic-ref", "-m", word, "HEAD", n.from} : std::vector<std::string>{"update-ref", "--no-deref", "-m", word, "HEAD", n.from}); !done.ok()) return wrong(done);
        }
        if (!updates.empty())
            if (const auto done = git(at, {"update-ref", "-m", word, "--stdin"}, updates); !done.ok()) return wrong(done);
        if (const auto is = commit_at(git, at, "HEAD"); is != was)
            if (const auto done = index_from(git, at, as_it_was ? std::string{} : was, as_it_was ? staged->from : is, as_it_was); !done) return wrong(done.error());
        for (const auto& n : names | std::views::filter([](const auto& n) { return n.name == kStash; })) {
            const auto there = stashes_in(git.asked(at, kStashes)).value_or(std::vector<Stash>{});
            const auto it    = std::ranges::find(there, n.to, &Stash::commit);
            if (it == there.end()) continue;    // whoever had it has used it
            if (const auto done = git(at, {"stash", "drop", "-q", std::format("stash@{{{}}}", it - there.begin())}); !done.ok()) return wrong(done);
        }
        // Its branches are at those commits again.
        if (const auto left = git(at, {"for-each-ref", "--format=delete %(refname)", kept_before(run)}); left.ok() && !left.out.empty()) static_cast<void>(git(at, {"update-ref", "--stdin"}, left.out));
    }
    return {};
}

namespace {

struct Coming {
    std::string              at;       // where git has them
    std::set<std::string>    heads;    // the names here come to these, and what cannot join is left at these
    std::vector<std::string> commits;  // as git is asked for them: those no name of whoever takes has yet
};

Coming coming_by(const Git& git, const Joining& j, bool stashes = true) {
    const bool anew = j.repository.anew;
    Coming     out {.at = anew ? j.room : j.repository.here, .heads = j.moves | std::views::transform(&Joining::Move::to) | std::ranges::to<std::set<std::string>>(), .commits = {}};
    out.heads.insert_range(j.left);
    if (stashes) out.heads.insert_range(j.stashes | std::views::transform(&Stash::commit));
    if (!j.head.empty()) out.heads.insert(j.head);
    if (anew) out.heads.insert_range(parts(git(out.at, {"for-each-ref", "--format=%(objectname)"}).out, '\n'));
    out.commits.assign_range(out.heads);
    if (!anew) out.commits.append_range(std::array<std::string, 3>{"--not", "--branches", "--tags"});
    if (!j.from.empty()) out.commits.push_back(j.from);
    return out;
}

}  // namespace

namespace {

std::set<std::string> changed_by(const Git& git, const Coming& coming) {
    const auto& [at, heads, commits] = coming;
    if (heads.empty()) return {};
    std::vector<std::string> words {"-c", "log.showRoot=true", "log", "--format=", "--name-only", "--no-renames", "--cc", "-z"};
    words.append_range(commits);
    std::set<std::string> out;
    for (auto& name : parts(git(at, std::move(words)).out, '\0')) out.insert(name.substr(std::min(name.find_first_not_of('\n'), name.size())));
    out.erase("");
    return out;
}

}  // namespace

std::vector<std::string> changed_by_commits(const Git& git, const Joining& j) { return changed_by(git, coming_by(git, j)) | std::ranges::to<std::vector>(); }

std::expected<Uncommitted, std::string> uncommitted(const Git& git, const Repository& r, const Theirs& theirs, const Joining* j, const std::map<std::string, bool>& changed) {
    Uncommitted out;
    if (r.anew) return out;
    const auto committed = j ? changed_by(git, coming_by(git, *j, false)) : std::set<std::string>{};
    if (committed.empty() && changed.empty()) return out;
    // Those git ignores are none of what somebody would have committed.
    const auto tracked = parts(git.asked(r.here, kNotCommitted[0]).out, '\0') | std::ranges::to<std::set<std::string>>();
    const auto unknown = parts(git.asked(r.here, {"ls-files", "-o", "-z", "--exclude-standard"}).out, '\0');
    std::vector<std::string> own;
    own.append_range(tracked);
    own.append_range(unknown);
    std::erase_if(own, [&](const std::string& f) { return !committed.contains(f) && !changed.contains(f); });
    if (own.empty()) return out;
    const auto written = not_committed([&](std::vector<std::string> words) { return Git::run(r.here, theirs(When::now, r.at, std::move(words))); });
    if (!written) return std::unexpected(written.error());
    for (const auto& f : own) {
        const auto it = changed.find(f);
        if (committed.contains(f)) out.committed.push_back(f);
        else if (it->second && !tracked.contains(f)) out.removed.push_back(f);
        else if (!it->second && !written->contains(f)) out.taken_back.push_back(f);
    }
    return out;
}

Said committed_with(const Git& git, const Joining& j, const std::vector<std::string>& texts) {
    const auto [at, heads, coming] = coming_by(git, j);
    if (texts.empty() || heads.empty()) return {};
    std::set<std::string> files, messages;
    // A tag says something of itself too.
    const auto asked = heads | std::views::join_with('\n') | std::ranges::to<std::string>();
    for (const auto& line : parts(git(at, {"cat-file", "--batch-check"}, asked + "\n").out, '\n')) {
        const auto words = parts(line, ' ');
        if (words.size() < 2 || words[1] != "tag") continue;
        const auto tag = git(at, {"cat-file", "tag", words[0]}).out;
        if (std::ranges::none_of(texts, [&](const std::string& one) { return tag.contains(one); })) continue;
        const auto named = tag.find("\ntag ");
        messages.insert(std::format("tag {}", named == tag.npos ? words[0].substr(0, 12) : tag.substr(named + 5, tag.find('\n', named + 5) - named - 5)));
    }
    constexpr std::size_t kAtOnce = 500;    // as many as a line of a command holds
    for (std::size_t from = 0; from < texts.size(); from += kAtOnce) {
        // A mark has nothing in it that an expression reads otherwise.
        const auto any  = texts | std::views::drop(from) | std::views::take(kAtOnce) | std::views::join_with('|') | std::ranges::to<std::string>();
        const auto with = [&](std::vector<std::string> words) {
            words.insert(words.begin(), {"log", "--format=%H"});
            words.append_range(coming);
            return parts(git(at, std::move(words)).out, '\n') | std::ranges::to<std::set<std::string>>();
        };
        for (const auto& commit : with({"-E", "--grep=" + any})) messages.insert("commit " + commit.substr(0, 12));
        for (const auto& commit : with({"-m", "--no-renames", "--pickaxe-regex", "-S" + any})) {
            // As it is in that commit: one that takes a mark out is none that holds it.
            auto names = parts(git(at, {"diff-tree", "-r", "-m", "--root", "--no-commit-id", "--name-only", "-z", "--no-renames", "--pickaxe-regex", "-S" + any, commit}).out, '\0');
            if (names.empty()) continue;
            std::vector<std::string> words {"--literal-pathspecs", "grep", "-l", "-z", "-a", "-E", "--no-color", "--full-name", "-e", any, commit, "--"};
            words.append_range(names);
            for (const auto& one : parts(git(at, std::move(words)).out, '\0')) files.insert(one.substr(one.find(':') + 1));
        }
    }
    return {files | std::ranges::to<std::vector>(), messages | std::ranges::to<std::vector>()};
}

std::expected<std::set<std::string>, std::string> ignored_by(const Git& git, const Repository& r, const Theirs& theirs, const std::vector<std::string>& paths) {
    // Of a path in a submodule git says nothing, and nothing of those asked with it either: they are asked by halves then, until that one
    // is alone. Of a repository it cannot read at all it says nothing ever.
    constexpr int kMostAsked = 200;
    std::set<std::string> out;
    int                   times = 0;
    const auto ask = [&](this auto&& self, std::span<const std::string> some, const std::function<Git::Ran(std::string_view)>& git_says) -> std::expected<void, std::string> {
        if (some.empty()) return {};
        std::string all;
        for (const auto& p : some) all += p + '\0';
        const auto said = git_says(all);
        if (said.status == 0 || said.status == 1) return out.insert_range(parts(said.out, '\0')), std::expected<void, std::string>{};
        if (said.status != kFatal || ++times > kMostAsked) return std::unexpected(said.why());
        if (some.size() == 1) return {};
        if (auto half = self(some.first(some.size() / 2), git_says); !half) return half;
        return self(some.subspan(some.size() / 2), git_says);
    };
    // Of a run that came from another node the project may not be here.
    std::error_code none;
    if (!r.anew && std::filesystem::is_directory(r.here, none))
        if (auto here = ask(paths, [&](std::string_view all) { return git.asked(r.here, kIgnored, all); }); !here) return std::unexpected(here.error());
    if (auto there = ask(paths, [&](std::string_view all) { return Git::run(started_in(r), theirs(When::now, r.at, kIgnored), all); }); !there) return std::unexpected(there.error());
    return out;
}

std::expected<Committed, std::string> commits_of(const Repository& r, const Theirs& theirs, const Git& git) {
    const auto began = began_of(git, r, theirs), now = refs_of(git, r, through(theirs, When::now, r));
    if (!began) return std::unexpected(began.error());
    if (!now) return std::unexpected(now.error());
    Committed out;
    const auto stashes = stashed_by(git, r, *began, *now, theirs);
    if (!stashes) return std::unexpected(stashes.error());
    for (const auto& s : *stashes) out.stashes.push_back(s.says);
    if (now->head.empty() || now->head == began->head) return out;
    const auto without = [&](const std::string& one, const std::string& other) {
        auto words = kLog;
        words.push_back(one);
        if (!other.empty()) words.push_back("^" + other);
        words.push_back("--");
        return Git::run(started_in(r), theirs(When::now, r.at, std::move(words)));
    };
    const auto said = without(now->head, began->head);
    if (!said.ok()) return std::unexpected(said.why());
    out.commits = parts(said.out, '\n');
    if (!began->head.empty() && now->branch == began->branch) out.gone = parts(without(began->head, now->head).out, '\n').size();
    return out;
}

}  // namespace luban
