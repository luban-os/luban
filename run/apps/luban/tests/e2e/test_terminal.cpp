// A run that goes on by itself has a terminal, which a person comes to and leaves as often as they like. The person's
// own terminal is made here the same way, on the same bus.
import std;
import luban.run.test;
import luban.run.terminal;
import luban.xbus.node;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {

namespace xbus = luban::xbus;
using Words = std::vector<std::string>;

// A terminal with a person at it, who starts one program there.
class Screen {
public:
    Screen(xbus::Node& bus, const run::Home& home, RunId number, run::TerminalSize size, const Words& command)
        : bus_(bus), at_(run::terminal_of(number)) {
        auto started = run::start_on_a_terminal(home, number, size, command);
        if (!started) skip(started.error());
        program_ = std::move(*started);
        expect(fatal(eventually([&] { return there(); })));
    }
    // Whether this is shown, after what was waited for before.
    bool shows(std::string_view text) {
        return eventually([&] {
            if (!there()) return false;
            if (const auto piece = way_->read(20ms)) shown_ += piece->bytes;
            const auto at = shown_.find(text, seen_);
            if (at != shown_.npos) seen_ = at + text.size();
            return at != shown_.npos;
        });
    }
    // Whether the bus this was reached by has ended.
    bool is_cut() {
        return eventually([&] { return static_cast<void>(way_->read(20ms)), way_->ended(); });
    }
    void types(std::string_view keys) {
        expect(eventually([&] { return there() && way_->write(keys); })) << keys;
    }
    int  ends() {
        const auto ended = program_.wait_for(30s);
        return ended && *ended ? (*ended)->shell_code() : -1;
    }
    const std::string& shown() const { return shown_; }

private:
    // The bus may have ended, and another be there: what was shown is then shown again.
    bool there() {
        if (way_ && !way_->ended()) return true;
        auto way = bus_.open(at_);
        if (!way) return false;
        way_.emplace(std::move(*way));
        shown_.clear();
        seen_ = 0;
        return true;
    }

    xbus::Node&                 bus_;
    std::string                 at_;
    process                     program_;
    std::optional<xbus::Stream> way_;
    std::string                 shown_;
    std::size_t                 seen_ { 0 };
};

struct Person : Luban {
    // The first question starts the manager, which is the luban under test and not this program.
    run::Outside manager {(static_cast<void>(runs(true)), run::Outside::manager(home).value())};
    mutable RunId last { 100 };    // of this person's own terminals, which are no runs

    Screen at(run::TerminalSize size, Words words) const {
        words.insert(words.begin(), home.root.string());
        return {*manager.node(), home, ++last, size, child_command("person", words)};
    }
    RunId leaves(Words program) const {
        Words words {"run", "--detach", "--"};
        words.append_range(program);
        const auto said = (*this)(words);
        expect(fatal(eq(said.status, 0))) << said.err;
        RunId id = 0;
        std::from_chars(said.out.data(), said.out.data() + said.out.size(), id);
        return id;
    }
};

}  // namespace

UTest Terminal__APersonComesToARunAndLeavesIt{"Terminal.APersonComesToARunAndLeavesIt", tag{"terminal"}, clause{"RUN-TERMINAL"}, [] {
    const Person me;
    const auto id = me.leaves(agent("talks", {}));
    if (!me.of(id).terminal) skip(me.of(id).notes.front().what);
    const Words attach {"attach", std::to_string(id)};
    {
        auto screen = me.at({70, 20}, attach);
        expect(fatal(screen.shows("at a terminal: true"))) << screen.shown();
        screen.types("one\r");
        expect(screen.shows("<one> 70x20")) << screen.shown();
        // Its own key leaves; the run goes on.
        screen.types("\x1c");
        expect(eq(screen.ends(), 0));
    }
    expect(eq(me.of(id).state, State::running));
    {
        // What was written before is there for whoever comes, at another size, and with another terminal's way to tell keys.
        auto screen = me.at({81, 25}, attach);
        expect(screen.shows("<one> 70x20")) << screen.shown();
        screen.types("two\r");
        expect(screen.shows("<two> 81x25")) << screen.shown();
        // Whoever manages the runs ends, and the way is taken again.
        me.end("program");
        expect(screen.is_cut());
        screen.types("three\r");
        expect(screen.shows("<three> 81x25")) << screen.shown();
        screen.types("end\r");
        expect(eq(screen.ends(), 7)) << screen.shown();
    }
    expect(fatal(ended(me, id)));
    expect(eq(me.of(id).ending->status, 7));
    const auto late = me({"attach", std::to_string(id)});
    expect(ne(late.status, 0) && late.err.contains("has ended")) << late.err;
}};

UTest Terminal__OneThatEndsUnseenIsTold{"Terminal.OneThatEndsUnseenIsTold", tag{"terminal"}, clause{"RUN-TERMINAL"}, [] {
    const Person me;
    const auto id = me.leaves(agent("exit", {"3"}));
    expect(fatal(ended(me, id)));
    expect(eq(me.of(id).ending->how, How::returned) && eq(me.of(id).ending->status, 3));
    // One that was started at a terminal has that one.
    RunId here = 0;
    auto works = me.start({}, agent("count", {(me.here / "counter").string()}), here);
    const auto said = me({"attach", std::to_string(here)});
    expect(ne(said.status, 0) && said.err.contains("no terminal to join")) << said.err;
    expect(eq(me({"stop", std::to_string(here)}).status, 0));
}};
