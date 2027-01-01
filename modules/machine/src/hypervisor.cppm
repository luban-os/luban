// luban.machine.hypervisor: the other end of the connection `mvm serve` is told over (mvm, docs/program.md). It is the
// router of that openbus connection: it welcomes the program, calls what it offers and opens its streams, and
// sends what a machine is made of as handles beside the call.
export module luban.machine.hypervisor;

import std;
export import openkal.types;

export namespace luban {

struct Share {
    std::string tag;
    bool        write { false };
    kal_handle  directory {};
    bool        several { false };    // it has no directory itself: each in it is given while the machine runs (`give`)
};

// What a machine is made of. The handles stay the caller's.
struct Machinery {
    kal_handle         kernel {}, files {}, processors {};    // two files, and a connection to a processors' provider
    std::vector<Share> shares;
    std::optional<kal_handle> disk;    // a file in the form of qcow2, which the machine writes
    std::uint64_t      memory { 0 };
    std::uint32_t      cpus { 1 };
    std::string        command_line;
    std::int64_t       ahead { 0 };    // seconds, its clock is, of this computer's time
    std::string        owner;    // `<uid>:<gid>`: whom the files of the shares are said to be
    std::optional<kal_handle> card;    // the machine has a graphics card, and this is a connection to a provider of it (openhal §11)
    std::optional<kal_handle> display, sound;    // it has a screen with what is typed and pointed with, and a sound card: the same of theirs (§6, §5)
    bool               network { false };    // it has a network card, whose connections are asked for (`Asked`)
    bool               joined { false };     // and is on a network with others: its datagrams are told (`Datagram`)
};

// What a machine asks for while it runs: a connection to a host, by the name its program looked up, or, without one, to a
// provider of graphics cards for one more program of it.
struct Asked {
    std::string   host;
    std::uint16_t port { 0 };
};

// One of the machine's, which it sends to an address, and may to all.
struct Datagram {
    std::uint16_t from_port { 0 };
    std::string   to;
    std::uint16_t port { 0 };
    std::string   bytes;
};

class Hypervisor {
public:
    using Heard = std::function<void(std::string_view)>;
    // What is given for it, away: a connection, or the stream one goes on.
    using Given = std::function<std::expected<kal_handle, std::string>(const Asked& asked)>;

    // `connection`: the end kept of the one `mvm serve` has as its standard input. `console` is what the guest's
    // console says, `control` what comes by its control port, `over` is called once, when there is no machine any
    // more; all three on one thread. `given` is called on threads of its own, several at once, and may still be after this
    // is gone.
    // `sends` is called on the thread that reads, and does not wait.
    Hypervisor(std::uintptr_t connection, Heard console, Heard control, std::function<void()> over, Given given, std::function<void(Datagram)> sends);
    ~Hypervisor();    // closes
    // The connection ends, and `mvm` turns its machine off; nothing more is heard when this returns, and whoever
    // waits to tell the guest something is let go.
    void close();
    Hypervisor(const Hypervisor&)            = delete;
    Hypervisor& operator=(const Hypervisor&) = delete;

    std::expected<void, std::string> start(const Machinery& made_of);
    // To the guest's control port, waiting for room; false where the machine is gone.
    bool tell(std::string_view bytes);
    // A directory for a share that has several, by a name of its own there. The handle stays the caller's.
    std::expected<void, std::string> give(const std::string& share, const std::string& name, kal_handle directory);
    // Somebody comes to the machine: a connection from an address to its `port`, an end of a stream, which stays the caller's; refused
    // where it takes none there. And a datagram, which may be lost.
    std::expected<void, std::string> open(const std::string& from, std::uint16_t port, kal_handle connection);
    void                             datagram(const std::string& from, std::uint16_t from_port, std::uint16_t port, std::string_view bytes);
    std::expected<void, std::string> pause();    // when it returns, no processor of the guest runs
    std::expected<void, std::string> resume();
    bool        over() const;
    std::string reason() const;    // why it is, where that was said

private:
    struct State;
    std::shared_ptr<State> state_;
};

}  // namespace luban

module :private;

import mcpplibs.os.error;
import openbus;
import openkal.conn;

