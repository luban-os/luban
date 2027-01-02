// What owners declare, and what is chosen.
import std;
import luban.home;
import luban.tradeoff;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
namespace fs = std::filesystem;

namespace {

struct Place {
    Home home {fs::temp_directory_path() / std::format("luban-tradeoff-{:08x}", std::random_device{}())};
    ~Place() {
        std::error_code none;
        fs::remove_all(home.root, none);
    }
    void        write(std::string_view text) const { fs::create_directories(home.root), std::ofstream{home.settings(), std::ios::binary} << text; }
    std::string settings() const { return read_file(home.settings()).value().value_or(""); }
};

constexpr std::string_view kWell = R"([[tradeoff]]
name = "a.b"
says = "x"
gives = "y"
costs = "z"
values = ["off", "on"]
normally = "off"
zh = { says = "甲", gives = "乙", costs = "丙" }
)";

}  // namespace

UTest Tradeoff__EachThatIsDeclaredReads{"Tradeoff.EachThatIsDeclaredReads", tag{"run"}, clause{"RUN-TRADEOFF"}, [] {
    expect(ge(tradeoffs().size(), 3uz));
    for (const auto& one : tradeoffs()) {
        expect(takes(one, one.normally).has_value()) << one.name;
        for (const auto* said : {&one.said, &one.in_chinese}) expect(!said->says.empty() && !said->gives.empty() && !said->costs.empty()) << one.name;
        expect(tradeoff(one.name) == &one) << one.name;
    }
    expect(tradeoff("xfs") == nullptr);
}};

UTest Tradeoff__WhatIsMissingIsSaid{"Tradeoff.WhatIsMissingIsSaid", tag{"run"}, clause{"RUN-TRADEOFF"}, [] {
    expect(fatal(read_tradeoffs(kWell).has_value()));
    // Each line of it is needed, and each word of it means something.
    const auto lines = kWell | std::views::split('\n') | std::views::transform([](auto l) { return std::string{std::string_view{l}}; }) | std::ranges::to<std::vector>();
    for (std::size_t without = 1; without + 1 < lines.size(); ++without) {
        std::string text;
        for (std::size_t at = 0; at < lines.size(); ++at)
            if (at != without) text += lines[at] + "\n";
        expect(!read_tradeoffs(text)) << lines[without];
    }
    const auto with = [](std::string_view what, std::string_view other) { return std::string{kWell}.replace(kWell.find(what), what.size(), other); };
    expect(!read_tradeoffs(with(R"("off"
zh)", R"("never"
zh)")) && !read_tradeoffs(with("normally = \"off\"\n", "normally = \"off\"\nunder = { speed = \"never\" }\n")) && !read_tradeoffs(with("a.b", "ab")) && !read_tradeoffs(with("a.b", "a.")) && !read_tradeoffs(with(R"(["off", "on"])", R"("often")")));
    expect(!read_tradeoffs(std::string{kWell} + "color = \"red\"\n"));
}};

UTest Tradeoff__NothingIsOtherThanItWasUntilSomebodyChooses{"Tradeoff.NothingIsOtherThanItWasUntilSomebodyChooses", tag{"run"}, clause{"RUN-TRADEOFF"}, [] {
    const Place p;
    const Chosen now {p.home};
    expect(!now.on("xfs.spare") && now.time("xfs.age") == std::chrono::days{7} && eq(now.bytes("xfs.size"), 10ull << 30));
    const auto told = now.told(*tradeoff("xfs.spare"));
    expect(eq(told["chosen"], Json(false)) && !told.contains("by") && !fs::exists(p.home.root)) << told.dump();
}};

