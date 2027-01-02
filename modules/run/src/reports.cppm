// luban.run.reports: how a program of a run came to its end, where it did not return. The implementation of openkal beneath a program writes it
// down where whoever started the program names a directory (`KAL_REPORTS`): the reason, and where the program was, from the innermost function
// outwards. Each run has such a directory (`Home::reports`). What is read here was written by the run's programs, so nothing of it is taken for
// more than words. A program that is not of openkal, as the system's own are, leaves nothing.
export module luban.run.reports;

import std;
import luban.run.record;

export namespace luban {

inline constexpr std::string_view kKeepsReports = "KAL_REPORTS";
// What a program is told may be spent for its speed, `performance` or `economy` (openkal, kal_env_resources).
inline constexpr std::string_view kResources = "KAL_RESOURCES";

struct Frame {
    std::string   function;          // as it is written in the program, without its arguments; empty where the program does not name it
    std::string   file;              // the file that holds it, without its directory
    std::uint64_t at { 0 };          // and where in that
    bool operator==(const Frame&) const = default;
};

struct Report {
    enum class Why : std::uint8_t { absent, forbidden, memory, instruction, arithmetic, stack, itself, exception, other } why { Why::other };
    std::string        program;      // the file it was started from, without its directory
    std::vector<Frame> frames;       // of the program, the innermost first: neither what runs it nor how it went about ending
    std::uint32_t      times { 1 };
    std::optional<std::uint64_t> address;         // that it reached for, of `absent`, `forbidden` and `memory`
    std::uint64_t                memory { 0 }, most { 0 };    // bytes that it held then, and ever; 0: not known
    bool operator==(const Report&) const = default;
};

std::optional<Report> report_of(std::string_view text);
// Those there are, what came last first. Several that came by the same way are one.
std::vector<Report>   reports_in(const std::filesystem::path& directory);
// Where it was: a function, or a place in a file.
std::string           named(const Frame& frame);
// The innermost of the program's own, where there is one: what it called of a library is not where its error is looked for.
const Frame&          where(const Report& report);
// In a sentence: which program, where, and why.
std::string           line_of(const Report& report);
// Which problem it is, whatever the run, its arguments and the addresses are: the same print is the same way to the same end. It is what an
// agent knows a problem again by (luban.agentsys.memory).
std::string           problem_of(const Report& report);

// What else is known that leads to the cause: from the runs there were of the same program.
struct Earlier {
    std::vector<RunId>   same;              // that ended in the same way, the latest first
    std::optional<RunId> well;              // the last one of the same command that ended well
    bool                 written { false };    // the program was, since that one
    int                  from { 0 }, to { 0 };    // generations of the packages it had and this one has, where they differ
    bool operator==(const Earlier&) const = default;
};
Json   to_json(const Earlier& earlier);
Earlier read_earlier(const Json& json);

// How the computer was as the run ended; 0: not known.
struct Computer {
    std::uint64_t memory { 0 }, of_memory { 0 };    // that could be had, and that there is
    std::uint64_t room { 0 }, of_room { 0 };        // the same on the disk where luban keeps its files
    bool operator==(const Computer&) const = default;
};
Json   to_json(const Computer& computer);
Computer read_computer(const Json& json);
// So little that it may be why a program failed: less than a twentieth of it, and less than 1 GiB.
bool   is_little(std::uint64_t left, std::uint64_t of);

Json                to_json(const std::vector<Report>& reports);
std::vector<Report> read_reports(const Json& json);

// One problem over all the runs there are.
struct Crashes {
    Report               latest;
    std::vector<RunId>   runs;             // that it was in, the latest first
    std::uint32_t        times { 0 };      // in all of them
    std::int64_t         first { 0 }, last { 0 };    // when
    std::optional<RunId> well;             // that the latest one's command went well after it
    bool operator==(const Crashes&) const = default;
};
// What ended one run, and when it did.
struct Crashed {
    RunId               run { 0 };
    std::int64_t        when { 0 };
    std::vector<Report> reports;
};
// `all`: the latest run first, as the problems are then.
std::vector<Crashes> crashes_of(std::span<const Crashed> all);
Json                 to_json(const std::vector<Crashes>& crashes);
std::vector<Crashes> read_crashes(const Json& json);

}  // namespace luban