namespace luban {

namespace {

using namespace std::chrono_literals;
using openbus::Fields;
using openbus::Frame;
using openbus::Kind;

constexpr std::size_t   kPiece = 4096, kBeside = 16;    // what every message connection carries at once
constexpr std::uint64_t kRoom = 1u << 20;               // what a stream may send before more is granted
constexpr std::uint32_t kConsole = 2, kControl = 3, kFirstCall = 10;
constexpr auto          kAnswer = 30s;
constexpr int           kAtOnce = 64;    // that a machine asks for and is not answered yet

Frame frame(Kind kind, std::uint32_t channel, std::string payload, openbus::Codec codec = openbus::Codec::fields) {
    Frame f;
    f.kind    = static_cast<std::uint8_t>(kind);
    f.channel = channel;
    f.codec   = static_cast<std::uint16_t>(codec);
    f.payload = std::move(payload);
    return f;
}

std::string not_passed_on(int error) { return mcpplibs::os::from_kal(error, "what is given to the machine's program did not reach it").message(); }

}  // namespace

struct Hypervisor::State : std::enable_shared_from_this<State> {
    ~State() { kal_close(kal_handle{kal::kind::conn, connection.h}); }

    kal_conn              connection {};
    Heard                 console, control;
    std::function<void()> ended;
    Given                 given;
    std::function<void(Datagram)> sends;
    std::thread           reading;

    std::mutex                        sending;
    std::mutex                        lock;    // of what is below
    std::condition_variable           changed;
    bool                              welcomed { false }, over { false };
    std::uint64_t                     window { 0 };    // of the control stream, to the guest
    std::uint32_t                     last { kFirstCall };
    std::map<std::uint32_t, std::optional<std::string>> answers;    // by call: empty, or what was refused
    int                                                 asked { 0 };    // that the machine asks for, and is not answered yet
    std::string                       reason;

    // What the system answered: kal_ok, where all of it went.
    int send(Frame f, std::span<const kal_handle> handles = {}) {
        if (!handles.empty()) f.flags = openbus::flag::descriptors;
        std::string bytes = openbus::encode(f);
        const std::size_t pieces = std::max((bytes.size() + kPiece - 1) / kPiece, (handles.size() + kBeside - 1) / kBeside);
        const std::scoped_lock held{sending};
        std::size_t at = 0;
        for (std::size_t i = 0; i < pieces; ++i) {
            const std::size_t length = (bytes.size() - at + (pieces - i) - 1) / (pieces - i);
            const std::size_t beside = std::min(kBeside, handles.size() - std::min(handles.size(), i * kBeside));
            std::array<kal_handle, kBeside> carried {};
            for (std::size_t k = 0; k < beside; ++k) carried[k] = handles[i * kBeside + k];
            const kal_message out {sizeof(kal_message), bytes.data() + at, length, beside ? carried.data() : nullptr, beside};
            kal_uintptr sent = 0;
            if (const int e = kal_conn_send(connection, &out, &sent); e != kal_ok) return e;
            at += length;
        }
        return kal_ok;
    }

    void grant(std::uint32_t channel, std::size_t bytes) {
        Fields fields;
        fields.add("bytes", static_cast<std::int64_t>(bytes));
        static_cast<void>(send(frame(Kind::credit, channel, fields.encode())));
    }

