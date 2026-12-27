// What joins two ends as a network does: it carries all, takes its time, and falls silent without a word.
import std;
import luban.ipc.relay;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace luban;

namespace {

using Clock = std::chrono::steady_clock;

// An end as somebody at it has it: what they say, and what they hear.
struct End {
    std::mutex              lock;
    std::condition_variable changed;
    std::deque<std::string> said;       // an empty one is the end of it
    std::string             heard;
    bool                    told { false };    // that nothing more comes
    Clock::time_point       last {};

    void says(std::string text) {
        const std::scoped_lock held{lock};
        said.push_back(std::move(text));
        changed.notify_all();
    }
    bool hears(std::string_view text, std::chrono::milliseconds most = 5s) {
        std::unique_lock held{lock};
        return changed.wait_for(held, most, [&] { return heard == text; });
    }
    Side side() {
        return {.read = [this](std::chrono::milliseconds wait) -> std::optional<std::string> {
                    std::unique_lock held{lock};
                    if (!changed.wait_for(held, wait, [&] { return !said.empty(); })) return std::nullopt;
                    auto piece = said.front();
                    if (!piece.empty()) said.pop_front();
                    return piece;
                },
                .write = [this](std::string_view bytes) {
                    const std::scoped_lock held{lock};
                    heard += bytes, last = Clock::now();
                    changed.notify_all();
                    return true;
                },
                .finish = [this] {
                    const std::scoped_lock held{lock};
                    told = true;
                }};
    }
};

}  // namespace

UTest Relay__ASlowWireCarriesAllInItsOrder{"Relay.ASlowWireCarriesAllInItsOrder", tag{"run"}, clause{"RUN-NETWORK"}, [] {
    End  a, b;
    Wire wire {.delay = 80ms};
    std::jthread carrying {[&] { relay(a.side(), b.side(), wire); }};
    const auto began = Clock::now();
    std::string all;
    for (int i = 0; i < 100; ++i) a.says(std::format("{} ", i)), all += std::format("{} ", i);
    expect(b.hears(all) && b.last - began >= 80ms && b.last - began < 2s) << b.heard;    // each has its time, and not after the other
    b.says("back");
    expect(a.hears("back"));
    a.says(""), b.says("");
    carrying.join();
    expect(a.told && b.told && eq(b.heard, all));
}};

UTest Relay__OverASilentWireNobodyIsTold{"Relay.OverASilentWireNobodyIsTold", tag{"run"}, clause{"RUN-NETWORK"}, [] {
    End  a, b;
    Wire wire;
    std::jthread carrying {[&] { relay(a.side(), b.side(), wire); }};
    a.says("one");
    expect(b.hears("one"));
    wire.silent = true;
    a.says("two"), b.says("three");
    std::this_thread::sleep_for(50ms);
    a.says("");
    std::this_thread::sleep_for(50ms);
    expect(eq(b.heard, "one") && a.heard.empty() && !b.told && !a.told) << "the other does not hear that it has gone";
    b.says("");
    carrying.join();
    expect(!a.told && !b.told);
}};

UTest Relay__ARouterForgetsWhatIsIdle{"Relay.ARouterForgetsWhatIsIdle", tag{"run"}, clause{"RUN-NETWORK"}, [] {
    End  a, b;
    Wire wire {.forgets = 1s};
    std::jthread carrying {[&] { relay(a.side(), b.side(), wire); }};
    // Whoever says something now and then is remembered.
    for (int i = 0; i < 4; ++i) a.says("."), std::this_thread::sleep_for(400ms);
    expect(b.hears("....") && !wire.silent);
    std::this_thread::sleep_for(2200ms);
    a.says("late");
    expect(!b.hears("....late", 300ms) && wire.silent);
    a.says(""), b.says("");
}};
