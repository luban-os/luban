// luban.cli.move: `luban move 12 study`, a run that goes on at another node of the owner's (luban.service.runs.moving); and the program
// that takes one there, which the service at the other end speaks with: lines of JSON, and files between them.
export module luban.cli.move;

import std;
export import luban.cli.asking;

export namespace luban {

int move(const Typed& t);
// What the other node starts here, over `luban at`: whoever takes a run that comes, whoever gives one that is fetched, and what became of a
// move, which is asked or told.
inline constexpr std::string_view kCome = "__come", kGive = "__give", kMoved = "__moved";
int comes();
int gives(const std::vector<std::string>& words);
int became_of_a_move(const std::vector<std::string>& words);

}  // namespace luban

module :private;

import luban.cli.at;
import luban.cli.visit;
import luban.home;
import luban.ipc.streams;
import openkal.stream;
import openkal.types;

namespace luban {

namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;

constexpr std::uint64_t kLines = 1u << 20;       // bytes of one line

// Whoever a run comes from, or goes to: lines of JSON, and files between them.
class Other {
public:
    std::function<std::string()>          reads;     // some of what they say; empty: its end
    std::function<bool(std::string_view)> writes;

    bool tell(const Json& line) const { return writes(line.dump(-1, ' ', false, Json::error_handler_t::replace) + "\n"); }
    // Nothing at its end.
    std::optional<Json> line() {
        for (;;) {
            if (const auto end = held_.find('\n'); end != held_.npos) {
                auto out = Json::parse(held_.substr(0, end), nullptr, false);
                held_.erase(0, end + 1);
                return out.is_object() ? std::optional{std::move(out)} : std::nullopt;
            }
            if (held_.size() > kLines || !more()) return std::nullopt;
        }
    }
    bool into(const fs::path& file, std::uint64_t bytes) {
        std::ofstream out {file, std::ios::binary | std::ios::trunc};
        while (bytes != 0) {
            if (held_.empty() && !more()) return false;
            const auto n = static_cast<std::size_t>(std::min<std::uint64_t>(bytes, held_.size()));
            if (!out.write(held_.data(), static_cast<std::streamsize>(n))) return false;
            held_.erase(0, n), bytes -= n;
        }
        out.close();
        return out.good();
    }

private:
    bool more() {
        const auto piece = reads();
        held_ += piece;
        return !piece.empty();
    }
    std::string held_;
};

// At the streams of this program.
Other at_these_streams() {
    Other out;
    out.reads = [] {
        std::string piece(1 << 16, '\0');
        piece.resize(static_cast<std::size_t>(std::max<kal_intptr>(kal_stream_read(kal_stdin(), piece.data(), piece.size()), 0)));
        return piece;
    };
    out.writes = [](std::string_view bytes) {
        while (!bytes.empty()) {
            const auto n = kal_stream_write(kal_stdout(), bytes.data(), bytes.size());
            if (n <= 0) return false;
            bytes.remove_prefix(static_cast<std::size_t>(n));
        }
        return true;
    };
    return out;
}
int refuses(const Other& other, const Problems& why) { return other.tell({{"refused", to_json(why)}}), kNo; }

// A run that comes here: what is said of it, its files, and the word that it is this node's. The record it has here then.
Answer takes_one(Outside& outside, Other& other) {
    const auto offer = other.line();
    if (!offer) return refused("the other node", "said nothing that reads");
    if (offer->contains("refused")) return std::unexpected(read_problems((*offer)["refused"]));
    const auto no = [&](Problems why) -> Answer {
        refuses(other, why);
        return std::unexpected(std::move(why));
    };
    const auto takes = outside.ask("move-in", {{"do", "offer"}, {"offer", *offer}}, {}, nullptr, 60s);
    if (!takes) return no(takes.error());
    other.tell(*takes);
    const auto last = other.line();
    if (last && last->contains("refused")) return std::unexpected(read_problems((*last)["refused"]));
    if (!last) return refused("the run", "stays where it was: the way there ended");    // nothing was made here
    const auto home = Home::of_this_person();
    if (!home) return no({{"this node", home.error(), {}}});
    // Its files lie here until each is where it belongs.
    struct Here {
        fs::path at;
        ~Here() {
            std::error_code none;
            fs::remove_all(at, none);
        }
    } const here {home->root / "node" / std::format("moving-{:08x}{:08x}", std::random_device{}(), std::random_device{}())};
    std::error_code ec;
    fs::create_directories(here.at, ec);
    if (ec) return no({{here.at.string(), ec.message(), {}}});
    // That there is room for it is known before any of it comes.
    const auto    room   = fs::space(here.at, ec).available;
    std::uint64_t needed = 0;
    for (const auto& one : last->value("files", Json::array()))
        if (const auto bytes = one.value("bytes", std::uint64_t{0}); ec || bytes > room - needed) return no({{"this node", "has no room for the files of the run", {}}});
        else needed += bytes;
    std::size_t n = 0;
    for (const auto& one : last->value("files", Json::array()))
        if (const auto file = here.at / std::to_string(n++); !other.into(file, one.value("bytes", std::uint64_t{0}))) return no({{file.string(), "did not come as a whole", {}}});
    const auto ready = outside.ask("move-in", {{"do", "ready"}, {"offer", *offer}, {"last", *last}, {"from", here.at.string()}}, {}, nullptr, kLong);
    if (!ready) return no(ready.error());
    other.tell(*ready);
    // By this word it is this node's. Without it, that is asked of the other, or told by it.
    const auto word = other.line();
    const bool goes = word && word->value("go", false);
    const auto begun = outside.ask("move-in", {{"do", goes ? "go" : "left"}, {"offer", *offer}}, {}, nullptr, 3min);
    if (!goes) return word && word->contains("refused") ? std::unexpected(read_problems((*word)["refused"])) : refused("the way there", "ended before it was said who goes on: luban settles that once the two reach each other", "luban ps");
    if (!begun) return no(begun.error());
    other.tell({{"begun", true}});
    auto out = *begun;
    out["stay"] = last->value("stay", Json::array());
    return out;
}

// One is fetched from a node this one reaches, and which may not reach this one.
Answer fetched(Outside& outside, const std::string& from, RunId id, const std::string& here) {
    auto visit = Visit::to(outside, from);
    if (!visit) return std::unexpected(visit.error());
    if (const auto began = visit->ask("start", {{"words", {kGive, std::to_string(id), here}}}, 30s); !began) return began;
    auto out = visit->node().open(there("stream"), "1"), in = visit->node().open(there("stream"), "0");
    if (!out || !in) return refused(from, "is reached no more");
    Other other;
    other.reads = [&] {
        while (!out->ended())
            if (const auto chunk = out->read(200ms)) return std::string{chunk->bytes};
        const auto chunk = out->read(0ms);
        return chunk ? std::string{chunk->bytes} : std::string{};
    };
    other.writes = [&](std::string_view bytes) { return in->write(bytes, 60s); };
    auto done = takes_one(outside, other);
    in->close();
    // What was said last is heard before the way ends: the program there ends by itself then.
    for (const auto until = std::chrono::steady_clock::now() + 10s; !out->ended() && std::chrono::steady_clock::now() < until;) static_cast<void>(out->read(200ms));
    visit->node().close();
    return done;
}

void say_what_stayed(const Json& said) {
    if (const auto stay = words_of(said, "stay"); !stay.empty()) tell("files that hold keys are not brought along: {}", joined_words(stay));
}

}  // namespace

