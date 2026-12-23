// luban.run.hosts: the way to the hosts an environment names, for the programs in it: a proxy at its loopback, which
// there is its own. What a program asks of it is answered with a connection that whoever runs the environment gives.
export module luban.run.hosts;

import std;
export import luban.run.proxy;
export import luban.run.relay;

export namespace luban::run {

// The far end of the connection a request is for, or the status and words it is answered with.
using Reach = std::function<std::expected<Side, std::pair<int, std::string>>(const Wanted_host& wanted)>;
// Listens at the loopback, and answers what is asked there with what `reach` gives; the port. What serves it goes
// with this program.
std::expected<std::uint16_t, std::string> hear_hosts(Reach reach);

}  // namespace luban::run

module :private;

import mcpplibs.os.ipc;
import mcpplibs.os.net;

namespace luban::run {

namespace {

namespace os = mcpplibs::os;

void serve(const Reach& reach, std::shared_ptr<os::ipc::connection> near) {
    std::string head;
    std::size_t end = 0;
    while ((end = head.find("\r\n\r\n")) == head.npos) {
        if (head.size() > kLongestHead) return static_cast<void>(near->write(answer_to(431, "the head of the request is too long")));
        const auto piece = near->read();
        if (!piece || piece->empty()) return;
        head += *piece;
    }
    const auto wanted = read_request_head(std::string_view{head}.substr(0, end + 4));
    if (!wanted) return static_cast<void>(near->write(answer_to(wanted.error(), "this is a proxy, and the request names no host it knows how to reach")));

    const auto far = reach(*wanted);
    if (!far) return static_cast<void>(near->write(answer_to(far.error().first, far.error().second)));
    if (wanted->tunnel ? !near->write("HTTP/1.1 200 Connection established\r\n\r\n") : !far->write(wanted->first)) return;
    if (const auto more = std::string_view{head}.substr(end + 4); !more.empty() && !far->write(more)) return;
    relay(side_of(near), *far);
}

}  // namespace

std::expected<std::uint16_t, std::string> hear_hosts(Reach reach) {
    auto heard = os::net::loopback_listener::listen();
    if (!heard) return std::unexpected(heard.error().message());
    const auto port = heard->port();
    std::thread([reach = std::move(reach), at = std::move(*heard)]() mutable {
        for (;;) {
            auto one = at.accept();
            if (!one) return;
            std::thread([&reach, near = std::make_shared<os::ipc::connection>(std::move(*one))]() mutable { serve(reach, std::move(near)); }).detach();
        }
    }).detach();
    return port;
}

}  // namespace luban::run
