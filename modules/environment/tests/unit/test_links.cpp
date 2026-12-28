// Where a name and an address lead between machines that are on links, and where they do not.
import std;
import luban.environment.links;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace luban;

namespace {

Links said(std::string_view toml) {
    auto links = Links::read(toml);
    expect(fatal(links.has_value())) << (links ? "" : links.error().front().where + " " + links.error().front().what);
    return std::move(*links);
}
std::string wrong(std::string_view toml) {
    const auto links = Links::read(toml);
    return links ? "" : links.error().front().where + " " + links.error().front().what;
}

// Two houses and an office on one city; the office is a network of guests.
struct City {
    Links               links = said("[home]\nbehind = \"city\"\ndelay = 1\nforgets = \"5m\"\n[there]\nbehind = \"city\"\n[office]\nbehind = \"city\"\napart = true\n[city]\nrange = \"203.0.113\"\ndelay = 30\n");
    std::vector<Member> all {{1, {"home", "laptop", links.range("home") + ".2"}}, {2, {"home", "desk", links.range("home") + ".3"}}, {3, {"there", "friend", links.range("there") + ".2"}},
                             {4, {"city", "server", "203.0.113.2"}}, {5, {"office", "one", links.range("office") + ".2"}}, {6, {"office", "two", links.range("office") + ".3"}}, {7, {"", "carried", ""}}};
    // `<run> from <address>`, why not, or `elsewhere`.
    std::string leads(RunId from, std::string_view host) const {
        const auto way = links.way(*std::ranges::find(all, from, &Member::run), host, all);
        return !way ? "elsewhere" : *way ? std::format("{} from {}", (*way)->to, (*way)->from) : way->error();
    }
};

}  // namespace

UTest Links__ANameLeadsWhereItsMachineIs{"Links.ANameLeadsWhereItsMachineIs", tag{"links"}, clause{"RUN-LINK"}, [] {
    const City c;
    const auto home = c.links.range("home");
    expect(eq(c.leads(1, "desk"), std::format("2 from {}.2", home)) && eq(c.leads(1, home + ".3"), std::format("2 from {}.2", home)));
    // Beyond the router it is the router that comes, each with an address of its own.
    expect(eq(c.leads(1, "server"), "4 from 203.0.113.200") && eq(c.leads(5, "server"), "4 from 203.0.113.201") && eq(c.leads(3, "203.0.113.2"), "4 from 203.0.113.202"));
    // Nobody comes in: neither by a name nor by an address, and not by the router's.
    for (const auto* host : {"laptop", "friend"}) expect(eq(c.leads(4, host), "elsewhere")) << host;
    expect(eq(c.leads(3, home + ".2"), "elsewhere") && eq(c.leads(4, "203.0.113.200"), "is nobody's address on the link city"));
    expect(eq(c.leads(5, "two"), "is on the link office, where nobody sees another") && eq(c.leads(1, home + ".9"), "is nobody's address on the link home"));
    expect(eq(c.leads(1, "example.org"), "elsewhere") && eq(c.leads(7, "server"), "is on no link now"));
    const auto way = *c.links.way(c.all[0], "server", c.all);
    expect(way && eq(way->delay, 31ms) && eq(way->forgets, 300s));
    expect(c.links.out_of("home") == std::pair{31ms, 300s} && c.links.out_of("never said") == std::pair{0ms, 0s});
}};

UTest Links__ADatagramStaysOnItsLink{"Links.ADatagramStaysOnItsLink", tag{"links"}, clause{"RUN-LINK"}, [] {
    const City c;
    const auto heard = [&](RunId from, std::string_view to) {
        return c.links.heard_by(*std::ranges::find(c.all, from, &Member::run), to, c.all) | std::views::transform(&Member::run) | std::ranges::to<std::vector>();
    };
    for (const auto& to : {std::string{"255.255.255.255"}, std::string{"10.0.2.255"}, c.links.range("home") + ".255", c.links.range("home") + ".3"}) expect(heard(1, to) == std::vector<RunId>{2}) << to;
    expect(heard(1, "203.0.113.2").empty() && heard(5, "255.255.255.255").empty() && heard(7, "255.255.255.255").empty());
}};

UTest Links__AnAddressIsNobodyElses{"Links.AnAddressIsNobodyElses", tag{"links"}, clause{"RUN-LINK"}, [] {
    const City c;
    const auto home = c.links.range("home");
    expect(c.links.free_address("home", c.all) == std::expected<std::string, std::string>{home + ".4"});
    // The same wherever it is asked, a private one, and never what a machine sees as its own.
    for (const auto* name : {"home", "a", "b", "x-y_z"}) {
        const auto range = Links{}.range(name);
        expect(range.starts_with("10.") && !range.starts_with("10.0.") && range == Links{}.range(name)) << range;
    }
    // One that left is looked for there for a while: who comes next has another.
    expect(Links{}.free_address("home", std::vector<Member>{{1, {"home", "a", Links{}.range("home") + ".7"}}}) == std::expected<std::string, std::string>{Links{}.range("home") + ".8"});
    std::vector<Member> full;
    for (RunId i = 0; i < 198; ++i) full.push_back({i, {"home", std::to_string(i), Links{}.free_address("home", full).value_or("")}});
    expect(!Links{}.free_address("home", full));
}};

UTest Links__WhatDoesNotReadIsSaid{"Links.WhatDoesNotReadIsSaid", tag{"links"}, clause{"RUN-LINK"}, [] {
    for (const auto& [toml, says] : std::initializer_list<std::pair<std::string_view, std::string_view>>{
             {"[home]\nrange = \"10.0.2\"\n", "home.range"}, {"[home]\nrange = \"10.300.1\"\n", "home.range"}, {"[home]\nrange = \"10.1\"\n", "home.range"}, {"[home]\ndelay = 60001\n", "home.delay"},
             {"[home]\nbehind = \"b\"\n[b]\nbehind = \"home\"\n", "leads nowhere"}, {"[home]\nbehind = \"home\"\n", "leads nowhere"}, {"[Home]\n", "is no name of a link"}, {"[home]\ndely = 3\n", "dely"}})
        expect(wrong(toml).contains(says)) << toml << wrong(toml);
    for (const auto* name : {"home", "a-b", "x1"}) expect(is_name_on_a_link(name)) << name;
    for (const auto* name : {"", "-a", "12", "Home", "a.b", "a b"}) expect(!is_name_on_a_link(name)) << name;
    for (const auto* name : {"build", "hub.example.org", "a-1.b"}) expect(is_name_of_a_machine(name)) << name;
    for (const auto* name : {"", "10.77.0.2", "a..b", ".a", "a.", "-a.b", "A.b"}) expect(!is_name_of_a_machine(name)) << name;
}};
