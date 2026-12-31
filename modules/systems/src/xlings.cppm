// luban.systems.xlings: xlings, which has the packages, as it is asked here: one interface, a JSON object a line. What it tells
// meanwhile is passed on, and what it answers is data or the reasons why not.
export module luban.systems.xlings;

import std;
export import luban.home.terms;

export namespace luban {

// What is told while something is done that takes its time.
struct Progress {
    enum class Kind : std::uint8_t {
        step,      // what is begun now
        detail,    // how far that is
        note       // something whoever asked should know afterwards
    } kind { Kind::detail };
    std::string text;
    double      part { -1 };          // of that step, 0 to 1; below 0 where it is not known
    bool        counted { false };    // the text says how far that is, in what is counted
    bool        held_up { false };    // nothing goes on, and why: for whoever sees no share as well
};
using Sink = std::function<void(const Progress&)>;

// One answer, read line by line.
class Heard {
public:
    // What there is to tell of this line, if anything.
    std::optional<Progress> line(std::string_view text);

    // The data of that kind, each as an object or a list; one kind may come more than once.
    std::vector<Json>  all(std::string_view kind) const;
    std::optional<Json> last(std::string_view kind) const;
    const Problems&    wrong() const { return wrong_; }
    // The number it ended with; nothing where it was cut off.
    std::optional<int> status() const { return status_; }

private:
    std::vector<std::pair<std::string, Json>> data_;
    Problems                                  wrong_;
    std::optional<int>                        status_;
};

class Xlings {
public:
    // How one is started that finds other names than this program does: by these words before its own, and with that directory as it finds
    // its own there.
    struct Elsewhere {
        std::vector<std::string> before;
        std::string              directory;
    };
    // The one that is installed in this directory. `over`: whoever waits for it wants no more of it.
    explicit Xlings(std::string directory, std::stop_token over = {}, Elsewhere elsewhere = {})
        : directory_(std::move(directory)), over_(std::move(over)), elsewhere_(std::move(elsewhere)) {}

    const std::string& directory() const { return directory_; }
    // Whether it is started so, and what another who starts it does it by: its program with these words.
    bool                     is_elsewhere() const { return !elsewhere_.before.empty(); }
    std::vector<std::string> command(std::vector<std::string> words) const;
    // The same, which goes on to its end whoever waits for it.
    Xlings                   to_its_end() const { return Xlings{directory_, {}, elsewhere_}; }
    std::string        program() const { return directory_ + "/bin/xlings"; }
    bool               there() const;
    std::string        version() const;    // empty where it says none

    std::expected<Heard, Problems> ask(std::string_view capability, const Json& with, const Sink& tell = {}) const;
    // `xlings subos <words>`. `agreed`: whoever it is done for has said yes to what it would ask.
    std::expected<Heard, Problems> subos(const std::vector<std::string>& words, bool agreed = false, const Sink& tell = {}) const;
    // These packages, into that system.
    std::expected<void, Problems>  install(const std::vector<std::string>& packages, const std::string& system, const Sink& tell = {}) const;

private:
    // As it finds its own directory.
    const std::string& own() const { return elsewhere_.directory.empty() ? directory_ : elsewhere_.directory; }

    std::string     directory_;
    std::stop_token over_;
    Elsewhere       elsewhere_;
};

}  // namespace luban

module :private;

import luban.home;
import mcpplibs.os.process;

