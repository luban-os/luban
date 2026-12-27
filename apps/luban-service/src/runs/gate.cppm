// luban.service.runs.gate: how many runs are started at the same time. A start asks much of this computer for a moment: names on
// the bus, a view, a branch, programs. More of them at once than it has processors are all later than one after another.
export module luban.service.runs.gate;

import std;

export namespace luban {

class Gate {
public:
    using Place = std::shared_ptr<void>;    // given back with whoever holds it last

    explicit Gate(unsigned places) : free_(places) {}

    // A place, once there is one, in the order they are asked for. The gate is there for longer than its places.
    Place enter();

private:
    std::mutex              lock_;
    std::condition_variable changed_;
    std::uint64_t           asked_ { 0 }, let_ { 0 };
    unsigned                free_;
};

}  // namespace luban

module :private;

namespace luban {

Gate::Place Gate::enter() {
    std::unique_lock held{lock_};
    const auto mine = asked_++;
    changed_.wait(held, [&] { return let_ == mine && free_ > 0; });
    ++let_;
    --free_;
    changed_.notify_all();    // the next in the row may enter as well
    return {static_cast<void*>(this), [this](void*) {
                {
                    const std::scoped_lock held{lock_};
                    ++free_;
                }
                changed_.notify_all();
            }};
}

}  // namespace luban