    void heard(const Frame& f) {
        switch (f.known()) {
            case Kind::hello: {
                Fields fields;
                fields.add("router", "luban");
                static_cast<void>(send(frame(Kind::welcome, f.channel, fields.encode())));
                const std::scoped_lock held{lock};
                welcomed = true;
                break;
            }
            case Kind::stream_data:
                if (f.channel == kConsole) console(f.payload);
                if (f.channel == kControl) control(f.payload);
                grant(f.channel, f.payload.size());
                return;
            case Kind::credit: {
                if (f.channel != kControl) return;
                const auto fields = Fields::decode(f.payload);
                const std::scoped_lock held{lock};
                window += static_cast<std::uint64_t>(std::max<std::int64_t>(fields ? fields->number("bytes") : 0, 0));
                break;
            }
            case Kind::reply_end: {
                const std::scoped_lock held{lock};
                answers[f.channel].emplace();
                break;
            }
            case Kind::error: {
                const auto fields = Fields::decode(f.payload);
                const std::scoped_lock held{lock};
                answers[f.channel] = fields ? fields->value("message", "it was refused") : "it was refused";
                break;
            }
            case Kind::event: {
                const auto envelope = openbus::open_envelope(f.payload);
                if (envelope && envelope->fields.value("path").ends_with("network/datagram")) {
                    const auto& said = envelope->fields;
                    if (sends) sends({static_cast<std::uint16_t>(said.number("from-port")), said.value("to"), static_cast<std::uint16_t>(said.number("port")), std::string{envelope->body}});
                    return;
                }
                if (!envelope || !envelope->fields.value("path").ends_with("machine/ended")) return;
                const std::scoped_lock held{lock};
                reason = std::format("{}: {}", envelope->fields.value("how"), envelope->fields.value("reason"));
                return;
            }
            case Kind::call: {
                const auto envelope = openbus::open_envelope(f.payload);
                const auto path     = envelope ? envelope->fields.value("path") : std::string{};
                const auto body     = envelope ? Fields::decode(envelope->body) : std::nullopt;
                Asked asked;
                if (path.ends_with("network/connect") && body) {
                    asked.host = body->value("host");
                    asked.port = static_cast<std::uint16_t>(body->number("port"));
                } else if (!path.ends_with("card/connect")) return refuse(f.channel, "nothing of that name is given here");
                {
                    const std::scoped_lock held{lock};
                    if (this->asked >= kAtOnce) return refuse(f.channel, "too much is asked for at once");
                    ++this->asked;
                }
                std::thread([self = shared_from_this(), channel = f.channel, asked = std::move(asked)] { self->give(channel, asked); }).detach();
                return;
            }
            case Kind::ping: static_cast<void>(send(frame(Kind::pong, f.channel, {}))); return;
            default: return;
        }
        changed.notify_all();
    }

    // Answers what the machine asks for, which may take a while.
    void give(std::uint32_t channel, const Asked& for_it) {
        const auto one = given(for_it);
        {
            const std::scoped_lock held{lock};
            --asked;
        }
        if (!one) return refuse(channel, one.error());
        const int sent = send(frame(Kind::reply, channel, {}), std::span{&*one, 1});
        kal_close(*one);
        if (sent != kal_ok) return refuse(channel, not_passed_on(sent));
        static_cast<void>(send(frame(Kind::reply_end, channel, {})));
    }
    void refuse(std::uint32_t channel, std::string why) {
        Fields fields;
        fields.add("code", std::string{openbus::name_of(openbus::ErrorCode::denied)}).add("message", std::move(why));
        static_cast<void>(send(frame(Kind::error, channel, fields.encode())));
    }

    void read() {
        openbus::Decoder decoder;
        std::array<char, 65536> bytes;
        std::array<kal_handle, 64> handles;
        for (bool more = true; more;) {
            kal_message in {sizeof(kal_message), bytes.data(), bytes.size(), handles.data(), handles.size()};
            if (kal_conn_recv(connection, &in) != kal_ok || in.len == 0) break;
            for (std::size_t i = 0; i < in.count; ++i) kal_close(handles[i]);    // nothing is asked for
            decoder.feed({bytes.data(), in.len});
            for (;;) {
                auto next = decoder.next();
                if (!next) more = false;
                if (!next || !*next) break;
                heard(**next);
            }
        }
        {
            const std::scoped_lock held{lock};
            over = true;
        }
        changed.notify_all();
        ended();
    }

    std::expected<void, std::string> call(std::string_view path, const Fields& body, std::span<const kal_handle> handles = {}) {
        std::uint32_t channel = 0;
        {
            const std::scoped_lock held{lock};
            channel = ++last;
        }
        Fields envelope;
        envelope.add("path", std::string{path});
        if (const int e = send(frame(Kind::call, channel, openbus::address(envelope, body.encode())), handles); e != kal_ok)
            return std::unexpected(e == kal_err_closed ? std::string{"the machine's program has gone"} : not_passed_on(e));
        std::unique_lock held{lock};
        if (!changed.wait_for(held, kAnswer, [&] { return over || (answers.contains(channel) && answers[channel]); }))
            return std::unexpected("the machine's program does not answer");
        const auto it = answers.find(channel);
        if (it == answers.end() || !it->second) return std::unexpected("the machine's program has gone");
        const auto said = *it->second;
        answers.erase(it);
        if (!said.empty()) return std::unexpected(said);
        return {};
    }

