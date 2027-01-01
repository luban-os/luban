// luban.ipc.client: how one luban asks another. A person's command asks the manager of their home by the bus, which
// luban-init is started for when none is met; a program in a run asks the luban outside, by the name in the directory its run was
// given, and which run it is follows from that name and from nothing it says.
//
// A question is a call on the bus (openbus): a verb, a JSON object, and handles beside it. The answer is what
// was asked for, or every reason it was refused.
export module luban.ipc.client;

import std;
export import luban.home;
export import luban.run.record;
export import luban.xbus.node;

export namespace luban {

// Services of an older luban than the command that asks are replaced, as after an upgrade. Those of a newer one answer an older
// command for as long as this number is the same: it changes where a question or an answer is no longer what it was.
inline constexpr int kProtocol = 1;
// What a manager says once it answers: whoever holds a run tells it of that.
inline constexpr std::string_view kAnother = "runs/another";
// What it says to the git it starts to look at a run's files (`luban __git`): the bytes of the run's memory limit that the
// look has, 0 where it has the run's limits as they are.
inline constexpr std::string_view kLook = "LUBAN_LOOK";
// What it says of each thing an agent that has a name was let do: `agent`, `verb`, `place`.
inline constexpr std::string_view kActs = "runs/acts";
// The names of what a run has once for each term it was carried: its supervisor (and its terminal, luban.ipc.terminal). Of the
// first one the number alone.
std::string of_term(std::string path, std::uint64_t term);
std::string supervisor_of(RunId run, std::uint64_t term);
// What a supervisor is told of a run that another one carries now: its program is to end, and the run is not.
inline constexpr std::string_view kAnothers = "another's";

using Handle  = xbus::Handle;
using Handles = std::vector<Handle>;
using Answer  = std::expected<Json, Problems>;

std::unexpected<Problems> refused(std::string where, std::string what, std::string help = {});
// An answer with nothing in it.
Json nothing();
// The run that asks; nothing: somebody outside of all of them.
using From = std::optional<RunId>;

// The help beside a refusal to reach a host the environment does not name.
inline constexpr std::string_view kNotNamed = "name it in the environment's `connect`";
// How a refusal says that the owner is asked: `question 4`, and what waits. And how one says that whoever asks is not told
// of a thing, whether or not it is there.
inline constexpr std::string_view kQuestion = "question ", kNotThere = "is not there for whoever asks";
std::optional<std::uint32_t> question_in(const Problems& problems);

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

// The request of an action flow that something is asked for, `12:3`, the third of the flow of run 12 (luban.service.runs.flows): a luban
// that is started for one says it with whatever it asks, and a service with what it asks another meanwhile. Empty: none. It is told as the
// words `kFlow 12:3` before its command, and not by a variable: what it starts itself is not what the code asked for.
inline constexpr std::string_view kFlow = "__flow";
void        works_for_a_flow(std::string request);
std::string in_a_flow();

class Outside {
public:
    // The manager of this home.
    static std::expected<Outside, Problems> manager(const Home& home, xbus::NodeOptions options = {});
    // The luban outside the run this program is in; nothing where it is in none.
    static std::optional<std::expected<Outside, Problems>> of_this_run();
    // Whichever of the two this program asks.
    static std::expected<Outside, Problems> here();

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

// What luban-init answers. It meets a bus that took the place of another a moment after that one is there, and is waited for.
std::expected<std::vector<std::string>, xbus::CallError> ask_init(xbus::Node& node, std::string_view verb, const Json& with);

// Starts luban-init for the services of a home (luban.home.services), as a program of its own: no terminal, no stream
// and no unit of the caller's. Harmless where one runs.
std::expected<void, std::string> start_services(const Home& home);
// Why there is no such service: nobody answers yet, or it `fails`: it ends each time it is started, and says why.
struct Missing {
    std::string why;
    bool        fails { false };
};
// Until a service answers, which luban-init is asked for where it does not.
std::expected<void, Missing> have_service(xbus::Node& node, std::string_view name, std::chrono::milliseconds patience);
// Whether it is there now, which starts nothing.
bool is_there(xbus::Node& node, std::string_view name);
// One service asks another, which luban-init is asked for when nobody answers, and again when it has gone.
Answer ask_service(xbus::Node& node, const Home& home, std::string_view service, std::string_view verb, const Json& with, Handles handles = {}, Handles* brought = nullptr);

// Of what is asked for by the same word one at a time. A question whose answer was lost with the bus is asked again, and may come
// while whoever answers is at the first one still: it waits, and finds what became of that. An empty word is nobody's.
class Turns {
public:
    class Turn {
    public:
        Turn(Turns& of, std::string word);
        ~Turn();
        Turn(const Turn&)            = delete;
        Turn& operator=(const Turn&) = delete;

