// An environment as a person writes it: every word is understood or refused, and nothing is looked at yet.
import std;
import luban.environment.definition;
import luban.subos.core.preset;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
namespace subos = luban::subos;

namespace {
using Words = std::vector<std::string>;

Words where(const Problems& problems) { return problems | std::views::transform(&subos::Problem::where) | std::ranges::to<Words>(); }
}  // namespace

UTest Definition__EveryWordOfItIsRead{"Definition.EveryWordOfItIsRead", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    const auto d = read_definition(R"toml(
like = "confined"

[has]
base    = "none"
connect = ["models", "example.org"]
tools   = ["xim:git"]
devices = ["gpu"]
variables = ["KEY"]
copies  = ["~/.gitconfig"]

[[has.files]]
at        = "project"
hide      = [".env", "secrets/"]
read_only = ["tests/"]

[[has.files]]
at    = "~/notes"
write = true

[[has.files]]
at    = "~/.cache/tool"
apart = true

[bounds]
isolation  = "kernel"
memory     = "2G"
processors = 3
time       = "90m"

[keeps]
changes = "discard"
life    = "agent"
)toml", "work");
    expect(fatal(d.has_value())) << (d ? "" : d.error().front().where + d.error().front().what);
    const auto& e = d->environment;
    expect(eq(e.name, "work") && eq(d->base, "none") && !d->system());
    expect(e.isolation == subos::Isolation::kernel && e.changes == subos::Changes::discard && e.life == subos::Life::agent);
    expect(eq(e.limits.memory_bytes.value_or(0), 2ull << 30) && eq(e.limits.processors.value_or(0), 3u) && e.limits.time == std::chrono::minutes{90});
    const Wants wants {
        .places = {{.at = "project", .hidden = {".env", "secrets"}, .read_only = {"tests"}}, {.at = "~/notes", .write = true},
                   {.at = "~/.cache/tool", .from = "apart:~/.cache/tool", .write = true}},
        .hosts = {"models", "example.org"}, .tools = {"xim:git"}, .devices = {"gpu"}, .variables = {"KEY"}, .copies = {"~/.gitconfig"},
    };
    expect(d->wants == wants);
}};

UTest Definition__AnEmptyOneIsWhatItIsLike{"Definition.AnEmptyOneIsWhatItIsLike", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    const auto d = read_definition("", "mine");
    expect(fatal(d.has_value()));
    auto confined = *subos::preset("confined");
    confined.name = "mine";
    expect(d->environment == confined && d->wants == Wants{} && eq(d->base, "host") && !d->system());
    // One with a kernel of its own is on a machine: it need not be said twice.
    const auto linux = read_definition("[has]\nkernel = \"linux\"\n", "l");
    expect(fatal(linux.has_value()));
    expect(linux->environment.isolation == subos::Isolation::separate && linux->environment.kernel == subos::Kernel::own_linux);
    // A boundary is of what is given: whoever states one finds nothing else, whatever it is like.
    const auto branch = read_definition("like = \"branch\"", "b"), held = read_definition("like = \"branch\"\n[bounds]\nisolation = \"kernel\"\n", "h");
    expect(fatal(branch.has_value() && held.has_value()));
    expect(branch->environment.finds == subos::Finds::all && held->environment.finds == subos::Finds::given && subos::problems(held->environment).empty());
}};

UTest Definition__AllThatIsWrongIsSaidWithItsLine{"Definition.AllThatIsWrongIsSaidWithItsLine", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    const auto d = read_definition(R"toml(like = "nothing"
[has]
connect = 4
conect  = "all"
[[has.files]]
from = "host:/a"
[[has.files]]
at    = "/b"
from  = "host:/b"
apart = true
[bounds]
memory = "much"
[keep]
changes = "drop"
)toml", "x");
    expect(fatal(!d.has_value()));
    const auto said = where(d.error());
    for (const auto part : {"like", "connect", "conect", "at", "apart", "memory", "keep"})
        expect(std::ranges::any_of(said, [&](const auto& w) { return w.contains(part); })) << part;
    expect(eq(said.size(), 7uz)) << d.error().size();
    expect(std::ranges::all_of(said, [](const auto& w) { return w.contains("line"); })) << said.front();
    expect(fatal(!read_definition("a = ", "x").has_value()));
}};

// Its name is that of files of its own as well, as its disk's.
UTest Definition__ItsNameIsAName{"Definition.ItsNameIsAName", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    for (const std::string_view name : {"../../etc/x", "a/b", "..", ".x", "-x", "c:x", "a\\\\b", "", "a\\u001b[2Jb", "a\\nb"}) {
        const auto d = read_definition(std::format("name = \"{}\"\n", name), "x");
        expect(fatal(!d.has_value())) << name;
        expect(where(d.error()).front().contains("name")) << name;
    }
    expect(!read_definition("", "a/b").has_value() && !read_definition("", std::string(101, 'x')).has_value());
    for (const std::string_view name : {"box", "my box", "箱子", "a.b", "x-1"}) expect(read_definition(std::format("name = \"{}\"\n", name), "x").has_value()) << name;
}};