int move(const Typed& t) {
    constexpr std::string_view kNot = "the run did not move";
    const auto& which = t.words.front();
    const auto  colon = which.rfind(':');
    const auto  from  = colon == which.npos ? std::string{} : which.substr(0, colon);
    const auto  id    = number<RunId>(colon == which.npos ? which : which.substr(colon + 1));
    if (!id || (from.empty() && t.words.size() != 2)) return misunderstood("a run and where it is to go on: `luban move 12 study`; or one of another node that is to come here, `luban move study:12`", t.command);
    auto outside = Outside::here();
    if (!outside) return refuse(kNot, outside.error(), t.json());
    const auto node = outside->ask("node");
    if (!node) return refuse(kNot, node.error(), t.json());
    const auto to = node_meant(*node, t.words.size() == 2 ? t.words[1] : "here");
    if (!to) return refuse(kNot, to.error(), t.json());
    const bool comes_here = *to == word(*node, "node");
    if (from.empty() && comes_here) return refuse(kNot, {{std::format("run {}", *id), "is here already", {}}}, t.json());
    if (!from.empty() && comes_here) {
        const auto said = fetched(*outside, from, *id, *to);
        if (!said) return refuse(kNot, said.error(), t.json());
        if (t.json()) return give(*said);
        did("run {} of {} goes on here, as run {}", *id, from, said->value("run", RunId{0}));
        say_what_stayed(*said);
        if (const auto r = read_record(*said)) go_on(next_of(*r));
        return 0;
    }
    // From one other node to another: the first is asked, which knows whether the run can go.
    if (!from.empty()) {
        const auto said = told_there(*outside, from, {"move", std::to_string(*id), *to}, kLong);
        if (!said) return refuse(kNot, said.error(), t.json());
        if (said->contains("why")) return refuse(kNot, read_problems((*said)["why"]), t.json());
        if (t.json()) return give(*said);
        const auto away = said->value("away", Json::object());
        did("run {} of {} goes on at {}, as run {} there", *id, from, word(away, "called"), away.value("run", RunId{0}));
        return 0;
    }
    const auto said = outside->ask("move", {{"run", *id}, {"node", *to}}, {}, nullptr, kLong);
    if (!said) return refuse(kNot, said.error(), t.json());
    if (t.json()) return give(*said);
    const auto away = said->value("away", Json::object());
    const auto called = word(away, "called"), number_there = std::to_string(away.value("run", RunId{0}));
    did("run {} goes on at {}, as run {} there", *id, called, number_there);
    say_what_stayed(*said);
    if (said->contains("not_told")) tell("the way there was lost, and it begins there once {} has heard of it: {}", called, text_of(read_problems((*said)["not_told"])));
    go_on({{"see it there", {"luban", "at", called, "attach", number_there}}, {"have it back", {"luban", "move", std::format("{}:{}", called, number_there)}}});
    return 0;
}

