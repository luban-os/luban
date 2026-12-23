// luban.run.asking: how one luban asks another. A person's command asks the manager of their home, which is
// started when none answers; a program in a run asks the luban outside, by the name in the directory its run was
// given, and which run it is follows from that name and from nothing it says.
//
// A question is a call on the bus (openbus): a verb, a JSON object, and handles beside it. The answer is what
// was asked for, or every reason it was refused.
export module luban.run.asking;

import std;
export import luban.run.home;
export import luban.run.record;
export import luban.xbus.node;

export namespace luban::run {

// The questions and their answers change together with this number: a manager with a smaller one is replaced.
inline constexpr int kProtocol = 1;

using Handle  = xbus::Handle;
using Handles = std::vector<Handle>;
using Answer  = std::expected<Json, Problems>;

std::unexpected<Problems> refused(std::string where, std::string what, std::string help = {});
// An answer with nothing in it.
Json nothing();
// The help beside a refusal to reach a host the environment does not name.
inline constexpr std::string_view kNotNamed = "name it in the environment's `connect`";

// The body of an answer, and back.
std::string body_of(const Answer& answer);
Answer      answer_of(std::string_view body);
// What the replies to a call say and brought, together.
Answer joined(std::vector<xbus::Reply>& replies, Handles* brought);
// What `answer` says to the question in `body`. Any program in a run may ask, with whatever words: a question that
// does not read, or has a word of another kind, is answered so.
Answer answered(std::string_view body, const std::function<Answer(const Json&)>& answer);
// Answers a call and ends it; more handles than one message carries go over several.
void answer_call(const xbus::Call& call, const Answer& answer, Handles handles = {});

class Outside {
public:
    // The manager of this home.
    static std::expected<Outside, Problems> manager(const Home& home, xbus::NodeOptions options = {});
    // The luban outside the run this program is in; nothing where it is in none.
    static std::optional<std::expected<Outside, Problems>> of_this_run();

    // One question. Where whoever answers has gone, the next one is asked; `brought` is what came with the answer.
    Answer ask(std::string_view verb, const Json& with = Json::object(), Handles handles = {}, Handles* brought = nullptr,
               std::chrono::milliseconds most = std::chrono::seconds{60});
    // One whose answer comes when something has happened, however long that takes.
    Answer wait(std::string_view verb, const Json& with);

    bool                               in_a_run() const { return !home_; }
    const std::optional<Home>&         home() const { return home_; }    // luban's, for whoever is in no run
    const std::shared_ptr<xbus::Node>& node() const { return node_; }

private:
    std::optional<Home>         home_;       // of the manager; nothing: outside of this run
    std::shared_ptr<xbus::Node> node_;
    std::string                 prefix_;    // of every verb asked
    std::expected<void, Problems> answers(std::chrono::milliseconds patience);
};

// The address of a name in a directory of luban's; and beside it one for a program of the system, whose bus knows
// streams of bytes and no handles (openhal's).
xbus::Address name_in(const std::filesystem::path& directory);
xbus::Address stream_in(const std::filesystem::path& directory);

// Starts the manager of a home, or one of the programs it asks, as a program of its own: no terminal, no
// stream and no unit of the caller's. Harmless where one runs.
std::expected<void, std::string> start_manager(const Home& home);
std::expected<void, std::string> start_versions(const Home& home);
std::expected<void, std::string> start_network(const Home& home);

// What copies whole directories takes as long as there is to copy.
inline constexpr std::chrono::milliseconds kLong = std::chrono::hours{24};

// How this program is started again, with these words after its name.
std::vector<std::string> this_program(std::vector<std::string> words);
// What the system calls this program, to be written down for whoever looks for it.
std::string own_number();

// Where the loader of images keeps what it starts them sooner with (openkal-image, docs/snapshot.md), as it finds
// it by these variables; empty where there is no such directory. `kLoadersCache` names it for one that would not.
inline constexpr std::string_view kLoadersCache = "OKRUN_CACHE";
std::string loaders_cache(const std::string& person);

}  // namespace luban::run

module :private;

import luban.xbus.raw;
import openbus;
import mcpplibs.os.env;
import mcpplibs.os.process;
import openkal.process;
import openkal.types;

namespace luban::run {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;

constexpr auto kPatience = 10s;    // for a manager to start and answer, or for the next one to come

// What a manager needs of its surroundings: none of the keys a person's shell may hold.
constexpr std::string_view kKept[] = {
    "HOME", "USER", "LOGNAME", "PATH", "LANG", "LC_ALL", "TMPDIR", "TZ", "XDG_RUNTIME_DIR", "XDG_CONFIG_HOME",
    "DBUS_SESSION_BUS_ADDRESS", "XLINGS_HOME",
    "USERNAME", "USERPROFILE", "APPDATA", "LOCALAPPDATA", "TEMP", "TMP", "SystemRoot", "SystemDrive", "windir",
    "ComSpec", "PATHEXT", "ProgramData", "ProgramFiles"};

}  // namespace

