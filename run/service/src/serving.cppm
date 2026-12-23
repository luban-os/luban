// luban.run.serving: when a service is to end: whoever started it has gone, or has closed what it reads.
export module luban.run.serving;

import std;

export namespace luban::run {

class Over {
public:
    void say() {
        {
            const std::scoped_lock held{lock_};
            said_ = true;
        }
        changed_.notify_all();
    }
    // Whether it is, after `most` at the latest.
    bool within(std::chrono::milliseconds most) {
        std::unique_lock held{lock_};
        return changed_.wait_for(held, most, [&] { return said_; });
    }

private:
    std::mutex              lock_;
    std::condition_variable changed_;
    bool                    said_ { false };
};

}  // namespace luban::run
