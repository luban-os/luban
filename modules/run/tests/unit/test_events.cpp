// What happens, by its weight.
import std;
import luban.run.events;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {
Event event(Weight weight, std::string kind, std::string place, std::string what = "x") { return {.weight = weight, .kind = std::move(kind), .place = std::move(place), .what = std::move(what)}; }
const auto kAll = [](const Event&) { return true; };
}  // namespace

UTest Events__TheWeightiestIsToldFirst{"Events.TheWeightiestIsToldFirst", tag{"run"}, clause{"RUN-EVENTS"}, [] {
    Events all;
    all.add(event(Weight::later, "run ended", "runs/1", "run 1 ended"));
    all.add(event(Weight::now, "run lost", "runs/2", "run 2 is lost"));
    all.add(event(Weight::soon, "question", "questions/1", "question 1 waits"));
    all.add(event(Weight::later, "run ended", "runs/3", "run 3 ended"));
    const auto seen = all.after(0, kAll);
    expect(fatal(eq(seen.size(), 4uz)));
    expect(eq(seen[0].place, "runs/2") && eq(seen[1].place, "questions/1") && eq(seen[2].place, "runs/3") && eq(seen[3].place, "runs/1"));
    // Only what whoever asks may see, and only what they were not told.
    expect(eq(all.after(0, [](const Event& e) { return e.place == "runs/1"; }).size(), 1uz) && all.after(all.last(), kAll).empty());
}};

UTest Events__TheSameIsOneUntilItIsTold{"Events.TheSameIsOneUntilItIsTold", tag{"run"}, clause{"RUN-EVENTS"}, [] {
    Events all;
    for (int i = 0; i < 3; ++i) all.add(event(i == 1 ? Weight::now : Weight::later, "service failed", "services/bus", "the bus failed"));
    auto seen = all.after(0, kAll);
    expect(fatal(eq(seen.size(), 1uz)));
    expect(eq(seen[0].times, 3u) && seen[0].weight == Weight::now);
    all.told_up_to(all.last());
    all.add(event(Weight::later, "service failed", "services/bus"));
    seen = all.after(0, kAll);
    expect(eq(seen.size(), 2uz) && eq(all.after(all.last() - 1, kAll).front().times, 1u));
}};

UTest Events__NoNumberIsGivenTwice{"Events.NoNumberIsGivenTwice", tag{"run"}, clause{"RUN-EVENTS"}, [] {
    Events next {1000};
    expect(eq(next.last(), 1000u) && next.after(0, kAll).empty());
    next.add(event(Weight::later, "run ended", "runs/1"));
    expect(eq(next.after(1000, kAll).front().id, 1001u));
}};

UTest Events__OneIsReadAsItWasWritten{"Events.OneIsReadAsItWasWritten", tag{"run"}, clause{"RUN-EVENTS"}, [] {
    const Event one {.id = 7, .when = 5, .weight = Weight::soon, .kind = "run failed", .place = "runs/1", .what = "run 1 failed", .times = 2};
    const auto  read = read_event(to_json(one));
    expect(read && eq(read->id, 7u) && read->weight == Weight::soon && eq(read->place, "runs/1") && eq(read->times, 2u) && !read_event(Json{{"weight", "heavy"}}));
    const Snapshot is {.running = 2, .questions = 1, .room = 5u, .whole = 9u, .services = {"bus"}};
    expect(read_snapshot(to_json(is)) == is);
}};

UTest Events__LittleRoomIsLittleOnAnyDisk{"Events.LittleRoomIsLittleOnAnyDisk", tag{"run"}, clause{"RUN-EVENTS"}, [] {
    constexpr std::uint64_t kGiB = 1ull << 30;
    const auto little = [](std::uint64_t room, std::uint64_t whole) { return little_room({.room = room, .whole = whole}); };
    expect(!little(30 * kGiB, 2000 * kGiB) && little(4 * kGiB, 2000 * kGiB));
    expect(!little(4 * kGiB, 16 * kGiB) && little(1 * kGiB, 16 * kGiB));
    expect(!little_room({}));
}};
