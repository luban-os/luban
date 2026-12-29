// The runs in files: found again by whoever opens them, whole whenever the writer ended.
import std;
import luban.run.table;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
namespace fs = std::filesystem;

namespace {

Home home() { return {plain(temp_dir().string())}; }

Table opened(const Home& at) {
    auto table = Table::open(at);
    expect(fatal(table.has_value())) << (table ? "" : table.error());
    return std::move(*table);
}

RunId added(Table& table, std::optional<RunId> parent = std::nullopt) {
    const auto id = table.take();
    expect(fatal(id.has_value())) << (id ? "" : id.error());
    const auto written = table.add({.id = *id, .parent = parent, .actor = "program:x", .path = "/x"});
    expect(fatal(written.has_value())) << (written ? "" : written.error());
    return *id;
}

}  // namespace

UTest Table__TheNextOneFindsWhatWasWritten{"Table.TheNextOneFindsWhatWasWritten", tag{"run"}, clause{"RUN-RECORD"}, [] {
    const auto at = home();
    {
        auto table = opened(at);
        const auto one = added(table), two = added(table, one);
        expect(table.change(two, [](Record& r) { r.happen(Happened::started); r.reference = "R"; }).has_value());
        expect(!table.change(99, [](Record&) {}).has_value());
        expect(fs::is_directory(at.door(two)));
    }
    auto table = opened(at);
    expect(eq(table.all().size(), 2uz) && table.unread().empty());
    expect(eq(table.find(2)->reference, "R") && eq(table.find(2)->state, State::running) && eq(*table.find(2)->parent, 1ull));
    expect(eq(added(table), 3ull));
}};

UTest Table__ANumberIsGivenOnce{"Table.ANumberIsGivenOnce", tag{"run"}, clause{"RUN-RECORD"}, [] {
    const auto at = home();
    {
        auto table = opened(at);
        added(table), added(table);
        table.forget(2);
        table.forget(1);
        expect(!fs::exists(at.run(1)) && table.all().empty());
    }
    {
        auto table = opened(at);
        expect(eq(added(table), 3ull));
        // One that was taken and came to nothing is given to no other.
        expect(eq(table.take().value_or(0), 4ull) && eq(table.next(), 5ull));
    }
    auto table = opened(at);
    expect(eq(added(table), 5ull));
}};

// A file that is replaced by one that was not asked to last may be neither after a loss of power.
UTest Table__OneThatIsOnTheDiskStaysThere{"Table.OneThatIsOnTheDiskStaysThere", tag{"run"}, clause{"RUN-RECORD"}, [] {
    const auto at    = home();
    auto       table = opened(at);
    const auto one   = added(table);
    const auto started = [](Record& r) { r.happen(Happened::started); };
    expect(table.change(one, started).has_value());
    expect(eq(table.loose(), std::vector{at.record(one)})) << "it is written in passing at first, and is to be made to last";
    expect(table.change(one, [](Record& r) { r.reference = "R"; }).has_value());
    expect(table.loose().empty()) << "from then on each time it is written it lasts";
    expect(eq(opened(at).find(one)->reference, "R"));
}};

UTest Table__AWriterMayEndAtAnyPoint{"Table.AWriterMayEndAtAnyPoint", tag{"run"}, clause{"RUN-RECORD"}, [] {
    const auto at = home();
    {
        auto table = opened(at);
        added(table), added(table), added(table);
    }
    // One whose record was never written, one with a new record beside it that was not finished, and one that
    // something else has damaged.
    fs::remove(at.record(1));
    std::ofstream{at.record(2).string() + ".new"} << "{\"run\": 2, \"sta";
    std::ofstream{at.record(3)} << "{\"run\": 3, \"sta";
    std::ofstream{at.runs() / "notes.txt"} << "not a run";
    auto table = opened(at);
    expect(!table.find(1) && !fs::exists(at.run(1))) << "nothing had been started for it";
    expect(fatal(table.find(2) != nullptr));
    expect(!table.find(3) && eq(table.unread(), (std::vector<std::string>{at.record(3).string()}))) << "said, and left where it is";
    expect(fs::exists(at.record(3)));
    expect(eq(added(table), 4ull));
}};

UTest Table__WhatIsAnotherSinceIsKnown{"Table.WhatIsAnotherSinceIsKnown", tag{"run"}, clause{"RUN-RECORD"}, [] {
    auto table = opened(home());
    const auto one = added(table), two = added(table), three = added(table);
    const auto mark = table.changes();
    expect(!table.changed_since(one, mark) && table.changed_since(one, 0) && table.forgotten_since(0).empty());
    expect(table.change(two, [](Record& r) { r.happen(Happened::ended); }).has_value());
    expect(table.changed_since(two, mark) && !table.changed_since(three, mark) && gt(table.changes(), mark));
    table.forget(two);
    expect(!table.changed_since(two, mark) && eq(table.forgotten_since(mark), std::vector{two}) && table.forgotten_since(table.changes()).empty());
}};

UTest Table__AFamilyIsThoseAskedForBeneath{"Table.AFamilyIsThoseAskedForBeneath", tag{"run"}, clause{"RUN-PARENT"}, [] {
    auto table = opened(home());
    const auto a = added(table), b = added(table, a), c = added(table), d = added(table, b), e = added(table, c);
    expect(eq(table.family(a), (std::vector<RunId>{a, b, d})));
    expect(eq(table.family(c), (std::vector<RunId>{c, e})));
    expect(eq(table.family(d), (std::vector<RunId>{d})));
}};

UTest Table__HowItEndedNeedsNobodyElse{"Table.HowItEndedNeedsNobodyElse", tag{"run"}, clause{"RUN-ENDING"}, [] {
    const auto at = home();
    auto table = opened(at);
    const auto id = added(table);
    expect(!read_ending(at, id).has_value());
    expect(write_ending(at, id, {{How::returned, 5, {}}, 77, true}).has_value());
    const auto ended = read_ending(at, id);
    expect(fatal(ended.has_value()));
    expect(eq(ended->ending.how, How::returned) && eq(ended->ending.status, 5) && eq(ended->over, 77) && ended->left);
}};