    void open(std::uint32_t channel, std::string_view path) {
        Fields envelope;
        envelope.add("path", std::string{path}).add("credit", std::to_string(kRoom));
        static_cast<void>(send(frame(Kind::stream_open, channel, openbus::address(envelope, {}))));
    }
};

Hypervisor::Hypervisor(std::uintptr_t connection, Heard console, Heard control, std::function<void()> over, Given given, std::function<void(Datagram)> sends)
    : state_(std::make_shared<State>()) {
    state_->connection = kal_conn{connection};
    state_->console    = std::move(console);
    state_->control    = std::move(control);
    state_->ended      = std::move(over);
    state_->given      = std::move(given);
    state_->sends      = std::move(sends);
    state_->reading    = std::thread([s = state_.get()] { s->read(); });
}

Hypervisor::~Hypervisor() { close(); }

void Hypervisor::close() {
    static_cast<void>(kal::conn::shutdown(state_->connection, kal::conn::shut::both));
    if (state_->reading.joinable()) state_->reading.join();
}

std::expected<void, std::string> Hypervisor::start(const Machinery& m) {
    auto& s = *state_;
    {
        std::unique_lock held{s.lock};
        if (!s.changed.wait_for(held, kAnswer, [&] { return s.welcomed || s.over; }) || s.over)
            return std::unexpected("mvm did not start");
    }
    s.open(kConsole, "machine/console");
    s.open(kControl, "machine/control");
    Fields body;
    body.add("memory", std::to_string(m.memory)).add("processors", std::to_string(m.cpus)).add("command-line", m.command_line);
    body.add("initial-files", "1").add("owner", m.owner).add("provider", "1");
    std::vector<kal_handle> handles {m.kernel, m.files};
    for (const auto& share : m.shares) {
        body.add("share", share.several ? share.tag + ":several" : share.write ? share.tag : share.tag + ":ro");
        if (!share.several) handles.push_back(share.directory);
    }
    if (m.disk) {
        body.add("disks", "rw:qcow2");
        handles.push_back(*m.disk);
    }
    handles.push_back(m.processors);
    if (m.card) {
        body.add("card", "1");
        handles.push_back(*m.card);
    }
    if (m.display) {
        body.add("display", "1");
        handles.push_back(*m.display);
    }
    if (m.sound) {
        body.add("sound", "1");
        handles.push_back(*m.sound);
    }
    if (m.network) body.add("network", "1");
    if (m.joined) body.add("datagrams", "1");
    if (m.ahead) body.add("clock", std::to_string(m.ahead));
    return s.call("machine/start", body, handles);
}

std::expected<void, std::string> Hypervisor::give(const std::string& share, const std::string& name, kal_handle directory) {
    Fields body;
    body.add("share", share).add("name", name);
    return state_->call("machine/give", body, std::span{&directory, 1});
}

std::expected<void, std::string> Hypervisor::open(const std::string& from, std::uint16_t port, kal_handle connection) {
    Fields body;
    body.add("from", from).add("port", static_cast<std::int64_t>(port));
    return state_->call("network/open", body, std::span{&connection, 1});
}

void Hypervisor::datagram(const std::string& from, std::uint16_t from_port, std::uint16_t port, std::string_view bytes) {
    Fields envelope;
    envelope.add("path", "network/datagram").add("from", from).add("from-port", static_cast<std::int64_t>(from_port)).add("port", static_cast<std::int64_t>(port));
    static_cast<void>(state_->send(frame(Kind::event, 0, openbus::address(envelope, bytes), openbus::Codec::raw)));
}

bool Hypervisor::tell(std::string_view bytes) {
    auto& s = *state_;
    while (!bytes.empty()) {
        std::size_t n = 0;
        {
            std::unique_lock held{s.lock};
            s.changed.wait(held, [&] { return s.over || s.window > 0; });
            if (s.over) return false;
            n = static_cast<std::size_t>(std::min<std::uint64_t>({s.window, bytes.size(), kPiece - openbus::kHeaderSize}));
            s.window -= n;
        }
        if (s.send(frame(Kind::stream_data, kControl, std::string{bytes.substr(0, n)}, openbus::Codec::raw)) != kal_ok) return false;
        bytes.remove_prefix(n);
    }
    return true;
}

std::expected<void, std::string> Hypervisor::pause() { return state_->call("machine/pause", {}); }
std::expected<void, std::string> Hypervisor::resume() { return state_->call("machine/resume", {}); }

bool Hypervisor::over() const {
    const std::scoped_lock held{state_->lock};
    return state_->over;
}

std::string Hypervisor::reason() const {
    const std::scoped_lock held{state_->lock};
    return state_->reason;
}

}  // namespace luban
