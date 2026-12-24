// luban.run.project: the project a directory is in: what has to be branched so that nothing done in it reaches
// the original. Of a git project that is its working tree from the top, and, where the repository itself lies
// elsewhere, as a worktree's and a submodule's does, that directory too: a commit is written there. A layout that
// is not known is refused, not guessed at.
export module luban.run.project;

import std;
import luban.run.home;
import luban.run.record;

export namespace luban::run {

struct Project {
    std::vector<std::string> directories;    // each at its own name; the first is the project's top
};

// Of a directory in no git project, that directory.
std::expected<Project, subos::Problem> project_of(const std::string& directory, const Home& home);

// Where the repository of a working tree is, from what its `.git` holds where that is a file.
std::optional<std::string> named_in(std::string_view git_file, std::string_view directory);

// Whether a path is a repository's own: a `.git`, or what is in one.
bool of_a_repository(std::string_view path);

}  // namespace luban::run

module :private;

import luban.subos.core.path;

namespace luban::run {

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

}  // namespace

bool of_a_repository(std::string_view path) {
    return path == ".git" || path.starts_with(".git/") || path.ends_with("/.git") || path.contains("/.git/");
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
            if (const auto where = real(git); !subos::below(where, *at)) out.directories.push_back(where);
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
            for (const auto& where : {real(shared), real(*named)})
                if (std::ranges::none_of(out.directories, [&](const auto& d) { return subos::below(where, d).has_value(); })) out.directories.push_back(where);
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

}  // namespace luban::run
