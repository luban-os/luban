// luban.service.versions.shared_look: looking through a large directory takes long, and tells everybody who asks at the same
// time the same. It is done once for all of them.
export module luban.service.versions.shared_look;

import std;

export namespace luban {

template <class Found>
class Shared_look {
public:
    // What a look at `what` finds that began after this was asked for: whatever was written before is in it. Whoever asks while
    // one is under way waits for that, and the first of them makes the next for all.
    Found at(const std::string& what, const std::function<Found()>& look) {
        const auto place = [&] {
            const std::scoped_lock held{lock_};
            auto& p = places_[what];
            if (!p) p = std::make_shared<Place>();
            return p;
        }();
        std::unique_lock held{place->lock};
        const auto mine = place->begun + 1;
        place->changed.wait(held, [&] { return place->over >= mine || !place->looking; });
        if (place->over >= mine) return *place->found;
        ++place->begun;
        place->looking = true;
        held.unlock();
        std::optional<Found> found;
        try {
            found = look();
        } catch (...) {    // the next of those who wait looks itself
            held.lock();
            place->looking = false;
            place->changed.notify_all();
            throw;
        }
        held.lock();
        place->looking = false;
        place->over    = place->begun;
        place->found   = found;
        place->changed.notify_all();
        return *std::move(found);
    }

private:
    struct Place {
        std::mutex              lock;
        std::condition_variable changed;
        std::uint64_t           begun { 0 }, over { 0 };    // looks, by their numbers
        bool                    looking { false };
        std::optional<Found>    found;                      // by the last
    };
    std::mutex                                    lock_;
    std::map<std::string, std::shared_ptr<Place>> places_;
};

}  // namespace luban
