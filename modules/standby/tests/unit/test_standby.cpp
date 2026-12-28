// What a node keeps of an agent of another node's: all of what came or nothing, its key for as long as it is needed, and one of them at a
// time by what either side has on its disk.
import std;
import luban.standby;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace luban;
namespace fs = std::filesystem;

namespace {

void put(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}
std::string text_of(const fs::path& file) { return read_file(file).value_or(std::nullopt).value_or("(nothing)"); }

// The node an agent is at, and the one that is sent it.
struct Two {
    fs::path from {temp_dir() / "from"};
    Home     home {temp_dir() / "luban", {}};
    Json     head {{"agent", "dev"}, {"number", "17"}, {"from", "abc"}, {"lease", 60}, {"is", {{"in", "confined"}}}};

    Two() { put(from / "self.json", R"({"number":"17"})"), put(from / "key", "secret"), put(from / "s.jsonl", std::string{"one\r\n\0two", 9}); }
    Json says(std::string_view what, const std::vector<std::pair<std::string, std::string>>& files = {}) const {
        auto with = head;
        with["what"] = what;
        std::vector<std::pair<std::string, fs::path>> all;
        for (const auto& [name, file] : files) all.emplace_back(name, from / file);
        const auto answer = receive(home, *packed(with, all));
        return answer ? *answer : Json{{"no", answer.error().front().where + " " + answer.error().front().what}};
    }
    static std::vector<std::pair<std::string, std::string>> whole(bool key = true) {
        std::vector<std::pair<std::string, std::string>> out {{"self/self.json", "self.json"}, {"home/.p/s.jsonl", "s.jsonl"}};
        if (key) out.emplace_back("key", "key");
        return out;
    }
};

}  // namespace

UTest Standby__AllOfItIsThereOrNothing{"Standby.AllOfItIsThereOrNothing", tag{"standby"}, clause{"RUN-STANDBY"}, [] {
    const Two two;
    expect(two.says("still") == Json{{"took", false}} && two.says("all", two.whole(false)) == Json{{"took", false}} && held_here(two.home).empty()) << "without its key it is of no use";
    expect(fatal(two.says("all", two.whole()) == Json{{"took", true}} && two.says("still") == Json{{"took", true}}));
    const auto one = held_here(two.home, "dev");
    expect(fatal(one.has_value()));
    expect(eq(one->number, "17") && eq(one->from, "abc") && one->lease == 60s && eq(one->is["in"].get<std::string>(), "confined"));
    expect(eq(text_of(one->at / "key"), "secret") && eq(text_of(one->at / "home" / ".p" / "s.jsonl"), std::string{"one\r\n\0two", 9})) << "as it was, whatever is in it";
    // What it wrote down goes over again and again, and its key once.
    put(two.from / "s.jsonl", "three");
    expect(two.says("all", two.whole(false)) == Json{{"took", true}} && eq(text_of(one->at / "key"), "secret") && eq(text_of(one->at / "home" / ".p" / "s.jsonl"), "three"));
    // What was cut off, and what would lie elsewhere, changes nothing.
    auto with = two.head;
    with["what"] = "all";
    const auto all = *packed(with, {{"self/self.json", two.from / "self.json"}, {"home/a", two.from / "s.jsonl"}});
    expect(!receive(two.home, all.substr(0, all.size() - 1)) && !receive(two.home, "GET / HTTP/1.1\r\n\r\n") && !receive(two.home, ""));
    for (const auto* name : {"../dev/key", "self/../../x", "/etc/x", "agent.toml", "self//x", "home/c:x", "home/a\\b"}) expect(two.says("all", {{"self/self.json", "self.json"}, {name, "key"}}).contains("no")) << name;
    expect(eq(text_of(one->at / "home" / ".p" / "s.jsonl"), "three"));
    expect(eq(std::ranges::distance(fs::directory_iterator{two.home.standby()}), 1)) << "nothing is left of any of it";
}};

UTest Standby__ItsKeyGoesBackAndWhoWentOnSaysSo{"Standby.ItsKeyGoesBackAndWhoWentOnSaysSo", tag{"standby"}, clause{"RUN-STANDBY"}, [] {
    Two two;
    expect(two.says("back") == Json{{"key", ""}});
    expect(fatal(two.says("all", two.whole()) == Json{{"took", true}}));
    // Asked for twice it is there twice: the first answer may not have come back. By itself it goes on here no more.
    for (int i = 0; i < 2; ++i) expect(two.says("back") == Json{{"key", "secret"}} && !held_here(two.home, "dev")->lease);
    expect(two.says("end") == Json{{"took", true}} && held_here(two.home).empty());

    // It goes on here: whoever had it is told, also while it is just being taken up, and nothing else is left.
    expect(fatal(two.says("all", two.whole()) == Json{{"took", true}}));
    const auto one = *held_here(two.home, "dev");
    expect(fatal(!begun_as(one)));
    expect(fatal(goes_on(one, "dev").has_value()));
    expect(begun_as(one) == "dev");
    expect(two.says("still") == Json{{"over", "dev"}} && two.says("back") == Json{{"over", "dev"}} && two.says("all", two.whole()) == Json{{"over", "dev"}});
    does_not_go_on(one);
    expect(two.says("still") == Json{{"took", true}}) << "nothing came of it";
    expect(fatal(goes_on(one, "dev").has_value()));
    put(two.home.agents() / "dev" / "self" / "self.json", R"({"number":"17"})");
    went_on(one);
    expect(two.says("still") == Json{{"over", "dev"}} && held_here(two.home).empty() && !fs::exists(one.at / "key"));
    // From here it went on elsewhere since: it can be held here again.
    expect(fatal(write_sent(two.home, "dev", {.to = "study", .key = true, .print = "p", .when = 5, .lease = {}, .over = "dev"}).has_value()));
    expect(two.says("still") == Json{{"took", false}} && two.says("all", two.whole()) == Json{{"took", true}});

    // Another one of that name is neither overwritten nor taken for it.
    two.head["number"] = "18";
    expect(two.says("all", two.whole()).contains("no") && two.says("still") == Json{{"took", false}} && two.says("back") == Json{{"key", ""}} && two.says("end") == Json{{"took", true}} && held_here(two.home, "dev")->number == "17");
    two.head["number"] = "17", two.head["agent"] = "ops";
    put(two.home.agents() / "ops" / "self" / "self.json", R"({"number":"3"})");
    expect(two.says("all", two.whole())["no"].get<std::string>().contains("is another one"));
}};

