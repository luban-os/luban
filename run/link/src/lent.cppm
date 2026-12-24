// luban.run.lent: the streams of this program, lent to one that does its work or carries them on. A terminal may be for
// the programs at it alone, as a console of Windows is: to any other that has a stream of it, the stream is none. This
// program then reads and writes it, and the other has a pipe.
export module luban.run.lent;

import std;
export import luban.run.asking;

export namespace luban::run {

class Lent {
public:
    // `piped`: in the place of a terminal's they are pipes from the beginning, for one that carries them on.
    explicit Lent(bool piped = false);
    ~Lent();    // as `over`
    Lent(const Lent&)            = delete;
    Lent& operator=(const Lent&) = delete;

    // Lent anew for each question.
    Handles handles() const;
    // A question with them; asked again with pipes where a terminal's are of no use to whoever answers.
    Answer ask(Outside& outside, std::string_view verb, Json with, std::chrono::milliseconds most = std::chrono::seconds{60});
    // Whoever had them has ended: what they wrote is shown when this returns.
    void over();

private:
    struct State;
    std::shared_ptr<State> state_;
};

// For whoever answers: whether what came with the question is what it says of it, and the answer where that is not so.
bool of_use(const Json& with, const Handles& streams);
std::unexpected<Problems> of_no_use();

}  // namespace luban::run

module :private;

import luban.run.wire;
import mcpplibs.os.channel;
import openkal.stream;
import openkal.types;

namespace luban::run {

namespace {

namespace os = mcpplibs::os;

constexpr std::string_view kItsTerminal = "its terminal", kForItsOwn = "is for the programs at it alone";
constexpr const char*      kTerminals   = "terminals";    // in a question: which of the streams are a terminal's

bool of_a_terminal(kal_stream s) { return kal::properties(s).has(kal::stream_prop::interactive); }

}  // namespace

struct Lent::State {
    std::array<kal_stream, 3>          streams {kal_stdin(), kal_stdout(), kal_stderr()};
    std::array<os::channel::stream, 3> pipes;    // the ends of whoever has them
    std::vector<std::thread>           showing;
    std::atomic<bool>                  over { false };

    static void pipe(const std::shared_ptr<State>& s) {
        for (std::size_t i = 0; i < s->streams.size(); ++i) {
            const auto own = s->streams[i];
            if (!of_a_terminal(own)) continue;
            auto made = os::channel::stream::pipe();
            if (!made) continue;
            auto& [reads, writes] = *made;
            if (i == 0) {
                // Waited for by nobody: a read of a terminal is not taken back everywhere.
                std::thread([s, own, to = std::move(writes)] { pass_on(own, kal_stream{to.handle()}, s->over); }).detach();
                s->pipes[i] = std::move(reads);
            } else {
                s->showing.emplace_back([s, own, from = std::move(reads)] { pass_on(kal_stream{from.handle()}, own, s->over); });
                s->pipes[i] = std::move(writes);
            }
            s->streams[i] = kal_stream{s->pipes[i].handle()};
        }
    }
};

Lent::Lent(bool piped) : state_(std::make_shared<State>()) {
    if (piped) State::pipe(state_);
}

Lent::~Lent() { over(); }

Handles Lent::handles() const {
    Handles out;
    for (const auto s : state_->streams) out.push_back(Handle::lent(static_cast<std::intptr_t>(s.h), kal::kind::stream));
    return out;
}

Answer Lent::ask(Outside& outside, std::string_view verb, Json with, std::chrono::milliseconds most) {
    for (bool piped = false;; piped = true) {
        auto terminals = Json::array();
        for (std::size_t i = 0; i < state_->streams.size(); ++i)
            if (of_a_terminal(state_->streams[i])) terminals.push_back(i);
        with[kTerminals] = std::move(terminals);
        auto said = outside.ask(verb, with, handles(), nullptr, most);
        if (said || piped || said.error().size() != 1 || said.error().front().where != kItsTerminal || said.error().front().what != kForItsOwn) return said;
        State::pipe(state_);
    }
}

void Lent::over() {
    state_->over = true;
    for (auto& end : state_->pipes) end.close();
    for (auto& one : state_->showing) one.join();
    state_->showing.clear();
}

bool of_use(const Json& with, const Handles& streams) {
    return std::ranges::all_of(with.value(kTerminals, std::vector<std::size_t>{}), [&](std::size_t i) {
        return i < streams.size() && of_a_terminal(kal_stream{static_cast<std::uintptr_t>(streams[i].value())});
    });
}

std::unexpected<Problems> of_no_use() { return refused(std::string{kItsTerminal}, std::string{kForItsOwn}); }

}  // namespace luban::run
