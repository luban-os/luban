// luban.service.versions.git_index: what git is told of the files that are hidden from a run and are not in its branch. Git tracks them, and
// would take their absence for their removal: `git add -A` would commit that, and whoever takes the commit would have them
// no more in the history of the project. Git has a word for a file that it tracks and that is not there (`skip-worktree`).
// It writes that itself into the index of the branch, by a configuration that is neither the project's nor a run's: what is in
// a branch may be what another run wrote, so nothing of it is followed, and nothing of it is a setting here.
export module luban.service.versions.git_index;

import std;
import luban.xfs;
import openkal.types;

export namespace luban {

struct Absent {
    std::vector<std::string> names;             // what git tracks and the run is not given
    bool                     known { true };    // whether git was told that they are not there
};

// `top`: the directory of the branch; `repository`: that of its repository itself. `room`: a directory in which this may make
// one, that is gone when it returns.
Absent tell_git(kal_dir top, kal_dir repository, const std::vector<std::string>& hidden, const std::filesystem::path& room);

}  // namespace luban

module :private;

import mcpplibs.os.env;
import mcpplibs.os.process;

namespace luban {

namespace {

namespace fs = std::filesystem;
namespace os = mcpplibs::os;
using namespace std::chrono_literals;

struct Room {
    fs::path at;
    explicit Room(const fs::path& in) : at(in / ("git-" + xfs::random_name())) {
        std::error_code ignored;
        for (const auto* part : {"git/objects", "git/refs", "tree"}) fs::create_directories(at / part, ignored);
    }
    ~Room() {
        std::error_code ignored;
        fs::remove_all(at, ignored);
    }
    void write(const char* name, std::string_view text) const { std::ofstream{at / name, std::ios::binary} << text; }
    std::string read(const char* name) const {
        std::ifstream in {at / name, std::ios::binary};
        return {std::istreambuf_iterator<char>{in}, {}};
    }
};

// A file of a branch as it is there: no link's, and none that is larger than one of git's comes to be.
std::optional<std::string> itself(kal_dir directory, std::string_view name) {
    constexpr std::uint64_t kMost = 256 << 20;
    const auto info = xfs::look(directory, name);
    if (!info || info->node != xfs::Node::file || info->size > kMost) return std::nullopt;
    auto text = xfs::read_text(directory, name);
    return text ? std::optional{std::move(*text)} : std::nullopt;
}

std::optional<std::string> git_says(const fs::path& program, const Room& room, std::vector<std::string> words, std::string_view input = {}) {
    words.insert_range(words.begin(), std::array<std::string, 4>{"-c", "core.fsmonitor=false", "-C", (room.at / "tree").string()});
    os::process::spawn_options how {.program = program.string(), .args = std::move(words)};
    how.env.emplace_back("GIT_DIR", (room.at / "git").string());
    how.env.emplace_back("GIT_WORK_TREE", (room.at / "tree").string());
    how.env.emplace_back("GIT_INDEX_FILE", (room.at / "index").string());
    auto done = os::process::run(how, os::process::bounds{.hard = 30s}, input);
    if (!done || done->status.shell_code() != 0) return std::nullopt;
    return std::move(done->out);
}

}  // namespace

Absent tell_git(kal_dir top, kal_dir repository, const std::vector<std::string>& hidden, const fs::path& room) {
    Absent     out;
    const auto program = os::env::find_executable("git");
    const auto index   = itself(repository, "index");
    if (!program || !index || index->empty()) return out;
    const Room own {room};
    own.write("index", *index);
    own.write("git/HEAD", "ref: refs/heads/none\n");
    // The index has the names of contents in it, which are longer in a repository of the other kind.
    const auto says_sha256 = itself(repository, "config").transform([](std::string text) {
        std::ranges::transform(text, text.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
        std::erase_if(text, [](char c) { return c == ' ' || c == '\t'; });
        return text.contains("objectformat=sha256");
    });
    own.write("git/config", says_sha256.value_or(false) ? "[core]\nrepositoryformatversion = 1\n[extensions]\nobjectformat = sha256\n" : "[core]\nrepositoryformatversion = 0\n");

    const auto tracked = git_says(*program, own, {"ls-files", "-z"});
    const xfs::Patterns meant {hidden, true};
    std::string told;
    for (const auto part : tracked.value_or("") | std::views::split('\0')) {
        const std::string_view name {part};
        if (name.empty() || !meant.match(name)) continue;
        // One a volume tells apart from what is hidden is there, and what the run changes of it is a change.
        if (const auto info = xfs::look(top, name); !info || info->node != xfs::Node::absent) continue;
        out.names.emplace_back(name);
        told.append(name).push_back('\0');
    }
    if (out.names.empty()) return out;
    out.known = git_says(*program, own, {"update-index", "-z", "--skip-worktree", "--stdin"}, told).has_value();
    // Not written where it lies: that may be the same file as another branch's.
    const auto fresh = "index." + xfs::random_name();
    out.known = out.known && xfs::write_text(repository, fresh, own.read("index"), false) && xfs::rename_name(repository, fresh, repository, "index");
    return out;
}

}  // namespace luban
