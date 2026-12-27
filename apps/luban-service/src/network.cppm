// luban.service.network: the program that connects to hosts for runs whose environment names them. It is asked by the
// manager alone, which has judged by then; it has the network, and nothing of the runs. What a run is given is the
// end of a connection within this computer: nothing that could be connected to anywhere else. It is started when it
// is needed and ends when it carries nothing. It joins two machines that are on a network with one another as well: each has an end,
// and nothing of this computer is between them but this program.
export module luban.service.network;

import std;
import luban.home;
import luban.ipc.service;

export namespace luban {

std::expected<void, std::string> serve_network(const Home& home, Over& over);

}  // namespace luban

module :private;

import luban.ipc.client;
import luban.provision.proxy;
import luban.ipc.relay;
import luban.xbus.node;
import mcpplibs.os.ipc;
import mcpplibs.tinyhttps;
import openkal.conn;
import openkal.datagram;
import openkal.stream;
import openkal.types;

namespace luban {

namespace {

namespace os = mcpplibs::os;
using namespace std::chrono_literals;
using Clock  = std::chrono::steady_clock;
using Socket = mcpplibs::tinyhttps::Socket;

constexpr auto kIdle = 5s, kConnecting = 30s;

Side side_of(std::shared_ptr<Socket> s) {
    return {.read =
                [s](std::chrono::milliseconds wait) -> std::optional<std::string> {
                    if (!s->wait_readable(static_cast<int>(wait.count()))) return std::nullopt;
                    std::string piece(64 * 1024, '\0');
                    const int n = s->read(piece.data(), static_cast<int>(piece.size()));
                    piece.resize(n > 0 ? static_cast<std::size_t>(n) : 0);
                    return piece;
                },
            .write =
                [s](std::string_view bytes) {
                    while (!bytes.empty()) {
                        const int n = s->write(bytes.data(), static_cast<int>(std::min<std::size_t>(bytes.size(), 1 << 20)));
                        if (n <= 0) return false;
                        bytes.remove_prefix(static_cast<std::size_t>(n));
                    }
                    return true;
                },
            .finish = [] {}};    // the host is told by the end of the connection
}

std::expected<std::shared_ptr<Socket>, std::string> connected(const std::string& host, std::uint16_t port, const std::string& proxy) {
    const int most = static_cast<int>(std::chrono::milliseconds{kConnecting}.count());
    if (proxy.empty()) {
        auto socket = std::make_shared<Socket>();
        if (!socket->connect(host.c_str(), port, most)) return std::unexpected("cannot be connected to");
        return socket;
    }
    auto tunnel = mcpplibs::tinyhttps::proxy_tunnel(mcpplibs::tinyhttps::parse_proxy_url(proxy), host, port, most);
    if (tunnel.proxyTls) return std::unexpected("is behind a proxy that is itself reached by https, which is not provided here");
    if (!tunnel.ok()) return std::unexpected(std::format("cannot be connected to: {}", tunnel.error));
    return std::make_shared<Socket>(std::move(tunnel.socket));
}

using Address = std::vector<unsigned char>;    // four bytes, or sixteen

// Whether that is this computer: a datagram can be received at an address of its own, and at no other.
bool own(Address address) {
    constexpr std::array<unsigned char, 12> kOfIPv4 {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff};
    if (address.size() == 16 && std::ranges::equal(std::span(address).first<12>(), kOfIPv4)) address.erase(address.begin(), address.begin() + 12);
    kal_endpoint at {};
    at.addr_len = static_cast<decltype(at.addr_len)>(address.size());
    std::ranges::copy(address, at.addr);
    const auto opened = kal::datagram::open(at);
    if (opened.e != kal_ok) return false;
    kal::datagram::close(opened.d);
    return true;
}
std::string written(const Address& a) {
    if (a.size() == 4) return std::format("{}.{}.{}.{}", a[0], a[1], a[2], a[3]);
    std::string out;
    for (std::size_t i = 0; i < a.size(); i += 2) out += std::format("{}{:x}", i ? ":" : "", a[i] << 8 | a[i + 1]);
    return out;
}

// A run's connections are threads and sockets of this program, which carries those of all. A run may have as many as are left: alone
// half of all, and so none has so many that another has none.
class Shares {
public:
    bool takes(RunId run) {
        const std::scoped_lock held{lock_};
        if (const auto it = of_.find(run); (it == of_.end() ? 0 : it->second) >= kAll - all_) return false;
        return ++all_, ++of_[run], true;
    }
    void gives(RunId run) {
        const std::scoped_lock held{lock_};
        --all_;
        if (const auto it = of_.find(run); --it->second == 0) of_.erase(it);
    }

private:
    static constexpr std::size_t kAll = 128;    // the sockets an image has, until its C library is of openkal-musl 0.32.2
    std::mutex                   lock_;
    std::map<RunId, std::size_t> of_;
    std::size_t                  all_ { 0 };
};

// What each run's connections go over, for as long as they do.
class Wires {
public:
    std::shared_ptr<Wire> between(std::initializer_list<RunId> runs, const Json& with) {
        auto wire = std::make_shared<Wire>(std::chrono::milliseconds{with.value("delay", 0)}, std::chrono::seconds{with.value("forgets", 0)});
        const std::scoped_lock held{lock_};
        for (const auto run : runs) {
            std::erase_if(of_, [](const auto& one) { return one.second.expired(); });
            of_.emplace(run, wire);
        }
        return wire;
    }
    // It is not where it was: what it had open leads nowhere.
    void part(RunId run) {
        const std::scoped_lock held{lock_};
        for (const auto [at, end] = of_.equal_range(run); const auto& wire : std::ranges::subrange(at, end) | std::views::values)
            if (const auto there = wire.lock()) there->silent = true;
    }

private:
    std::mutex                                lock_;
    std::multimap<RunId, std::weak_ptr<Wire>> of_;
};

// Two ends within this computer: one is carried here, and the other is the run's alone once it has been sent: its end there is then the
// end of the connection.
struct Ends {
    std::shared_ptr<os::ipc::connection> mine;
    Handle                               theirs;
};
std::optional<Ends> ends() {
    kal_conn mine {}, theirs {};
    if (kal_conn_pair(0, &mine, &theirs) != kal_ok) return std::nullopt;
    const kal_stream stream = kal_stream_of(kal_handle{kal::kind::conn, theirs.h});
    return Ends{std::make_shared<os::ipc::connection>(os::ipc::connection::adopt(mine.h)),
                Handle::part_of(Handle(static_cast<std::intptr_t>(theirs.h), kal::kind::conn), static_cast<std::intptr_t>(stream.h), kal::kind::stream)};
}

struct Counting {
    std::atomic<int>&        n;
    std::atomic<Clock::rep>& last;
    ~Counting() {
        last = Clock::now().time_since_epoch().count();
        --n;
    }
};

}  // namespace

std::expected<void, std::string> serve_network(const Home& home, Over& over) {
    auto met = xbus::Node::connect({.name = "luban-network", .router = name_in(home.bus()), .patient = true});
    if (!met) return std::unexpected(met.error());
    const auto node = std::move(*met);
    std::atomic<int>        carrying {0};
    Shares                  shares;
    Wires                   wires;
    std::atomic<Clock::rep> last {Clock::now().time_since_epoch().count()};
    const auto connect = [&](xbus::Call call) {
        const Counting count {carrying, last};
        const auto refuse = [&](std::string what) { answer_call(call, refused("the network", std::move(what))); };
        const auto with = read_json(call.body());
        if (!with.is_object()) return refuse("was asked something that does not read");
        const auto run = with.value("run", RunId{0});
        if (!shares.takes(run)) return refuse(std::format("has as many connections of run {} open as are left for others", run));
        const std::unique_ptr<void, std::function<void(void*)>> share {&shares, [&shares, run](void*) { shares.gives(run); }};
        const auto host = with.value("host", std::string{}), proxy = with.value("proxy", std::string{});
        auto       to   = host;
        if (with.value("elsewhere", false)) {
            const auto address = Socket::resolve_address(host.c_str());
            if (address.empty() && proxy.empty()) return refuse(std::format("{} has no address", host));
            if (!address.empty() && own(address)) return refuse(std::format("{} is this computer, which is reached where `connect` names it", host));
            if (proxy.empty()) to = written(address);    // what was looked at, and no other of its addresses
        }
        const auto far = connected(to, with.value("port", std::uint16_t{0}), proxy);
        if (!far) return refuse(std::format("{} {}", host, far.error()));
        auto near = ends();
        if (!near) return refuse("has no room for another connection");
        const auto wire = wires.between({run}, with);
        Handles    out;
        out.push_back(std::move(near->theirs));
        answer_call(call, nothing(), std::move(out));
        relay(side_of(near->mine), side_of(*far), *wire);
    };
    // Two machines, each of which is given an end, that of whoever asked first.
    const auto join = [&](xbus::Call call) {
        const Counting count {carrying, last};
        const auto refuse = [&](std::string what) { answer_call(call, refused("the network", std::move(what))); };
        const auto with = read_json(call.body());
        if (!with.is_object()) return refuse("was asked something that does not read");
        const auto run = with.value("run", RunId{0}), to = with.value("to", RunId{0});
        if (!shares.takes(run)) return refuse(std::format("has as many connections of run {} open as are left for others", run));
        const std::unique_ptr<void, std::function<void(void*)>> share {&shares, [&shares, run](void*) { shares.gives(run); }};
        auto one = ends(), other = ends();
        if (!one || !other) return refuse("has no room for another connection");
        const auto wire = wires.between({run, to}, with);
        Handles    out;
        out.push_back(std::move(one->theirs)), out.push_back(std::move(other->theirs));
        answer_call(call, nothing(), std::move(out));
        relay(side_of(one->mine), side_of(other->mine), *wire);
    };
    static_cast<void>(node->offer("network/connect", {}, [&](xbus::Call call) {
        ++carrying;
        std::thread(connect, std::move(call)).detach();
    }));
    static_cast<void>(node->offer("network/join", {}, [&](xbus::Call call) {
        ++carrying;
        std::thread(join, std::move(call)).detach();
    }));
    static_cast<void>(node->offer("network/part", {}, [&](xbus::Call call) {
        if (const auto with = read_json(call.body()); with.is_object()) wires.part(with.value("run", RunId{0}));
        answer_call(call, nothing());
    }));
    static_cast<void>(node->offer("network/hello", {}, [&](xbus::Call call) {
        last = Clock::now().time_since_epoch().count();
        call.reply("{}");
        call.end();
    }));
    // Without a manager for a while there is nobody to connect for.
    for (auto seen = Clock::now(); (Clock::now() - seen < kIdle || carrying > 0) && !over.within(200ms);)
        if (node->connected() && Clock::now().time_since_epoch().count() - last < std::chrono::duration_cast<Clock::duration>(kIdle).count()) seen = Clock::now();
    node->close();
    return {};
}

}  // namespace luban
