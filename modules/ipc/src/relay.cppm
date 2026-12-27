// luban.ipc.relay: bytes carried between two connections, both ways at once, until both have ended.
export module luban.ipc.relay;

import std;
import mcpplibs.os.ipc;

export namespace luban {

// One end, as the relay uses it: read and written from two threads at once.
struct Side {
    std::function<std::optional<std::string>(std::chrono::milliseconds)> read;    // nothing: none came in that time; empty: the end
    std::function<bool(std::string_view)>                                write;
    std::function<void()>                                                finish;    // nothing more is written
};
Side side_of(std::shared_ptr<mcpplibs::os::ipc::connection> connection);

// What two ends are joined by, as a network is: what crosses it takes `delay`; a router on it forgets a connection nothing passed on
// for `forgets`; and once it is `silent` nothing comes any more and nobody is told, as where a cable was drawn.
struct Wire {
    std::chrono::milliseconds delay { 0 };
    std::chrono::seconds      forgets { 0 };    // 0: never
    std::atomic<bool>         silent { false };
};
// Returns when both have ended; when one has, and the other says nothing for a while, as well.
void relay(const Side& a, const Side& b, Wire& wire);
void relay(const Side& a, const Side& b);

}  // namespace luban

module :private;

namespace luban {

namespace {

using namespace std::chrono_literals;

using Clock = std::chrono::steady_clock;

constexpr std::chrono::seconds kLook = 1s, kSilence = 30s, kPatience = 15min;    // the last: of whoever hears nothing over a silent wire
constexpr std::size_t kUnderWay = 1u << 20;                             // bytes that are on a slow wire at once

// What is on its way over a wire that takes its time, in its order; its end is an empty one.
class Way {
public:
    explicit Way(std::chrono::milliseconds takes) : takes_(takes) {}
    bool put(std::string piece) {    // false where nobody takes any more
        std::unique_lock held{lock_};
        changed_.wait(held, [&] { return size_ < kUnderWay || gone_; });
        size_ += piece.size();
        all_.emplace_back(Clock::now() + takes_, std::move(piece));
        changed_.notify_all();
        return !gone_;
    }
    std::string next() {
        std::unique_lock held{lock_};
        changed_.wait(held, [&] { return !all_.empty(); });
        const auto due = all_.front().first;
        held.unlock();
        std::this_thread::sleep_until(due);
        held.lock();
        auto piece = std::move(all_.front().second);
        all_.pop_front();
        size_ -= piece.size();
        changed_.notify_all();
        return piece;
    }
    void gone() {
        const std::scoped_lock held{lock_};
        gone_ = true;
        changed_.notify_all();
    }

private:
    const std::chrono::milliseconds takes_;
    std::mutex                      lock_;
    std::condition_variable         changed_;
    std::deque<std::pair<Clock::time_point, std::string>> all_;
    std::size_t                     size_ { 0 };
    bool                            gone_ { false };
};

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
    Wire wire;
    relay(a, b, wire);
}

void relay(const Side& a, const Side& b, Wire& wire) {
    std::atomic<int>        ended {0};
    std::atomic<Clock::rep> passed {Clock::now().time_since_epoch().count()};    // either way
    // What is read of `from`, given to `on` until that takes no more; whether whoever is there is told of the end.
    const auto read = [&](const Side& from, const std::function<bool(std::string)>& on) {
        for (auto heard = Clock::now();;) {
            auto       piece = from.read(kLook);
            const auto now   = Clock::now();
            if (wire.forgets.count() && now - Clock::time_point{Clock::duration{passed}} > wire.forgets) wire.silent = true;
            // What is said over a silent wire is said to nobody.
            if (wire.silent) {
                if (piece ? piece->empty() : now - heard > (ended != 0 ? Clock::duration{kSilence} : Clock::duration{kPatience})) return false;
                continue;
            }
            if (!piece) {
                if (ended != 0 && now - heard > kSilence) return true;
                continue;
            }
            if (piece->empty() || !on(std::move(*piece))) return true;
            heard  = Clock::now();
            passed = heard.time_since_epoch().count();
        }
    };
    const auto carry = [&](const Side& from, const Side& to) {
        bool told = false;
        if (wire.delay.count() == 0) {
            told = read(from, [&](std::string piece) { return to.write(piece); });
        } else {
            Way         way {wire.delay};
            std::thread there {[&] {
                for (auto piece = way.next(); !piece.empty(); piece = way.next())
                    if (!wire.silent && !to.write(piece)) return way.gone();
            }};
            told = read(from, [&](std::string piece) { return way.put(std::move(piece)); });
            way.put({});
            there.join();
        }
        ++ended;
        if (told && !wire.silent) to.finish();
    };
    std::thread back {[&] { carry(b, a); }};
    carry(a, b);
    back.join();
}

}  // namespace luban