    private:
        Turns&      of_;
        std::string word_;
    };

private:
    std::mutex              lock_;
    std::condition_variable over_;
    std::set<std::string>   now_;
};

// What copies whole directories takes as long as there is to copy.
inline constexpr std::chrono::milliseconds kLong = std::chrono::hours{24};

// Bytes in a question or an answer, which are text: two digits for each. Nothing where they do not read.
std::string                hex_of(std::string_view bytes);
std::optional<std::string> bytes_in(std::string_view hex);

// What anybody wrote, as it can be read at a terminal: a program in a run chooses its words and the names of its files, and
// those could move the cursor, or turn a line around, so that what a person reads is not what is there. `lines`: it may
// have several, and tells nothing of who wrote each.
std::string legible(std::string_view text, bool lines = false);
// Problems in a line; and on the error stream, for a person.
std::string text_of(const Problems& problems);
void say(std::string_view what, const Problems& problems);

}  // namespace luban

module :private;

import luban.home.finding;
import luban.home.programs;
import luban.home.services;
import luban.home.version;
import luban.xbus.raw;
import openbus;
import mcpplibs.os.env;
import mcpplibs.os.file;
import mcpplibs.os.process;
import openkal.types;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

constexpr auto kPatience = 10s;    // for the services to start and answer, or for the next ones to come
constexpr auto kSettling = kPatience;    // what met the bus again says one after the other what it answers

// What a service needs of its surroundings: none of the keys a person's shell may hold.
constexpr std::string_view kKept[] = {
    "HOME", "USER", "LOGNAME", "PATH", "LANG", "LC_ALL", "TMPDIR", "TZ", "XDG_RUNTIME_DIR", "XDG_CONFIG_HOME",
    "DBUS_SESSION_BUS_ADDRESS", "XLINGS_HOME", "XLINGS_ACTIVE_SUBOS", "XLINGS_SUBOS_LIB", kPrograms,
    // The providers of devices (luban.home.devices), and what they find this person's cards, desktop and sound by.
    "OPENHAL_GPU", "OPENHAL_DISPLAY", "OPENHAL_AUDIO", "OPENSAL", "VK_DRIVER_FILES", "DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "XDG_SESSION_TYPE",
    "XDG_CURRENT_DESKTOP", "PULSE_SERVER", "PULSE_COOKIE", "SDL_VIDEO_DRIVER",
    // What a system begins with, where another directory than luban's package has it (luban.environment.beginning); and where the names of
    // hosts are asked on a system without a file for that.
    "LUBAN_MACHINE", "LUBAN_LOADER", "KAL_ETC",
    // How this person reaches other hosts: packages a run asks for are fetched outside of it.
    "https_proxy", "http_proxy", "all_proxy", "no_proxy", "HTTPS_PROXY", "HTTP_PROXY", "ALL_PROXY", "NO_PROXY",
    "USERNAME", "USERPROFILE", "APPDATA", "LOCALAPPDATA", "TEMP", "TMP", "SystemRoot", "SystemDrive", "windir",
    "ComSpec", "PATHEXT", "ProgramData", "ProgramFiles"};

}  // namespace

