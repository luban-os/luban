// luban.service.versions.shared_look: many who ask at once are told by one look, which began after each of them asked.
import std;
import luban.service.versions.shared_look;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;

UTest Look__ServesAllWhoAskedBeforeItBegan{"Look.ServesAllWhoAskedBeforeItBegan", clause{"RUN-VERSIONS"}, [] {
    luban::Shared_look<int> looks;
    std::atomic<int>        made { 0 }, asking { 0 };
    std::latch              first { 1 };
    std::atomic<bool>       go { false };
    const auto look = [&] {
        if (++made == 1) first.count_down();
        go.wait(false);
        return made.load();
    };
    std::vector<int>          found(20);
    std::vector<std::jthread> all;
    all.emplace_back([&] { found[0] = looks.at("here", look); });
    first.wait();
    // These ask while the first look is under way: what they wrote before may not be in it.
    for (std::size_t i = 1; i < found.size(); ++i) all.emplace_back([&, i] { ++asking; found[i] = looks.at("here", look); });
    while (asking < 19) std::this_thread::yield();
    std::this_thread::sleep_for(100ms);
    go = true;
    go.notify_all();
    all.clear();
    expect(eq(found[0], 1) and eq(made.load(), 2));
    expect(std::ranges::all_of(found | std::views::drop(1), [](int f) { return f == 2; }));
}};

UTest Look__SeesWhatWasThereWhenItWasAskedFor{"Look.SeesWhatWasThereWhenItWasAskedFor", clause{"RUN-VERSIONS"}, [] {
    luban::Shared_look<int> looks;
    std::atomic<int>        written { 0 };
    std::atomic<int>        old { 0 };
    std::vector<std::jthread> all;
    for (int i = 0; i < 8; ++i)
        all.emplace_back([&] {
            for (int n = 0; n < 200; ++n) {
                const int mine = ++written;
                if (looks.at("here", [&] { const int now = written; std::this_thread::sleep_for(50us); return now; }) < mine) ++old;
            }
        });
    all.clear();
    expect(eq(old.load(), 0));
}};

UTest Look__ThatFailsIsMadeByTheNext{"Look.ThatFailsIsMadeByTheNext", clause{"RUN-VERSIONS"}, [] {
    luban::Shared_look<int> looks;
    expect(throws([&] { static_cast<void>(looks.at("here", []() -> int { throw std::runtime_error("no"); })); }));
    expect(eq(looks.at("here", [] { return 7; }), 7) and eq(looks.at("there", [] { return 8; }), 8));
}};
