// What a run finds in an environment that gives nothing but what it names, as a function: which directories there
// are, what a name leads to and what whoever asks has is said here.
import std;
import luban.environment.choice;
import luban.environment.catalog;
import luban.environment.contents;
import luban.subos.core;
import luban.subos.core.preset;
import mcpplibs.mtest;
import mcpplibs.os.env;

using namespace mcpplibs::mtest;
using namespace luban;
namespace subos = luban::subos;

namespace {
using Words = std::vector<std::string>;

struct Here {
    std::set<std::string>              directories {"/usr", "/lib64", "/etc", "/home/me/.cargo/bin", "/home/me/.npm/_cacache", "/home/me/.xlings", "/home/me/.xlings/subos", "/home/me/.xlings/subos/box", "/home/me/.xlings/subos/current",
                                                       "/home/me/.xlings/subos/default", "/home/me/.xlings/subos/other", "/home/me/notes", "/home/me/.omp", "/opt/tool/bin"};
    std::map<std::string, std::string> links;
    Words                              finds {"/home/me/.xlings/subos/box/bin", "/usr/bin"};
    std::map<std::string, Words>       beneath {{"/home/me/.xlings", {"bin", "data", "run", "subos"}}, {"/home/me/.xlings/subos", {"box", "default", "other"}},
                                                {"/home/me/.xlings/subos/box", {"bin", "home", "tmp", "usr"}}, {"/home/me/.xlings/subos/default", {"bin", "lib"}}};

    Around around(std::string program = "/usr/bin/sh") const {
        return {.home = "/home/me", .typed = program, .program = program, .finds = finds, .luban = {"/opt/luban/bin/okrun"}, .cache = "",
                .door = "/run/luban/7/door",
                .there = [this](const std::string& d) { return directories.contains(d); },
                .in = [this](const std::string& d) { const auto it = beneath.find(d); return it == beneath.end() ? Words{} : it->second; },
                .real = [this](const std::string& f) { const auto it = links.find(f); return it == links.end() ? f : it->second; },
                .given = [](const std::vector<subos::Place>&) { return true; },
                .reached = [](const std::string&) { return true; },
                .package = [](const std::string& name) -> std::expected<Package, subos::Problem> {
                    if (name == "xim:git") return Package{{"/packages/git/2", "/packages/ssl/1"}, {{.name = "git", .file = "/packages/git/2/bin/git"}}};
                    return std::unexpected(subos::Problem{name, "is not installed", "xlings install " + name});
                },
                .tools = "/home/me/.luban/runs/7/own/tools"};
    }
};

Definition defined(std::string_view toml = "") {
    auto d = read_definition(toml, "e");
    expect(fatal(d.has_value())) << (d ? "" : d.error().front().where + d.error().front().what);
    d->environment.places = {{.at = "/work", .from = "xfs:app", .write = true}};
    return std::move(*d);
}

struct Whole { subos::Environment environment; Problems wrong; Outfit outfit; };
Whole completed(const Definition& d, const Around& around, const Wants& needs = {}) {
    Whole out {.environment = d.environment, .wrong = {}, .outfit = {}};
    out.outfit = complete(out.environment, d, needs, around, out.wrong);
    return out;
}
std::string from(const Whole& w, std::string_view at) {
    const auto it = std::ranges::find(w.environment.places, at, &subos::Place::at);
    return it == w.environment.places.end() ? "" : it->from + (it->write ? " w" : "");
}
}  // namespace

UTest Surroundings__OnlyWhatIsNamedIsThere{"Surroundings.OnlyWhatIsNamedIsThere", tag{"run"}, clause{"RUN-CONFINED"}, [] {
    const Here here;
    const auto w = completed(defined(), here.around());
    expect(eq(w.wrong.size(), 0uz));
    expect(eq(from(w, "/work"), "xfs:app w") && eq(from(w, "/usr"), "host:/usr") && eq(from(w, "/home/me/.cargo/bin"), "host:/home/me/.cargo/bin"));
    expect(eq(from(w, "/home/me/.npm/_cacache"), "apart:/home/me/.npm/_cacache w"));
    expect(eq(from(w, "/home/me"), "own:home w") && eq(from(w, "/tmp"), "own:tmp w"));
    expect(eq(from(w, "/opt/luban/bin"), "host:/opt/luban/bin") && eq(from(w, "/run/luban/7/door"), "luban:door"));
    // Neither what nobody named nor a directory that is not there.
    expect(eq(from(w, "/home/me/notes"), "") && eq(from(w, "/lib"), ""));
    for (const auto& p : w.environment.places)
        if (p.write) expect(made_for_the_run(p) || p.from.starts_with(kApart) || p.from.starts_with(kBranched)) << p.at << p.from;
    expect(w.environment.network == subos::Network::none);
    const auto wrong = subos::problems(w.environment);
    expect(wrong.empty()) << (wrong.empty() ? "" : wrong.front().where + " " + wrong.front().what);
}};

