// luban.environment.project: the project a directory is in: what has to be branched so that nothing done in it reaches
// the original. Of a git project that is its working tree from the top, and, where the repository itself lies
// elsewhere, as a worktree's and a submodule's does, that directory too: a commit is written there. A layout that
// is not known is refused, not guessed at.
export module luban.environment.project;

import std;
import luban.home;
import luban.run.record;

export namespace luban {

struct Project {
    std::vector<std::string>      directories;    // each at its own name; the first is the project's top
    // Of one whose repository lies elsewhere and does not say that the project is a working tree of its. For whoever is held to the
    // project: what a project says of itself, which may be anybody's, gives them nothing of another.
    std::optional<subos::Problem> one_sided {};
};

// Of a directory in no git project, that directory.
std::expected<Project, subos::Problem> project_of(const std::string& directory, const Home& home);

// Where the repository of a working tree is, from what its `.git` holds where that is a file.
std::optional<std::string> named_in(std::string_view git_file, std::string_view directory);

// Whether a path is a repository's own: a `.git`, or what is in one.
bool of_a_repository(std::string_view path);
// The path to a name that is a `.git` on some systems, and is spelled otherwise: with capitals, as Windows' short name, with signs
// macOS passes over. Empty: there is none in it.
std::string_view spelled_as_a_repository(std::string_view path);

// A project may have come with its repository, whose hooks and settings name programs for git to start. Luban starts git with these
// words before its own, by which it runs no hook, and asks no program what has changed or who signed.
inline const std::vector<std::string> kGit {"-c", "core.fsmonitor=false", "-c", "core.hooksPath=/dev/null", "-c", "log.showSignature=false"};
// ... and, where it is only asked something, with these variables: it speaks to no other repository but by files, and what is not
// there is not there.
inline const std::vector<std::pair<std::string, std::string>> kGitAsked {{"GIT_ALLOW_PROTOCOL", "file"}, {"GIT_NO_LAZY_FETCH", "1"}, {"GIT_OPTIONAL_LOCKS", "0"}};

}  // namespace luban

module :private;

import luban.subos.core.path;

