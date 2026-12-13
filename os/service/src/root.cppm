// A root's presenter (interface B, opensubos §6.1; convergence design §5.4): the content owner
// (xlings) writes the next generation of an instance's content table, content/next.json, and runs
// `luban __present <instance dir>`; this makes it the root -- /usr's generation committed from the
// table's links, the tree laid out, /etc and its users filled, the library cache refreshed through
// the table's view -- or fails and leaves the previous generation as it was. It reads nothing of the
// owner's state files and does not call the owner back (the owner is waiting on it).
export module luban.service.root;

import std;
import nlohmann.json;

export namespace luban::service::root {

namespace fs = std::filesystem;

struct Presented {
    int generation{0};          // the root's /usr generation now
    bool changed{false};
    std::size_t conflicts{0};   // names two claimants wanted
};

// Presents content/next.json of `scope_dir` (an instance directory, <home>/subos/<name>). An
// instance that is not a root has nothing of it to present: no generation, no change.
std::expected<Presented, std::string> present(const fs::path& scope_dir);

// The root generations of an instance directory, oldest first, as rows: generation, current,
// created, reason, links.
nlohmann::json generations(const fs::path& scope_dir);

// What a rollback hands the content owner: the scope's packages as a generation recorded them
// (`xlings subos __restore <name> --content <N> | --record <N>`). The words after the name.
using Restore = std::function<int(std::vector<std::string> words)>;

// A root back to generation `to` (the one before the current, when none): its /usr switched, its
// packages restored by the content owner, its library cache refreshed. Run where the instance
// lives (its domain's namespace, when it has one). The previous generation stays current when a
// step fails.
struct RolledBack { int from{0}; int to{0}; };

// The machine's boot entries (the home's boot.json): listed with no name; with one, it becomes the
// default, the fallback or the next boot's (once), or -- `now` -- user space is handed to it at once
// where the running machine's init can restart into stage-0. `mark_good` confirms this boot.
struct Boot {
    std::string name;
    bool once{false}, fallback{false}, now{false}, mark_good{false};
};
std::expected<nlohmann::json, std::string> boot(const fs::path& home, const Boot& request);

// The self-check of the system this program runs in (design 2026-10-16 L §11), its items as
// luban.subos.root_check reports them; `index_readable` is whether its package index can be read.
struct CheckResult { nlohmann::json report; bool ok{false}; std::vector<std::string> lines; };
std::expected<CheckResult, std::string> check_here(bool fast, bool index_readable);
std::expected<RolledBack, std::string> rollback(const fs::path& scope_dir, std::optional<int> to, const Restore& restore);

}  // namespace luban::service::root
