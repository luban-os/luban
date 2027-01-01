// luban.service.versions.hidden_files: what a run is not shown of its files. Of those somebody named for it (its `hide_secrets_in`, by default
// none), but for what git has as well, its branch is given marks in place of the secrets (luban.secrets); the versions
// and the person's directory keep the secrets. What a branch did not touch of such a file is no change, and what it changed
// comes back with the secrets where their marks are.
//
// What is hidden from a run stays hidden from all that comes of it, whatever became of the words around it: it is known by its
// value there, and not by the rules, which whoever has the file in hand can write around.
export module luban.service.versions.hidden_files;

import std;
export import luban.ipc.client;
export import luban.service.versions.symlinks;
export import luban.secrets;
import luban.home;
import luban.environment.project;
import luban.run.record;
import luban.xfs;

export namespace luban {

// The secrets a run was not shown, by the file its marks were given in. Of each all there ever were: whoever works on a branch
// has seen the mark, whatever has become of the file since.
using Kept = std::map<std::string, std::vector<Secret>, std::less<>>;

class Hiding {
public:
    Hiding(const Home& home, std::string key) : file_(home.root / "secrets.toml"), key_(std::move(key)) { static_cast<void>(read_rules()); }

    // What the person added to the rules is read anew. No branch is made where that does not read.
    std::expected<void, Problems> read_rules();

    // The names of the files and directories it is about, for a run: as the manager says them with each question.
    void                     name(RunId run, std::vector<std::string> names);
    std::vector<std::string> names_of(RunId run) const;

    // How the history of the directory `at` is for a run. `as_it_is`: told of each named file that git has secrets of.
    xfs::Rules  rules(RunId run) const;
    xfs::Filter filter(const std::string& at, RunId run, std::shared_ptr<std::vector<std::string>> as_it_is = {});

    // What a branch was given marks for, by what it was given and from what, each time it was given something: that is kept
    // with the branch.
    std::expected<Kept, Problems> given(xfs::Scope& scope, const std::string& at, const xfs::WorkingDirectory& work) const;
    // All that is known to be hidden from a run there: what its branch was given, and what whoever asked for it was not shown.
    Kept kept(RunId run, const std::string& at) const;
    void keep(RunId run, const std::string& at, const Kept& more);
    void forget(RunId run);
    // Of what was hidden from one run, what is to be hidden from another that is given its changes: `there` is what that one
    // has of a file now. What stands in it in clear is no secret to it.
    void hand_on(RunId from, RunId to, const std::string& at, const std::function<std::string(const std::string& path)>& there);

    // A text of one of its files, as a run may see it.
    std::string shown(RunId run, const std::string& at, std::string_view path, std::string_view text);

    // What whoever works on a branch is told before anything else: which files are not as they are elsewhere, where a secret can be
    // read all the same, and which name hides nothing.
    Json told_first(RunId run, const std::string& at, const Kept& given, std::span<const std::string> as_it_is, const Led& led) const;

private:
    using Rules = std::shared_ptr<const Secret_rules>;
    Rules                           rules_now() const;
    std::shared_ptr<const Filtered> hide(std::string_view contents);
    std::optional<std::string>      give(RunId run, const std::string& at, std::string_view path, std::string_view contents, std::vector<std::string>* as_it_is);

    std::filesystem::path      file_;
    std::string                key_;                     // of the marks
    mutable std::mutex         hiding_;                  // of the rules and of what was hidden by them
    std::optional<std::string> own_;                     // the person's rules, as they were read
    std::expected<Rules, Problems> rules_;
    std::map<xfs::ContentId, std::shared_ptr<const Filtered>> hidden_;    // by what was hidden
    mutable std::mutex         lock_;                    // of the two below
    std::map<RunId, std::vector<std::string>>    names_;
    std::map<std::pair<RunId, std::string>, Kept> kept_;
};

// The files named here that are never in a history but where they are hidden: what is turned back has to be in one. Those that
// are in a directory now.
std::vector<std::string> carried_beneath(kal_dir directory, const std::vector<std::string>& names);
std::vector<std::string> carried_in(kal_dir directory);    // all of those

xfs::Result<std::string> contents_of(xfs::Scope& scope, const xfs::ContentId& id);
// Whether what was a file is none any more.
bool is_gone(const xfs::Change& change);
// What whoever takes is told of the secrets a run had as marks: which of its files hold a mark and not the secret, which of the
// secrets here are in a file no more, and which file stays though the run has it no more. `here`: what whoever takes changed
// since the run began.
Json of_marks(xfs::Scope& scope, const Kept& secrets, const std::vector<xfs::Change>& come, const std::vector<xfs::Change>& here);

}  // namespace luban