std::unexpected<Problems> refused(std::string where, std::string what, std::string help) {
    return std::unexpected(Problems{{std::move(where), std::move(what), std::move(help)}});
}

Json nothing() { return Json::object(); }

std::string body_of(const Answer& answer) {
    const Json body = answer ? Json{{"said", *answer}} : Json{{"why", to_json(answer.error())}};
    return body.dump(-1, ' ', false, Json::error_handler_t::replace);
}

Answer answer_of(std::string_view body) {
    auto json = Json::parse(body, nullptr, false);
    if (json.is_object() && json.contains("said")) return std::move(json["said"]);
    if (json.is_object() && json.contains("why")) return std::unexpected(read_problems(json["why"]));
    return refused("the answer", "does not read");
}

Answer joined(std::vector<xbus::Reply>& replies, Handles* brought) {
    std::string all;
    for (auto& reply : replies) {
        all += reply.body;
        if (brought) std::ranges::move(reply.handles, std::back_inserter(*brought));
    }
    return answer_of(all);
}

Answer answered(std::string_view body, const std::function<Answer(const Json&)>& answer) {
    const auto with = Json::parse(body.empty() ? std::string_view{"{}"} : body, nullptr, false);
    if (!with.is_object()) return refused("the question", "does not read");
    try { return answer(with); } catch (const Json::exception& e) { return refused("the question", std::format("does not read: {}", e.what())); }
}

void answer_call(const xbus::Call& call, const Answer& answer, Handles handles) {
    constexpr std::size_t kMost = 16;    // that every implementation of openkal carries
    std::string body = body_of(answer);
    do {
        const auto n = static_cast<std::ptrdiff_t>(std::min(handles.size(), kMost));
        Handles piece {std::make_move_iterator(handles.begin()), std::make_move_iterator(handles.begin() + n)};
        handles.erase(handles.begin(), handles.begin() + n);
        call.reply_with(std::exchange(body, {}), std::move(piece));
    } while (!handles.empty());
    call.end();
}

xbus::Address name_in(const std::filesystem::path& directory) { return {"local", (directory / kName).string()}; }
xbus::Address stream_in(const std::filesystem::path& directory) { return {"unix", (directory / (std::string{kName} + ".sock")).string()}; }

std::vector<std::string> this_program(std::vector<std::string> words) {
    auto command = os::env::self_command();
    for (auto& w : command) w = plain(std::move(w));
    std::ranges::move(words, std::back_inserter(command));
    return command;
}

std::string loaders_cache(const std::string& person) {
    const auto in = [](std::string_view name, std::string_view beneath) {
        const auto value = os::env::get(name);
        return value && !value->empty() ? std::format("{}{}", plain(*value), beneath) : std::string{};
    };
    std::error_code ignored;
    for (const auto& at : {in(kLoadersCache, ""), in("XDG_RUNTIME_DIR", "/okrun"), in("XDG_CACHE_HOME", "/okrun"), person + "/.cache/okrun"})
        if (!at.empty() && std::filesystem::is_directory(at, ignored)) return at;
    return {};
}

std::string own_number() {
    kal_program_info self {};
    self.self_size = sizeof self;
    kal_process me {};
    if (kal_process_self(&me) != kal_ok || kal_process_info(me, kal::process::info::id, &self) != kal_ok) return {};
    return std::to_string(self.id);
}

namespace {

std::expected<void, std::string> start_own(const Home& home, std::string word) {
    const auto command = this_program({std::move(word)});
    os::process::spawn_options how {.program = command.front(), .args = {command.begin() + 1, command.end()}};
    how.cwd = home.root;
    how.in = how.out = how.err = os::process::stdio::null;
    how.clear_env = true;
    for (const auto name : kKept)
        if (auto value = os::env::get(name)) how.env.emplace_back(name, std::move(*value));
    how.env.emplace_back(kHome, home.root.string());
    how.own_unit = how.no_terminal = true;
    auto started = os::process::process::spawn(how);
    if (!started && started.error().code == os::errc::not_supported) {
        how.no_terminal = false;
        started = os::process::process::spawn(how);
    }
    if (!started) return std::unexpected(started.error().message());
    started->detach();
    return {};
}

}  // namespace

std::expected<void, std::string> start_manager(const Home& home) { return start_own(home, "__manager"); }
std::expected<void, std::string> start_versions(const Home& home) { return start_own(home, "__versions"); }
std::expected<void, std::string> start_network(const Home& home) { return start_own(home, "__network"); }