// A directory of tools that holds the homes of others shows its tools.
UTest Surroundings__OfADirectoryOnlyWhatIsMeantIsShown{"Surroundings.OfADirectoryOnlyWhatIsMeantIsShown", tag{"run"}, clause{"RUN-CONFINED"}, [] {
    const Here here;
    const auto w = completed(defined(), here.around());
    for (const auto* given : {"/home/me/.xlings", "/home/me/.xlings/subos/box"}) expect(eq(from(w, given), std::string{"host:"} + given)) << given;
    for (const auto* covered : {"/home/me/.xlings/run", "/home/me/.xlings/subos", "/home/me/.xlings/subos/box/home", "/home/me/.xlings/subos/box/tmp"})
        expect(eq(from(w, covered), std::string{"empty:"} + covered)) << covered;
    for (const auto* no_place : {"/home/me/.xlings/bin", "/home/me/.xlings/subos/box/usr", "/home/me/.xlings/subos/default", "/home/me/.xlings/subos/other"}) expect(eq(from(w, no_place), "")) << no_place;
    // A run asked for in it cannot have the rest by another name.
    auto more = w.environment;
    more.places.push_back({.at = "/x", .from = "host:/home/me/.xlings/subos/box/home"});
    expect(!subos::wider(w.environment, more).empty());
    for (const auto* whole : {"host:/home/me/.xlings/subos/box", "host:/home/me/.xlings/subos/other"}) {
        more.places.back().from = whole;
        expect(!subos::wider(w.environment, more).empty()) << whole;
    }
    // What a person names there they mean.
    const auto named = completed(defined("[has]\nfiles = [{ at = \"~/.xlings/subos/box/home\" }]\n"), [&] { auto a = here.around(); a.there = [](const std::string&) { return true; }; return a; }());
    expect(eq(from(named, "/home/me/.xlings/subos/box/home"), "host:/home/me/.xlings/subos/box/home"));
}};

UTest Surroundings__TheDirectoriesOfThePathAreTheVariables{"Surroundings.TheDirectoriesOfThePathAreTheVariables", tag{"run"}, clause{"RUN-CONFINED"}, [] {
    const auto list = [](const Words& all) { return mcpplibs::os::env::join_list(all | std::ranges::to<std::vector<std::filesystem::path>>()); };
    // Where a system writes them another way (Windows), they are beneath a volume.
    const std::string top = list({"/a"}) == "/a" ? "" : "C:";
    expect(eq(finds_in({"HOME=/home/me", "path=" + list({top + "/other"}), "PATH=" + list({top + "/a/bin", "here", top + "/b", top + "/a/bin"})}), Words{top + "/a/bin", top + "/b"}));
    expect(eq(finds_in({"Path=" + list({top + "/a"})}), Words{top + "/a"}));
    expect(finds_in({}).empty() && finds_in({"PATH", "PATHS=/a", "PATH="}).empty());
}};