module :private;

import mcpplibs.os.env;
import mcpplibs.os.process;
import openkal.types;

namespace luban {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

namespace {

// Keys go along into a branch and never into a history.
const std::vector<std::string> kCarried {".env", ".env.local", ".env.*.local"};

// The names somebody typed, where a system may not tell capitals apart: rather one too many.
xfs::Patterns places_of(const std::vector<std::string>& names) { return xfs::Patterns{names, true}; }

// What git says in a directory, of the repository that is there; nothing where that is none, or it has not what is asked for.
std::optional<std::string> git_says(std::string_view directory, std::vector<std::string> words, std::string_view input = {}) {
    const auto git = os::env::find_executable("git");
    if (!git) return std::nullopt;
    words.insert_range(words.begin(), std::array<std::string, 2>{"-C", std::string{directory}});
    words.insert_range(words.begin(), kGit);
    os::process::spawn_options how {.program = git->string(), .args = std::move(words)};
    for (const auto* elsewhere : {"GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE"}) how.env.emplace_back(elsewhere, std::nullopt);
    how.env.append_range(kGitAsked);
    auto done = os::process::run(how, os::process::bounds{.hard = 30s}, input);
    if (!done || done->status.shell_code() != 0) return std::nullopt;
    return std::move(done->out);
}

std::pair<std::string_view, std::string_view> parted(std::string_view file) {
    const auto slash = file.rfind('/');
    return {file.substr(0, slash), file.substr(slash + 1)};
}

// A file as git has it in the commit its directory is at, which is in every clone.
std::optional<std::string> committed(std::string_view file) {
    const auto [directory, name] = parted(file);
    return git_says(directory, {"cat-file", "blob", std::format("HEAD:./{}", name)});
}

// These and those, each value once.
void with(std::vector<Secret>& all, std::span<const Secret> more) {
    std::set<std::string, std::less<>> known;
    for (const auto& s : all) known.insert(s.value);
    for (const auto& s : more)
        if (known.insert(s.value).second) all.push_back(s);
}

// What git was given of a file and is in no commit of a branch, by `git add` and by `git stash`: it is in the repository, and
// in no clone.
std::string put_aside(std::string_view file) {
    const auto [directory, name] = parted(file);
    if (name.contains('\n')) return {};
    std::string asked = std::format(":./{}\n", name);
    const auto  stashed = git_says(directory, {"stash", "list", "--format=%H"}).value_or("");
    for (const auto line : stashed | std::views::split('\n'))
        for (const auto* tree : {"", "^2", "^3"})
            if (!line.empty()) asked += std::format("{}{}:./{}\n", std::string_view{line}, tree, name);
    return git_says(directory, {"cat-file", "--batch"}, asked).value_or("");
}

}  // namespace

std::expected<void, Problems> Hiding::read_rules() {
    std::ifstream file(file_, std::ios::binary);
    auto own = file ? std::string{std::istreambuf_iterator<char>{file}, {}} : std::string{};
    const std::scoped_lock held{hiding_};
    if (own != own_) {
        rules_ = read_secret_rules(own).transform([](Secret_rules rules) { return std::make_shared<const Secret_rules>(std::move(rules)); });
        own_   = std::move(own);
        hidden_.clear();
    }
    if (!rules_) return std::unexpected(rules_.error());
    return {};
}

Hiding::Rules Hiding::rules_now() const {
    const std::scoped_lock held{hiding_};
    return rules_ ? *rules_ : std::make_shared<const Secret_rules>(secret_rules());
}

void Hiding::name(RunId run, std::vector<std::string> names) {
    const std::scoped_lock held{lock_};
    names_[run] = std::move(names);
}

std::vector<std::string> Hiding::names_of(RunId run) const {
    const std::scoped_lock held{lock_};
    const auto it = names_.find(run);
    return it == names_.end() ? std::vector<std::string>{} : it->second;
}

// Of each line of versions the newest are kept.
xfs::Rules Hiding::rules(RunId run) const {
    xfs::Rules out {.skip = {}, .carry = kCarried, .only = {}, .keep = 20};
    for (const auto& one : names_of(run)) out.carry.push_back("!" + one);
    return out;
}

std::shared_ptr<const Filtered> Hiding::hide(std::string_view contents) {
    const auto id    = xfs::ContentId::of(contents);
    const auto rules = rules_now();
    if (const std::scoped_lock held{hiding_}; hidden_.contains(id)) return hidden_.at(id);
    // Looked through with nothing held: others have files of their own to look through.
    auto out = std::make_shared<const Filtered>(hidden(contents, key_, *rules, true));
    if (const std::scoped_lock held{hiding_}; rules_ && *rules_ == rules) hidden_.insert_or_assign(id, out);
    return out;
}

// What a branch is given for a file that is named; nothing where it is as it is.
std::optional<std::string> Hiding::give(RunId run, const std::string& at, std::string_view path, std::string_view contents, std::vector<std::string>* as_it_is) {
    std::vector<Secret> known;
    {
        const std::scoped_lock held{lock_};
        if (const auto all = kept_.find({run, at}); all != kept_.end())
            if (const auto it = all->second.find(path); it != all->second.end()) known = it->second;
    }
    const auto found = known.empty() ? hide(contents) : std::make_shared<const Filtered>(hidden(contents, key_, *rules_now(), true, known));
    if (found->found.empty()) return std::nullopt;
    // What git has is in every clone and every commit: a mark would hide nothing, and be committed. What was written since is
    // hidden, and so is what whoever asked for the run was not shown.
    auto text = found->text;
    if (const auto git = committed(std::format("{}/{}", at, path))) {
        const auto there = hide(*git);
        auto       open  = found->found;
        std::set<std::string_view> in_git, not_shown;
        for (const auto& s : there->found) in_git.insert(s.value);
        for (const auto& s : known) not_shown.insert(s.value);
        std::erase_if(open, [&](const Secret& s) { return !in_git.contains(s.value) || not_shown.contains(s.value); });
        if (!open.empty() && as_it_is) as_it_is->emplace_back(path);
        if (open.size() == found->found.size()) return std::nullopt;
        text = shown_again(text, open);
    }
    // It comes back as it was, or it is given as one mark: a mark that could not be told would stand where a secret was.
    if (shown_again(text, what_was_hidden(text, contents, key_)) != contents) return all_hidden(contents, key_).text;
    return text;
}

xfs::Filter Hiding::filter(const std::string& at, RunId run, std::shared_ptr<std::vector<std::string>> as_it_is) {
    const auto names = names_of(run);
    return {.named = [those = places_of(names)](std::string_view path) { return !those.empty() && those.match(path); },
            .give = [this, at, run, as_it_is](std::string_view path, std::string_view contents) { return give(run, at, path, contents, as_it_is.get()); },
            .take_back = [this, at, run](std::string_view path, std::string_view contents, std::string_view given, std::string_view from) {
                if (contents == given) return std::string{from};
                // A mark of its file is one, whichever time it was given.
                auto secrets = what_was_hidden(given, from, key_);
                const auto all = kept(run, at);
                if (const auto it = all.find(path); it != all.end()) secrets.append_range(it->second);
                return shown_again(contents, secrets);
            }};
}

std::expected<Kept, Problems> Hiding::given(xfs::Scope& scope, const std::string& at, const xfs::WorkingDirectory& work) const {
    Kept out;
    for (const auto& f : work.given()) {
        if (f.as == f.from) continue;    // it was given as it is
        const auto as = contents_of(scope, f.as), from = contents_of(scope, f.from);
        for (const auto* one : {&as, &from})
            if (!*one) return refused(std::format("{}/{}", at, f.path), std::format("was given to a run, and what was cannot be read: {}", one->error().what));
        with(out[f.path], what_was_hidden(*as, *from, key_));
    }
    return out;
}

Kept Hiding::kept(RunId run, const std::string& at) const {
    const std::scoped_lock held{lock_};
    const auto it = kept_.find({run, at});
    return it == kept_.end() ? Kept{} : it->second;
}

void Hiding::keep(RunId run, const std::string& at, const Kept& more) {
    const std::scoped_lock held{lock_};
    for (const auto& [path, secrets] : more) with(kept_[{run, at}][path], secrets);
}

void Hiding::forget(RunId run) {
    const std::scoped_lock held{lock_};
    names_.erase(run);
    std::erase_if(kept_, [&](const auto& one) { return one.first.first == run; });
}

void Hiding::hand_on(RunId from, RunId to, const std::string& at, const std::function<std::string(const std::string& path)>& there) {
    const auto those = places_of(names_of(to));
    Kept more;
    for (auto& [path, secrets] : kept(from, at)) {
        if (those.empty() || !those.match(path)) continue;    // nothing of it was hidden from that one
        std::set<std::string_view> values;
        for (const auto& s : secrets) values.insert(s.value);
        const auto text = there(path);
        const auto open = those_in(text, values);
        for (const auto& s : secrets)
            if (!open.contains(s.value)) more[path].push_back(s);
    }
    keep(to, at, more);
}

std::string Hiding::shown(RunId run, const std::string& at, std::string_view path, std::string_view text) {
    const auto all = kept(run, at);
    const auto it  = all.find(path);
    return hidden(text, key_, *rules_now(), true, it == all.end() ? std::span<const Secret>{} : std::span{it->second}).text;
}

Json Hiding::told_first(RunId run, const std::string& at, const Kept& given, std::span<const std::string> as_it_is, const Led& led) const {
    Json out = Json::array();
    const auto say = [&](std::string path, std::string what) { out.push_back({{"path", std::move(path)}, {"what", std::move(what)}}); };
    if (!given.empty())
        say(given | std::views::keys | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>(),
            "has marks (<secret:...>) in place of its secrets, as was asked; the secrets are where it came from");
    for (const auto& path : as_it_is) say(path, "holds secrets that git has as well: those are as they are");
    for (const auto& [path, secrets] : given) {
        const auto                 aside = put_aside(std::format("{}/{}", at, path));
        std::set<std::string_view> values;
        for (const auto& s : secrets) values.insert(s.value);
        if (!those_in(aside, values).empty()) say(path, "was given to git with its secrets (git add, git stash): whoever looks for them in the repository finds them");
    }
    for (const auto& [link, says] : led.out) say(link, std::format("leads out of the project, to {}: nothing is hidden there", says));
    // A name that hid nothing may be mistyped. One that links led to is told by the name somebody gave.
    for (const auto& name : names_of(run) | std::views::filter([](const std::string& n) { return !n.starts_with('/'); })) {
        std::vector<std::string> meant {name};
        for (const auto& [to, written] : led.to)
            if (written == name) meant.push_back(to);
        const auto those = places_of(meant);
        const auto match = [&](const std::string& path) { return those.match(path); };
        if (std::ranges::none_of(given | std::views::keys, match) && std::ranges::none_of(as_it_is, match) && std::ranges::none_of(led.out | std::views::keys, match))
            say(name, "has no secret that luban knows, and nothing is hidden there");
    }
    return out;
}

std::vector<std::string> carried_in(kal_dir directory) { return carried_beneath(directory, kCarried); }

std::vector<std::string> carried_beneath(kal_dir directory, const std::vector<std::string>& names) {
    const auto carried = places_of(kCarried), those = places_of(names);
    std::vector<std::string> out;
    if (those.empty()) return out;
    for (std::vector<std::string> todo {std::string{}}; !todo.empty();) {
        const auto above = std::move(todo.back());
        todo.pop_back();
        const auto all = xfs::list(directory, above);
        if (!all) continue;    // recording says what cannot be read
        for (const auto& [entry, info] : *all) {
            auto path = above.empty() ? entry : above + "/" + entry;
            if (info.node == xfs::Node::directory) {
                if (entry != ".git" && (those.match(path) || those.may_match_beneath(path))) todo.push_back(std::move(path));
            } else if (info.node == xfs::Node::file && carried.match(path) && those.match(path)) {
                out.push_back(std::move(path));
            }
        }
    }
    return out;
}

// ── what comes back ──────────────────────────────────────────────────

xfs::Result<std::string> contents_of(xfs::Scope& scope, const xfs::ContentId& id) {
    auto source = scope.content(id);
    if (!source) return std::unexpected(source.error());
    std::string all;
    std::vector<std::byte> piece(1 << 16);
    while (true) {
        const auto n = (*source)->read(piece);
        if (!n) return std::unexpected(n.error());
        if (*n == 0) return all;
        all.append(reinterpret_cast<const char*>(piece.data()), *n);
    }
}

bool is_gone(const xfs::Change& c) { return c.before && c.before->kind == xfs::Kind::file && (!c.after || c.after->kind != xfs::Kind::file); }

namespace {

// Whether the contents are packed: what is in them cannot be seen here.
bool is_packed(xfs::Scope& scope, const xfs::Entry& file) {
    using namespace std::string_view_literals;
    auto source = scope.content(file.content);
    std::array<std::byte, 16> piece {};
    const auto n = source ? (*source)->read(piece).value_or(0) : 0;
    const std::string_view head {reinterpret_cast<const char*>(piece.data()), n};
    return std::ranges::any_of(std::array{"\x1f\x8b"sv, "PK\x03\x04"sv, "\xfd""7zXZ"sv, "\x28\xb5\x2f\xfd"sv, "BZh"sv, "7z\xbc\xaf\x27\x1c"sv, "\x04\x22\x4d\x18"sv, "Rar!"sv, "!<arch>\ndebian"sv},
                               [&](std::string_view begins) { return head.starts_with(begins); });
}

// Which of these stand in some contents, read a piece at a time: a file may be larger than what is held at once.
xfs::Result<std::set<std::string_view>> standing(xfs::Scope& scope, const xfs::ContentId& id, const std::set<std::string_view>& texts) {
    std::size_t longest = 0;
    for (const auto text : texts) longest = std::max(longest, text.size());
    auto source = scope.content(id);
    if (!source) return std::unexpected(source.error());
    std::set<std::string_view> out;
    std::string                held;
    std::vector<std::byte>     piece(1 << 20);
    while (out.size() < texts.size()) {
        const auto n = (*source)->read(piece);
        if (!n) return std::unexpected(n.error());
        if (*n == 0) break;
        held.append(reinterpret_cast<const char*>(piece.data()), *n);
        out.merge(those_in(held, texts));
        if (held.size() > longest) held.erase(0, held.size() - longest);    // one may stand across two pieces
    }
    return out;
}

}  // namespace

Json of_marks(xfs::Scope& scope, const Kept& secrets, const std::vector<xfs::Change>& come, const std::vector<xfs::Change>& here) {
    Json out = Json::array();
    if (secrets.empty()) return out;
    std::set<std::string_view> marks;
    for (const auto& s : secrets | std::views::values | std::views::join) marks.insert(s.mark);
    const auto say = [&](const xfs::Change& c, std::string what) { out.push_back({{"path", c.path}, {"what", std::move(what)}}); };
    for (const auto& c : come) {
        if (of_a_repository(c.path)) continue;    // which is git's to bring, and is looked through there
        const auto had = secrets.find(c.path);
        if (had != secrets.end() && is_gone(c)) say(c, "was removed by the run, which did not see its secrets: it stays as it is here");
        if (!c.after || c.after->kind != xfs::Kind::file) continue;
        if (is_packed(scope, *c.after)) {
            say(c, std::format("is packed, by a run that had marks in place of the secrets of {}: it may hold those, and not the secrets", secrets | std::views::keys | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()));
            continue;
        }
        auto texts = marks;
        if (had != secrets.end())
            for (const auto& s : had->second) texts.insert(s.value);
        const auto there = standing(scope, c.after->content, texts);
        if (!there) {
            say(c, std::format("cannot be looked through for marks: {}", there.error().what));
            continue;
        }
        for (const auto mark : marks)
            if (there->contains(mark)) say(c, std::format("holds {}, the mark of a secret, and not the secret", mark));
        if (had == secrets.end()) continue;
        // Of what was hidden, what whoever takes has in it now.
        const auto own = std::ranges::find(here, c.path, &xfs::Change::path);
        const auto& as = own != here.end() ? own->after : c.before;
        std::set<std::string_view> values;
        for (const auto& s : had->second)
            if (!there->contains(s.value)) values.insert(s.value);
        const auto lost = as && as->kind == xfs::Kind::file ? standing(scope, as->content, values) : xfs::Result<std::set<std::string_view>>{std::set<std::string_view>{}};
        if (!lost) say(c, std::format("cannot be compared with what it is here: {}", lost.error().what));
        else if (!lost->empty()) say(c, std::format("no longer holds {} of the secrets it has here", lost->size()));
    }
    return out;
}

}  // namespace luban
