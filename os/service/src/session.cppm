export module luban.service.session;

import std;
import nlohmann.json;
import luban.service.port;
import luban.service.events;

// A system's session (convergence design §5.4 ⑤): luban enters its own roots. The root is entered as
// its own `/` -- its tree, the generation of /usr its presenter made current, the store closure that
// generation's content table names, its own login and identity -- through base's kit, with a
// supervisor, the broker and session-init as base's session gives them; the xlings of this home is
// what runs inside as session-init and on the host as the broker's client. A system in a prefix
// domain is entered by the luban placed in that domain, through its owner's xlings.
export namespace luban::service::session {

namespace fs = std::filesystem;

struct Request {
    std::vector<std::string> argv;     // empty: the login shell
    std::string persist { "all" };     // all | home | none
    std::string user;                  // who logs in; empty: the root's etc/luban/login, else root
    bool detached { false };           // a session that outlives this program (no main command)
    int ttl { 0 };
    std::optional<std::chrono::milliseconds> timeout;
    std::string cwd;
    std::map<std::string, std::string> env;   // --env: set explicitly, bounded by the policy
    std::vector<std::string> mounts;          // --mount <host>[:<inside>][:ro|rw]: this call's grants (tighten-only policy)
};

nlohmann::json to_json(const Request& r);
Request request_from_json(const nlohmann::json& j);

// Enters the root `name` of the home `home` (its exit code: the command's, or the session's set-up
// failure, 125).
int enter(const fs::path& home, const Port& port, std::string_view name, const Request& request, const Sink& sink);

// Asks its running session to end; false when none runs.
bool stop(const fs::path& home, std::string_view name);

// `luban-native __session-supervise`: a detached session's supervisor, the root view taken over.
int supervise_detached(const fs::path& home);

}  // namespace luban::service::session
