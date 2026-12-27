// luban.ipc.service: a service as a program: one of those the program is, by the name luban-init gives it (luban.home.services),
// one at a time for each home, until nothing asks for it any more, or until whoever started it closes its input or is gone.
export module luban.ipc.service;

import std;
export import luban.home;

export namespace luban {

// When it is to end.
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

// For so long, or until it is asked to stop: whoever ends is not waited for by whoever asks for the next one.
void rest(std::stop_token stop, std::chrono::milliseconds most);

struct Serves {
    std::string_view name;
    std::expected<void, std::string> (*serve)(const Home& home, Over& over);    // else why it cannot
    bool alone { true };    // one of it at a time; else it is of one that is, and finds nothing of the home but its own
};
// The status its program ends with.
int serve_one_of(std::span<const Serves> all);

}  // namespace luban

module :private;

import mcpplibs.os.env;
import mcpplibs.os.fs;
import openkal.stream;
import openkal.types;

namespace luban {

void rest(std::stop_token stop, std::chrono::milliseconds most) {
    std::mutex                  none;
    std::condition_variable_any ends;
    std::unique_lock            held{none};
    ends.wait_for(held, stop, most, [] { return false; });
}

int serve_one_of(std::span<const Serves> all) {
    const auto words = mcpplibs::os::env::arguments();
    const auto home  = Home::of_this_person();
    const auto one   = std::ranges::find(all, words.size() == 2 ? std::string_view{words[1]} : std::string_view{}, &Serves::name);
    if (one == all.end() || !home) {
        std::println(std::cerr, "luban: {}", home ? "a service is started by luban-init, with its name" : home.error());
        return 2;
    }
    auto& over = *new Over;    // of a thread that goes with the program
    std::thread([&over] {
        char nothing[64];
        while (kal_stream_read(kal_stdin(), nothing, sizeof nothing) > 0) {}
        over.say();
    }).detach();
    const auto said = [](const std::expected<void, std::string>& served) {
        if (!served) std::println(std::cerr, "{}", served.error());    // the last of what it writes is why: luban-init says so
        return served ? 0 : 1;
    };
    if (!one->alone) return said(one->serve(*home, over));
    // One at a time: another may still put away what it had.
    std::error_code ignored;
    std::filesystem::create_directories(home->bus(), ignored);
    const auto file = home->bus() / std::format("{}.lock", one->name);
    using mcpplibs::os::fs::lock;
    auto alone = lock::acquire(file, lock::kind::exclusive, false);
    for (const auto until = std::chrono::steady_clock::now() + std::chrono::minutes{1}; !alone && std::chrono::steady_clock::now() < until;) {
        if (over.within(std::chrono::milliseconds{20})) return 0;
        alone = lock::acquire(file, lock::kind::exclusive, false);
    }
    return said(alone ? one->serve(*home, over) : std::unexpected(std::format("another one has {}", file.string())));
}

}  // namespace luban
