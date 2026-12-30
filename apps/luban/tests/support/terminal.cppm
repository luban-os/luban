// What the cases with a terminal share: one that is made as a run's own is, on the same bus, and a person at it.
export module luban.test.terminal;

import std;
export import luban.test;
export import luban.ipc.terminal;
export import luban.xbus.node;

export namespace testing {

namespace xbus = luban::xbus;

// A terminal with a person at it, who starts one program there.
class Screen {
public:
    Screen(xbus::Node& bus, const luban::Home& home, RunId number, luban::TerminalSize size, const std::vector<std::string>& command)
        : bus_(bus), at_(luban::terminal_of(number)) {
        auto started = luban::start_on_a_terminal(home, luban::terminal_of(number), size, command);
        if (!started) skip(started.error());
        program_ = std::move(*started);
        expect(fatal(eventually([&] { return there(); })));
    }
    // The same with these variables and in this directory: of a person whose home is not this program's.
    Screen(xbus::Node& bus, const luban::Elsewhere& elsewhere, RunId number, luban::TerminalSize size, const std::vector<std::string>& command)
        : bus_(bus), at_(luban::terminal_of(number)) {
        auto started = luban::start_on_a_terminal(elsewhere, luban::terminal_of(number), size, command);
        if (!started) skip(started.error());
        program_ = std::move(*started);
        expect(fatal(eventually([&] { return there(); })));
    }
    // Whether this is shown, after what was waited for before; also with the end of the program there.
    bool shows(std::string_view text, std::chrono::milliseconds most = 15s) {
        return eventually([&] {
            if (const auto piece = way_ ? way_->read(20ms) : std::nullopt) shown_ += piece->bytes;
            else static_cast<void>(there());
            const auto at = shown_.find(text, seen_);
            if (at != shown_.npos) seen_ = at + text.size();
            return at != shown_.npos;
        }, most);
    }
    // Whether the bus this was reached by has ended.
    bool is_cut() {
        return eventually([&] { return static_cast<void>(way_->read(20ms)), way_->ended(); });
    }
    void types(std::string_view keys) {
        expect(eventually([&] { return there() && way_->write(keys); })) << keys;
    }
    // All that is written there until the program has ended.
    const std::string& all() {
        for (const auto until = std::chrono::steady_clock::now() + 60s; !way_->ended() && std::chrono::steady_clock::now() < until;)
            if (const auto piece = way_->read(100ms)) shown_ += piece->bytes;
        expect(way_->ended()) << "it did not end:" << shown_;
        return shown_;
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

struct AtATerminal : Luban {
    fs::path    where = here;       // the directory the person is in
    std::string reads { "en" };    // the language of theirs
    // The first question starts the manager, which is the luban under test and not this program.
    luban::Outside manager {(static_cast<void>(runs(true)), luban::Outside::manager(home).value())};
    mutable RunId last { 100 };    // of this person's own terminals, which are no runs

    Screen at(luban::TerminalSize size, std::vector<std::string> words) const {
        words.insert_range(words.begin(), std::vector<std::string>{home.root.string(), where.string(), reads});
        return {*manager.node(), home, ++last, size, child_command("person", words)};
    }
    // A run they leave going on by itself; its number.
    RunId leaves(std::vector<std::string> program, std::vector<std::string> options = {}) const {
        options.insert_range(options.begin(), std::vector<std::string>{"run", "--detach"});
        options.push_back("--");
        options.append_range(program);
        auto o = how(options);
        o.cwd = where;
        const auto done = os::process::run(o, os::process::bounds{.hard = 60s});
        expect(fatal(done.has_value() && eq(done->status.shell_code(), 0))) << (done ? done->err : "it was not started");
        RunId id = 0;
        std::from_chars(done->out.data(), done->out.data() + done->out.size(), id);
        return id;
    }
};

}  // namespace testing