std::string of_term(std::string path, std::uint64_t term) { return term > 1 ? std::format("{}/{}", path, term) : path; }
std::string supervisor_of(RunId run, std::uint64_t term) { return of_term(std::format("supervisor/{}", run), term); }

std::unexpected<Problems> refused(std::string where, std::string what, std::string help) {
    return std::unexpected(Problems{{std::move(where), std::move(what), std::move(help)}});
}

Json nothing() { return Json::object(); }

std::optional<std::uint32_t> question_in(const Problems& problems) {
    if (problems.size() != 1 || !problems.front().where.starts_with(kQuestion) || !problems.front().help.ends_with("--wait")) return std::nullopt;
    const auto number = std::string_view{problems.front().where}.substr(kQuestion.size());
    std::uint32_t id = 0;
    const auto [end, wrong] = std::from_chars(number.data(), number.data() + number.size(), id);
    return wrong == std::errc{} && end == number.data() + number.size() ? std::optional{id} : std::nullopt;
}

std::string body_of(const Answer& answer) {
    const Json body = answer ? Json{{"said", *answer}} : Json{{"why", to_json(answer.error())}};
    return body.dump(-1, ' ', false, Json::error_handler_t::replace);
}

Answer answer_of(std::string_view body) {
    auto json = read_json(body);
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

namespace {

// Of the question that is answered on this thread; and of this program.
thread_local std::string answers_in;
std::string              works_in;

// What is asked, with the request it is asked for.
std::string body_with_its_flow(const Json& with) {
    const auto flow = in_a_flow();
    if (flow.empty() || !with.is_object()) return with.dump(-1, ' ', false, Json::error_handler_t::replace);
    auto more    = with;
    more["flow"] = flow;
    return more.dump(-1, ' ', false, Json::error_handler_t::replace);
}

}  // namespace

void        works_for_a_flow(std::string request) { works_in = std::move(request); }
std::string in_a_flow() { return !answers_in.empty() ? answers_in : works_in; }

Answer answered(std::string_view body, const std::function<Answer(const Json&)>& answer) {
    const auto with = read_json(body.empty() ? std::string_view{"{}"} : body);
    if (!with.is_object()) return refused("the question", "does not read");
    const auto flow = with.find("flow");
    answers_in      = flow != with.end() && flow->is_string() ? flow->get<std::string>() : std::string{};
    const struct Over { ~Over() { answers_in.clear(); } } over;
    try { return answer(with); } catch (const Json::exception& e) { return refused("the question", std::format("does not read: {}", e.what())); }
}

void answer_call(const xbus::Call& call, const Answer& answer, Handles handles) {
    constexpr std::size_t kMost  = 16;            // that every implementation of openkal carries
    constexpr std::size_t kPiece = 512u << 10;    // more than a frame of the bus holds goes in several
    std::string body = body_of(answer);
    for (; body.size() > kPiece; body.erase(0, kPiece)) call.reply(std::string_view{body}.substr(0, kPiece));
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

std::string text_of(const Problems& problems) {
    std::string out;
    for (const auto& p : problems) out += std::format("{}{} {}", out.empty() ? "" : "; ", p.where, p.what);
    return out;
}

std::string hex_of(std::string_view bytes) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const char c : bytes) out += digits[static_cast<unsigned char>(c) >> 4], out += digits[static_cast<unsigned char>(c) & 15];
    return out;
}

std::optional<std::string> bytes_in(std::string_view hex) {
    if (hex.size() % 2 != 0) return std::nullopt;
    std::string out(hex.size() / 2, '\0');
    for (std::size_t i = 0; i < out.size(); ++i) {
        unsigned value = 0;
        if (const auto [end, bad] = std::from_chars(hex.data() + 2 * i, hex.data() + 2 * i + 2, value, 16); bad != std::errc{} || end != hex.data() + 2 * i + 2) return std::nullopt;
        out[i] = static_cast<char>(value);
    }
    return out;
}

