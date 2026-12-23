// An environment as a person writes it: every word is understood or refused, and nothing is looked at yet.
import std;
import luban.run.definition;
import luban.subos.core.preset;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;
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
    expect(eq(e.name, "work") && !d->system);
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
    expect(d->environment == confined && d->wants == Wants{} && d->system);
    // One with a kernel of its own is on a machine: it need not be said twice.
    const auto linux = read_definition("[has]\nkernel = \"linux\"\n", "l");
    expect(fatal(linux.has_value()));
    expect(linux->environment.isolation == subos::Isolation::separate && linux->environment.kernel == subos::Kernel::own_linux);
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

UTest Definition__NeedsAddUp{"Definition.NeedsAddUp", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    Wants to {.places = {{.at = "/a", .write = true}}, .hosts = {"x"}, .tools = {"t"}};
    add(to, {.places = {{.at = "/a"}, {.at = "/b"}}, .hosts = {"x", "y"}, .every_host = true, .tools = {"t"}, .copies = {"~/c"}});
    expect(to == Wants{.places = {{.at = "/a", .write = true}, {.at = "/b"}}, .hosts = {"x", "y"}, .every_host = true, .tools = {"t"}, .copies = {"~/c"}});
}};
