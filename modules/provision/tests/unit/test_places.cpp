// The places in which luban looks at what a run left, as data.
import std;
import luban.environment.catalog;
import luban.provision.places;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
namespace subos = luban::subos;

UTest Places__WhatLooksAtARunFindsWhatItFinds{"Places.WhatLooksAtARunFindsWhatItFinds", tag{"run"}, clause{"RUN-CONFINED"}, [] {
    Record r;
    auto&  e    = r.environment;
    e.name      = "confined";
    e.isolation = subos::Isolation::kernel;
    e.network   = subos::Network::named;
    e.hosts     = {"example.org"};
    e.limits    = {.memory_bytes = 1u << 30, .time = std::chrono::hours{1}};
    e.places    = {{.at = "/p", .from = "xfs:/p", .write = true, .hidden = {"keys"}, .read_only = {"docs"}},
                   {.at = "/usr", .from = "host:/usr"},
                   {.at = "/usr/private", .from = "empty:/usr/private"},
                   {.at = "/usr/cache", .from = "apart:/usr/cache", .write = true},
                   {.at = "/usr/mine", .from = "own:mine", .write = true},
                   {.at = "/usr/share/data", .from = "host:/srv/data", .write = true},
                   {.at = "/elsewhere/private", .from = "empty:/elsewhere/private"},
                   {.at = "/home/me", .from = "own:home", .write = true},
                   {.at = "/srv/out", .from = "host:/srv/out", .write = true}};
    const auto read = to_read(r);
    std::map<std::string, std::string> found;
    for (const auto& p : read.places) {
        expect(!p.write) << p.at;
        found[p.at] = p.from;
    }
    // Whoever looks has a git that may lie where a person of this system keeps programs, which no run finds by itself.
    for (const auto& at : persons_here())
        if (std::filesystem::is_directory(at)) expect(eq(found[at], "host:" + at)), found.erase(at);
    // Every cover in a place that stays is there, and what stood in the way of one covers it.
    const std::map<std::string, std::string> wanted {{"/p", "xfs:/p"}, {"/usr", "host:/usr"}, {"/usr/private", "empty:/usr/private"},
                                                     {"/usr/cache", "host:/usr/cache"}, {"/usr/mine", "empty:/usr/mine"}, {"/usr/share/data", "host:/srv/data"}};
    expect(found == wanted) << (found | std::views::keys | std::views::join_with(' ') | std::ranges::to<std::string>());
    expect(read.places.front().hidden == std::vector<std::string>{"keys"} && read.places.front().read_only == std::vector<std::string>{"docs"});
    expect(read.network == subos::Network::none && read.hosts.empty());
    expect(eq(read.limits.memory_bytes.value_or(0), 1u << 30) && eq(read.limits.time->count(), 600));
    e.limits.time = std::chrono::seconds{5};
    expect(eq(to_read(r).limits.time->count(), 5));
}};

// Where this system shows no directory at another name, the run's own home lies in luban's, which most often lies in the person's:
// what a run has at its own name is there, also within the name of that home.
UTest Places__WhatIsAtItsNameIsNotElsewhere{"Places.WhatIsAtItsNameIsNotElsewhere", tag{"run"}, clause{"RUN-CONFINED"}, [] {
    Places places;
    for (const auto& [at, lies] : std::map<std::string, std::string>{{"/home/me", "/home/me/.luban/runs/1/own/home"}, {"/home/me/.luban/runs/1/door", ""}, {"/home/me/work", "/home/me/.luban/versions/run-1"}})
        places.held.push_back({at, Handle{}, lies});
    for (const auto& [name, lies] : std::map<std::string, std::string>{{"/home/me", "/home/me/.luban/runs/1/own/home"}, {"/home/me/x", "/home/me/.luban/runs/1/own/home/x"},
                                                                      {"/home/me/.luban/runs/1/door", "/home/me/.luban/runs/1/door"}, {"/home/me/.luban/runs/1/door/bus", "/home/me/.luban/runs/1/door/bus"},
                                                                      {"/home/me/work/a", "/home/me/.luban/versions/run-1/a"}, {"/srv", "/srv"}})
        expect(eq(places.where(name), lies)) << name;
}};

