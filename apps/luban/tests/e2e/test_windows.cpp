// The windows of a run that has them in memory: whoever started it sees them as pictures and uses them by words, and nothing is on
// anybody's screen. The program is this test program, which has a window of opensal's.
import std;
import luban.test;
import mcpplibs.mtest;
import openkal.stream;
import openkal.types;
import opensal;
import osal.client;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

using Words = std::vector<std::string>;
namespace surface = opensal::surface;

// A window of one colour, which is another once it was pressed. It writes what is typed to its output, and ends when it is closed.
const child kWindow{"window", [](Words) {
    const auto to = osal::client::Surfaces::open();
    if (!to) return std::println("no windows: {}", to.error()), std::fflush(nullptr), 1;
    osal::client::Window window{*to, surface::Open{.title = "one colour", .name = "one-colour", .width = 200, .height = 100}};
    std::uint32_t        colour = 0xff204060;
    bool                 stale  = true;
    while (!(*to)->over()) {
        const auto m = (*to)->wait(200ms);
        if (m) {
            window.hear(*m);
            if (const auto* s = std::get_if<surface::State>(&*m); s && (s->flags & opensal::is::typed_to))
                (*to)->say(surface::Typing{.surface = s->surface, .wanted = true, .width = 1, .height = 16, .purpose = surface::Purpose::lines});
            if (const auto* p = std::get_if<surface::Pointer>(&*m); p && p->does == surface::Does::presses) colour = 0xffc04020, stale = true;
            if (const auto* t = std::get_if<surface::Text>(&*m); t && t->typed) std::println("typed {}", t->text), std::fflush(nullptr);
            if (std::holds_alternative<surface::Asked>(*m)) return 5;
        }
        if (!stale) continue;
        if (const auto canvas = window.next()) {
            for (std::uint32_t y = 0; y < canvas->height; ++y) std::ranges::fill(std::span(canvas->row(y), canvas->width), colour);
            window.show();
            stale = false;
        }
    }
    return 6;
}};

// The colour in the middle of a picture as `luban windows <run> see` writes it: rows that are not packed, eight bits for each of three.
struct Seen {
    std::string bytes;
    bool        is_a_png() const { return bytes.starts_with("\x89PNG\r\n\x1a\n") && bytes.size() > 60; }
    bool operator==(const Seen&) const = default;
};

template <class Who>
struct AtWork : Who {
    RunId   id { 0 };
    process program;
    AtWork() {
        for (const std::string_view like : {"confined", "branch", "direct"})
            write(this->home.environments() / std::format("{}-windows.toml", like), std::format("like = \"{}\"\n[has]\nwindows = \"virtual\"\n", like));
    }
    // Its window is there once this returns.
    void starts(const std::string& in) {
        id      = 0;
        program = this->start({"--in", in}, agent("window", {}), id, this->here);
        const bool there = eventually([&] { return !windows_now().empty() && windows_now().front().value("frames", 0) != 0; }, 20s);
        expect(fatal(there)) << (*this)({"windows", std::to_string(id)}).err << this->how_it_stands();
    }
    Json windows_now() const {
        const auto all = Json::parse((*this)({"windows", std::to_string(id), "--json"}).out, nullptr, false);
        return all.is_object() ? all.value("windows", Json::array()) : Json::array();
    }
    Said does(Words words) const {
        words.insert(words.begin(), {"windows", std::to_string(id)});
        return (*this)(words);
    }
    // What a program of this test's says and does in an environment.
    Said runs_in(const std::string& environment, const Words& program) const {
        Words words {"run", "--in", environment, "--"};
        words.append_range(program);
        return (*this)(words);
    }
    Seen sees() const {
        const auto file = this->scratch->at / "seen.png";
        const auto said = does({"see", file.string()});
        expect(eq(said.status, 0)) << said.err;
        return {read(file)};
    }
    // What a person does with a window, one after another; the program says which end it had by how it ends.
    void uses(const std::string& in, std::string_view title) {
        starts(in);
        const auto all = windows_now();
        expect(fatal(eq(all.size(), 1uz))) << all.dump();
        expect(eq(all[0].value("width", 0), 200) && eq(all[0].value("height", 0), 100)) << all.dump();
        expect(eq(all[0].value("title", std::string{}), title));
        const auto before = sees();
        expect(before.is_a_png() && sees() == before);
        expect(eq(does({"click", "100", "50"}).status, 0));
        expect(eventually([&] { return !(sees() == before); })) << in << ": pressing it changed nothing";
        expect(eq(does({"type", "to whom it concerns"}).status, 0));
        // What cannot be done says so, and leaves the window there.
        const auto none = does({"press", "NoSuchKey"}), other = does({"--window", "9", "close"});
        expect(ne(none.status, 0) && none.err.contains("NoSuchKey") && ne(other.status, 0) && other.err.contains("has no window 9")) << none.err << other.err;
        expect(eq(does({"close"}).status, 0));
        const auto ended = program.wait();
        expect(ended && eq(ended->shell_code(), 5)) << in;
    }
};

}  // namespace

UTest Windows__AreSeenAndUsedByWhoeverStartedTheRun{"Windows.AreSeenAndUsedByWhoeverStartedTheRun", clause{"RUN-WINDOWS"}, [] {
    AtWork<Luban> me;
    me.uses("direct-windows", "one colour");
}};

UTest Windows__SayWhereAProgramIsHeld{"Windows.SayWhereAProgramIsHeld", tag{"confined"}, clause{"RUN-WINDOWS"}, [] {
    AtWork<Person> me;
    me.uses("confined-windows", "[confined-windows] one colour");
    me.uses("branch-windows", "one colour");
}};

UTest Windows__AreNobodyElses{"Windows.AreNobodyElses", tag{"confined"}, clause{"RUN-WINDOWS"}, [] {
    AtWork<Person> me;
    me.starts("confined-windows");
    // A run that somebody else asked for does not see them, whatever it is itself in.
    const auto asked = me.runs_in("confined-windows", agent("raw", {"windows", std::format(R"({{"run":{}}})", me.id)}));
    expect(ne(asked.status, 0) && asked.out.contains("is not there for whoever asks")) << asked.out << asked.err;
    // One that has none says so before anything starts, and one that looks for them is told.
    const auto none = me.runs_in("confined", agent("window", {}));
    expect(ne(none.status, 0) && none.out.contains("no windows")) << none.out << none.err;
}};

UTest Windows__AFileIsChosenForAProgramThatAsks{"Windows.AFileIsChosenForAProgramThatAsks", tag{"confined"}, clause{"RUN-WINDOWS"}, [] {
    AtWork<Person> me;
    write(me.itself / "letters/one.txt", "dear reader\n");
    RunId id = 0;
    auto  asks = me.start({"--in", "confined-windows"}, agent("raw", {"pick", R"({"what":"file","title":"which one"})"}), id, me.here);
    const auto number = std::to_string(id);
    expect(fatal(eventually([&] { return me({"windows", number}).out.contains("which one"); }, 20s))) << me.how_it_stands();
    const auto chosen = me({"windows", number, "choose", (me.itself / "letters/one.txt").string()});
    expect(eq(chosen.status, 0)) << chosen.err;
    const auto ended = asks.wait();
    expect(ended && eq(ended->shell_code(), 0));
    // Where there are no windows nobody is asked.
    const auto none = me.runs_in("confined", agent("raw", {"pick", "{}"}));
    expect(ne(none.status, 0) && none.out.contains("has none of")) << none.out;
}};
