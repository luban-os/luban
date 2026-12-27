// luban.service.plugins: parts somebody wrote that work something out of what they are given: two versions of a file made one by what
// it says, and whether what came of a work holds. Each is an image that provides an interface (openkal.plugin), and has nothing
// but what it is handed: no file, no network, so much memory and so much time. Where this system can hold a program to that, each
// is held to it; elsewhere those run that came with luban, in a program of their own, and no other does.
export module luban.service.plugins;

import std;
import luban.home;
import luban.ipc.service;
export import luban.xfs;

export namespace luban {

// For a merge (luban.xfs): whoever knows the file says what comes of the two sides. Which are here is looked for when the first is
// asked about. One that fails is as one that does not know the file.
xfs::Join joined_by_plugins(const Home& home);

// As a service: `work-redo`, whether a result holds by a criterion (openanet 5.4).
std::expected<void, std::string> serve_plugins(const Home& home, Over& over);

}  // namespace luban

module :private;

import luban.home.programs;
import luban.ipc.files;
import luban.journal;
import luban.sha.sha256;
import luban.xbus.node;
import luban.xfs.merging;
import openlifa.openanet.criterion;
import openkal.plugin;

namespace luban {

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
namespace fs      = std::filesystem;
namespace plugin  = openkal::plugin;
namespace merging = luban::xfs::merging;

constexpr std::size_t kMemory = 256 << 20;    // of one plugin's program
constexpr auto        kCall   = 20s;          // of one thing it is asked
constexpr std::size_t kResult = 64 << 20;     // bytes of a result, and of a criterion
constexpr auto        kIdle   = 30s;
constexpr auto        kTick   = 500ms;

fs::path beside_luban() { return fs::path{file_of(Part::service)}.parent_path(); }
bool     came_with_luban(const fs::path& file) { return plain(file.string()).starts_with(plain((beside_luban() / "plugins").string()) + "/"); }

// One is held to what it is given, or it came with luban and has a program of its own; else why it does not run.
template <class I>
std::expected<std::shared_ptr<I>, std::string> opened(const fs::path& file) {
    std::string why;
    for (const auto& how : {plugin::options{.where = plugin::confined, .memory = kMemory, .call = kCall}, plugin::options{.where = plugin::apart, .call = kCall}}) {
        if (how.where == plugin::apart && !came_with_luban(file)) break;
        try {
            return plugin::open<I>(file, how);
        } catch (const std::exception& e) {
            if (why.empty()) why = e.what();
        }
    }
    return std::unexpected(why);
}

// Whether a file is one of those a plugin knows: by its last name, or by how that ends (`*.json`).
bool is_named(std::string_view path, std::string_view name) {
    const auto last = path.substr(path.rfind('/') + 1);
    return name.starts_with('*') ? last.ends_with(name.substr(1)) : last == name;
}

std::vector<std::uint8_t> bytes_of(std::string_view text) { return {text.begin(), text.end()}; }
std::string               text_of(std::span<const std::uint8_t> bytes) { return {bytes.begin(), bytes.end()}; }

struct Joining {
    fs::path                          file;
    std::shared_ptr<merging::Merging> does;
    std::vector<std::string>          names;
};

}  // namespace

xfs::Join joined_by_plugins(const Home& home) {
    struct Here {
        std::mutex                          lock;
        std::optional<std::vector<Joining>> all;
    };
    return [home, here = std::make_shared<Here>()](const xfs::Sides& sides) -> xfs::Joined {
        const auto failed = [&](const fs::path& file, std::string_view why) {
            luban::journal::append(home.journal(), {.kind = luban::journal::Kind::Ops, .ts = {}, .fields = {{"what", "a plugin is not used"}, {"plugin", plain(file.string())}, {"why", why}}});
        };
        const std::scoped_lock held{here->lock};
        if (!here->all) {
            here->all.emplace();
            std::vector<std::string> refused;
            for (const auto& one : plugin::find<merging::Merging>(&refused)) {
                const auto does = opened<merging::Merging>(one.file);
                if (!does) failed(one.file, does.error());
                else try { here->all->push_back({one.file, *does, (*does)->names()}); } catch (const std::exception& e) { failed(one.file, e.what()); }
            }
            for (const auto& why : refused) failed({}, why);
            // One somebody chose knows better than the one that is there for everybody.
            std::ranges::stable_partition(*here->all, [](const Joining& one) { return !came_with_luban(one.file); });
        }
        for (auto it = here->all->begin(); it != here->all->end();) {
            if (std::ranges::none_of(it->names, [&](const std::string& name) { return is_named(sides.path, name); })) { ++it; continue; }
            try {
                const auto made = it->does->join({.path = std::string{sides.path}, .base = bytes_of(sides.base), .ours = bytes_of(sides.ours), .theirs = bytes_of(sides.theirs), .prefer = static_cast<merging::Prefer>(sides.prefer)});
                if (made.how == merging::How::joined) return {.how = xfs::Joins::joined, .text = text_of(made.text)};
                if (made.how == merging::How::clash) return {.how = xfs::Joins::clash, .text = {}};
                ++it;
            } catch (const std::exception& e) {
                failed(it->file, e.what());
                it = here->all->erase(it);    // its program is gone, or may be
            }
        }
        return {};
    };
}