std::string legible(std::string_view text, bool lines) {
    const auto at    = [&](std::size_t i) { return i < text.size() ? static_cast<unsigned char>(text[i]) : 0u; };
    // Of the signs whose first byte is e2, those that end a line or turn it around.
    const auto turns = [](unsigned sign) { return sign == 0x200e || sign == 0x200f || (sign >= 0x2028 && sign <= 0x202e) || (sign >= 0x2066 && sign <= 0x2069); };
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto c = at(i), next = at(i + 1), sign = 0x2000u + ((next & 0x3f) << 6) + (at(i + 2) & 0x3f);
        if (c == '\t' || (c == '\n' && lines)) out += text[i];
        else if (c == '\n') out += "\\n";
        else if (c < 0x20 || c == 0x7f) out += std::format("\\x{:02x}", c);
        else if (c == 0xc2 && next >= 0x80 && next < 0xa0) out += std::format("\\x{:02x}", next), ++i;
        else if (c == 0xe2 && turns(sign)) out += std::format("\\u{:04x}", sign), i += 2;
        else out += text[i];
    }
    return out;
}

void say(std::string_view what, const Problems& problems) {
    std::println(std::cerr, "luban: {}", legible(what));
    for (const auto& p : problems) {
        std::println(std::cerr, "  {} {}", legible(p.where), legible(p.what, true));
        if (!p.help.empty()) std::println(std::cerr, "    {}", legible(p.help));
    }
}