int comes() {
    auto       other   = at_these_streams();
    auto       outside = Outside::here();
    if (!outside) return refuses(other, outside.error());
    return takes_one(*outside, other) ? 0 : kNo;
}

int gives(const std::vector<std::string>& words) {
    const auto other = at_these_streams();
    const auto id    = words.size() == 2 ? number<RunId>(words.front()) : std::nullopt;
    if (!id) return refuses(other, {{"the run", "is not said", {}}});
    auto outside = Outside::here();
    if (!outside) return refuses(other, outside.error());
    Lent       streams;
    const auto said = outside->ask("move", {{"run", *id}, {"node", words.back()}}, streams.handles(), nullptr, kLong);
    streams.over();
    return said ? 0 : refuses(other, said.error());
}

int became_of_a_move(const std::vector<std::string>& words) {
    const auto other = at_these_streams();
    if (words.size() < 2) return refuses(other, {{"the move", "is not said", {}}});
    auto outside = Outside::here();
    if (!outside) return refuses(other, outside.error());
    const auto& way  = words[1];
    const auto  said = words.front() == "asks" ? outside->ask("move-was", {{"run", words.size() == 3 ? number<RunId>(words[2]).value_or(0) : 0}, {"way", way}})
                                               : outside->ask("move-in", {{"do", words.front() == "goes" ? "go" : "stays"}, {"offer", {{"way", way}}}}, {}, nullptr, 3min);
    if (!said) return refuses(other, said.error());
    return other.tell(said->is_object() ? *said : Json::object()), 0;
}

}  // namespace luban
