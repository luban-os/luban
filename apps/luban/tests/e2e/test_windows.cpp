// The windows of a run that has them in memory: whoever started it sees them as pictures and uses them by words, and nothing is on
// anybody's screen. The program is this test program, which has a window of opensal's.
import std;
import luban.test;
import luban.test.desktop;
import luban.test.terminal;
import luban.subos.core;
import mcpplibs.mtest;
import openkal.fs;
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

// Has windows as often as it can.
const child kMany{"many", [](Words) {
    std::vector<std::shared_ptr<osal::client::Surfaces>> all;
    while (all.size() < 40) {
        const auto one = osal::client::Surfaces::open();
        if (!one) return std::println("{} times, and then: {}", all.size(), one.error()), 0;
        all.push_back(*one);
    }
    return 1;
}};

// Has a person choose, by the name of docs/93 alone, and uses what comes back: it can reach nothing of it by a name.
const child kPicks{"picks", [](Words a) {
    auto outside = luban::Outside::of_this_run();
    if (!outside || !*outside) return 99;
    auto said = (*outside)->node()->call_with("desktop/pick", std::format(R"({{"what":"{}","title":"which one","name":"new.txt"}})", a.at(1)), {}, 30s);
    if (!said) return std::println("not answered: {}", said.error().message), 98;
    luban::Handles handles;
    const auto     answer = luban::joined(*said, &handles);
    if (!answer) return std::println("{}", luban::text_of(answer.error())), 1;
    const auto names = answer->value("names", Words{});
    std::println("{} chosen", names.size());
    for (std::size_t i = 0; i < handles.size(); ++i) {
        const auto        number = static_cast<std::uintptr_t>(handles[i].value());
        kal_file          file {number};
        std::array<char, 64> text {};
        if (handles[i].kind() == kal::kind::dir) {
            const std::string_view beneath = "one.txt", new_one = "made.txt";
            if (kal_fs_open(kal_dir{number}, new_one.data(), new_one.size(), (kal::fs::open::write | kal::fs::open::create).bits, &file) == kal_ok) std::println("a directory it can write");
            if (kal_fs_open(kal_dir{number}, beneath.data(), beneath.size(), kal::fs::open::read.bits, &file) != kal_ok) return 3;
        }
        if (a.at(1) == "save") {
            if (a.size() > 2) continue;    // it ends before it has written
            if (kal_fs_write_at(file, "written by it", 13, 0) != 13 || kal_fs_truncate(file, 13) != kal_ok) return 4;
        } else if (const auto n = kal_fs_read_at(file, text.data(), text.size(), 0); n > 0) std::print("{}: {}", names.at(i), std::string_view{text.data(), static_cast<std::size_t>(n)});
    }
    return 0;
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

// A person has them on a desktop for a while, and they are in memory again: the program is the same one all the time.
UTest Windows__AreOnADesktopForAWhile{"Windows.AreOnADesktopForAWhile", clause{"RUN-WINDOWS"}, [] {
    AtWork<Luban> me;
    me.starts("direct-windows");
    const auto    before = me.sees();
    const Desktop desk{me.scratch->at / "d1"}, other{me.scratch->at / "d2"};
    const Words   attach {"windows", std::to_string(me.id), "attach"};
    auto          viewer = shows(me, desk, attach);
    auto          at     = desk.window();
    expect(eq(at.is.title, std::string{"one colour"}) && at.is.width == 200u);
    const auto listed = me({"windows", std::to_string(me.id)});
    expect((listed.out + listed.err).contains("a person has them on a desktop")) << listed.out << listed.err;
    // One who uses them by words is told so, and not that it was done.
    const auto pressed = me.does({"click", "1", "1"});
    expect(ne(pressed.status, 0) && pressed.err.contains("are on a person's desktop")) << pressed.out << pressed.err;
    // What a person does there is done to it.
    const auto was = at.sees();
    expect(at.at->clicks(at.is.surface, 100, 50));
    expect(eventually([&] { return desk.window().sees() != was; })) << "pressing it changed nothing";

    // Whoever comes last has them, and the one before gives up.
    auto second = shows(me, other, attach);
    expect(eq(other.window().is.title, std::string{"one colour"}));
    const auto over = viewer.wait();
    expect(over && eq(over->shell_code(), 0)) << "it has none to show any more";
    expect(desk.empty() && eq(other.windows().size(), 1uz)) << "they are on two desktops";

    // Without anybody they are in memory, as the program has them now.
    second.kill();
    expect(eventually([&] { return me.windows_now().size() == 1 && me.windows_now()[0].value("frames", 0) != 0; }, 20s)) << me.how_it_stands();
    expect(!(me.sees() == before));
    expect(eq(me.does({"close"}).status, 0));
    const auto ended = me.program.wait();
    expect(ended && eq(ended->shell_code(), 5));
}};

// At a terminal it says what is so, and Ctrl-C ends it and nothing else.
UTest Windows__GoBackAtCtrlC{"Windows.GoBackAtCtrlC", tag{"terminal"}, clause{"RUN-WINDOWS"}, [] {
    AtWork<AtATerminal> me;
    me.starts("direct-windows");
    const Desktop desk{me.scratch->at / "desk"};
    auto screen = me.at({100, 20}, {"OPENSAL=" + desk.named, "windows", std::to_string(me.id), "attach"});
    expect(fatal(screen.shows("until this ends (Ctrl-C)", 20s))) << screen.shown();
    expect(eq(desk.window().is.title, std::string{"one colour"}));
    screen.types("\x03");
    expect(eq(screen.ends(), 0));
    expect(desk.empty());
    expect(eventually([&] { return me.windows_now().size() == 1; }, 20s)) << me.how_it_stands();
    expect(eq(me.does({"close"}).status, 0));
    const auto ended = me.program.wait();
    expect(ended && eq(ended->shell_code(), 5));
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

// They are held outside of what a run's memory is bound to.
UTest Windows__AreSoManyAtATime{"Windows.AreSoManyAtATime", clause{"RUN-WINDOWS"}, [] {
    AtWork<Person> person;
    const auto     said = person.runs_in("branch-windows", agent("many", {}));
    expect(eq(said.status, 0) && said.out.contains("16 times") && said.err.contains("which is the most")) << said.out << said.err;
}};

UTest Windows__AFileIsChosenForAProgramThatAsks{"Windows.AFileIsChosenForAProgramThatAsks", tag{"confined"}, clause{"RUN-WINDOWS"}, [] {
    AtWork<Person> me;
    const auto     letters = me.itself / "letters";
    write(letters / "one.txt", "dear reader\n");
    const auto picks = [&](const std::string& what, const Words& chosen, const Words& more = {}) {
        // Its output comes when it ends, and meanwhile it is answered.
        Words how {"x", what};
        how.append_range(more);
        auto told = std::async(std::launch::async, [&] { return me.runs_in("confined-windows", agent("picks", how)); });
        RunId id = 0;
        expect(fatal(eventually([&] {
            for (const auto& [n, r] : me.runs(false)) id = std::max(id, n);
            return id != 0 && me({"windows", std::to_string(id)}).out.contains("which one");
        }, 20s))) << me.how_it_stands();
        Words words {"windows", std::to_string(id), "choose"};
        words.append_range(chosen);
        const auto done = me(words);
        expect(eq(done.status, 0)) << done.err;
        const auto said = told.get();
        expect(eq(said.status, 0)) << said.out << said.err;
        return said.out;
    };
    expect(eq(picks("file", {(letters / "one.txt").string()}), "1 chosen\none.txt: dear reader\n"));
    expect(eq(picks("file", {}), "0 chosen\n"));
    if (!luban::subos::holds_by_place()) expect(eq(picks("directory", {letters.string()}), "1 chosen\nletters: dear reader\n")) << "to be read, and no more";
    else {    // a program is held by where a file lies: a directory that comes later is none it was given
        const auto none = me.runs_in("confined-windows", agent("picks", {"x", "directory"}));
        expect(ne(none.status, 0) && none.out.contains("cannot be used by a program that is held")) << none.out;
    }
    expect(eq(picks("save", {(letters / "new.txt").string()}), "1 chosen\n") && eq(read(letters / "new.txt"), "written by it"));
    // One that is there keeps what it holds until the program writes.
    write(letters / "old.txt", "a letter that was there before");
    expect(eq(picks("save", {(letters / "old.txt").string()}, {"leaves"}), "1 chosen\n") && eq(read(letters / "old.txt"), "a letter that was there before"));
    expect(eq(picks("save", {(letters / "old.txt").string()}), "1 chosen\n") && eq(read(letters / "old.txt"), "written by it"));
    // Where there are no windows nobody is asked.
    const auto none = me.runs_in("confined", agent("picks", {"x", "file"}));
    expect(ne(none.status, 0) && none.out.contains("has none of")) << none.out;
}};