module :private;

// Of the C++ runtime that a program is built with.
extern "C" char* __cxa_demangle(const char* name, char* out, std::size_t* length, int* status);

namespace luban {

namespace {

namespace fs = std::filesystem;
using Why = Report::Why;

constexpr std::size_t kMostFiles = 64, kMostBytes = 64 << 10, kMostFrames = 64, kMostName = 200;
// A page: what a null pointer leads to, and the members of what it was to be.
constexpr std::uint64_t kAboutNull = 4096;
constexpr std::array<std::string_view, 9> kWhy {"absent", "forbidden", "memory", "instruction", "arithmetic", "stack", "itself", "exception", "other"};
// As the implementations word it. The first that is found in the line stands.
constexpr std::pair<std::string_view, Why> kSaid[] = {
    {"that is not there", Why::absent}, {"may not make", Why::forbidden}, {"cannot serve", Why::memory}, {"may not execute", Why::instruction},
    {"arithmetic", Why::arithmetic}, {"stack is exhausted", Why::stack}};

std::optional<std::uint64_t> hex(std::string_view text) {
    std::uint64_t n = 0;
    if (!text.starts_with("0x")) return std::nullopt;
    const auto [end, error] = std::from_chars(text.data() + 2, text.data() + text.size(), n, 16);
    return error == std::errc{} && end == text.data() + text.size() ? std::optional{n} : std::nullopt;
}

std::string as_words(std::string_view text) {
    return text.substr(0, kMostName) | std::views::transform([](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7f ? '?' : c; }) | std::ranges::to<std::string>();
}

// `int std::__1::vector<int>::at[abi:v1]<char>(unsigned long) const` is `std::vector<int>::at<char>`. What a template was given is left out where
// that is long, as are the module a name is of and the type of what is answered.
std::string without_arguments(std::string name) {
    for (std::size_t at; (at = name.find("[abi:")) != name.npos;) name.erase(at, name.find(']', at) - at + 1);
    for (const std::string_view inner : {"std::__1::", "std::__2::", "std::__3::"})
        for (std::size_t at; (at = name.find(inner)) != name.npos;) name.replace(at, inner.size(), "std::");
    for (std::size_t at; (at = name.find("> >")) != name.npos;) name.erase(at + 1, 1);
    for (std::size_t at; (at = name.find('@')) != name.npos;) name.erase(at, std::min(name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.", at + 1), name.size()) - at);
    for (std::size_t at; (at = name.find("'lambda'")) != name.npos;) name.replace(at, 8, "lambda");
    // The arguments begin at the parenthesis that belongs to no template's list and is not `(anonymous namespace)`; what is answered ends at the
    // last blank before the name.
    std::string       out, given;    // of a list: what stands in it
    std::size_t       depth = 0;
    const auto        names = [&](std::string_view word) { return std::string_view{out}.ends_with(word); };
    for (std::size_t i = 0; i < name.size(); ++i) {
        const char c = name[i];
        if (c == '<' && !(depth == 0 && (names("operator") || names("operator<")))) {
            if (depth++ == 0) given.clear();
            else given += c;
        } else if (c == '>' && depth > 0 && name[i - 1] != '-') {
            if (--depth > 0) given += c;
            else out += given.size() > 24 ? "<...>" : "<" + given + ">";
        } else if (depth > 0) given += c;
        else if (c == '(' && !out.empty() && !name.substr(i).starts_with("(anonymous") && !names("operator")) break;
        else if (c == '(' && name.substr(i).starts_with("(anonymous namespace)")) out += "(anonymous)", i += 20;
        else if (c == ' ' && !names("operator")) out.clear();
        else out += c;
    }
    return out;
}

std::string readable(std::string_view symbol) {
    int         status = 0;
    const auto  given  = std::string{symbol};
    char* const made   = symbol.starts_with("_Z") ? __cxa_demangle(given.c_str(), nullptr, nullptr, &status) : nullptr;
    auto        out    = made ? without_arguments(made) : given;
    std::free(made);
    if (!made) std::ranges::replace(out, ' ', '_');    // a name is one word: what a program calls itself is read by agents as well, and is no sentence to them
    return as_words(out);
}

// `  #2 0x15710b94b694 /a/directory/app.oke+0x1b693 _Z5worksi+0x43`; one that lies in no file is none.
std::optional<Frame> frame_of(std::string_view line) {
    line = line.substr(std::min(line.find(' '), line.size()));                     // its number
    line = line.substr(std::min(line.find_first_not_of(' '), line.size()));
    const auto address = line.find(' ');
    if (address == line.npos || !hex(line.substr(0, address))) return std::nullopt;
    line.remove_prefix(address + 1);
    // A name of a file may have blanks and plus signs in it: it ends at the first place in it.
    for (auto plus = line.find("+0x"); plus != line.npos; plus = line.find("+0x", plus + 1)) {
        const auto end = std::min(line.find(' ', plus), line.size());
        const auto at  = hex(line.substr(plus + 1, end - plus - 1));
        if (!at) continue;
        const auto file     = line.substr(0, plus);
        const auto symbol   = line.substr(std::min(end + 1, line.size()));
        const auto distance = symbol.rfind("+0x");
        return Frame{.function = readable(symbol.substr(0, distance)), .file = as_words(file.substr(file.find_last_of("/\\") + 1)), .at = *at};
    }
    return std::nullopt;
}

bool is_image(const Frame& f) { return f.file.ends_with(".oke") || f.file.ends_with(".okso"); }

// How a program goes about ending itself: of the C library, and of the C++ runtime.
bool ends_it(const Frame& f) {
    constexpr std::string_view kEnds[] = {"raise", "abort", "__restore_sigs", "__block_all_sigs", "__abort_message", "abort_message", "demangling_terminate_handler", "std::terminate",
                                          "std::__terminate", "__cxa_throw", "__cxa_rethrow", "__cxxabiv1::failed_throw", "pthread_kill", "gsignal", "kal_abort"};
    return std::ranges::contains(kEnds, f.function) || f.function.starts_with("__okm_") || f.function.contains("::__throw_") || f.function.starts_with("__cxxabiv1::__terminate");
}
bool throws(const Frame& f) { return f.function.starts_with("__cxa_") || f.function.contains("::__throw_") || f.function.contains("terminate"); }

// Of a library that a program is made with.
bool is_librarys(const Frame& f) {
    return f.function.starts_with("std::") || f.function.starts_with("__") || f.function.starts_with("operator new");
}

// Of all the frames those that are the program's.
std::vector<Frame> of_the_program(std::vector<Frame> all) {
    // What runs an image is beneath it, and around it where it ends.
    if (const auto first = std::ranges::find_if(all, is_image); first != all.end()) {
        const auto last = std::ranges::find_last_if(all, is_image).begin();
        all = std::vector<Frame>(first, std::next(last));
    }
    if (const auto main = std::ranges::find(all, "main", &Frame::function); main != all.end()) all.erase(std::next(main), all.end());
    return all;
}

}  // namespace

std::string named(const Frame& f) { return f.function.empty() ? std::format("{}+{:#x}", f.file, f.at) : f.function; }

const Frame& where(const Report& r) {
    const auto own = std::ranges::find_if_not(r.frames, is_librarys);
    return own == r.frames.end() ? r.frames.front() : *own;
}

std::optional<Report> report_of(std::string_view text) {
    Report             out;
    std::vector<Frame> all;
    bool               told = false;
    for (const auto part : text | std::views::split('\n')) {
        auto line = std::string_view{part};
        if (line.ends_with('\r')) line.remove_suffix(1);
        if (!line.starts_with("openkal: ")) continue;
        line.remove_prefix(9);
        if (line.starts_with("abort:")) out.why = Why::itself, told = true;
        else if (line.starts_with("fault:")) {
            const auto is = std::ranges::find_if(kSaid, [&](const auto& one) { return line.contains(one.first); });
            out.why = is == std::end(kSaid) ? Why::other : is->second, told = true;
            if (const auto at = line.rfind(" at 0x"); at != line.npos && (out.why == Why::absent || out.why == Why::forbidden || out.why == Why::memory)) out.address = hex(line.substr(at + 4));
            // What lies about null is there for nobody. macOS keeps it taken, with no right to any of it, and says that.
            if (out.why == Why::forbidden && out.address && *out.address < kAboutNull) out.why = Why::absent;
        }
        else if (line.starts_with("memory: ")) {
            const auto number = [](std::string_view text) {
                std::uint64_t n = 0;
                std::from_chars(text.data(), text.data() + text.size(), n);
                return n;
            };
            out.memory = number(line.substr(8));
            if (const auto most = line.find("at most "); most != line.npos) out.most = number(line.substr(most + 8));
        }
        else if (const auto at = line.find_first_not_of(' '); told && at != line.npos && line[at] == '#' && all.size() < kMostFrames)
            if (auto frame = frame_of(line.substr(at))) all.push_back(std::move(*frame));
    }
    out.frames = of_the_program(std::move(all));
    if (!told || out.frames.empty()) return std::nullopt;
    out.program = out.frames.back().file;
    // Of one that ended itself: where it was before it did, and what made it.
    if (const auto last = std::ranges::find_last_if(out.frames, ends_it); out.why == Why::itself && last.size() > 1) {
        const auto own = std::next(last.begin());
        if (std::any_of(out.frames.begin(), own, throws)) out.why = Why::exception;
        out.frames.erase(out.frames.begin(), own);
    }
    return out;
}

std::string line_of(const Report& r) {
    const auto at = named(where(r));
    switch (r.why) {
        case Why::absent: return std::format("{} ended in {}: it reached for memory that is not there.", r.program, at);
        case Why::forbidden: return std::format("{} ended in {}: it reached for memory it may not use.", r.program, at);
        case Why::memory: return std::format("{} ended in {}: its memory could not be read or written there.", r.program, at);
        case Why::instruction: return std::format("{} ended in {}: it came to an instruction it may not execute.", r.program, at);
        case Why::arithmetic: return std::format("{} ended in {}: it divided by zero, or the result did not fit.", r.program, at);
        case Why::stack: return std::format("{} ended in {}: its stack was used up.", r.program, at);
        case Why::itself: return std::format("{} ended itself in {}.", r.program, at);
        case Why::exception: return std::format("{} ended in {}: an exception was thrown there that nothing caught.", r.program, at);
        case Why::other: return std::format("{} ended in {}, at a fault.", r.program, at);
    }
    return {};
}

std::string problem_of(const Report& r) {
    std::uint64_t hash = 14695981039346656037ull;
    const auto    add  = [&](std::string_view text) {
        for (const char c : text) hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ull;
        hash = (hash ^ 0xff) * 1099511628211ull;
    };
    add(kWhy[static_cast<std::size_t>(r.why)]), add(r.program);
    // How often a function called itself is another each time; a place without a name moves with every build.
    for (std::string_view last; const auto& f : r.frames)
        if (const std::string_view name = f.function.empty() ? std::string_view{f.file} : std::string_view{f.function}; name != last) add(last = name);
    return std::format("problem-{:012x}", hash & 0xffff'ffff'ffffull);
}

Json to_json(const Computer& a) {
    Json out = Json::object();
    if (a.of_memory) out["memory"] = a.memory, out["of_memory"] = a.of_memory;
    if (a.of_room) out["room"] = a.room, out["of_room"] = a.of_room;
    return out;
}

Computer read_computer(const Json& j) {
    if (!j.is_object()) return {};
    return {j.value("memory", std::uint64_t{0}), j.value("of_memory", std::uint64_t{0}), j.value("room", std::uint64_t{0}), j.value("of_room", std::uint64_t{0})};
}

bool is_little(std::uint64_t left, std::uint64_t of) { return of != 0 && left < std::min(of / 20, std::uint64_t{1} << 30); }

Json to_json(const Earlier& b) {
    Json out = Json::object();
    if (!b.same.empty()) out["same"] = b.same;
    if (b.well) out["well"] = *b.well;
    if (b.written) out["written"] = true;
    if (b.from != b.to) out["packages"] = {b.from, b.to};
    return out;
}

Earlier read_earlier(const Json& j) {
    Earlier out;
    if (!j.is_object()) return out;
    out.same    = j.value("same", std::vector<RunId>{});
    if (j.contains("well")) out.well = j.value("well", RunId{0});
    out.written = j.value("written", false);
    if (const auto two = j.value("packages", std::vector<int>{}); two.size() == 2) out.from = two[0], out.to = two[1];
    return out;
}

std::vector<Report> reports_in(const fs::path& directory) {
    std::error_code ignored;
    std::vector<std::pair<fs::file_time_type, fs::path>> files;
    for (fs::directory_iterator it{directory, ignored}, end; !ignored && it != end && files.size() < kMostFiles; it.increment(ignored))
        if (it->path().extension() == ".report" && it->symlink_status(ignored).type() == fs::file_type::regular) files.emplace_back(it->last_write_time(ignored), it->path());
    std::ranges::sort(files, std::greater{});
    std::vector<Report> out;
    for (const auto& [when, file] : files) {
        std::string   text(kMostBytes, '\0');
        std::ifstream from{file, std::ios::binary};
        from.read(text.data(), static_cast<std::streamsize>(text.size()));
        text.resize(static_cast<std::size_t>(from.gcount()));
        auto one = report_of(text);
        if (!one) continue;
        if (const auto same = std::ranges::find(out, problem_of(*one), problem_of); same != out.end()) ++same->times;
        else out.push_back(std::move(*one));
    }
    return out;
}

Json to_json(const std::vector<Report>& reports) {
    Json out = Json::array();
    for (const auto& r : reports) {
        Json frames = Json::array();
        for (const auto& f : r.frames) {
            Json one {{"file", f.file}, {"at", f.at}};
            if (!f.function.empty()) one["function"] = f.function;
            frames.push_back(std::move(one));
        }
        Json one {{"program", r.program}, {"why", kWhy[static_cast<std::size_t>(r.why)]}, {"problem", problem_of(r)}, {"times", r.times}, {"frames", std::move(frames)}};
        if (r.address) one["address"] = *r.address;
        if (r.most) one["memory"] = r.memory, one["most"] = r.most;
        out.push_back(std::move(one));
    }
    return out;
}

std::vector<Crashes> crashes_of(std::span<const Crashed> all) {
    std::vector<Crashes> out;
    for (const auto& one : all)
        for (const auto& report : one.reports) {
            auto same = std::ranges::find(out, problem_of(report), [](const Crashes& c) { return problem_of(c.latest); });
            if (same == out.end()) same = out.insert(out.end(), {.latest = report, .last = one.when});
            if (!std::ranges::contains(same->runs, one.run)) same->runs.push_back(one.run);
            same->times += report.times, same->first = one.when;
        }
    return out;
}

Json to_json(const std::vector<Crashes>& crashes) {
    Json out = Json::array();
    for (const auto& c : crashes) {
        auto one = to_json(std::vector{c.latest}).front();
        one["says"] = line_of(c.latest), one["runs"] = c.runs, one["times"] = c.times, one["first"] = c.first, one["last"] = c.last;
        if (c.well) one["well"] = *c.well;
        out.push_back(std::move(one));
    }
    return out;
}

std::vector<Crashes> read_crashes(const Json& json) {
    std::vector<Crashes> out;
    for (const auto& j : json.is_array() ? json : Json::array())
        if (auto latest = read_reports(Json::array({j})); !latest.empty())
            out.push_back({.latest = std::move(latest.front()), .runs = j.value("runs", std::vector<RunId>{}), .times = j.value("times", 1u), .first = j.value("first", std::int64_t{0}), .last = j.value("last", std::int64_t{0}),
                           .well = j.contains("well") ? std::optional{j.value("well", RunId{0})} : std::nullopt});
    return out;
}

std::vector<Report> read_reports(const Json& json) {
    std::vector<Report> out;
    for (const auto& j : json.is_array() ? json : Json::array()) {
        const auto why = j.is_object() ? std::ranges::find(kWhy, j.value("why", std::string{})) : kWhy.end();
        if (why == kWhy.end()) continue;
        Report r {.why = static_cast<Why>(why - kWhy.begin()), .program = j.value("program", std::string{}), .frames = {}, .times = j.value("times", 1u),
                  .address = j.contains("address") ? std::optional{j.value("address", std::uint64_t{0})} : std::nullopt, .memory = j.value("memory", std::uint64_t{0}), .most = j.value("most", std::uint64_t{0})};
        for (const auto& f : j.value("frames", Json::array()))
            if (f.is_object()) r.frames.push_back({f.value("function", std::string{}), f.value("file", std::string{}), f.value("at", std::uint64_t{0})});
        if (!r.frames.empty()) out.push_back(std::move(r));
    }
    return out;
}

}  // namespace luban
