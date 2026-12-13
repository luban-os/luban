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

}  // namespace luban::service::root
