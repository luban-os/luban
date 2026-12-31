// What starts a program, on systems that are not here as on this one: only the formats differ.
import std;
import luban.runner;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {

const std::vector<Runner> kAll {
    {.name = "wine", .runs = {"windows-x86_64", "windows-i686"}, .on = "linux-x86_64", .program = {"wine"}, .kernel = {}, .package = "xim:wine"},
    {.name = "qemu-aarch64", .runs = {"linux-aarch64"}, .on = "linux-x86_64", .program = {"qemu-aarch64"}, .kernel = {}, .package = {}},
    {.name = "qemu-x86_64", .runs = {"linux-x86_64"}, .on = "linux-aarch64", .program = {"qemu-x86_64"}, .kernel = {}, .package = {}},
    {.name = "linux", .runs = {"linux-${arch}"}, .on = "ok", .program = {}, .kernel = "linux", .package = "xim:linux-kernel-virt"}};

bool all(const Runner&) { return true; }

std::string through(std::string_view format, std::string_view here, const std::function<bool(const Runner&)>& usable = all) {
    const auto found = way(format, here, kAll, usable);
    if (!found) return "none";
    return *found | std::views::transform(&Runner::name) | std::views::join_with(std::string_view{" "}) | std::ranges::to<std::string>();
}

}  // namespace

UTest Runners__AProgramIsOfTheFormatItsFileSays{"Runners.AProgramIsOfTheFormatItsFileSays", tag{"run"}, clause{"RUN-RUNNER"}, [] {
    expect(eq(format_of({Form::native, "Windows", "x86_64", {}}), "windows-x86_64"));
    expect(eq(format_of({Form::native, "Linux", "aarch64", {}}), "linux-aarch64"));
    expect(eq(format_of({Form::native, "macOS", "aarch64", {}}), "macos-arm64"));
    expect(eq(format_of({Form::image, {}, "x86_64", {}}), "ok"));
    const Kind both {Form::native, "macOS", "x86_64", {}, {"aarch64"}};
    expect(eq(format_of(both, "macos-arm64"), "macos-arm64") && eq(format_of(both, "macos-x86_64"), "macos-x86_64") && eq(format_of(both, "linux-x86_64"), "macos-x86_64"));
    for (const auto& none : {Kind{Form::script, {}, {}, "/bin/sh"}, Kind{}, Kind{Form::native, "macOS", {}, {}}}) expect(format_of(none).empty());
}};

UTest Runners__TheSameProgramIsStartedOnEachSystemByWhatIsThere{"Runners.TheSameProgramIsStartedOnEachSystemByWhatIsThere", tag{"run"}, clause{"RUN-RUNNER"}, [] {
    // The system itself; a runner on the same kernel; a runner in a machine that has the kernel it needs.
    expect(eq(through("windows-x86_64", "windows-x86_64"), ""));
    expect(eq(through("windows-x86_64", "linux-x86_64"), "wine"));
    expect(eq(through("windows-x86_64", "macos-x86_64"), "wine linux"));
    expect(eq(through("windows-x86_64", "luban-x86_64"), "wine linux"));
    // Another processor takes one more, and a machine has the processor that is here.
    expect(eq(through("windows-x86_64", "macos-arm64"), "wine qemu-x86_64 linux"));
    expect(eq(through("windows-x86_64", "linux-aarch64"), "wine qemu-x86_64"));
    expect(eq(through("linux-x86_64", "windows-x86_64"), "linux"));
    expect(eq(through("linux-aarch64", "windows-x86_64"), "qemu-aarch64 linux"));
    expect(eq(through("ok", "windows-x86_64"), "") && eq(through("openbsd-x86_64", "linux-x86_64"), "none"));
}};

UTest Runners__OnlyWhatCanBeUsedIsOnTheWay{"Runners.OnlyWhatCanBeUsedIsOnTheWay", tag{"run"}, clause{"RUN-RUNNER"}, [] {
    expect(eq(through("windows-x86_64", "linux-x86_64", [](const Runner& r) { return r.name != "wine"; }), "none"));
    expect(eq(through("linux-x86_64", "windows-x86_64", [](const Runner& r) { return r.kernel.empty(); }), "none"));
    // Of two as near the first; and a kernel of its own only where no program does it, however long the way.
    std::vector<Runner> more {{.name = "mine", .runs = {"windows-x86_64"}, .on = "linux-x86_64", .program = {"mine"}, .kernel = {}, .package = {}}};
    more.append_range(kAll);
    expect(eq(way("windows-x86_64", "linux-x86_64", more, all)->front().name, "mine"));
    more = {{.name = "machine", .runs = {"a-x"}, .on = "ok", .program = {}, .kernel = "a", .package = {}},
            {.name = "one", .runs = {"a-x"}, .on = "b-x", .program = {"one"}, .kernel = {}, .package = {}},
            {.name = "two", .runs = {"b-x"}, .on = "here-x", .program = {"two"}, .kernel = {}, .package = {}}};
    expect(eq(way("a-x", "here-x", more, all)->size(), 2uz));
    // Runners that start one another lead nowhere, and that is found out.
    more = {{.name = "a", .runs = {"a-x"}, .on = "b-x", .program = {"a"}, .kernel = {}, .package = {}}, {.name = "b", .runs = {"b-x"}, .on = "a-x", .program = {"b"}, .kernel = {}, .package = {}}};
    expect(!way("a-x", "here-x", more, all));
}};