// A machine's clock may be apart from this computer's.
UTest Definition__AMachinesClockMayBeApart{"Definition.AMachinesClockMayBeApart", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    using namespace std::chrono_literals;
    const auto by = [](std::string_view clock) { return read_definition(std::format("[has]\nkernel = \"linux\"\nclock = \"{}\"\n", clock), "x"); };
    expect(fatal(by("+40d").has_value() && by("-90m").has_value() && by("+14600d").has_value()));
    expect(by("+40d")->ahead == std::chrono::days{40} && by("-90m")->ahead == -90min);
    expect(read_definition("[has]\nkernel = \"linux\"\n", "x")->ahead == 0s);
    for (const std::string_view none : {"", "+", "40d", "+40", "+-4d", "tomorrow", "+14601d"}) {
        const auto d = by(none);
        expect(!d && std::ranges::any_of(where(d.error()), [](const auto& w) { return w.contains("clock"); })) << none;
    }
    const auto here = read_definition("[has]\nclock = \"+40d\"\n", "x");
    expect(fatal(!here.has_value()));
    expect(where(here.error()).front().contains("clock"));
}};

// A disk is of a machine, and all its files are on it.
UTest Definition__ALinuxMayHaveADisk{"Definition.ALinuxMayHaveADisk", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    const auto d = read_definition("[has]\nkernel = \"linux\"\ndisk = true\nconnect = \"all\"\n", "linux");
    expect(fatal(d.has_value()));
    expect(d->disk && !d->system() && std::ranges::contains(beyond(*d) | std::views::keys, "is in"));
    expect(!read_definition("[has]\nkernel = \"linux\"\n", "l")->disk);
    const auto none = read_definition("[has]\ndisk = true\n", "x");
    expect(fatal(!none.has_value()));
    expect(where(none.error()).front().contains("disk"));
    const auto more = read_definition("[has]\nkernel = \"linux\"\ndisk = true\nbase = \"none\"\ntools = [\"git\"]\n[[has.files]]\nat = \"~\"\n", "x");
    expect(fatal(!more.has_value()));
    expect(eq(more.error().size(), 3uz));
}};

UTest Definition__NeedsAddUp{"Definition.NeedsAddUp", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    Wants to {.places = {{.at = "/a", .write = true}}, .hosts = {"x"}, .tools = {"t"}};
    add(to, {.places = {{.at = "/a"}, {.at = "/b"}}, .hosts = {"x", "y"}, .every_host = true, .tools = {"t"}, .copies = {"~/c"}});
    expect(to == Wants{.places = {{.at = "/a", .write = true}, {.at = "/b"}}, .hosts = {"x", "y"}, .every_host = true, .tools = {"t"}, .copies = {"~/c"}});
}};

// Said of an environment that whoever asks has written, in the question about it.
UTest Definition__WhatItGivesBeyondTheOneItIsLikeIsNamed{"Definition.WhatItGivesBeyondTheOneItIsLikeIsNamed", tag{"run"}, clause{"RUN-QUESTIONS"}, [] {
    const auto said = [](std::string_view toml) {
        const auto d = read_definition(toml, "mine");
        std::string out;
        for (const auto& [kind, names] : d ? beyond(*d) : decltype(beyond(*d)){})
            out += std::format("{}: {}; ", kind, names | std::views::join_with(' ') | std::ranges::to<std::string>());
        return out;
    };
    expect(eq(said("like = \"confined\""), std::string{}));
    expect(eq(said("[[has.files]]\nat = \"project\"\nread_only = [\"tests\"]"), std::string{}));
    expect(eq(said(R"toml(
[has]
connect = ["example.org"]
copies  = ["~/.netrc"]
variables = ["KEY"]
tools   = ["xim:git"]
devices = ["gpu"]
[[has.files]]
at    = "~"
write = true
[[has.files]]
at   = "/data"
from = "host:~/.ssh"
[keeps]
changes = "keep"
)toml"), std::string{"writes: ~ the project itself; reads: ~/.ssh; connects to: example.org; copies: ~/.netrc; passes: KEY; has the tools: xim:git; has the devices: gpu; "}));
    expect(eq(said("[has]\nconnect = \"all\""), std::string{"connects to: all; "}));
    expect(eq(said("like = \"branch\"\n[has]\nconnect = \"all\""), std::string{}));
}};

// What would take long to look through is not looked through.
UTest Definition__WhatIsTooLongIsRefused{"Definition.WhatIsTooLongIsRefused", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    const auto listing = [](std::size_t n) {
        std::string out {"[has]\ncopies = ["};
        for (std::size_t i = 0; i < n; ++i) out += std::format("\"~/{}\",", i);
        return out + "]\n";
    };
    expect(read_definition(listing(1000), "x").has_value());
    const auto many = read_definition(listing(1001), "x");
    expect(fatal(!many.has_value()));
    expect(eq(many.error().size(), 1uz) && many.error()[0].where.starts_with("has.copies") && many.error()[0].what.contains("at most 1000")) << many.error()[0].what;
    const auto long_one = read_definition("# " + std::string(70'000, 'x'), "x");
    expect(fatal(!long_one.has_value()));
    expect(long_one.error()[0].what.contains("65536")) << long_one.error()[0].what;
}};

