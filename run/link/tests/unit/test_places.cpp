// The places in which luban looks at what a run left, as data.
import std;
import luban.run.places;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;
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