// Of the environments of xlings those are there that programs are found in: by the directories of the path, by where a
// link among them leads, and by the program's own file. A person may have any number of others.
UTest Surroundings__OfManyThoseInUseAreThere{"Surroundings.OfManyThoseInUseAreThere", tag{"run"}, clause{"RUN-CONFINED"}, [] {
    constexpr std::string_view kTop = "/home/me/.xlings/subos";
    const auto those = [&](const Around& around) {
        std::set<std::string> out;
        for (const auto& p : completed(defined(), around).environment.places)
            if (const auto at = p.at.starts_with(kTop) && p.at.size() > kTop.size() ? p.at.substr(kTop.size() + 1) : ""; !at.empty() && !at.contains('/')) out.insert(at);
        return out;
    };
    using Names = std::set<std::string>;
    Here here;
    for (int i = 0; i < 100; ++i) {
        const auto one = std::format("many{}", i);
        here.directories.insert(std::format("{}/{}", kTop, one));
        here.beneath[std::string{kTop}].push_back(one);
        here.beneath[std::format("{}/{}", kTop, one)] = {"bin", "home", "tmp"};
    }
    expect(those(here.around()) == Names{"box"});
    expect(completed(defined(), here.around()).environment.places.size() < 20uz);
    here.links = {{"/home/me/.xlings/subos/current/bin", "/home/me/.xlings/subos/default/bin"}};
    here.finds = {"/home/me/.xlings/subos/current/bin"};
    expect(those(here.around()) == Names{"current", "default"});
    expect(those(here.around("/home/me/.xlings/subos/other/bin/tool")) == Names{"current", "default", "other"});
    here.finds = {"/usr/bin", "bin", "/home/me/.xlings/subos", "/home/me/.xlings/subos/gone/bin"};
    expect(those(here.around()).empty());
    // Named as a whole they are all there, each without what is a home of its own in it, and nothing stands at a link.
    here.finds = {"/home/me/.xlings/subos/current/bin"};
    here.beneath[std::string{kTop}] = {"box", "default"};
    const auto named = completed(defined("[has]\nfiles = [{ at = \"~/.xlings/subos\" }]\n"), here.around());
    expect(eq(from(named, kTop), std::format("host:{}", kTop)) && those(here.around()) == Names{"current", "default"});
    for (const auto* no_place : {"current", "default", "box"}) expect(eq(from(named, std::format("{}/{}", kTop, no_place)), "")) << no_place;
    expect(eq(from(named, std::format("{}/box/home", kTop)), std::format("empty:{}/box/home", kTop)));
    // One that whoever asks does not have is not had by finding programs in it.
    here.finds = {"/home/me/.xlings/subos/box/bin"};
    auto around = here.around();
    around.given = [](const std::vector<subos::Place>& all) { return std::ranges::none_of(all, [](const auto& p) { return p.from.starts_with(kHost) && p.from.ends_with("/box"); }); };
    expect(those(around).empty());
}};

// xlings is where the person has it, and what luban knows of it is said of that.
UTest Surroundings__XlingsIsWhereThePersonHasIt{"Surroundings.XlingsIsWhereThePersonHasIt", tag{"run"}, clause{"RUN-CONFINED"}, [] {
    Here here;
    here.directories = {"/usr", "/home/me/.xlings", "/srv/x", "/srv/x/subos", "/srv/x/subos/box", "/srv/x/subos/other"};
    here.finds   = {"/srv/x/subos/box/bin"};
    here.beneath = {{"/srv/x", {"bin", "data", "run", "subos"}}, {"/srv/x/subos", {"box", "other"}}, {"/srv/x/subos/box", {"bin", "home"}}};
    auto around  = here.around();
    around.xlings = "/srv/x";
    const auto w = completed(defined(), around);
    for (const auto* given : {"/srv/x", "/srv/x/subos/box"}) expect(eq(from(w, given), std::string{"host:"} + given)) << given;
    for (const auto* covered : {"/srv/x/run", "/srv/x/subos", "/srv/x/subos/box/home"}) expect(eq(from(w, covered), std::string{"empty:"} + covered)) << covered;
    expect(eq(from(w, "/home/me/.xlings"), ""));
    // Where it has no environments nothing stands for them.
    here.directories.erase("/srv/x/subos");
    expect(eq(from(completed(defined(), around), "/srv/x/subos"), ""));
    // A directory that holds the person's home, or all there is, is none to give.
    for (const auto* wide : {"/", "/home", "/home/me"}) {
        here.directories.insert(wide);
        around.xlings = wide;
        const auto all = completed(defined(), around);
        expect(std::ranges::none_of(all.environment.places, [&](const auto& p) { return p.from == std::string{"host:"} + wide; })) << wide;
    }
}};