namespace luban {

namespace os = mcpplibs::os;

namespace {

constexpr auto kQuiet = std::chrono::seconds{5};    // until whoever waits is told that nothing was heard

std::string word(const Json& of, const char* name) {
    const auto it = of.find(name);
    return it != of.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

std::string first_line(std::string text) {
    if (const auto end = text.find('\n'); end != text.npos) text.resize(end);
    return text;
}

// What a program wrote to nobody in particular before it ended, as one line: its first few.
std::string in_one_line(const std::string& text) {
    std::string out;
    int         lines = 0;
    for (const auto part : text | std::views::split('\n')) {
        std::string_view line {part};
        line.remove_prefix(std::min(line.find_first_not_of(" \t\r"), line.size()));
        if (line.empty()) continue;
        out += std::format("{}{}", out.empty() ? "" : "; ", line);
        if (++lines == 3) break;
    }
    return out;
}

// What it says is to be done, by the command that is luban's where there is one.
std::string in_lubans_words(std::string help) {
    help = first_line(std::move(help));
    if (help.starts_with("usage:")) return {};
    for (const auto& [theirs, ours] : {std::pair<std::string_view, std::string_view>{"xlings subos remove ", "luban rm "}, {"xlings subos upgrade ", "luban upgrade "}, {"xlings subos config ", "luban config "}})
        if (const auto at = help.find(theirs); at != help.npos) help.replace(at, theirs.size(), ours);
    return help;
}

double number(const Json& of, const char* name) {
    const auto it = of.find(name);
    return it != of.end() && it->is_number() ? it->get<double>() : 0;
}

// `xim:fish@4.8.1` is `fish` for whoever looks on.
std::string called(std::string name) {
    if (const auto colon = name.rfind(':'); colon != name.npos) name.erase(0, colon + 1);
    if (const auto at = name.find('@'); at != name.npos) name.resize(at);
    return name;
}

// What it is at, `xim:fish@4.8.1 extracting 40%` or `configured xim:fish@4.8.1`, without a second share: that of all of it is told.
std::string at_work(std::string text) {
    if (const auto more = text.find(": ["); more != text.npos) text.resize(more);
    if (text.ends_with('%'))
        if (const auto space = text.rfind(' '); space != text.npos) text.resize(space);
    if (const auto space = text.find(' '); space != text.npos && text.find('@') < space) text = std::format("{} {}", text.substr(space + 1), called(text.substr(0, space)));
    else if (const auto last = text.rfind(' '); last != text.npos && text.find('@', last) != text.npos) text = std::format("{} {}", text.substr(0, last), called(text.substr(last + 1)));
    return text;
}

// Several files that are fetched at once, as one amount. While the size of one of them is not known, neither is that of all.
std::optional<Progress> fetched(const Json& payload) {
    const auto files = payload.is_object() ? payload.find("files") : payload.end();
    if (files == payload.end() || !files->is_array()) return std::nullopt;
    double      had = 0, all = 0;
    std::string names;
    for (const auto& f : *files) {
        if (!f.is_object()) continue;
        had += number(f, "downloadedBytes"), all += number(f, "totalBytes");
        if (f.value("started", false) && !f.value("finished", false)) names += (names.empty() ? "" : ", ") + called(word(f, "name"));
    }
    if (names.empty()) return std::nullopt;
    if (payload.value("sizesReady", Json(true)) == false) all = 0;
    return Progress{.text = std::format("{:.0f}{} MB  fetching {}", had / 1e6, all > had ? std::format(" of {:.0f}", all / 1e6) : "", names), .part = all > 0 ? had / all : -1, .counted = true};
}

// No project is meant, and there is none where it is started.
os::process::spawn_options started(std::vector<std::string> command, const std::string& in, const std::string& own) {
    return {.program = command.front(), .args = {command.begin() + 1, command.end()}, .cwd = in,
            .env = {{"XLINGS_HOME", own}, {"XLINGS_ACTIVE_SUBOS", std::nullopt}, {std::string{kOutside}, std::nullopt}}};
}

}  // namespace

std::optional<Progress> Heard::line(std::string_view text) {
    const auto said = read_json(text);
    if (!said.is_object()) return std::nullopt;
    const auto kind = word(said, "kind");
    if (kind == "result") {
        status_ = static_cast<int>(number(said, "exitCode"));
    } else if (kind == "progress") {
        const auto percent = said.contains("percent") ? number(said, "percent") : -1.0, part = percent > 1 ? percent / 100 : percent;
        return Progress{.text = at_work(first_line(word(said, "message"))), .part = part};
    } else if (kind == "log") {
        const auto level = word(said, "level");
        if (level == "warn" || level == "error") return Progress{.kind = Progress::Kind::note, .text = first_line(word(said, "message"))};
        if (level == "info") return Progress{.text = first_line(word(said, "message"))};
    } else if (kind == "error") {
        if (auto what = first_line(word(said, "message")); !what.empty()) wrong_.push_back({"xlings", std::format("says: {}", what), in_lubans_words(word(said, "hint"))});
    } else if (kind == "data") {
        const auto of = word(said, "dataKind");
        auto payload  = said.value("payload", Json::object());
        if (payload.is_string()) payload = read_json(payload.get<std::string>());
        if (of == "download_progress") return fetched(payload);
        if (of == "passed_over" || of == "installed_only") {
            if (auto what = payload.is_object() ? first_line(word(payload, "message")) : std::string{}; !what.empty()) return Progress{.kind = Progress::Kind::note, .text = std::move(what)};
            return std::nullopt;
        }
        if (!payload.is_discarded()) data_.emplace_back(of, std::move(payload));
    }
    return std::nullopt;
}

std::vector<Json> Heard::all(std::string_view kind) const {
    return data_ | std::views::filter([&](const auto& d) { return d.first == kind; }) | std::views::values | std::ranges::to<std::vector<Json>>();
}

std::optional<Json> Heard::last(std::string_view kind) const {
    auto found = all(kind);
    return found.empty() ? std::nullopt : std::optional{std::move(found.back())};
}

bool Xlings::there() const {
    std::error_code none;
    return std::filesystem::is_regular_file(program(), none);
}

std::vector<std::string> Xlings::command(std::vector<std::string> words) const {
    words.insert(words.begin(), own() + "/bin/xlings");
    words.insert_range(words.begin(), elsewhere_.before);
    return words;
}

std::string Xlings::version() const {
    if (!there()) return {};
    const auto said = os::process::run(started(command({"interface", "--version"}), directory_, own()), os::process::bounds{.hard = std::chrono::seconds{20}});
    const auto json = said ? read_json(said->out) : Json{};
    return json.is_object() ? word(json, "version") : std::string{};
}

std::expected<Heard, Problems> Xlings::ask(std::string_view capability, const Json& with, const Sink& tell) const {
    const auto refuse = [&](std::string where, std::string what, std::string help = {}) { return std::unexpected(Problems{{std::move(where), std::move(what), std::move(help)}}); };
    if (!there()) return refuse("xlings", std::format("is not installed in {}, and systems are made of its packages", directory_), "https://github.com/openxlings/xlings says how");
    auto how = started(command({"interface", std::string{capability}, "--args", with.dump(-1, ' ', false, Json::error_handler_t::replace)}), directory_, own());
    how.in = os::process::stdio::null;
    auto started = os::process::process::spawn(how);
    if (!started) return refuse(program(), started.error().message());

    std::string errors;
    Heard       heard;
    {
        std::jthread listens {[&] {
            for (auto more = started->read_error(); more && !more->empty(); more = started->read_error()) errors += *more;
        }};
        const std::stop_callback ends {over_, [&] { started->terminate(); }};
        // It does one thing at a time in a home, and says to nobody that it waits for another.
        std::mutex                  telling;
        std::condition_variable_any said;
        bool                        spoke = false;
        std::jthread waits {[&](std::stop_token over) {
            std::unique_lock held{telling};
            if (!said.wait_for(held, over, kQuiet, [&] { return spoke; }) && !over.stop_requested() && tell)
                tell({.text = "waiting for xlings, which does one thing at a time: another command of it may be at work here", .held_up = true});
        }};
        std::string pending;
        const auto  take = [&](std::string_view line) {
            const std::scoped_lock held{telling};
            if (!std::exchange(spoke, true)) said.notify_all();
            if (auto told = heard.line(line); told && tell && !told->text.empty()) tell(*told);
        };
        for (auto more = started->read_output(); more && !more->empty(); more = started->read_output()) {
            pending += *more;
            std::size_t from = 0;
            for (auto end = pending.find('\n'); end != pending.npos; from = end + 1, end = pending.find('\n', from)) take(std::string_view{pending}.substr(from, end - from));
            pending.erase(0, from);
        }
        take(pending);
    }
    const auto ended = started->wait();
    if (over_.stop_requested()) return refuse("this", "was ended before it was done");
    if (!heard.status()) return refuse("xlings", std::format("ended without an answer{}{}", errors.empty() ? "" : ": ", in_one_line(errors)), ended ? "" : ended.error().message());
    if (*heard.status() == 0) return heard;
    if (heard.wrong().empty()) return refuse("xlings", std::format("did not do it, and says no more than {}", *heard.status()));
    return std::unexpected(heard.wrong());
}

std::expected<Heard, Problems> Xlings::subos(const std::vector<std::string>& words, bool agreed, const Sink& tell) const {
    Json with {{"argv", words}};
    if (agreed) with["yes"] = true;
    return ask("subos_command", with, tell);
}

std::expected<void, Problems> Xlings::install(const std::vector<std::string>& packages, const std::string& system, const Sink& tell) const {
    return ask("install_packages", {{"targets", packages}, {"subos", system}, {"yes", true}}, tell).transform([](const Heard&) {});
}

}  // namespace luban