// What the system prefers moves those nobody chose, and no other; and everything it can prefer is known to those that follow it.
UTest Tradeoff__TheOthersFollowWhatTheSystemPrefers{"Tradeoff.TheOthersFollowWhatTheSystemPrefers", tag{"run"}, clause{"RUN-TRADEOFF"}, [] {
    const auto& prefers = *tradeoff(kPrefers);
    for (const auto& one : tradeoffs())
        for (const auto& [by, is] : one.under) expect(takes(prefers, by).has_value() && takes(one, is).has_value() && ne(by, prefers.normally)) << one.name << by;
    const Place p;
    expect(Chosen{p.home}.resources().empty());
    p.write("\"xfs.age\" = \"2d\"\n");
    expect(fatal(choose(p.home, prefers, "speed", "person:me").has_value()));
    const Chosen quick {p.home};
    expect(quick.on("xfs.spare") && eq(quick.bytes("xfs.size"), 40ull << 30) && quick.time("xfs.age") == std::chrono::days{2} && eq(quick.resources(), "performance"));
    const auto told = quick.told(*tradeoff("xfs.spare"));
    expect(eq(told["prefers"], Json("speed")) && eq(told["chosen"], Json(false)) && !quick.told(*tradeoff("xfs.age")).contains("prefers")) << told.dump();
    expect(choose(p.home, *tradeoff("xfs.spare"), "off", "person:me").has_value() && !Chosen{p.home}.on("xfs.spare"));
    expect(choose(p.home, prefers, "power", "person:me").has_value());
    const Chosen last {p.home};
    expect(eq(last.bytes("xfs.size"), 10ull << 30) && eq(last.resources(), "economy"));
}};

UTest Tradeoff__AChoiceIsThePersonsFileAndKeepsTheRestOfIt{"Tradeoff.AChoiceIsThePersonsFileAndKeepsTheRestOfIt", tag{"run"}, clause{"RUN-TRADEOFF"}, [] {
    const Place p;
    p.write("# mine\nlanguage = \"zh\"\n");
    const auto& spare = *tradeoff("xfs.spare");
    expect(fatal(choose(p.home, spare, "on", "agent:admin;via=person:me").has_value()));
    expect(eq(p.settings(), "# mine\nlanguage = \"zh\"\n\"xfs.spare\" = \"on\"\n"));
    auto told = Chosen{p.home}.told(spare);
    expect(Chosen{p.home}.on("xfs.spare") && eq(told["by"], Json("agent:admin;via=person:me")) && eq(told["was"], Json("off"))) << told.dump();

    expect(choose(p.home, *tradeoff("xfs.age"), "30d", "person:me").has_value() && Chosen{p.home}.time("xfs.age") == std::chrono::days{30});
    expect(!choose(p.home, spare, "perhaps", "person:me") && !choose(p.home, *tradeoff("xfs.size"), "much", "person:me") && Chosen{p.home}.on("xfs.spare"));

    // A time that no count of nanoseconds holds would come out as none at all.
    expect(!choose(p.home, *tradeoff("xfs.age"), "200000d", "person:me") && Chosen{p.home}.time("xfs.age") == std::chrono::days{30});

    // Without a value it is as if nobody had chosen, and the file has no word of it.
    expect(choose(p.home, spare, std::nullopt, "person:me").has_value() && !Chosen{p.home}.on("xfs.spare"));
    expect(eq(p.settings(), "# mine\nlanguage = \"zh\"\n\"xfs.age\" = \"30d\"\n"));
    // What the person wrote there themselves is theirs, and is no word of whoever chose before; what it cannot be is not taken.
    p.write("\"xfs.age\" = \"2d\"\n\"xfs.size\" = \"much\"\n");
    told = Chosen{p.home}.told(*tradeoff("xfs.age"));
    expect(eq(told["is"], Json("2d")) && eq(told["chosen"], Json(true)) && !told.contains("by")) << told.dump();
    expect(eq(Chosen{p.home}.bytes("xfs.size"), 10ull << 30));
    p.write("what does not read");
    expect(Chosen{p.home}.time("xfs.age") == std::chrono::days{7} && !choose(p.home, spare, "on", "person:me"));
}};