UTest Surroundings__APersonsWordComesFirst{"Surroundings.APersonsWordComesFirst", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    const Here here;
    const auto d = defined(R"toml(
[has]
base    = "none"
connect = ["models", "example.org"]
[[has.files]]
at   = "project"
hide = [".env"]
[[has.files]]
at    = "~/notes"
write = true
[[has.files]]
at   = "/docs"
from = "host:~/notes"
[[has.files]]
at   = "~"
from = "own:elsewhere"
)toml");
    const auto w = completed(d, here.around());
    expect(eq(w.wrong.size(), 0uz)) << (w.wrong.empty() ? "" : w.wrong.front().what);
    expect(eq(from(w, "/home/me/notes"), "host:/home/me/notes w") && eq(from(w, "/docs"), "host:/home/me/notes") && eq(from(w, "/home/me"), "own:elsewhere"));
    expect(eq(from(w, "/home/me/.cargo/bin"), "")) << "without the system's directories, the person's tools are not there either";
    expect(eq(from(w, "/usr/bin"), "host:/usr/bin")) << "the program is, whatever is left out";
    expect(eq(w.environment.places.front().hidden, Words{".env"}));
    expect(w.environment.network == subos::Network::named && std::ranges::contains(w.environment.hosts, "example.org") && w.environment.hosts.size() > 1);
    expect(!std::ranges::contains(w.environment.hosts, "models"));
}};

UTest Surroundings__WhatCannotBeGivenIsSaid{"Surroundings.WhatCannotBeGivenIsSaid", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    const Here here;
    const auto d = defined("[[has.files]]\nat = \"/nowhere\"\n[[has.files]]\nat = \"/\"\n[[has.files]]\nat = \"/x\"\nfrom = \"web:x\"\n");
    const auto w = completed(d, here.around());
    expect(eq(w.wrong.size(), 3uz));
    // A program that lies in the home, or at the top, would need all of it to be given.
    expect(eq(completed(defined(), here.around("/home/me/tool")).wrong.size(), 1uz));
    expect(eq(completed(defined(), here.around("/tool")).wrong.size(), 1uz));
    expect(eq(completed(defined("[[has.files]]\nat = \"/opt/tool/bin\"\n"), here.around("/opt/tool/bin/t")).wrong.size(), 0uz));
}};

UTest Surroundings__WhatAPersonPutBesideTheSystemIsGivenByName{"Surroundings.WhatAPersonPutBesideTheSystemIsGivenByName", tag{"run"}, clause{"RUN-CONFINED"}, [] {
    Here here;
    here.directories.insert_range(std::vector<std::string>{"/opt", "/opt/homebrew"});
    here.links = {{"/opt/homebrew/bin/node", "/opt/homebrew/Cellar/node/1/bin/node"}};
    expect(eq(from(completed(defined(), here.around()), "/opt"), "host:/opt")) << "a system's own, elsewhere";

    const auto there = [&](std::string program) {
        auto out    = here.around(std::move(program));
        out.persons = {"/opt"};
        return out;
    };
    const auto w = completed(defined(), there("/usr/bin/sh"));
    expect(eq(w.wrong.size(), 0uz) && eq(from(w, "/opt"), "") && eq(from(w, "/usr"), "host:/usr"));
    expect(eq(from(w, "/opt/luban/bin"), "host:/opt/luban/bin")) << "luban's own files are what it is started from";

    const auto none = completed(defined(), there("/opt/homebrew/bin/node"));
    expect(fatal(eq(none.wrong.size(), 1uz)));
    expect(none.wrong.front().help.contains(R"(files = [{ at = "/opt/homebrew" }])")) << none.wrong.front().help;
    const auto named = completed(defined("[[has.files]]\nat = \"/opt/homebrew\"\n"), there("/opt/homebrew/bin/node"));
    expect(eq(named.wrong.size(), 0uz) && eq(from(named, "/opt/homebrew"), "host:/opt/homebrew") && eq(from(named, "/opt"), ""));
}};

UTest Surroundings__AProgramIsFoundWhereItsNameLeads{"Surroundings.AProgramIsFoundWhereItsNameLeads", tag{"run"}, clause{"RUN-CONFINED"}, [] {
    Here here;
    here.links = {{"/opt/tool/bin/t", "/srv/store/t-1/bin/t"}};
    const auto w = completed(defined(), here.around("/opt/tool/bin/t"));
    expect(eq(w.wrong.size(), 0uz));
    expect(eq(from(w, "/opt/tool/bin"), "host:/opt/tool/bin") && eq(from(w, "/srv/store/t-1/bin"), "host:/srv/store/t-1/bin"));
}};