namespace {

std::unexpected<Problems> no(std::string where, std::string what, std::string help = {}) { return std::unexpected(Problems{{std::move(where), std::move(what), std::move(help)}}); }

std::string digest_of(const fs::path& file) {
    sha256::Hasher    out;
    std::ifstream     in {file, std::ios::binary};
    std::vector<char> piece(1 << 18);
    while (in.read(piece.data(), static_cast<std::streamsize>(piece.size())), in.gcount() > 0) out.update(piece.data(), static_cast<std::size_t>(in.gcount()));
    return out.hex_digest();
}

// One that was given for this question alone, in a directory of its own.
struct Brought {
    fs::path in {fs::temp_directory_path() / std::format("luban-plugin-{:08x}{:08x}", std::random_device{}(), std::random_device{}())};
    Brought() { fs::create_directories(in); }
    ~Brought() { std::error_code ignored; fs::remove_all(in, ignored); }
    Brought(const Brought&)            = delete;
    Brought& operator=(const Brought&) = delete;
};

Json told(openanet::Finding found, std::string why, std::string about = {}) {
    constexpr std::string_view kFound[] = {"pass", "fail", "unclear"};
    return {{"found", kFound[std::to_underlying(found)]}, {"why", in_short(why, 500)}, {"about", in_short(about, 500)}};
}

// `criterion`: its digest; `names`: of the files of the result, which come as handles in that order, and the criterion after them
// where it is none of those that are here; `conditions`: as the work has them, a JSON value.
Answer redone(const Json& with, const Handles& handles) {
    const auto digest = with.value("criterion", std::string{});
    const auto names  = with.value("names", std::vector<std::string>{});
    if (names.empty() || handles.size() < names.size()) return no("the result", "is given as files beside the question");
    openanet::Result result;
    std::size_t      size = 0;
    for (std::size_t i = 0; i < names.size(); ++i) {
        const auto text = read_whole(handles[i], kResult - size);
        if (!text) return no(names[i], text.error());
        size += text->size();
        result.files.push_back({names[i], bytes_of(*text)});
    }
    std::optional<Brought> brought;
    fs::path               file;
    if (handles.size() > names.size()) {
        const auto text = read_whole(handles[names.size()], kResult);
        if (!text) return no("the criterion", text.error());
        if (sha256::hex(*text) != digest) return no("the criterion", "is another than the one the work names", std::format("the file whose digest is {}", digest));
        file = brought.emplace().in / (text->starts_with("okb") ? "criterion.okb" : "criterion.okso");
        if (const auto wrote = write_passing(file, *text); !wrote) return no("the criterion", std::format("cannot be written: {}", wrote.error()));
    } else {
        for (const auto& one : plugin::find<openanet::Criterion>())
            if (digest_of(one.file) == digest) file = one.file;
        if (file.empty()) return no("the criterion", "is none of those that are here", std::format("--criterion <file>: the one whose digest is {}", digest));
    }
    const auto does = opened<openanet::Criterion>(file);
    if (!does) return no("the criterion", std::format("does not run here: {}", does.error()));
    try {
        // One that does not find what its own samples are finds nothing.
        const auto holds = (*does)->sample(true), not_so = (*does)->sample(false);
        if ((*does)->judge(holds.result, holds.conditions).found != openanet::Finding::pass || (*does)->judge(not_so.result, not_so.conditions).found == openanet::Finding::pass)
            return told(openanet::Finding::unclear, "the criterion does not find what its own samples are", (*does)->about());
        const auto judged = (*does)->judge(result, with.value("conditions", std::string{"null"}));
        const bool known  = std::to_underlying(judged.found) >= 0 && std::to_underlying(judged.found) <= 2;
        return told(known ? judged.found : openanet::Finding::unclear, judged.why, (*does)->about());
    } catch (const std::exception& e) {
        return told(openanet::Finding::unclear, std::format("the criterion ended: {}", e.what()));
    }
}

}  // namespace

std::expected<void, std::string> serve_plugins(const Home& home, Over& over) {
    auto node = xbus::Node::connect({.name = "luban-plugins", .router = name_in(home.bus()), .patient = true});
    if (!node) return std::unexpected(node.error());
    static std::atomic<int>        attending { 0 };
    static std::atomic<Clock::rep> asked { Clock::now().time_since_epoch().count() };
    static_cast<void>((*node)->offer("plugins/work-redo", {}, [](xbus::Call call) {
        ++attending;
        std::thread([call = std::move(call)]() mutable {
            const auto brought = call.take_handles();
            answer_call(call, answered(call.body(), [&](const Json& with) { return redone(with, brought); }));
            asked = Clock::now().time_since_epoch().count();
            --attending;
        }).detach();
    }));
    static_cast<void>((*node)->offer("plugins/hello", {}, [](xbus::Call call) { answer_call(call, Json{{"protocol", kProtocol}}); }));
    while (!over.within(kTick) && (attending > 0 || Clock::now().time_since_epoch() - Clock::duration{asked.load()} < kIdle)) {}
    for (const auto* name : {"plugins/hello", "plugins/work-redo"}) (*node)->withdraw(name);
    std::this_thread::sleep_for(50ms);
    for (const auto until = Clock::now() + kCall; attending > 0 && Clock::now() < until;) std::this_thread::sleep_for(5ms);
    (*node)->close();
    return {};
}

}  // namespace luban