// What came is put in the place of what was there in two steps, and the power may go between them.
UTest Standby__WhatWasThereIsThereAgain{"Standby.WhatWasThereIsThereAgain", tag{"standby"}, clause{"RUN-STANDBY"}, [] {
    const Two  two;
    const auto at    = two.home.standby() / "dev";
    const auto aside = [&](std::chrono::milliseconds ago) { return two.home.standby() / std::format(".dev.{:x}-1-was", luban::now() - ago.count()); };
    expect(fatal(two.says("all", two.whole()) == Json{{"took", true}}));
    const auto just = aside(1s), before = aside(1min);
    fs::rename(at, just);
    expect(!held_here(two.home, "dev")) << "it is just being done";
    fs::rename(just, before);
    expect(held_here(two.home, "dev").has_value() && eq(text_of(at / "key"), "secret") && two.says("still") == Json{{"took", true}});
    // Where both are there it is of no use, and comes back for nothing.
    put(aside(1min) / "self" / "self.json", "{}");
    expect(eq(held_here(two.home).size(), 1u) && eq(std::ranges::distance(fs::directory_iterator{two.home.standby()}), 1));
    put(aside(1s) / "self" / "self.json", "{}");
    expect(two.says("end") == Json{{"took", true}} && fs::is_empty(two.home.standby()));
}};

UTest Standby__OneThatIsRemovedIsToldOf{"Standby.OneThatIsRemovedIsToldOf", tag{"standby"}, clause{"RUN-STANDBY"}, [] {
    const Two two;
    put(two.home.agents() / "dev" / "self" / "self.json", R"({"number":"17"})");
    expect(eq(number_of(two.home, "dev"), "17") && number_of(two.home, "nobody").empty() && number_of(two.home, "../dev").empty());
    expect(gone_here(two.home).empty() && write_gone(two.home, {"dev", "17", "study"}).has_value() && !write_gone(two.home, {"dev", "../17", "study"}));
    const auto all = gone_here(two.home);
    expect(fatal(eq(all.size(), 1u)));
    expect(eq(all[0].agent, "dev") && eq(all[0].number, "17") && eq(all[0].to, "study") && held_here(two.home).empty());
    forget_gone(two.home, "17");
    expect(gone_here(two.home).empty());
}};

UTest Standby__TheTimeIsTheLongerOfTwoClocks{"Standby.TheTimeIsTheLongerOfTwoClocks", tag{"standby"}, clause{"RUN-STANDBY"}, [] {
    const auto now = Moment::now();
    expect(now.since() < 1s && Moment{now.wall - 90'000, now.steady}.since() >= 90s) << "the computer slept";
    expect(Moment{now.wall, *now.steady - 90s}.since() >= 90s) << "its clock was set back a little";
    expect(eq(Moment{now.wall + 60'000, now.steady}.since(), std::chrono::milliseconds::max())) << "it was set back, and nobody knows by how much";
    expect(Moment{now.wall - 5'000, {}}.since() >= 5s);
    // Over there it goes on when here it has long ended, however the two clocks run.
    for (const auto lease : {60s, 600s, 86'400s}) expect(more_than(lease) >= lease + 60s && more_than(lease) >= lease * 3 / 2);
}};

UTest Standby__ItsLastSessionsGoWithIt{"Standby.ItsLastSessionsGoWithIt", tag{"standby"}, clause{"RUN-STANDBY"}, [] {
    const Home home {temp_dir() / "luban", {}};
    const auto its = home.agents() / "dev";
    put(its / "agent.toml", "");
    const auto none = written_down(home, "dev");
    expect(none.sessions.empty());
    for (int i = 0; i < 12; ++i) {
        put(its / "home" / ".p" / std::format("{:02}.jsonl", i), "x");
        fs::last_write_time(its / "home" / ".p" / std::format("{:02}.jsonl", i), fs::file_time_type::clock::now() - std::chrono::hours{12 - i});
    }
    put(its / "home" / "notes.txt", "no session");
    const auto some = written_down(home, "dev");
    expect(eq(some.sessions.size(), 8u) && eq(some.sessions.front().first, "home/.p/11.jsonl") && ne(some.print, none.print));
    expect(eq(written_down(home, "dev").print, some.print));
    put(its / "home" / ".p" / "11.jsonl", "xy");
    expect(ne(written_down(home, "dev").print, some.print));

    expect(read_sent(home, "dev")->to.empty());
    expect(write_sent(home, "dev", {.to = "study", .key = true, .print = "p", .when = 5, .lease = 60s, .over = {}, .held = 3, .alone = true}).has_value());
    const auto sent = *read_sent(home, "dev");
    expect(eq(sent.to, "study") && sent.key && eq(sent.print, "p") && sent.lease == 60s && sent.over.empty() && eq(sent.held, 3u) && sent.alone);
    put(its / "standby.json", "{");
    expect(!read_sent(home, "dev")) << "what does not read is not taken for nothing";
}};