UTest Surroundings__WhatAProgramNeedsIsGivenAsFarAsTheOneThatAsksHasIt{"Surroundings.WhatAProgramNeedsIsGivenAsFarAsTheOneThatAsksHasIt", tag{"run"}, clause{"RUN-NEVER-MORE"}, [] {
    const Here  here;
    const Wants needs {.places = {{.at = "~/.omp", .write = true}, {.at = "~/.omp-new", .write = true}, {.at = "~/.omp-read"}}, .hosts = {"a.example", "b.example"}};
    const auto  all = completed(defined(), here.around(), needs);
    expect(eq(from(all, "/home/me/.omp"), "host:/home/me/.omp w"));
    expect(eq(from(all, "/home/me/.omp-new"), "host:/home/me/.omp-new w")) << "it is made for the program";
    expect(eq(from(all, "/home/me/.omp-read"), "")) << "nothing to read";
    expect(eq(all.environment.hosts, Words{"a.example", "b.example"}));

    auto less    = here.around();
    less.given   = [](const std::vector<subos::Place>& all) { return !all.front().at.starts_with("/home/me/.omp") && all.front().at != "/home/me/.cargo/bin"; };
    less.reached = [](const std::string& h) { return h == "b.example"; };
    const auto w = completed(defined(), less, needs);
    expect(eq(w.wrong.size(), 0uz)) << "nobody stated it";
    expect(eq(from(w, "/home/me/.omp"), "") && eq(from(w, "/home/me/.cargo/bin"), "") && eq(w.environment.hosts, Words{"b.example"}));
}};

UTest Surroundings__AnAgreedOneOnlyAddsWhatIsStated{"Surroundings.AnAgreedOneOnlyAddsWhatIsStated", tag{"run"}, clause{"RUN-DEFINITION"}, [] {
    const Here here;
    auto d = defined("like = \"branch\"\n[[has.files]]\nat = \"~/notes\"\n");
    const auto w = completed(d, here.around(), {.places = {{.at = "~/.omp", .write = true}}, .hosts = {"a.example"}});
    expect(eq(w.environment.places.size(), 2uz) && eq(from(w, "/home/me/notes"), "host:/home/me/notes"));
    expect(w.environment.network == subos::Network::all && w.environment.hosts.empty());
}};

UTest Surroundings__AToolIsItsPackageAndWhatThatNeeds{"Surroundings.AToolIsItsPackageAndWhatThatNeeds", tag{"run"}, clause{"RUN-TOOLS"}, [] {
    const Here here;
    auto around  = here.around("");
    around.typed = "git";
    const std::string both = "tools = [\"xim:git\"]\n", none = "[has]\nbase = \"none\"\n" + both, host = "[has]\n" + both;
    const auto w = completed(defined(none), around);
    expect(eq(w.wrong.size(), 0uz)) << (w.wrong.empty() ? "" : w.wrong.front().what);
    expect(eq(from(w, "/packages/git/2"), "host:/packages/git/2") && eq(from(w, "/packages/ssl/1"), "host:/packages/ssl/1"));
    expect(eq(from(w, "/usr"), "own:tools") && eq(from(w, "/lib64"), "own:tools/lib64")) << "they stand in for the system's directories";
    expect(eq(w.outfit.program, "/usr/bin/git") && eq(w.outfit.tools, "/usr/bin"));
    // Beside the system's directories they have one of their own; so they do where nothing is held.
    const auto beside = completed(defined(host), around);
    expect(eq(from(beside, "/usr"), "host:/usr") && eq(from(beside, "/home/me/.luban/runs/7/own/tools"), "own:tools"));
    expect(eq(beside.outfit.program, "/home/me/.luban/runs/7/own/tools/bin/git") && eq(beside.outfit.tools, "/home/me/.luban/runs/7/own/tools/bin"));
    const auto agreed = completed(defined("like = \"branch\"\n" + host), around);
    expect(eq(agreed.outfit.program, "/home/me/.luban/runs/7/own/tools/bin/git") && eq(from(agreed, "/packages/git/2"), ""));
    // Named by its file, a program is that file; where nobody has it, that is said, and so is a tool that is not there.
    // Its name there ends as those of this system's programs do.
    around.ending = ".exe";
    expect(eq(completed(defined(host), around).outfit.program, "/home/me/.luban/runs/7/own/tools/bin/git.exe"));
    around.typed = around.program = "/usr/bin/git";
    expect(eq(completed(defined(host), around).outfit.program, "/usr/bin/git"));
    around.typed = "hg", around.program = "";
    expect(eq(completed(defined(host), around).wrong.size(), 1uz));
    expect(eq(completed(defined("[has]\ntools = [\"xim:hg\"]\n"), here.around()).wrong.front().help, "xlings install xim:hg"));
}};