std::expected<void, std::string> start_services(const Home& home) {
    std::error_code none;
    if (const auto file = file_of(Part::init); !std::filesystem::exists(file, none)) return std::unexpected(std::format("{} is not there", file));
    const auto command = command_of(Part::init, {"services"});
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

std::expected<std::vector<std::string>, xbus::CallError> ask_init(xbus::Node& node, std::string_view verb, const Json& with) {
    const auto asked = std::format("init/{}", verb);
    const auto body  = with.dump(-1, ' ', false, Json::error_handler_t::replace);
    for (const auto until = Clock::now() + kPatience;; std::this_thread::sleep_for(20ms)) {
        auto said = node.call(asked, body, 30s);
        if (said || said.error().code != openbus::ErrorCode::not_found || Clock::now() > until) return said;
    }
}

std::expected<void, Missing> have_service(xbus::Node& node, std::string_view name, std::chrono::milliseconds patience) {
    const auto  hello = std::format("{}/hello", service(name)->path);
    std::string why   = "nobody answers";
    for (const auto until = Clock::now() + patience; Clock::now() < until; std::this_thread::sleep_for(3ms)) {
        const auto met = node.call(hello, "{}", 2s);
        if (met) return {};
        why = met.error().message;
        if (met.error().code != openbus::ErrorCode::not_found && met.error().code != openbus::ErrorCode::gone) continue;
        const auto asked = node.call("init/start", Json{{"name", name}}.dump(), 2s);
        const auto said  = asked && !asked->empty() ? answer_of(asked->front()) : Answer{nothing()};
        if (said && said->contains("fails")) return std::unexpected(Missing{said->value("fails", std::string{}), true});
    }
    return std::unexpected(Missing{why});
}

bool is_there(xbus::Node& node, std::string_view name) {
    const auto all = node.resolve(std::format("{}/hello", service(name)->path), {}, 2s);
    return all && !all->empty();
}

Turns::Turn::Turn(Turns& of, std::string word) : of_(of), word_(std::move(word)) {
    if (word_.empty()) return;
    std::unique_lock held{of_.lock_};
    of_.over_.wait(held, [&] { return of_.now_.insert(word_).second; });
}

Turns::Turn::~Turn() {
    if (word_.empty()) return;
    {
        const std::scoped_lock held{of_.lock_};
        of_.now_.erase(word_);
    }
    of_.over_.notify_all();
}

Answer ask_service(xbus::Node& node, const Home& home, std::string_view name, std::string_view verb, const Json& with, Handles handles, Handles* brought) {
    const auto asked = std::format("{}/{}", name, verb);
    const std::string called {service(name)->called};
    const auto body = body_with_its_flow(with);
    const auto until = Clock::now() + kPatience;
    for (int attempt = 0;; ++attempt, std::this_thread::sleep_for(3ms)) {
        Handles lent;
        for (const auto& h : handles) lent.push_back(Handle::lent(h.value(), h.kind()));
        auto said = node.call_with(asked, body, std::move(lent), kLong);
        if (said) return joined(*said, brought);
        const auto code = said.error().code;
        if ((code != openbus::ErrorCode::gone && code != openbus::ErrorCode::not_found) || (attempt >= 3 && Clock::now() > until))
            return refused(called, said.error().message, std::format("see the end of {}", home.journal().string()));
        if (const auto s = have_service(node, name, kPatience); !s) return refused(called, std::format("cannot be had: {}", s.error().why));
    }
}

namespace {

// It holds copies of every project a run had a branch of: nobody else on this system is to read those, whatever is let where the
// projects are. Who may do so is nothing openkal speaks of, and where a program of the system says it, that is asked, once.
void for_its_person_alone(const Home& home) {
    const auto chmod = os::env::find_executable("chmod");
    if (!chmod) return;    // Windows: a directory in the person's own is theirs
    os::process::spawn_options how {.program = chmod->string(), .args = {"700", home.root.string()}};
    static_cast<void>(os::process::run(how, os::process::bounds{.hard = 5s}));
}

// The last that luban-init wrote of its own end, of what was written after `from`.
std::string why_it_ended(const Home& home, std::uintmax_t from) {
    std::ifstream in {home.journal(), std::ios::binary};
    in.seekg(static_cast<std::streamoff>(from));
    std::string out;
    for (std::string line; std::getline(in, line);)
        if (const auto one = read_json(line); one.is_object() && one.value("what", std::string{}) == "luban-init ended") out = one.value("why", std::string{});
    return out;
}

// Until the bus of a home is met; luban-init is started for it, and again if it went at that moment.
std::expected<void, Problems> met(const Home& home) {
    const auto at = name_in(home.bus());
    if (xbus::RawConnection::connect(at)) return {};
    // luban-init would fail at the same, and nobody hears it.
    if (const auto held = os::file::open(home.held(), {.write = true, .create = true}); !held)
        return refused("luban's directory", std::format("{} cannot be written: {}", home.held().string(), held.error().message()),
                       held.error().code == os::errc::permission ? std::format("what `sudo luban` made there is root's: make {} yours again, with all in it", home.root.string()) : std::string{});
    std::error_code none;
    const auto      from = std::filesystem::exists(home.journal(), none) ? std::filesystem::file_size(home.journal(), none) : 0;
    std::string     why;
    for (const auto until = Clock::now() + kPatience; Clock::now() < until;) {
        if (const auto s = start_services(home); !s) return refused("luban-init", std::format("cannot be started: {}", s.error()));
        for (const auto again = Clock::now() + 3s; Clock::now() < again; std::this_thread::sleep_for(2ms))
            if (xbus::RawConnection::connect(at)) return {};
        // It wrote down why it ended. Where that is the same once more, a third will end so too.
        const auto said = why_it_ended(home, from);
        if (!said.empty() && said == why) break;
        why = said;
    }
    return refused("the bus", why.empty() ? "nobody answers" : why, std::format("see the end of {}", home.journal().string()));
}

}  // namespace

std::expected<Outside, Problems> Outside::manager(const Home& home, xbus::NodeOptions options) {
    Outside out;
    out.home_   = home;
    out.prefix_ = "runs/";
    std::error_code ec;
    const bool there = std::filesystem::exists(home.root, ec);
    std::filesystem::create_directories(home.bus(), ec);
    if (ec) return refused("luban's directory", std::format("{} cannot be made: {}", home.bus().string(), ec.message()));
    if (!there) for_its_person_alone(home);
    options.router    = name_in(home.bus());
    options.telemetry = false;
    options.patient   = true;
    if (options.name.empty()) options.name = "luban";
    if (auto m = met(home); !m) return std::unexpected(std::move(m.error()));
    auto node = xbus::Node::connect(std::move(options));
    if (!node) return refused("the bus", node.error());
    out.node_ = std::move(*node);
    if (const auto a = out.answers(kPatience); !a) return std::unexpected(a.error());

    const auto hello = out.ask("hello");
    if (!hello) return std::unexpected(hello.error());
    const int protocol = hello->value("protocol", 0);
    if (protocol > kProtocol)
        return refused("the manager", "is of a newer luban than this one", "start the newer one, or end every run and try again");
    if (protocol < kProtocol || is_before(hello->value("version", std::string{}), kVersion)) {
        // What runs goes on without them; the next ones find it.
        static_cast<void>(out.node_->call("init/leave", "{}", 10s));
        for (const auto until = Clock::now() + kPatience; xbus::RawConnection::connect(name_in(home.bus())) && Clock::now() < until;) std::this_thread::sleep_for(10ms);
        if (auto m = met(home); !m) return std::unexpected(std::move(m.error()));
        if (const auto a = out.answers(kPatience); !a) return std::unexpected(a.error());
    }
    return out;
}

std::expected<Outside, Problems> Outside::here() {
    if (auto run = of_this_run()) return std::move(*run);
    const auto home = Home::of_this_person();
    if (!home) return refused("luban's directory", home.error());
    return manager(*home);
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
    const auto until = Clock::now() + patience;
    auto        away = Clock::now();
    auto        rest = std::chrono::milliseconds{300};
    std::string why  = "nobody answers";
    while (Clock::now() < until) {
        if (home_ && node_->connected()) {
            // For a moment at a time: a luban-init that is ending starts nothing, and the bus goes with it.
            const auto had = have_service(*node_, "runs", std::min(1000ms, std::chrono::duration_cast<std::chrono::milliseconds>(until - Clock::now())));
            if (had) return {};
            why = had.error().why;
            if (had.error().fails) break;
        } else if (home_ && Clock::now() - away > rest) {
            static_cast<void>(start_services(*home_));    // nobody else may be there to
            away = Clock::now();
            rest = std::min(rest * 2, std::chrono::milliseconds{3s});
        } else if (node_->connected()) {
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
    const auto body  = body_with_its_flow(with);
    const auto until = Clock::now() + kSettling;
    for (int attempt = 0;; ++attempt, std::this_thread::sleep_for(3ms)) {
        // Lent, so that what is asked can be asked again.
        Handles lent;
        for (const auto& h : handles) lent.push_back(Handle::lent(h.value(), h.kind()));
        auto said = node_->call_with(prefix_ + std::string{verb}, body, std::move(lent), most);
        if (said) return joined(*said, brought);
        const auto code = said.error().code;
        const bool gone = code == openbus::ErrorCode::gone || code == openbus::ErrorCode::not_found;
        if (!gone || (attempt >= 2 && Clock::now() > until)) return refused(home_ ? "the manager" : "the luban outside", said.error().message);
        if (const auto a = answers(kPatience); !a) return std::unexpected(a.error());
    }
}

Answer Outside::wait(std::string_view verb, const Json& with) {
    const auto body = body_with_its_flow(with);
    for (;; std::this_thread::sleep_for(3ms)) {
        const auto said = node_->call(prefix_ + std::string{verb}, body, kLong);
        if (said) return answer_of(*said | std::views::join | std::ranges::to<std::string>());
        const auto code = said.error().code;
        if (code == openbus::ErrorCode::deadline) continue;
        if (code != openbus::ErrorCode::gone && code != openbus::ErrorCode::not_found)
            return refused(home_ ? "the manager" : "the luban outside", said.error().message);
        if (const auto a = answers(kPatience); !a) return std::unexpected(a.error());
    }
}

}  // namespace luban