std::expected<Outside, Problems> Outside::manager(const Home& home, xbus::NodeOptions options) {
    Outside out;
    out.home_   = home;
    out.prefix_ = "runs/";
    std::error_code ec;
    std::filesystem::create_directories(home.manager(), ec);
    if (ec) return refused("luban's directory", std::format("{} cannot be made: {}", home.manager().string(), ec.message()));
    options.router    = name_in(home.manager());
    options.telemetry = false;
    options.patient   = true;
    if (options.name.empty()) options.name = "luban";
    if (!xbus::RawConnection::connect(*options.router))
        if (const auto s = start_manager(home); !s) return refused("the manager", std::format("cannot be started: {}", s.error()));
    auto node = xbus::Node::connect(std::move(options));
    if (!node) return refused("the manager", node.error());
    out.node_ = std::move(*node);
    if (const auto a = out.answers(kPatience); !a) return std::unexpected(a.error());

    const auto met = out.ask("hello");
    if (!met) return std::unexpected(met.error());
    const int protocol = met->value("protocol", 0);
    if (protocol > kProtocol)
        return refused("the manager", "is of a newer luban than this one", "start the newer one, or end every run and try again");
    if (protocol < kProtocol) {
        // What runs goes on without a manager; the next one finds it.
        static_cast<void>(out.ask("leave"));
        if (const auto s = start_manager(home); !s) return refused("the manager", std::format("cannot be started: {}", s.error()));
        if (const auto a = out.answers(kPatience); !a) return std::unexpected(a.error());
    }
    return out;
}

std::optional<std::expected<Outside, Problems>> Outside::of_this_run() {
    const auto directory = os::env::get(kOutside);
    if (!directory || directory->empty()) return std::nullopt;
    Outside out;
    out.prefix_ = "outside/";
    auto node = xbus::Node::connect({.name = "luban", .router = name_in(plain(*directory)), .telemetry = false, .patient = true});
    if (!node) return refused("the luban outside", node.error());
    out.node_ = std::move(*node);
    if (const auto a = out.answers(kPatience); !a) return std::unexpected(a.error());
    return out;
}

// Until whoever answers does. One that has a name and offers nothing yet is starting.
std::expected<void, Problems> Outside::answers(std::chrono::milliseconds patience) {
    const auto until = std::chrono::steady_clock::now() + patience;
    std::string why  = "nobody answers";
    while (std::chrono::steady_clock::now() < until) {
        if (node_->connected()) {
            const auto met = node_->call(prefix_ + "hello", "{}", 2s);
            if (met) return {};
            why = met.error().message;
        }
        std::this_thread::sleep_for(10ms);
    }
    return refused(home_ ? "the manager" : "the luban outside", why,
                   home_ ? std::format("see the end of {}", home_->journal().string()) : std::string{});
}

Answer Outside::ask(std::string_view verb, const Json& with, Handles handles, Handles* brought, std::chrono::milliseconds most) {
    const auto body = with.dump(-1, ' ', false, Json::error_handler_t::replace);
    for (int attempt = 0;; ++attempt) {
        // Lent, so that what is asked can be asked again.
        Handles lent;
        for (const auto& h : handles) lent.push_back(Handle::lent(h.value(), h.kind()));
        auto said = node_->call_with(prefix_ + std::string{verb}, body, std::move(lent), most);
        if (said) return joined(*said, brought);
        const auto code = said.error().code;
        const bool gone = code == openbus::ErrorCode::gone || code == openbus::ErrorCode::not_found;
        if (!gone || attempt == 2) return refused(home_ ? "the manager" : "the luban outside", said.error().message);
        if (home_)
            if (const auto s = start_manager(*home_); !s) return refused("the manager", std::format("cannot be started: {}", s.error()));
        if (const auto a = answers(kPatience); !a) return std::unexpected(a.error());
    }
}

Answer Outside::wait(std::string_view verb, const Json& with) {
    const auto body = with.dump(-1, ' ', false, Json::error_handler_t::replace);
    for (;;) {
        const auto said = node_->call(prefix_ + std::string{verb}, body, kLong);
        if (said) return answer_of(*said | std::views::join | std::ranges::to<std::string>());
        const auto code = said.error().code;
        if (code == openbus::ErrorCode::deadline) continue;
        if (code != openbus::ErrorCode::gone && code != openbus::ErrorCode::not_found)
            return refused(home_ ? "the manager" : "the luban outside", said.error().message);
        if (home_) static_cast<void>(start_manager(*home_));
        if (const auto a = answers(kPatience); !a) return std::unexpected(a.error());
    }
}

}  // namespace luban::run
