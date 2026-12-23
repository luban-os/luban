// luban.run.network: the program that connects to hosts for runs whose environment names them. It is asked by the
// manager alone, which has judged by then; it has the network, and nothing of the runs. What a run is given is the
// end of a connection within this computer: nothing that could be connected to anywhere else. It is started when it
// is needed and ends when it carries nothing.
export module luban.run.network;

import std;
import luban.run.home;
import luban.run.serving;

export namespace luban::run {

std::expected<void, std::string> serve_network(const Home& home, Over& over);

}  // namespace luban::run

module :private;

import luban.run.asking;
import luban.run.proxy;
import luban.run.relay;
import luban.xbus.node;
import mcpplibs.os.ipc;
import mcpplibs.tinyhttps;
import openkal.conn;
import openkal.stream;
import openkal.types;

namespace luban::run {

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
    std::atomic<Clock::rep> last {Clock::now().time_since_epoch().count()};
    const auto connect = [&](xbus::Call call) {
        const Counting count {carrying, last};
        const auto refuse = [&](std::string what) { answer_call(call, refused("the network", std::move(what))); };
        const auto with = Json::parse(call.body(), nullptr, false);
        if (!with.is_object()) return refuse("was asked something that does not read");
        const auto host = with.value("host", std::string{});
        const auto far  = connected(host, with.value("port", std::uint16_t{0}), with.value("proxy", std::string{}));
        if (!far) return refuse(std::format("{} {}", host, far.error()));
        kal_conn mine {}, theirs {};
        if (kal_conn_pair(0, &mine, &theirs) != kal_ok) return refuse("has no room for another connection");
        auto near = std::make_shared<os::ipc::connection>(os::ipc::connection::adopt(mine.h));
        // It is the run's alone once it has been sent: its end there is then the end of the connection.
        const kal_stream stream = kal_stream_of(kal_handle{kal::kind::conn, theirs.h});
        Handles out;
        out.push_back(Handle::part_of(Handle(static_cast<std::intptr_t>(theirs.h), kal::kind::conn), static_cast<std::intptr_t>(stream.h), kal::kind::stream));
        answer_call(call, nothing(), std::move(out));
        relay(side_of(near), side_of(*far));
    };
    static_cast<void>(node->offer("network/connect", {}, [&](xbus::Call call) {
        ++carrying;
        std::thread(connect, std::move(call)).detach();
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

}  // namespace luban::run
