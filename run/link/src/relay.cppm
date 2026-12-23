// luban.run.relay: bytes carried between two connections, both ways at once, until both have ended.
export module luban.run.relay;

import std;
import mcpplibs.os.ipc;

export namespace luban::run {

// One end, as the relay uses it: read and written from two threads at once.
struct Side {
    std::function<std::optional<std::string>(std::chrono::milliseconds)> read;    // nothing: none came in that time; empty: the end
    std::function<bool(std::string_view)>                                write;
    std::function<void()>                                                finish;    // nothing more is written
};
Side side_of(std::shared_ptr<mcpplibs::os::ipc::connection> connection);

// Returns when both have ended; when one has, and the other says nothing for a while, as well.
void relay(const Side& a, const Side& b);

}  // namespace luban::run

module :private;

namespace luban::run {

namespace {

using namespace std::chrono_literals;

constexpr auto kLook = 1s, kSilence = 30s;

}  // namespace

Side side_of(std::shared_ptr<mcpplibs::os::ipc::connection> c) {
    return {.read =
                [c](std::chrono::milliseconds wait) -> std::optional<std::string> {
                    auto piece = c->read_for(wait);
                    if (!piece) return std::string{};
                    return std::move(*piece);
                },
            .write  = [c](std::string_view bytes) { return c->write(bytes).has_value(); },
            .finish = [c] { c->shutdown_write(); }};
}

void relay(const Side& a, const Side& b) {
    std::atomic<int> ended {0};
    const auto carry = [&](const Side& from, const Side& to) {
        auto heard = std::chrono::steady_clock::now();
        for (;;) {
            const auto piece = from.read(kLook);
            if (!piece) {
                if (ended != 0 && std::chrono::steady_clock::now() - heard > kSilence) break;
                continue;
            }
            if (piece->empty() || !to.write(*piece)) break;
            heard = std::chrono::steady_clock::now();
        }
        ++ended;
        to.finish();
    };
    std::thread back {[&] { carry(b, a); }};
    carry(a, b);
    back.join();
}

}  // namespace luban::run
