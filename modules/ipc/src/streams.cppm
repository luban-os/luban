// luban.ipc.streams: the streams of this program, lent to one that does its work or carries them on. A terminal may be for
// the programs at it alone, as a console of Windows is: no stream of it reaches another. This program then reads and
// writes it, and the other has a pipe.
export module luban.ipc.streams;

import std;
export import luban.ipc.client;

export namespace luban {

struct Lending {
    bool piped { false };    // in the place of a terminal's they are pipes in any case, for one that only carries them on
    bool input { true };     // else it is given one at its end: what is typed stays for this program
    std::string* gathers { nullptr };    // what it writes on its output is added to this, and shown by nobody
};

class Lent {
public:
    explicit Lent(Lending how = {});
    ~Lent();    // as `over`
    Lent(const Lent&)            = delete;
    Lent& operator=(const Lent&) = delete;

    Handles handles() const;    // lent anew for each question
    // Whoever had them has ended: what they wrote is shown when this returns.
    void over();

private:
    struct State;
    std::shared_ptr<State> state_;
};

// Whether this program is at a terminal that is for the programs at it alone.
bool at_one_of_its_own();

}  // namespace luban

module :private;

import luban.ipc.wire;
import mcpplibs.os.channel;
import openkal.conn;
import openkal.stream;
import openkal.types;

namespace luban {

namespace {

namespace os = mcpplibs::os;

using Streams = std::array<kal_stream, 3>;

Streams own() { return {kal_stdin(), kal_stdout(), kal_stderr()}; }
bool    of_a_terminal(kal_stream s) { return kal::properties(s).has(kal::stream_prop::interactive); }

// Whether a stream reaches another program: a connection carries it, or says that it does not.
bool reaches_another(kal_stream s) {
    kal_conn one {}, other {};
    if (kal_conn_pair(kal::conn::messages_with_handles.bits, &one, &other) != kal_ok) return true;
    kal_handle  handle {kal::kind::stream, s.h};
    char        byte = 0;
    kal_uintptr sent = 0;
    const kal_message with_it {sizeof(kal_message), &byte, 1, &handle, 1};
    const int e = kal_conn_send(one, &with_it, &sent);
    for (const auto end : {one, other}) kal_close(kal_handle{kal::kind::conn, end.h});
    return e != kal_err_not_supported;
}

}  // namespace

struct Lent::State {
    Streams                            streams {own()};
    std::array<os::channel::stream, 3> pipes;    // the ends of whoever has them
    std::vector<std::thread>           showing;
    std::atomic<bool>                  over { false };
};

Lent::Lent(Lending how) : state_(std::make_shared<State>()) {
    for (std::size_t i = 0; i < state_->streams.size(); ++i) {
        auto& s = *state_;
        const auto own  = s.streams[i];
        const bool none = i == 0 && !how.input;
        const bool kept = i == 1 && how.gathers;
        if (!none && !kept && (!of_a_terminal(own) || (!how.piped && reaches_another(own)))) continue;
        auto made = os::channel::stream::pipe();
        if (!made) continue;
        auto& [reads, writes] = *made;
        if (none) s.pipes[i] = std::move(reads);    // which ends where nobody writes: `writes` goes
        else if (i == 0) {
            // Waited for by nobody: a read of a terminal is not taken back everywhere.
            std::thread([state = state_, own, to = std::move(writes)] { pass_on(own, kal_stream{to.handle()}, state->over); }).detach();
            s.pipes[i] = std::move(reads);
        } else if (kept) {
            s.showing.emplace_back([to = how.gathers, from = std::move(reads)]() mutable {
                for (auto some = from.read(); some && !some->empty(); some = from.read()) *to += *some;
            });
            s.pipes[i] = std::move(writes);
        } else {
            s.showing.emplace_back([&s, own, from = std::move(reads)] { pass_on(kal_stream{from.handle()}, own, s.over); });
            s.pipes[i] = std::move(writes);
        }
        s.streams[i] = kal_stream{s.pipes[i].handle()};
    }
}

Lent::~Lent() { over(); }

Handles Lent::handles() const {
    Handles out;
    for (const auto s : state_->streams) out.push_back(Handle::lent(static_cast<std::intptr_t>(s.h), kal::kind::stream));
    return out;
}

void Lent::over() {
    state_->over = true;
    for (auto& end : state_->pipes) end.close();
    for (auto& one : state_->showing) one.join();
    state_->showing.clear();
}

bool at_one_of_its_own() {
    return std::ranges::any_of(own(), [](kal_stream s) { return of_a_terminal(s) && !reaches_another(s); });
}

}  // namespace luban