// What this program was given is at its own name, with nothing beneath it named: `/`, or where the system has none, what
// its loader gives for one (`/etc` on Windows).
UTest Places__ADirectoryIsOpenedByItsName{"Places.ADirectoryIsOpenedByItsName", tag{"run"}, clause{"RUN-CONFINED"}, [] {
    int there = 0;
    for (const std::string name : {"/", "/etc", "/usr"}) {
        if (!std::filesystem::is_directory(name)) continue;
        ++there;
        expect(open_directory(name).valid()) << name;
    }
    expect(there > 0 && !open_directory("/there/is/none").valid() && !open_directory("").valid());
}};

// What somebody else may write in is reached from directory to directory, and what a link leads to is not.
UTest Places__WhatALinkLeadsToIsNotBeneath{"Places.WhatALinkLeadsToIsNotBeneath", tag{"run"}, clause{"RUN-NEVER-MORE"}, [] {
    namespace fs = std::filesystem;
    const auto top = temp_dir() / "beneath";
    fs::create_directories(top / "in/deep");
    fs::create_directories(top / "out");
    std::ofstream{top / "in/deep/file", std::ios::binary} << "0123456789";
    std::ofstream{top / "out/file", std::ios::binary} << "outside";
    const auto in   = open_directory((top / "in").string());
    const auto text = [&](std::string_view path, std::size_t most) {
        const auto end = end_of((top / "in").string(), path, most);
        return end ? std::format("{}{}", end->text, end->whole ? "." : "") : std::string{"nothing"};
    };
    expect(eq(text("deep/file", 100), "0123456789.") && eq(text("deep/file", 10), "0123456789.") && eq(text("deep/file", 4), "6789") && eq(text("deep", 4), "nothing") && eq(text("deep/none", 4), "nothing"));
    expect(beneath(in, "deep").valid() && beneath(in, ".").valid() && !beneath(in, "deep/file").valid() && !beneath(in, "made/here").valid());
    expect(beneath(in, "made/here", true).valid() && fs::is_directory(top / "in/made/here") && beneath(in, "made/here").valid());
    std::error_code wrong;
    fs::create_directory_symlink(top / "out", top / "in/way", wrong);
    if (!wrong) fs::create_symlink(top / "out/file", top / "in/one", wrong);
    if (wrong) skip("this system makes no link here: " + wrong.message());
    expect(eq(text("way/file", 100), "nothing") && eq(text("one", 100), "nothing"));
    expect(!beneath(in, "way").valid() && !beneath(in, "way/made", true).valid() && !fs::exists(top / "out/made"));
}};

// What this system does not hold is said with what a person types or writes, once for several of a kind.
UTest Places__WhatIsMissingIsSaidInAPersonsWords{"Places.WhatIsMissingIsSaidInAPersonsWords", tag{"run"}, clause{"RUN-REFUSED"}, [] {
    const subos::Environment e {.name = "strict", .places = {{.at = "/p", .from = "host:/p"}}, .network = subos::Network::named, .hosts = {"example.org"},
                                .isolation = subos::Isolation::kernel, .limits = {.memory_bytes = 1u << 30, .processors = 4}};
    const auto held = planned(e);
    expect(fatal(!held.has_value())) << "nothing holds a unit to a number of processors";
    std::map<std::string, int> helped;
    for (const auto& p : held.error()) {
        expect(!p.help.contains("own_linux") && !p.help.contains("isolation =") && !p.help.contains("network =")) << p.help;
        helped[p.where] += p.help.contains("kernel = \"linux\"") ? 1 : 0;
    }
    expect(helped.contains("limits.processors"));
    for (const auto& [where, times] : helped) expect(eq(times, 1)) << where;
}};