namespace luban {

namespace {

namespace fs = std::filesystem;

bool is(const std::string& path, fs::file_type type) {
    std::error_code ec;
    return fs::status(path, ec).type() == type;
}

// As git tells one: a HEAD, and either what it refers to or where that is.
bool is_repository(const std::string& at) {
    return is(at + "/HEAD", fs::file_type::regular)
        && (is(at + "/commondir", fs::file_type::regular)
            || (is(at + "/objects", fs::file_type::directory) && is(at + "/refs", fs::file_type::directory)));
}

// The directory itself, whatever links lead to it.
std::string real(const std::string& path) {
    std::error_code ec;
    const auto at = fs::canonical(path, ec);
    return ec ? path : plain(at.string());
}

std::optional<std::string> parent_of(const std::string& path) {
    const auto root = subos::root_of(path);
    if (path.size() <= root) return std::nullopt;
    const auto slash = path.rfind('/');
    return path.substr(0, std::max(slash, root));
}

std::string first_line(std::string_view text) {
    text = text.substr(0, text.find('\n'));
    if (text.ends_with('\r')) text.remove_suffix(1);
    return std::string{text};
}

std::string_view trimmed(std::string_view text) {
    constexpr std::string_view kBlank = " \t\r";
    const auto first = text.find_first_not_of(kBlank);
    return first == text.npos ? std::string_view{} : text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

bool is_called(std::string_view text, std::string_view name) {
    return std::ranges::equal(text, name, {}, [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
}

// A value as git writes it: in quotes where it holds what would end it.
std::string value_of(std::string_view text) {
    std::string out;
    bool        quoted = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '"') quoted = !quoted;
        else if (!quoted && (text[i] == '#' || text[i] == ';')) break;
        else if (text[i] == '\\' && i + 1 < text.size()) out += text[++i];
        else out += text[i];
    }
    return quoted ? out : std::string{trimmed(out)};
}

// Where a repository says that its files are, `core.worktree` in its settings.
std::optional<std::string> tree_in(std::string_view settings) {
    std::optional<std::string> out;
    bool                       core = false;
    for (const auto one : settings | std::views::split('\n')) {
        const auto line = trimmed(std::string_view{one});
        const auto is_  = line.find('=');
        if (line.starts_with('[')) core = is_called(trimmed(line.substr(1, line.find(']') - 1)), "core");
        else if (core && is_ != line.npos && is_called(trimmed(line.substr(0, is_)), "worktree")) out = value_of(trimmed(line.substr(is_ + 1)));
    }
    return out;
}

std::optional<std::string> text_of(const std::string& file) { return read_file(file).value_or(std::nullopt); }

// Whether a repository says that this is a working tree of its: of a worktree in what it keeps for each, where `own` then
// is, and of any other in its settings, as git writes them for a submodule.
bool knows(const std::string& shared, const std::string& own, const std::string& tree) {
    if (own != shared) {
        const auto name = subos::below(own, shared + "/worktrees");
        const auto back = text_of(own + "/gitdir");
        return name && !name->empty() && !name->contains('/') && back && real(beneath(first_line(*back), own)) == real(tree + "/.git");
    }
    const auto named = text_of(shared + "/config").and_then([](const std::string& settings) { return tree_in(settings); });
    return named && real(beneath(*named, shared)) == tree;
}

subos::Problem unknown_to(const std::string& shared, const std::string& own, const std::string& tree) {
    return {tree + "/.git", std::format("names the repository {}, which lies elsewhere and does not say that this is a working tree of its: who is held to the project is not given it", shared),
            own != shared ? std::format("git -C {} worktree repair {}", shared, tree) : std::format("where it is the project's own: git -C {} config core.worktree {}", tree, tree)};
}

}  // namespace

bool of_a_repository(std::string_view path) {
    return path == ".git" || path.starts_with(".git/") || path.ends_with("/.git") || path.contains("/.git/");
}

std::string_view spelled_as_a_repository(std::string_view path) {
    // Signs of no width, by their bytes: those HFS+ leaves out where it compares names.
    const auto passed_over = [](std::string_view at) {
        const auto last = at.size() > 2 ? static_cast<unsigned char>(at[2]) : 0u;
        return (at.starts_with("\xe2\x80") && ((last >= 0x8c && last <= 0x8f) || (last >= 0xaa && last <= 0xae)))
            || (at.starts_with("\xe2\x81") && last >= 0xaa && last <= 0xaf) || at.starts_with("\xef\xbb\xbf");
    };
    for (std::size_t from = 0; from < path.size();) {
        const auto  end  = std::min(path.find('/', from), path.size());
        const auto  part = path.substr(from, end - from);
        std::string name;
        for (std::size_t i = 0; i < part.size();) {
            if (passed_over(part.substr(i))) i += 3;
            else name += part[i++];
        }
        // What NTFS does not have at the end of a name, and what names another part of the same file there.
        name.resize(std::min(name.find(':'), name.size()));
        while (name.ends_with(' ') || name.ends_with('.')) name.pop_back();
        if (part != ".git" && (is_called(name, ".git") || is_called(name, "git~1"))) return path.substr(0, end);
        from = end + 1;
    }
    return {};
}

std::optional<std::string> named_in(std::string_view git_file, std::string_view directory) {
    constexpr std::string_view kSays = "gitdir: ";
    if (!git_file.starts_with(kSays)) return std::nullopt;
    const auto name = first_line(git_file.substr(kSays.size()));
    if (name.empty()) return std::nullopt;
    return beneath(name, directory);
}

std::expected<Project, subos::Problem> project_of(const std::string& directory, const Home& home) {
    const std::string here = real(directory);
    const auto refuse = [](std::string where, std::string what, std::string help = {}) {
        return std::unexpected(subos::Problem{std::move(where), std::move(what), std::move(help)});
    };
    if (!is(here, fs::file_type::directory)) return refuse(directory, "is not a directory");

    Project out;
    // Where an agent works that is in nobody's project is a directory of its own, whatever lies above it.
    if (subos::below(here, real(home.agents().string()))) out.directories.push_back(here);
    for (std::optional<std::string> at = here; at && out.directories.empty(); at = parent_of(*at)) {
        if (is_repository(*at)) return refuse(*at, "is a git directory itself, which holds no files to work on", "start it in the working tree");
        const auto git = (at->ends_with('/') ? *at : *at + "/") + ".git";
        if (is(git, fs::file_type::directory)) {
            if (!is_repository(git)) continue;    // git passes it by as well
            out.directories.push_back(*at);
            const auto where = real(git);
            if (subos::below(where, *at)) continue;
            out.directories.push_back(where);
            if (!knows(where, where, *at)) out.one_sided = unknown_to(where, where, *at);
        } else if (is(git, fs::file_type::regular)) {
            const auto text  = read_file(git);
            const auto named = text && *text ? named_in(**text, *at) : std::nullopt;
            if (!named || !is_repository(*named))
                return refuse(git, named ? std::format("names {}, which is no git directory", *named) : "does not say where its repository is",
                              std::format("git -C {} status says what is wrong with it", *at));
            // What a worktree writes for itself is in the repository it is one of.
            auto shared = *named;
            if (const auto common = read_file(*named + "/commondir"); common && *common) shared = beneath(first_line(**common), *named);
            out.directories.push_back(*at);
            const auto all = real(shared), own = real(*named);
            for (const auto& where : {all, own})
                if (std::ranges::none_of(out.directories, [&](const auto& d) { return subos::below(where, d).has_value(); })) out.directories.push_back(where);
            if (out.directories.size() > 1 && !knows(all, own, *at)) out.one_sided = unknown_to(all, own, *at);
        }
    }
    if (out.directories.empty()) out.directories.push_back(here);

    const auto kept = real(home.root.string());
    for (const auto& d : out.directories) {
        if (subos::root_of(d) == d.size()) return refuse(d, "is the root of everything, and no project", "start it in a project's directory");
        if (subos::below(kept, d))
            return refuse(d, std::format("holds {}, where luban keeps its own files: a branch of it would hold every other branch", kept),
                          "start it in a project's directory, or on the original files: --in direct");
        if (subos::below(d, kept + "/versions")) return refuse(d, "is where luban keeps the versions of other directories");
    }
    return out;
}

}  // namespace luban
