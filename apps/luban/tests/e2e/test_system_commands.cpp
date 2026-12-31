// The commands that make and change the systems of a person, against an xlings that is this test program: it answers its interface and
// lays a system out as xlings does, whose shell and whose other programs are this program as well.
import std;
import luban.test;
import luban.image;
import luban.image.tar;
import luban.subos.core;
import mcpplibs.mtest;
import mcpplibs.os.fs;
import mcpplibs.os.process;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace testing;

namespace {
using Words = std::vector<std::string>;

// ── the xlings of these cases ─────────────────────────────────────────
//
// It is asked where the person has it, and for what is done to a system at `/xlings`, in the environment luban starts it in: it finds the
// directory it laid out there itself, and nothing of this system. With a file `older` in its directory it is one from before that.
//
// Beside its answers it does what files in its directory say: `newest` is the version of luban's own edition, `fails` keeps it from making
// anything, `full` from laying out the directory of the systems, `breaks` has the next generation begin no program, `waits` keeps it from beginning for a while, `without-network` leaves it with
// the packages it has or is given, `meanwhile` has somebody change a system while a generation of it waits, and `without-generations` is one
// from before those were asked for.

std::string word(const Json& of, const char* name) { return of.is_object() ? of.value(name, std::string{}) : std::string{}; }
void say(const Json& event) { std::println("{}", event.dump()); }
void data(std::string_view kind, const Json& payload) { say({{"kind", "data"}, {"dataKind", kind}, {"payload", payload}}); }
int  error(std::string_view what, std::string_view help = "") { return say({{"kind", "error"}, {"message", what}, {"hint", help}}), 1; }

struct Answering {
    static constexpr const char* kSaid[] = {"newest", "fails", "breaks", "without-network", "fetches-nothing", "meanwhile", "without-generations"};

    fs::path    at {std::getenv("XLINGS_HOME")}, domain = at.filename() == "private" || at == "/xlings" ? at : at / "domains/xlings/private";    // it may be asked there itself
    std::string newest = fs::exists(at / "newest") ? read(at / "newest") : "2";

    fs::path instance(const std::string& name) const { return domain / "subos" / name; }
    fs::path owners(const std::string& name) const { return domain / "config/subos" / name / "instance.json"; }
    Json     json(const fs::path& file) const { return Json::parse(read(file)); }

    // What a system of that package is made of, the uppermost first.
    std::optional<Json> layers(std::string ref) const {
        const Json tiny {{"ref", std::format("luban:tiny@{}", ref.starts_with("luban:tiny@") ? ref.substr(11) : newest)}, {"index", "xim"}, {"manifest", {{"packages", {"xim:shell@1"}}}}};
        if (ref.starts_with("luban:tiny")) return Json::array({tiny});
        if (ref.starts_with("my:os")) return Json::array({Json{{"ref", "my:os@1"}, {"index", "mine"}, {"manifest", {{"packages", {"my:tool@1"}}}}}, tiny});
        return std::nullopt;
    }
    static fs::path prepared(const fs::path& system, int number) { return system / "root.gen" / std::format(".{}-prepared", number); }
    int current(const std::string& name) const {
        std::error_code none;
        const auto to = fs::read_symlink(instance(name) / "root", none);
        return none ? 0 : std::stoi(to.filename().string());
    }
    // One generation more, with these programs beside its shell and of that edition: whole, and not in effect.
    int prepare(const std::string& name, const std::set<std::string>& programs, const Json& of, std::string_view reason) const {
        const auto system = instance(name);
        int next = 1;
        while (fs::exists(system / "root.gen" / std::to_string(next)) || fs::exists(prepared(system, next)) || fs::exists(system / "content" / std::format("{}.json", next))) ++next;
        const auto usr = prepared(system, next) / "usr";
        fs::create_directories(usr / "bin");
        for (const auto& p : programs) fs::create_symlink("/xlings/data/xpkgs/xim-x-shell/1/bin/tool", usr / "bin" / p);
        fs::create_symlink(std::format("/xlings/data/xpkgs/xim-x-shell/1/bin/{}", fs::remove(at / "breaks") ? "broken" : "sh"), usr / "bin/sh");
        write(system / "content" / std::format("{}.json", next), Json{{"base", current(name)}, {"programs", programs}, {"edition", of}, {"reason", reason}}.dump());
        return next;
    }
    // In effect, with what it is made of, in one step.
    void take(const std::string& name, int number) const {
        const auto system = instance(name);
        if (fs::exists(prepared(system, number))) fs::rename(prepared(system, number), system / "root.gen" / std::to_string(number));
        fs::remove(system / "root");
        fs::create_symlink(std::format("root.gen/{}", number), system / "root");
        const auto is = json(system / "content" / std::format("{}.json", number));
        packages(name, is["programs"].get<std::set<std::string>>());
        edition(name, is["edition"]);
    }
    Json generations(const std::string& name) const {
        const auto system = instance(name);
        auto       all    = Json::array();
        for (int n = 1; fs::exists(system / "content" / std::format("{}.json", n)); ++n) {
            const bool waits = fs::exists(prepared(system, n));
            if (!waits && !fs::exists(system / "root.gen" / std::to_string(n))) continue;
            const auto is = json(system / "content" / std::format("{}.json", n));
            all.push_back({{"number", n}, {"base", is["base"]}, {"state", waits ? "prepared" : n == current(name) ? "current" : "earlier"}, {"created", waits ? "2999-01-01T00:00:00Z" : "2026-01-01T00:00:00Z"}, {"reason", is["reason"]}, {"kept", false}});
        }
        return {{"current", current(name)}, {"previous", json(system / "content" / std::format("{}.json", current(name)))["base"]}, {"all", all}};
    }
    int refused(const std::string& name, std::string_view why) const { return data("generation_refused", {{"name", name}, {"why", why}}), error(std::format("'{}': {}", name, why)); }
    int prepare(const std::string& name, const Json& with) const {
        const auto of = layers(with["change"]["edition"].get<std::string>());
        if (!of) return error("is not found");
        if (with["change"].size() != 1) return error("is more than an edition");
        auto programs = now(name);
        programs.insert("of-" + (*of)[0]["ref"].get<std::string>().substr(11));
        const int number = prepare(name, programs, *of, word(with, "reason"));
        // Somebody else changes it before this one is taken.
        if (fs::remove(at / "meanwhile")) take(name, prepare(name, now(name), *layers(json(owners(name))["edition"]["ref"]), "meanwhile"));
        return data("generation", {{"name", name}, {"number", number}, {"base", json(instance(name) / "content" / std::format("{}.json", number))["base"]}, {"state", "prepared"}}), 0;
    }
    void packages(const std::string& name, const std::set<std::string>& programs) const {
        auto of = json(instance(name) / ".xlings.json");
        of["workspace"] = Json::object();
        for (const auto& p : programs) of["workspace"][p] = {{"active", "1"}}, of["configured"]["xim:" + p + "@1"] = 1;
        write(instance(name) / ".xlings.json", of.dump());
    }
    std::set<std::string> now(const std::string& name) const {
        std::set<std::string> out;
        for (const auto& [p, is] : json(instance(name) / ".xlings.json")["workspace"].get<Json::object_t>()) out.insert(p);
        return out;
    }
    void edition(const std::string& name, const Json& of) const {
        write(owners(name), Json{{"kind", "rootfs"}, {"owner", "luban"}, {"edition", {{"ref", of[0]["ref"]}, {"index", of[0]["index"]}, {"chain", of.size() > 1 ? Json::array({of[1]["ref"]}) : Json::array()}, {"chain_index", of.size() > 1 ? Json::array({of[1]["index"]}) : Json::array()}, {"packages", {{"xim:tool", "1"}}}}}}.dump());
        write(instance(name) / "rootfs/etc/os-release", std::format("PRETTY_NAME=\"Tiny {}\"\n", of.back()["ref"].get<std::string>().substr(11)));
    }

    // The directory of the systems, as it is started there: a program of this system's is none there, so it has this one beside it.
    int prepare(std::string_view asked) const {
        const auto bin = domain / "bin";
        fs::create_directories(domain / "tmp");
        for (const auto& home : {at, domain}) fs::create_directories(home / "data/runtimedir");
        write(domain / ".xlings-domain.json", R"({"logical_home": "/xlings"})");
        fs::remove(bin / "tool");
        fs::copy_file(agent("exit", {}).front(), bin / "tool");
        write(bin / "xlings", "#!/xlings/bin/tool --mtest-child\n");
        for (const auto* p : {"tool", "xlings"}) static_cast<void>(os::fs::set_executable(bin / p, true));
        for (const auto* one : kSaid) {
            fs::remove(domain / one);
            if (fs::exists(at / one)) fs::copy_file(at / one, domain / one);
        }
        fs::remove(at / "breaks"), fs::remove(at / "meanwhile");
        return data("domain", {{"at", asked}, {"home", luban::plain(domain.string())}, {"downloads", luban::plain((at / "data/runtimedir").string())},
                               {"sets", {{"XLINGS_HOME", asked}, {"HOME", asked}, {"PATH", "/xlings/bin:/bin"}}}, {"passes", {"XLINGS_NON_INTERACTIVE", "https_proxy"}}}), 0;
    }

    // What it was given stands where its own packages are. As xlings does, it has no place for that before there is a system, and holds a
    // package for broken whose programs were counted by another.
    std::string place(const fs::path& given) const {
        if (!fs::exists(domain / ".xlings-domain.json")) return "domain ownership must be a readable regular file";
        const bool had = fs::exists(domain / "data/xpkgs/xim-x-shell");
        // What is there stays: a package by its version, an index by its name.
        const auto put = [](const fs::path& from, const fs::path& to) {
            if (fs::exists(to)) return;
            fs::create_directories(to.parent_path());
            fs::copy(from, to, fs::copy_options::recursive | fs::copy_options::copy_symlinks);
        };
        for (const auto& package : fs::directory_iterator{given / "payloads"})
            for (const auto& version : fs::directory_iterator{package.path()}) put(version.path(), domain / "data/xpkgs" / package.path().filename() / version.path().filename());
        for (const auto& index : fs::directory_iterator{given / "index"}) put(index.path(), domain / "data" / index.path().filename());
        return !had && read(domain / "data/xpkgs/xim-x-shell/1/.xpkg-install.json").contains("registered") ? "download failed" : "";
    }

    int make(const std::string& name, const std::string& from, bool dry, const std::string& given) const {
        if (from.empty()) {
            write(domain / ".xlings-domain.json", R"({"logical_home": "/xlings"})");
            fs::create_directories(domain / "data/xpkgs");
            return 0;
        }
        const auto of = layers(from);
        if (!of) return error(std::format("{} is not found", from));
        if (dry) return data("subos_plan", {{"layers", *of}, {"packages", {"xim:shell@1"}}}), 0;
        say({{"kind", "progress"}, {"message", "installed xim:shell@1"}, {"percent", 1.0}});
        write(at / "config/subos" / name / "instance.json", "{}");
        if (fs::exists(at / "fails")) {
            // It takes back what it has here, and not what it knows of it in the domain.
            fs::remove_all(at / "config/subos" / name);
            write(owners(name), "{}");
            write(domain / "subos" / std::format(".unfinished-{}-7", name) / "half", "x");
            return error("there is no room\nfor it", std::format("xlings subos remove {}", name));
        }
        if (const auto why = given.empty() ? std::string{} : place(given); !why.empty()) return error(why);
        write(domain / ".xlings-domain.json", R"({"logical_home": "/xlings"})");
        if (given.empty()) write(domain / "data/xim-pkgindex/pkgs/shell", "about it"), write(domain / "data/xim-pkgindex/.git/config", "its history");
        const auto shell = domain / "data/xpkgs/xim-x-shell/1/bin";
        if (!fs::exists(shell / "tool")) {
            if (fs::exists(at / "without-network")) return error("download failed");
            write(shell / "../.xpkg-install.json", R"({"registered": 2, "revision": 1})");
            fs::create_directories(shell);
            fs::copy_file(at == "/xlings" ? fs::path{"/xlings/bin/tool"} : fs::path{agent("exit", {}).front()}, shell / "tool");
            write(shell / "sh", "#!/usr/bin/tool --mtest-child\n");
            write(shell / "broken", "#!/usr/bin/none\n");
            for (const auto* p : {"tool", "sh", "broken"}) static_cast<void>(os::fs::set_executable(shell / p, true));
        }
        const auto root = instance(name) / "rootfs";
        for (const auto* own : {"dev", "etc", "home", "proc", "root", "run", "tmp", "usr", "var/tmp", "xlings"}) fs::create_directories(root / own);
        write(root / "etc/passwd", "root:x:0:0:root:/root:/bin/sh\n");
        write(root / "etc/group", "root:x:0:\n");
        fs::create_symlink("usr/bin", root / "bin");
        write(instance(name) / ".xlings.json", Json{{"from", from}, {"packages", {"xim:shell@1"}}}.dump());
        take(name, prepare(name, {"tool"}, *of, "workspace change"));
        return 0;
    }
    int upgrade(const std::string& name, const std::string& to, bool dry) const {
        auto       of   = json(owners(name));
        const auto was  = of["edition"]["ref"].get<std::string>(), is = std::format("luban:tiny@{}", to.empty() ? newest : to);
        data("subos_upgrade_plan", {{"from", was}, {"to", is}, {"up_to_date", was == is}, {"upgrade", {{{"key", "xim:shell"}, {"from", "1"}, {"to", "1.1"}}}}, {"add", Json::array()}, {"keep", Json::array()}});
        return dry ? 0 : error("is not asked for any more");
    }
    int subos(const Words& words) const {
        const auto value = [&](std::string_view option) { const auto it = std::ranges::find(words, option); return it == words.end() ? std::string{} : *std::next(it); };
        const bool dry   = std::ranges::contains(words, "--dry-run");
        if (words[0] == "new") return make(words[1], value("--from"), dry, value("--offline-from"));
        if (words[0] == "upgrade") return upgrade(words[1], value("--to"), dry);
        if (words[0] != "remove") return error("is no such command");
        if (!fs::exists(instance(words[1]))) return fs::remove_all(at / "config/subos" / words[1]) != 0 ? 0 : error("not found");
        for (const auto& gone : {instance(words[1]), at / "config/subos" / words[1], domain / "config/subos" / words[1]}) fs::remove_all(gone);
        return 0;
    }
    int answer(const std::string& asked, const Json& with) const {
        if (asked == "domain_prepare" && !fs::exists(at / "older")) return fs::exists(at / "full") ? error("No space left on device") : prepare(word(with, "at"));
        if (asked == "subos_command") return subos(with["argv"].get<Words>());
        if (asked == "search_packages") {
            const bool desktops = word(with, "category") == "luban-desktop";
            const Json tiny {{"namespace", "luban"}, {"name", "tiny"}, {"index", "xim"}, {"version", newest}, {"description", "small"}, {"status", "stable"}}, core {{"namespace", "luban"}, {"name", "core"}, {"index", "xim"}, {"version", newest}};
            return data("packages", desktops ? Json::array({Json{{"namespace", "luban"}, {"name", "labwc"}, {"index", "xim"}}}) : Json::array({core, tiny, Json{{"namespace", "my"}, {"name", "os"}, {"index", "mine"}}})), 0;
        }
        if (asked == "package_info") {
            const auto target = word(with, "target"), bare = target.substr(0, target.find('@'));
            if (bare != "my:os" && bare != "xim:one") return error(std::format("package '{}' not found\nin any index", target), "xlings update");
            const auto colon = bare.find(':');
            return data("package_info", {{"namespace", bare.substr(0, colon)}, {"name", bare.substr(colon + 1)}, {"index", bare == "my:os" ? "mine" : "xim"}, {"version", "1"}, {"type", bare == "my:os" ? "subos" : "package"}}), 0;
        }
        if (asked == "install_packages") {
            const auto name = word(with, "subos");
            if (fs::exists(at / "fetches-nothing")) return error("nothing answers");
            auto       programs = now(name);
            const auto before   = programs.size();
            for (const auto& target : with["targets"].get<Words>()) programs.insert(target.substr(target.find(':') + 1, target.find('@') - target.find(':') - 1));
            if (programs.size() != before) take(name, prepare(name, programs, *layers(json(owners(name))["edition"]["ref"]), "workspace change"));
            return 0;
        }
        // One from before a system was changed as a whole knows none of these.
        if (const auto name = word(with, "subos"); asked.ends_with("_generation") && !fs::exists(at / "without-generations")) {
            const auto number = with.value("number", 0);
            if (asked == "prepare_generation") return prepare(name, with);
            if (asked == "take_generation") return with["expected"].get<int>() != current(name) ? refused(name, "moved") : (take(name, number), 0);
            if (asked == "drop_generation") return number == current(name) ? refused(name, "in_effect") : (fs::remove_all(prepared(instance(name), number)), fs::remove_all(instance(name) / "root.gen" / std::to_string(number)), 0);
        }
        if (asked == "environment_info") return data("environment_info", {{"environment", word(with, "name")}, {"generations", generations(word(with, "name"))}}), 0;
        return error("unknown capability: " + asked);
    }
};

int answers(std::vector<std::string> a) {
    const Answering xlings;
    // As a person types it: `install --subos <system> <packages>`.
    if (a.at(0) == "install") return xlings.answer("install_packages", {{"subos", a.at(2)}, {"targets", Words{a.begin() + 3, a.end()}}});
    if (a.at(1) == "--version") return std::println("{}", Json{{"version", "2026.1.1"}, {"protocol_version", "1.24"}}.dump()), 0;
    std::ofstream{xlings.at / "asked", std::ios::app} << a.at(1) << " " << a.at(3) << "\n";
    if (fs::remove(xlings.at / "waits")) std::this_thread::sleep_for(6s);
    const int status = xlings.answer(a.at(1), Json::parse(a.at(3)));
    say({{"kind", "result"}, {"exitCode", status}});
    return status;
}
const child kXlings{"xlings", answers}, kXlingsThere{"/xlings/bin/xlings", answers};

// The shell of its systems, started by its first line: all that is asked of it works.
const child kShell{"/bin/sh", [](std::vector<std::string> a) { return a.size() == 2 && a.at(0) == "-c" ? 0 : 9; }};

struct Owner : Person {
    fs::path xlings = itself / ".xlings", domain = xlings / "domains/xlings/private";

    Owner() : Person(About::finding) {
        if (!can().images) skip("nothing here starts an image as a program");
        std::string starts;
        for (const auto& w : child_command("xlings", {})) starts += std::format("'{}' ", w);
        for (const auto& at : {xlings, domain}) {
            write(at / "bin/xlings", std::format("#!/bin/sh\nexec {}\"$@\"\n", starts));
            static_cast<void>(os::fs::set_executable(at / "bin/xlings", true));
        }
        // What a system begins with, of which nothing here is asked but its names.
        write(itself / "machine/busybox", "#!/bin/sh\necho sh\necho cat\n");
        write(itself / "machine/ca-certificates.crt", "none\n");
        more.emplace_back("LUBAN_MACHINE", luban::plain((itself / "machine").string()));
    }
    // What luban did by an xlings from before it was started anywhere else.
    void older(bool is) const { is ? write(xlings / "older", "") : static_cast<void>(fs::remove(xlings / "older")); }
    fs::path root(const std::string& name) const { return domain / "subos" / name / "rootfs"; }
    int      generation(const std::string& name) const { return std::stoi(fs::read_symlink(domain / "subos" / name / "root").filename().string()); }
    Json     told(Words words) const {
        words.push_back("--json");
        const auto said = (*this)(words);
        const auto json = Json::parse(said.out, nullptr, false);
        expect(fatal(json.is_object())) << said.out << said.err;
        return json;
    }
    void makes(const std::string& name) const {
        const auto said = (*this)({"new", name, "--edition", "tiny"});
        expect(fatal(eq(said.status, 0))) << said.out << said.err;
    }
    // Whether nothing at all is left of one of that name.
    bool nothing_of(const std::string& name) const {
        for (const auto& there : {domain / "subos" / name, domain / "subos" / std::format(".unfinished-{}-7", name), xlings / "config/subos" / name, domain / "config/subos" / name, home.systems() / (name + ".json"), home.systems() / (name + ".lock"), home.systems() / (name + ".making")})
            if (fs::exists(there)) return false;
        return true;
    }
};
}  // namespace

UTest SystemCommands__OneIsMadeAndWorks{"SystemCommands.OneIsMadeAndWorks", tag{"system"}, clause{"SYSTEM-MAKE"}, clause{"SYSTEM-USER"}, [] {
    const Owner me;
    expect(me({"ls"}).out.contains("luban new"));
    const auto said = me({"new", "box", "--edition", "tiny", "--user", "ann", "--password-stdin", "--xpkg", "xim:one"}, "a word\n");
    expect(fatal(eq(said.status, 0))) << said.out << said.err;
    expect(said.out.contains("box  Luban tiny 2") && said.out.contains("luban enter box") && said.err.contains("trying box")) << said.out << said.err;
    // Somebody is in it, whose password nobody can read, and what was asked for with it is there.
    expect(read(me.root("box") / "etc/passwd").contains("\nann:x:") && read(me.root("box") / "etc/shadow").contains("\nann:$6$") && !read(me.xlings / "asked").contains("a word"));
    expect(eq(me({"run", "box", "--", "one", "--mtest-child", "exit", "5"}).status, 5));
    // The value of an option before the name is not taken for the name: its shell is what ends so.
    for (const auto& words : {Words{"enter", "box"}, {"enter", "--time", "5m", "box"}, {"enter", "--time=5m", "--temp", "box"}, {"enter", "--temp", "--time", "5m", "box"}}) {
        const auto entered = me(words);
        // What it writes goes with it only where a directory can be kept apart.
        if (!can().apart && std::ranges::contains(words, "--temp")) expect(eq(entered.status, 125) && entered.err.contains("cannot be kept apart here")) << entered.err;
        else expect(eq(entered.status, 9)) << words[1] << entered.err;
    }
    // It was tried without a trace.
    expect(!read(me.root("box") / "etc/passwd").contains("user") || me.runs(true).size() > 1);

    const auto is = me.told({"status", "box", "--check"});
    expect(eq(is["edition"].get<std::string>(), "luban:tiny@2") && is["works"].get<bool>() && eq(is["users"].get<Words>(), Words{"ann"}) && eq(is["shell"].get<std::string>(), "/bin/sh")) << is.dump();
    expect(std::ranges::contains(is["packages"].get<Words>(), "xim:one@1"));
    // One that an older luban made is tried as well, where nothing of this one's is beside it yet.
    std::error_code none;
    fs::remove_all(me.home.systems(), none);
    expect(me.told({"status", "box", "--check"})["works"].get<bool>());
    const auto all = me.told({"ls"})["systems"];
    expect(eq(all.size(), 1uz) && eq(all[0]["name"].get<std::string>(), "box") && me.told({"ls", "nothing"})["systems"].empty());
    const auto history = me.told({"history", "box"})["generations"];
    expect(eq(history.size(), 2uz) && !history[0]["in_effect"].get<bool>() && history[1]["in_effect"].get<bool>());
    // Its name is taken.
    const auto again = me({"new", "box"});
    expect(eq(again.status, 1) && again.err.contains("is there already") && again.err.contains("luban rm box")) << again.err;
}};

UTest SystemCommands__XlingsFindsNothingOfThisSystemWhereItMakesOne{"SystemCommands.XlingsFindsNothingOfThisSystemWhereItMakesOne", tag{"system"}, clause{"SYSTEM-MAKE"}, [] {
    const Owner me;
    me.makes("box");
    // It was asked in the directory of the systems, and knows of the system there alone; what a package's steps find is luban's.
    const auto asked = read(me.domain / "asked");
    expect(asked.contains("\"new\"") && asked.contains("/xlings") && !asked.contains(me.itself.string())) << asked;
    expect(!read(me.xlings / "asked").contains("--rootfs") && !fs::exists(me.xlings / "config/subos/box")) << read(me.xlings / "asked");
    const auto kept = me.home.root / "beginning";
    std::vector<fs::path> all;
    for (const auto& one : fs::directory_iterator{kept}) all.push_back(one.path());
    expect(fatal(eq(all.size(), 1uz)));
    expect(eq(fs::read_symlink(all[0] / "bin/sh"), fs::path{"busybox"}) && eq(read(all[0] / "etc/ssl/certs/ca-certificates.crt"), "none\n") && read(all[0] / "etc/passwd").starts_with("root:"));
    // One is enough for all of them, and is known to be in use.
    fs::last_write_time(all[0], fs::file_time_type::clock::now() - 24h * 8);
    me.makes("other");
    expect(eq(std::ranges::distance(fs::directory_iterator{kept}), 1) && fs::last_write_time(all[0]) > fs::file_time_type::clock::now() - 1h);
    // Another comes with another luban; what lies there for longer than anything works in it goes then.
    fs::create_directories(kept / "0123456789abcdef/bin");
    fs::last_write_time(kept / "0123456789abcdef", fs::file_time_type::clock::now() - 24h * 8);
    write(me.itself / "machine/ca-certificates.crt", "others\n");
    me.makes("third");
    expect(!fs::exists(kept / "0123456789abcdef") && fs::exists(all[0]) && eq(std::ranges::distance(fs::directory_iterator{kept}), 2));
}};

UTest SystemCommands__OneMadeByAnOlderXlingsIsGoneOnWith{"SystemCommands.OneMadeByAnOlderXlingsIsGoneOnWith", tag{"system"}, clause{"SYSTEM-UPGRADE"}, [] {
    const Owner me;
    me.older(true);
    me.makes("box");
    expect(fs::exists(me.xlings / "config/subos/box") && !fs::exists(me.home.root / "beginning"));
    me.older(false);
    write(me.xlings / "newest", "3");
    expect(me.told({"upgrade", "box"})["goes_back"].get<bool>() && eq(me.told({"status", "box", "--check"})["edition"].get<std::string>(), "luban:tiny@3"));
    expect(eq(me({"rollback", "box"}).status, 0) && eq(me.generation("box"), 1));
    // What each of the two directories knows of it goes.
    expect(eq(me({"rm", "box", "--yes"}).status, 0) && me.nothing_of("box"));
}};

UTest SystemCommands__WhatItWouldBeIsSaidAndNothingMade{"SystemCommands.WhatItWouldBeIsSaidAndNothingMade", tag{"system"}, clause{"SYSTEM-MAKE"}, clause{"SYSTEM-SEARCH"}, [] {
    const Owner me;
    const auto  plan = me.told({"new", "box", "--edition", "tiny", "--dry-run"});
    expect(eq(plan["from"].get<std::string>(), "luban:tiny@2") && eq(plan["title"].get<std::string>(), "Luban tiny 2") && !plan["waits"].get<bool>()) << plan.dump();
    expect(me.nothing_of("box") && me.told({"ls"})["systems"].empty());
    for (const auto& [words, why] : {std::pair{Words{"new", "box", "--edition", "none"}, "core, tiny"}, {{"new", "box", "--edition", "labwc"}, "--desktop labwc"}, {{"new", "../box"}, "is no name"}, {{"new", "confined"}, "means something else"},
                                     {{"new", "12"}, "is no name"}, {{"new", "box", "--xpkg", "my:none"}, "not found"}, {{"new", "box", "--edition", "tiny", "--xpkg", "my:os"}, "one is made of one"}, {{"new", "box", "--edition", "tiny", "--user", "A B"}, "--user"},
                                     {{"new", "box", "--no-password"}, "somebody's"}, {{"new", "box", "--edition", "tiny", "--desktop", "none-such"}, "labwc"}}) {
        const auto said = me(words);
        expect(eq(said.status, 1) && said.err.contains(why)) << words.back() << said.err;
    }
    expect(me.nothing_of("box"));
    const auto offers = me.told({"search", "small"});
    expect(eq(offers["systems"].size(), 1uz) && eq(offers["systems"][0]["name"].get<std::string>(), "tiny") && offers["desktops"].empty());
    expect(me({"search", "--desktops"}).out.contains("labwc") && !me({"search", "--desktops"}).out.contains("tiny"));
}};

UTest SystemCommands__WhatIsNotLubansOwnIsAgreedToOnce{"SystemCommands.WhatIsNotLubansOwnIsAgreedToOnce", tag{"system"}, clause{"SYSTEM-AGREE"}, [] {
    const Owner me;
    const auto  no = me({"new", "box", "--xpkg", "my:os"});
    expect(eq(no.status, 1) && no.out.contains("my:tool@1") && no.err.contains("nobody at this terminal")) << no.out << no.err;
    expect(me.nothing_of("box") && me.told({"new", "box", "--xpkg", "my:os", "--dry-run"})["waits"].get<bool>());
    expect(eq(me({"new", "box", "--xpkg", "my:os", "--yes"}).status, 0));
    expect(read(me.root("box") / "etc/os-release").contains("PRETTY_NAME=\"os 1 (Luban tiny)\""));
    // It is the same thing the next time.
    const auto again = me({"new", "other", "--xpkg", "my:os"});
    expect(eq(again.status, 0) && !me.told({"new", "third", "--xpkg", "my:os", "--dry-run"})["waits"].get<bool>()) << again.err;
    expect(!fs::exists(me.xlings / "config/luban"));
}};

UTest SystemCommands__OneThatCannotBeMadeLeavesNothing{"SystemCommands.OneThatCannotBeMadeLeavesNothing", tag{"system"}, clause{"SYSTEM-MAKE"}, [] {
    const Owner me;
    const auto  refused = [&](Words words, std::string_view why) {
        words.insert(words.begin(), {"new", "box", "--edition", "tiny"});
        const auto said = me(words);
        expect(eq(said.status, 1) && said.err.contains(why)) << said.out << said.err;
        expect(me.nothing_of("box")) << why;
    };
    write(me.xlings / "fails", "");
    refused({}, "there is no room");
    fs::remove(me.xlings / "fails");
    write(me.xlings / "full", "");
    refused({}, "No space left on device");
    fs::remove(me.xlings / "full");
    write(me.xlings / "fetches-nothing", "");
    refused({"--xpkg", "xim:one"}, "nothing answers");
    fs::remove(me.xlings / "fetches-nothing");
    // One in which nothing runs is none.
    write(me.xlings / "breaks", "");
    refused({}, "ended with");
    me.makes("box");
}};

UTest SystemCommands__AnUpgradeThatDoesNotWorkIsUndone{"SystemCommands.AnUpgradeThatDoesNotWorkIsUndone", tag{"system"}, clause{"SYSTEM-UPGRADE"}, [] {
    const Owner me;
    me.makes("box");
    expect(!me.told({"upgrade", "box"})["any"].get<bool>() && me({"upgrade", "box"}).out.contains("newest"));
    write(me.xlings / "newest", "3");
    const auto would = me.told({"upgrade", "box", "--dry-run"});
    expect(would["any"].get<bool>() && eq(would["to"].get<std::string>(), "luban:tiny@3") && eq(me.generation("box"), 1)) << would.dump();
    // Its next generation begins no program: it is on the one before, and is made from what that is made from.
    write(me.xlings / "breaks", "");
    const auto broken = me({"upgrade", "box"});
    expect(eq(broken.status, 1) && broken.err.contains("does not work once it is upgraded") && eq(me.generation("box"), 1)) << broken.err;
    expect(eq(me.told({"history", "box"})["generations"].size(), 1uz)) << "what did not work is there still";
    expect(eq(me.told({"status", "box", "--check"})["edition"].get<std::string>(), "luban:tiny@2") && me.told({"upgrade", "box", "--dry-run"})["any"].get<bool>());
    const auto moved = me.told({"upgrade", "box"});
    expect(moved["goes_back"].get<bool>() && eq(me.generation("box"), 3) && eq(me.told({"status", "box"})["edition"].get<std::string>(), "luban:tiny@3")) << moved.dump();
    expect(eq(me({"run", "box", "--", "of-3", "--mtest-child", "exit", "4"}).status, 4));
    // Back, and what it is made from goes back with it: it can be upgraded again.
    const auto back = me.told({"rollback", "box", "--to", "1"});
    expect(eq(back["from"].get<int>(), 3) && eq(back["to"].get<int>(), 1) && eq(me.generation("box"), 1)) << back.dump();
    expect(ne(me({"run", "box", "--", "of-3"}).status, 0) && eq(me.told({"status", "box"})["edition"].get<std::string>(), "luban:tiny@2"));
    expect(me.told({"upgrade", "box", "--dry-run"})["any"].get<bool>());
    expect(eq(me({"rollback", "box", "--to", "3"}).status, 0) && eq(me.told({"status", "box"})["edition"].get<std::string>(), "luban:tiny@3"));
    for (const auto& words : {Words{"rollback", "box", "--to", "9"}, {"rollback", "box", "--to", "3"}, {"rollback", "box", "--to", "x"}, {"rollback", "none"}, {"upgrade", "none"}, {"history", "none"}}) expect(eq(me(words).status, 1)) << words.back();
    expect(eq(me.generation("box"), 3));
}};

// What somebody else made of it while a generation was tried is not taken back by that, and an xlings that changes a system in steps does not
// change it.
UTest SystemCommands__AnUpgradeTakesThePlaceOfWhatItWasMadeFrom{"SystemCommands.AnUpgradeTakesThePlaceOfWhatItWasMadeFrom", tag{"system"}, clause{"SYSTEM-UPGRADE"}, [] {
    const Owner me;
    me.makes("box");
    write(me.xlings / "newest", "3");
    write(me.xlings / "without-generations", "");
    const auto old = me({"upgrade", "box"});
    expect(eq(old.status, 1) && old.err.contains("xlings self update") && eq(me.generation("box"), 1)) << old.err;
    fs::remove(me.xlings / "without-generations");
    write(me.xlings / "meanwhile", "");
    const auto late = me({"upgrade", "box"});
    expect(eq(late.status, 1) && late.err.contains("moved") && eq(me.generation("box"), 3)) << late.err;
    // The one that waited is there to be told of, and is tried before it is in effect.
    const auto waits = me.told({"history", "box"})["generations"][1];
    expect(eq(waits["generation"].get<int>(), 2) && waits["prepared"].get<bool>()) << waits.dump();
    const auto taken = me({"rollback", "box", "--to", "2"});
    expect(eq(taken.status, 0) && taken.err.contains("trying generation 2") && eq(me.generation("box"), 2)) << taken.err;
    expect(eq(me.told({"status", "box"})["edition"].get<std::string>(), "luban:tiny@3"));
}};

// A run has the packages it began with until it ends, and they are there as long; what nothing needs is not kept for ever.
UTest SystemCommands__ARunKeepsItsGeneration{"SystemCommands.ARunKeepsItsGeneration", tag{"system"}, clause{"SYSTEM-GENERATIONS"}, [] {
    const Owner me;
    me.makes("box");
    const auto counter = me.here / "counter";
    const auto begun = me({"run", "--detach", "--in", "box", "--", "tool", "--mtest-child", "count", counter.string()});
    expect(fatal(eq(begun.status, 0) && counts(counter))) << begun.err;
    const auto id = std::stoull(begun.out);
    for (int n = 3; n <= 9; ++n) {
        write(me.xlings / "newest", std::to_string(n));
        expect(eq(me({"upgrade", "box"}).status, 0)) << n;
    }
    const auto numbers = [&] {
        std::vector<int> out;
        for (const auto& g : me.told({"history", "box"})["generations"]) out.push_back(g["generation"].get<int>());
        return out;
    };
    expect(eq(numbers(), std::vector<int>{1, 4, 5, 6, 7, 8})) << "what the run has is not there, or what nobody needs is";
    expect(eq(me.of(id).generation, 1));
    // Another is looked into without going back to it.
    expect(eq(me({"run", "--in", "box@4", "--", "of-5", "--mtest-child", "exit", "4"}).status, 4) && ne(me({"run", "--in", "box@4", "--", "of-6"}).status, 0) && eq(me.generation("box"), 8));
    // Its programs find no other generation's either: what comes after is found in a run of the newest alone.
    const auto finds = [&](const char* in) { return me({"run", "--in", in, "--", "of-5", "--mtest-child", "does", "variable", "PATH"}).out; };
    expect(finds("box").contains("/subos/box/root/usr/bin") && finds("box@4").contains("/usr/bin") && !finds("box@4").contains("/root/")) << finds("box") << finds("box@4");
    expect(me({"run", "--in", "box@77", "--", "tool"}).err.contains("has no generation 77"));
    expect(fatal(counts(counter))) << "it did not go on";
    me({"stop", "--now", std::to_string(id)});
    expect(fatal(ended(me, id)));
    write(me.xlings / "newest", "10");
    expect(eq(me({"upgrade", "box"}).status, 0) && eq(numbers(), std::vector<int>{5, 6, 7, 8, 9}));
}};

// Whoever shows the systems looks again when one is made, goes on another generation, is removed, or was to be and is not; and only then.
UTest SystemCommands__WhatBecameOfOneIsAnEvent{"SystemCommands.WhatBecameOfOneIsAnEvent", tag{"system"}, clause{"SYSTEM-EVENTS"}, [] {
    const Owner   me;
    std::uint64_t last = 0;
    const auto    news = [&] {
        const auto said = me.told({"events", "--since", std::to_string(last)});
        last = said["last"].get<std::uint64_t>();
        std::vector<std::string> out;
        for (const auto& e : said["events"])
            if (e["kind"].get<std::string>().starts_with("system")) out.push_back(std::format("{} {}", e["kind"].get<std::string>(), e["place"].get<std::string>()));
        return out;
    };
    using Is = std::vector<std::string>;
    me.makes("box");
    expect(eq(news(), Is{"system made systems/box"}));
    expect(eq(me({"upgrade", "box"}).status, 0) && ne(me({"upgrade", "none"}).status, 0) && eq(me({"new", "box"}).status, 1) && ne(me({"rm", "box"}).status, 0) && news().empty()) << "nothing became of one";
    write(me.xlings / "newest", "3");
    expect(eq(me({"upgrade", "box", "--dry-run"}).status, 0) && news().empty());
    write(me.xlings / "breaks", "");
    expect(eq(me({"upgrade", "box"}).status, 1) && eq(news(), Is{"system failed systems/box"}));
    expect(eq(me({"upgrade", "box"}).status, 0) && eq(news(), Is{"system changed systems/box"}));
    expect(eq(me({"rollback", "box"}).status, 0) && eq(news(), Is{"system changed systems/box"}));
    // A program that is in it asks for a package. It is told that the run it is in goes on with what it began with.
    const auto inside = me({"__packages", "box", "install", "xim:one"}), again_there = me({"__packages", "box", "install", "xim:one"});
    expect(eq(inside.status, 0) && inside.err.contains("in the next run") && eq(news(), Is{"system changed systems/box"})) << inside.out << inside.err;
    expect(eq(again_there.status, 0) && !again_there.err.contains("in the next run")) << again_there.err;
    expect(eq(me({"rollback", "box", "--to", "1"}).status, 0) && eq(news(), Is{"system changed systems/box"}));
    // In a Linux of the systems' own it is said by the status alone, to the luban outside which started this one and tells it.
    auto there = me.how({"rollback", "box", "--to", "3"});
    there.env.emplace_back("LUBAN_THERE", "linux");
    const auto said = os::process::run(there, os::process::bounds{.hard = 60s}), again = os::process::run(there, os::process::bounds{.hard = 60s});
    expect(said && again && eq(said->status.shell_code(), 64 + 2) && eq(again->status.shell_code(), 64 + 8 + 4) && news().empty()) << (said ? said->err : "") << (again ? again->err : "");
    // Whoever asks for it in a run has it done outside, and that is told as well.
    expect(eq(me.does({"--branch"}, {"luban", "rm", "--yes", "box"}).status, 0) && eq(news(), Is{"system removed systems/box"})) << me({"events"}).out;
}};

// A program that shows how far something is has each step as it begins and ends, and the answer in the last line.
UTest SystemCommands__EachStepIsALineForAProgram{"SystemCommands.EachStepIsALineForAProgram", tag{"system"}, clause{"RUN-PROGRAMS"}, [] {
    const Owner me;
    // Each line by itself, the last apart from the others: what `--json` would have answered is in it.
    const auto lines_of = [&](Words words) {
        words.insert(words.begin(), "--steps");
        const auto        said = me(words);
        std::vector<Json> out;
        for (const auto& line : lines(said.out)) out.push_back(Json::parse(line, nullptr, false));
        expect(fatal(!out.empty() && std::ranges::all_of(out, [](const Json& l) { return l.is_object() && l.contains("kind"); }))) << said.out << said.err;
        const auto last = out.back();
        out.pop_back();
        expect(eq(last["kind"], "result") && eq(last["exitCode"], said.status) && last["answer"].is_object()) << said.out;
        // A step ends before the next begins, and none is left at work.
        std::string open;
        for (const auto& l : out) {
            if (l["kind"] == "progress") expect(eq(l["phase"], open)) << said.out;
            if (l["kind"] != "phase") continue;
            if (l["state"] == "begin") expect(open.empty() && !l["text"].get<std::string>().empty()) << said.out, open = l["phase"];
            else expect(eq(l["phase"], open)) << said.out, open.clear();
        }
        expect(open.empty()) << said.out;
        return std::pair{out, last["answer"]};
    };
    const auto [made, box] = lines_of({"new", "box", "--edition", "tiny"});
    expect(eq(box["name"], "box") && eq(box["next"][0]["request"][1], "enter")) << box.dump();
    expect(made.size() > 3 && std::ranges::any_of(made, [](const Json& l) { return l["kind"] == "progress" && l["percent"] == 1.0 && l["text"].get<std::string>().contains("installed shell"); })) << Json(made).dump();
    expect(std::ranges::any_of(made, [](const Json& l) { return l["kind"] == "phase" && l["state"] == "begin" && l["text"].get<std::string>().contains("trying box"); })) << Json(made).dump();
    // The step it failed in is the last of them.
    write(me.xlings / "newest", "3");
    write(me.xlings / "breaks", "");
    const auto [moved, why] = lines_of({"upgrade", "box"});
    expect(eq(why["code"], "failed") && !why["why"].empty() && eq(moved.back()["state"], "failed")) << Json(moved).dump() << why.dump();
    // Where there is nothing to wait for the answer is all there is, and what does not read is one.
    expect(lines_of({"status", "box"}).first.empty() && eq(lines_of({"ls", "--no-such-option"}).second["code"], "invalid-argument"));
    // As one answer it is as it was, with none of this beside it.
    const auto quiet = me({"--json", "new", "other", "--edition", "tiny"});
    expect(eq(Json::parse(quiet.out, nullptr, false).value("name", std::string{}), "other") && quiet.err.empty()) << quiet.out << quiet.err;
    // In a run it is asked for outside, and its lines come from there.
    const auto inside = me.does({"--branch"}, {"luban", "--steps", "rm", "--yes", "other"});
    expect(inside.out.contains("{\"answer\":{\"removed\":\"other\"},\"exitCode\":0,\"kind\":\"result\"}")) << inside.out << inside.err;
}};

UTest SystemCommands__OneIsRemovedWhenThatIsMeant{"SystemCommands.OneIsRemovedWhenThatIsMeant", tag{"system"}, clause{"SYSTEM-REMOVE"}, [] {
    const Owner me;
    me.makes("box");
    write(me.root("box") / "home/ann/letter", "to keep\n");
    // What a program of it put where one of its directories was is not walked: not a home elsewhere, not a whole computer.
    write(me.home.root / "many/a", "x"), write(me.home.root / "many/b", "y");
    fs::create_symlink(me.home.root / "many", me.root("box") / "opt");
    fs::create_symlink(me.home.root / "many", me.root("box") / "srv");
    const auto asks = me({"rm", "box"});
    expect(eq(asks.status, 1) && asks.err.contains("--yes") && fs::exists(me.root("box"))) << asks.err;
    // Where nothing is kept apart, what its loader wrote for the program that tried it is there as well.
    expect(me.told({"rm", "box"})["why"][0]["what"].get<std::string>().contains(can().apart ? "1 file" : " file"));
    // Nobody loses the ground they stand on.
    RunId in = 0;
    auto  there = me.start({"--in", "box"}, {"tool", "--mtest-child", "does", "await", "never"}, in, me.project);
    const auto busy = me({"rm", "box", "--yes"});
    expect(eq(busy.status, 1) && busy.err.contains("luban stop box") && fs::exists(me.root("box"))) << busy.err;
    expect(eq(me({"stop", "box", "--now"}).status, 0) && ended(me, in));
    // xlings does one thing at a time: whoever waits for it is told why nothing happens.
    write(me.xlings / "waits", "");
    const auto gone = me({"rm", "box", "-y"});
    expect(eq(gone.status, 0) && gone.err.contains("one thing at a time")) << gone.err;
    expect(me.nothing_of("box") && ne(me({"rm", "box", "-y"}).status, 0));
}};

UTest SystemCommands__HowRunsAreInOneIsAnEnvironment{"SystemCommands.HowRunsAreInOneIsAnEnvironment", tag{"system"}, clause{"SYSTEM-CONFIG"}, clause{"RUN-DEFINITION"}, [] {
    const Owner me;
    me.makes("box");
    const auto file = me.home.environments() / "box.toml";
    const auto as_made = me.told({"config", "box"});
    expect(!as_made["written"].get<bool>() && as_made.contains("is") && !fs::exists(file)) << as_made.dump();
    expect(eq(me({"config", "box", "--write"}).status, 0) && read(file).contains("base = \"box\""));
    // What is written first is what holds without it.
    auto written = me.told({"config", "box"});
    expect(written["written"].get<bool>()) << written.dump();
    for (const auto* part : {"places", "network", "changes", "kernel", "isolation"}) expect(eq(written["is"]["environment"].value(part, Json{}).dump(), as_made["is"]["environment"].value(part, Json{}).dump())) << part;
    // Nobody but the person changes it, and it holds for each way into the system.
    expect(eq(me({"config", "box", "--write"}).status, 1));
    me.defines("box", "like = \"system\"\n[has]\nbase = \"box\"\nconnect = \"all\"\n[keeps]\nchanges = \"discard\"\n");
    const Words steps {"--", "tool", "--mtest-child", "does", "write", "/etc/passes", "x", ";", "read", "/etc/passes"};
    for (const auto& how : {Words{"run", "box"}, Words{"run", "--in", "box"}}) {
        auto words = how;
        words.append_range(steps);
        const auto said = me(words);
        expect((can().apart ? eq(said.out, "x") : eq(said.status, 125)) && !fs::exists(me.root("box") / "etc/passes")) << said.out << said.err;
    }
    // One of that name that is about something else is not meant.
    me.defines("box", "[has]\nbase = \"other\"\n");
    expect(eq(me({"run", "box", "--", "tool", "--mtest-child", "exit", "6"}).status, 6));
}};

UTest SystemCommands__WhatWasSettledBeforeIsTakenOver{"SystemCommands.WhatWasSettledBeforeIsTakenOver", tag{"system"}, clause{"SYSTEM-CONFIG"}, [] {
    const Owner me;
    me.makes("box");
    write(me.xlings / "config/subos/box/machine.json", R"({"persist": "none", "on_close": "ask"})");
    write(me.domain / "config/subos/box/policy.json", R"({"isolation": {"net": "none", "grants": ["clipboard"]}, "mounts": [{"src": "/srv/notes", "mode": "ro"}]})");
    const Words asks {"run", "box", "--", "tool", "--mtest-child", "does", "write", "/etc/passes", "x", ";", "read", "/etc/passes"};
    const auto  no = me(asks);
    expect(eq(no.status, 125) && no.err.contains("luban config box --write")) << no.err;
    const auto says = me.told({"config", "box"});
    expect(says["before"].dump().contains("connect = []") && says["before"].dump().contains("/srv/notes") && says["lost"].dump().contains("clipboard")) << says.dump();
    expect(eq(me({"config", "box", "--write"}).status, 0));
    const auto text = read(me.home.environments() / "box.toml");
    expect(text.contains("connect = []") && text.contains("changes = \"discard\"") && text.contains("at = \"/srv/notes\"")) << text;
    me.defines("box", "like = \"system\"\n[has]\nbase = \"box\"\nconnect = []\n[keeps]\nchanges = \"discard\"\n");
    const auto said = me(asks);
    expect((can().apart ? eq(said.out, "x") : eq(said.status, 125)) && !fs::exists(me.root("box") / "etc/passes")) << said.err;
}};

// Whoever is in a run asks for it outside. What the owner started and holds to nothing does it as the owner; for others the owner is asked.
UTest SystemCommands__WhoeverIsInARunAsksForThem{"SystemCommands.WhoeverIsInARunAsksForThem", tag{"system"}, clause{"SYSTEM-ASK"}, clause{"RUN-MAY"}, clause{"RUN-NEVER-MORE"}, [] {
    if (!can().held) skip("nothing here holds a program to what it is given");
    const Owner me;
    const Words tiny {"new", "box", "--edition", "tiny"};
    const auto  asks = [&](Words options, Words words) {
        words.insert(words.begin(), "tries");
        return me.does(std::move(options), std::move(words));
    };
    const auto own = asks({}, tiny);
    expect(own.out.contains("box  Luban tiny 2") && fs::exists(me.root("box"))) << own.out << own.err;
    expect(asks({}, {"ls"}).out.contains("box"));
    // One that has nothing but what it was given sees none of them, and waits for a word before it makes or removes one.
    const auto held = asks({"--in", "confined"}, {"ls"});
    expect(!held.out.contains("box") && held.err.contains("not there")) << held.out << held.err;
    for (const auto& words : {Words{"rm", "box", "--yes"}, {"new", "other", "--edition", "tiny"}, {"upgrade", "box"}, {"rollback", "box"}}) {
        const auto said = asks({"--in", "confined"}, words);
        expect(said.err.contains("waits for the owner's word")) << words.front() << said.out << said.err;
    }
    expect(fs::exists(me.root("box")) && !fs::exists(me.root("other")));
    // What reaches a file here is nobody's to ask for from there, nor what a person writes.
    expect(asks({}, {"config", "box", "--write"}).err.contains("a person's to write") && !fs::exists(me.home.environments() / "box.toml"));

    // An agent asks as well, and does what was let: that, and nothing else for the same name.
    const auto go = me.home.root / "go";
    Said said;
    std::jthread works {[&] {
        said = me.does({"--agent"}, {"tries", "new", "made", "--edition", "tiny", ";", "await", go.string(), ";", "tries", "new", "made", "--edition", "core", ";", "tries", "new", "made", "--xpkg", "my:os", "--yes", ";",
                                     "tries", "new", "made", "--edition", "tiny", ";", "await", go.string() + "-on"});
    }};
    std::string question;
    const auto waits = [&] {
        for (const auto& line : lines(me({"may"}).out))
            if (line.contains("luban new") && line.contains("made")) question = line | std::views::drop(line.find("question ") + 9) | std::views::take_while([](char c) { return c != ' '; }) | std::ranges::to<std::string>();
        return !question.empty();
    };
    expect(fatal(eventually(waits, 30s))) << me({"may"}).out;
    expect(eq(me({"allow", question}).status, 0) && !fs::exists(me.root("made")));
    write(go, "");
    expect(eventually([&] { return fs::exists(me.home.systems() / "made.lock") && me({"status", "made", "--check"}).status == 0; }, 60s)) << me({"may"}).out;
    const auto left = me({"may"}).out;
    expect(left.contains("--edition core") && left.contains("--xpkg my:os")) << left;
    write(go.string() + "-on", "");
    works.join();
    expect(eq(me.told({"status", "made"})["edition"].get<std::string>(), "luban:tiny@2")) << said.out << said.err;
}};

namespace {
// Everything beneath the directories of a system that are its own: what each is, who may do what with it, and what is in it.
std::map<std::string, std::string> state(const fs::path& root, const std::string& name) {
    std::map<std::string, std::string> out;
    for (const auto* part : {"etc", "home", "root", "var", "opt", "srv"}) {
        if (!fs::exists(root / part)) continue;
        std::vector<fs::path> all {root / part};
        for (const auto& e : fs::recursive_directory_iterator{root / part}) all.push_back(e.path());
        for (const auto& at : all) {
            auto& is = out[at.lexically_relative(root).generic_string()];
            if (fs::is_symlink(at)) {
                is = "to " + fs::read_symlink(at).string();
                if (const auto by = is.find("/subos/" + name + "/"); by != is.npos) is.replace(by + 7, name.size(), "it");
                continue;
            }
            const auto said = os::process::run({.program = "stat", .args = {"-c", "%a", at.string()}}, os::process::bounds{});
            is = std::format("{} {}", said ? said->out.substr(0, said->out.find('\n')) : "?", fs::is_directory(at) ? "directory" : read(at));
        }
    }
    out.erase("etc/machine-id");
    return out;
}
void mode(const fs::path& file, const char* is) { expect(fatal(os::process::run({.program = "chmod", .args = {is, file.string()}}, os::process::bounds{}).has_value())); }

// Files of every kind somebody may have in a system.
void lives_in(const fs::path& root, const std::string& name) {
    write(root / "home/ann/a letter", "dear"), mode(root / "home/ann/a letter", "600");
    write(root / "home/ann" / std::string(120, 'n') / "deep", "far"), mode(root / "home/ann" / std::string(120, 'n'), "700");
    write(root / "root/tool", "#!/bin/sh\n"), mode(root / "root/tool", "755");
    write(root / "etc/nothing", ""), mode(root / "etc/nothing", "444");
    write(root / "etc/machine-id", "of this one\n");
    for (const auto& [at, to] : std::map<std::string, std::string>{{"etc/own", "/xlings/subos/" + name + "/root/usr/bin/tool"}, {"home/ann/near", "a letter"}, {"home/ann/up", "../../etc/passwd"}, {"srv", ""}, {"opt", ""}})
        if (to.empty()) fs::create_directories(root / at);
        else fs::create_symlink(to, root / at);
}
}  // namespace

UTest SystemCommands__OneIsCarriedElsewhereAsItIs{"SystemCommands.OneIsCarriedElsewhereAsItIs", tag{"system"}, clause{"SYSTEM-CARRY"}, [] {
    const auto  file = temp_dir() / "box.luban";
    const Owner me;
    expect(fatal(eq(me({"new", "box", "--edition", "tiny", "--user", "ann", "--no-password", "--xpkg", "xim:one"}).status, 0)));
    lives_in(me.root("box"), "box");
    // What a loader keeps for itself changes with each start in a system that nothing keeps apart.
    const auto state_of = [](const Owner& of, const std::string& name = "box") { auto all = state(of.root(name), name); if (!can().apart) std::erase_if(all, [](const auto& f) { return f.first.contains(".cache"); }); return all; };
    const auto were = state_of(me);
    write(me.home.root / "precious", "precious");
    fs::create_symlink(me.home.root / "precious", me.domain / "data/xpkgs/xim-x-shell/1/.xpkg-install.json.new");
    const auto told = me.told({"export", "box", file.string()});
    expect(fatal(fs::exists(file))) << told.dump();
    expect(told["next"].dump().contains("import") && eq(me({"export", "box", file.string()}).status, 1) && !fs::exists(file.string() + ".partial"));

    // Somebody else, who has no system yet and no network, has the same one.
    const Owner other;
    write(other.xlings / "without-network", "");
    const auto asks = other({"import", file.string()});
    expect(eq(asks.status, 1) && asks.out.contains("xim:one@1") && asks.err.contains("nobody at this terminal") && !fs::exists(other.root("box"))) << asks.out << asks.err;
    // What it brings that is not here yet is used by the systems made later: that is said before anything is agreed to.
    expect(asks.out.contains("1 of them is not here yet") && other({"import", file.string(), "--json"}).out.contains("1 package of it is not here yet")) << asks.out;
    const auto made = other({"import", file.string(), "--yes"});
    expect(fatal(eq(made.status, 0))) << made.out << made.err;
    const auto are = state_of(other);
    for (const auto& [at, is] : were) expect(are.contains(at) && are.at(at) == is) << at << is << (are.contains(at) ? are.at(at) : " is not there");
    expect(eq(are.size(), were.size())) << (are | std::views::keys | std::views::join_with('\n') | std::ranges::to<std::string>());
    // The index that came with it was not here, and is none that later systems are made from; the packages stay.
    expect(read(other.root("box") / "etc/machine-id") != "of this one\n" && !fs::exists(other.domain / "data/xim-pkgindex") && fs::exists(other.domain / "data/xpkgs/xim-x-shell/1/bin/tool"));
    // What a package says of itself is taken in that package alone.
    expect(eq(read(me.home.root / "precious"), "precious"));
    expect(eq(other({"run", "box", "--", "one", "--mtest-child", "exit", "5"}).status, 5) && eq(other.told({"status", "box"})["edition"].get<std::string>(), "luban:tiny@2"));
    for (const auto& left : fs::directory_iterator{other.home.systems()}) expect(!left.path().filename().string().starts_with("carried-")) << left.path().string();
    // So it has no index of its own, and what is carried on from it says what that means. Where one is, nothing is said.
    const auto without = other({"export", "box", (temp_dir() / "without.luban").string()});
    const auto with    = me({"export", "box", (temp_dir() / "with.luban").string()});
    expect(eq(without.status, 0) && without.err.contains("only where there is a network")) << without.err;
    expect(eq(with.status, 0) && !with.err.contains("only where there is a network")) << with.err;

    // Where an import fails, what it brought goes with it.
    const Owner third;
    write(third.xlings / "fetches-nothing", "");
    const auto failed = third({"import", file.string(), "--yes"});
    expect(eq(failed.status, 1) && third.nothing_of("box") && !fs::exists(third.domain / "data/xpkgs/xim-x-shell") && !fs::exists(third.domain / "data/xim-pkgindex")) << failed.err;

    // Beside the one it was, by another name: what in it names itself names the new one. Nothing of it is new here.
    expect(!me({"import", file.string(), "--name", "twin"}).out.contains("not here yet"));
    const auto twin = me({"import", file.string(), "--yes", "--name", "twin"});
    expect(eq(me({"import", file.string(), "--yes"}).status, 1) && eq(twin.status, 0)) << twin.err;
    expect(state_of(me, "twin") == were && eq(fs::read_symlink(me.root("twin") / "etc/own").string(), "/xlings/subos/twin/root/usr/bin/tool"));
    expect(fs::exists(me.domain / "data/xim-pkgindex/pkgs/shell"));

    // One that somebody made to do harm leaves nothing.
    std::ofstream out{temp_dir() / "bad.luban", std::ios::binary | std::ios::trunc};
    out << read(file).substr(0, 512 * 3);
    out.close();
    const auto bad = other({"import", (temp_dir() / "bad.luban").string(), "--yes", "--name", "bad"});
    expect(eq(bad.status, 1) && other.nothing_of("bad")) << bad.out << bad.err;
}};

UTest SystemCommands__OthersHaveOneAsOneTree{"SystemCommands.OthersHaveOneAsOneTree", tag{"system"}, clause{"SYSTEM-MEDIUM"}, [] {
    const Owner me;
    expect(fatal(eq(me({"new", "box", "--edition", "tiny", "--user", "ann", "--no-password", "--xpkg", "xim:one"}).status, 0)));
    lives_in(me.root("box"), "box");
    write(me.domain / "logs/secret", "x"), write(me.domain / "config/subos/box/secret", "x");
    const auto file = temp_dir() / "box.tar";
    const auto said = me({"export", "box", file.string()});
    expect(fatal(eq(said.status, 0))) << said.err;
    std::map<std::string, luban::Entry> all;
    auto reader = luban::TarReader::open(file);
    expect(fatal(reader.has_value()));
    for (auto e = reader->next(); e && *e; e = reader->next()) all[(*e)->at] = **e;
    for (const auto* there : {"proc", "sys", "dev", "run", "tmp", "etc/passwd", "usr/bin/sh", "usr/bin/one", "xlings/data/xpkgs/xim-x-shell/1/bin/tool", "home/ann/a letter"}) expect(all.contains(there)) << there;
    for (const auto& [at, e] : all) {
        // Nothing xlings keeps for itself, no other system, and nothing that leads there.
        expect(!at.starts_with("xlings/") || at.starts_with("xlings/data")) << at;
        expect(e.kind != luban::Entry::Kind::link || !e.text.starts_with("/xlings/subos")) << at << e.text;
        const bool hers = at == "home/ann" || at.starts_with("home/ann/");
        expect(hers ? e.user != 0 : e.user == 0) << at;
    }
    expect(eq(all["etc/own"].text, "/usr/bin/tool") && all["home/ann/a letter"].mode == 0600 && all["tmp"].mode == 01777 && all["etc/machine-id"].size == 0);
    // As a directory it is the same, and whose the files are is lost.
    const auto as = me({"export", "box", (temp_dir() / "box/").string()});
    expect(eq(as.status, 0) && as.err.contains("are yours") && eq(read(temp_dir() / "box/home/ann/a letter"), "dear") && eq(fs::read_symlink(temp_dir() / "box/etc/own").string(), "/usr/bin/tool")) << as.err;

    // It has no first program, so no computer starts from it.
    const auto refused = [&](Words words, std::string_view why) {
        words.insert(words.begin(), {"export", "box"});
        const auto no = me(words);
        expect(eq(no.status, 1) && no.err.contains(why)) << words.back() << no.err;
        expect(!fs::exists(words[2]) && !fs::exists(words[2] + ".making")) << words[2];
    };
    refused({(temp_dir() / "a.img").string()}, "/sbin/init");
    refused({(temp_dir() / "a.zip").string()}, ".luban for `luban import`");
    refused({(temp_dir() / "a.tar").string(), "--size", "8G"}, "is for .img");
    refused({(temp_dir() / "a.img").string(), "--size", "much"}, "as in 8G");
    refused({(temp_dir() / "none/a.tar").string()}, "is no directory");
    expect(eq(me({"export", "none", (temp_dir() / "a.tar").string()}).status, 1) && eq(me({"export", "box", file.string()}).status, 1));
}};

// A program in a system makes what links it likes. What is taken out of it is what a run of it finds: nothing of another system, and nothing
// of this computer.
UTest SystemCommands__WhatItsLinksSayLeadsNowhereElse{"SystemCommands.WhatItsLinksSayLeadsNowhereElse", tag{"system"}, clause{"SYSTEM-CARRY"}, clause{"SYSTEM-MEDIUM"}, [] {
    const Owner me;
    me.makes("box"), me.makes("other"), me.makes("third");
    write(me.root("other") / "home/diary", "dear diary of the other\n");
    const auto elsewhere = me.home.root / "private";
    write(elsewhere / "id", "a key of this computer\n");
    const auto box = me.root("box");
    // To another system, by a name a run covers, and to all of it at once.
    fs::create_symlink("/xlings/subos/other/rootfs/home", box / "etc/peek");
    fs::create_symlink("/xlings", box / "etc/all");
    fs::create_symlink("/xlings/data/..", box / "etc/above");
    // To a directory here, by a store that is none: taken for the one, its packages lead where the program likes.
    fs::create_directories(box / "z/data/xpkgs/e");
    fs::create_directories(box / "z/data/xpkgs/xim-x-shell");
    fs::create_symlink(elsewhere, box / "z/data/xpkgs/e/1");
    fs::create_symlink("../../../../../../../data/xpkgs/xim-x-shell/1", box / "z/data/xpkgs/xim-x-shell/1");
    fs::create_symlink("/z/data/xpkgs/e/1/x", box / "etc/zz");

    const auto holds = [](const fs::path& file) {
        std::string all;
        auto        reader = luban::TarReader::open(file);
        expect(fatal(reader.has_value()));
        for (auto e = reader->next(); e && *e; e = reader->next()) {
            all += (*e)->at + "\n";
            if ((*e)->kind == luban::Entry::Kind::file && (*e)->size < 4096) all += reader->text(4096).value_or("");
        }
        return all;
    };
    for (const auto* name : {"box.tar", "box.luban"}) {
        const auto file = temp_dir() / name;
        const auto said = me({"export", "box", file.string()});
        expect(fatal(eq(said.status, 0))) << name << said.out << said.err;
        const auto is = holds(file);
        expect(!is.contains("dear diary of the other") && !is.contains("a key of this computer") && !is.contains("payloads/e/") && !is.contains("xlings/data/xpkgs/e/")) << name;
        // What was not followed is there as the link it is, or not at all.
        expect(!is.contains("etc/peek/") && !is.contains("etc/all/") && !is.contains("etc/above/") && !is.contains("subos/other")) << name;
    }
    // A directory of its own that it has replaced by a link is not looked into.
    const auto third = me.root("third");
    fs::create_directories(elsewhere / "etc");
    fs::create_symlink("/xlings/data/xpkgs/nothing-x-such/1/file", elsewhere / "etc/leads");
    fs::rename(third / "etc", third / "etc.was");
    fs::create_symlink(elsewhere / "etc", third / "etc");
    const auto said = me({"export", "third", (temp_dir() / "third.luban").string()});
    expect(eq(said.status, 0)) << said.out << said.err;
}};

UTest SystemCommands__AnExportTouchesOnlyWhatItMakes{"SystemCommands.AnExportTouchesOnlyWhatItMakes", tag{"system"}, clause{"SYSTEM-CARRY"}, clause{"SYSTEM-MEDIUM"}, [] {
    const Owner me;
    me.makes("box");
    // What is beside the file by the name it is written under first is somebody's: of another export, too.
    const auto tar = temp_dir() / "precious.tar", carried = temp_dir() / "precious.luban";
    write(tar.string() + ".making/notes", "mine"), write(carried.string() + ".partial", "mine");
    for (const auto& file : {tar, carried}) {
        const auto said = me({"export", "box", file.string()});
        expect(eq(said.status, 1) && said.err.contains("is there") && !fs::exists(file)) << file.filename().string() << said.err;
    }
    expect(eq(read(tar.string() + ".making/notes"), "mine") && eq(read(carried.string() + ".partial"), "mine"));
    // Programs that run in it could change what is read while it is read.
    RunId in    = 0;
    auto  there = me.start({"--in", "box"}, {"tool", "--mtest-child", "does", "await", "never"}, in, me.project);
    for (const auto* name : {"busy.tar", "busy.luban"}) {
        const auto said = me({"export", "box", (temp_dir() / name).string()});
        expect(eq(said.status, 1) && said.err.contains("is at work in box") && said.err.contains("luban stop box") && !fs::exists(temp_dir() / name)) << name << said.err;
    }
    expect(eq(me({"stop", "box", "--now"}).status, 0) && ended(me, in));
    expect(eq(me({"export", "box", (temp_dir() / "free.luban").string()}).status, 0) && !fs::exists(temp_dir() / "free.luban.partial"));
}};

UTest SystemCommands__OneThatWasNotFinishedSaysSo{"SystemCommands.OneThatWasNotFinishedSaysSo", tag{"system"}, clause{"SYSTEM-MAKE"}, clause{"SYSTEM-REMOVE"}, [] {
    const Owner me;
    me.makes("box");
    // As `new` leaves it when it is ended: whole to look at, and said to be in the making.
    write(me.home.systems() / "box.making", "{}");
    for (const auto& words : {Words{"ls"}, {"status", "box"}}) expect(me(words).out.contains("was not finished") || me(words).err.contains("was not finished")) << words.front() << me(words).out << me(words).err;
    for (const auto& words : {Words{"status", "box"}, {"new", "box", "--edition", "tiny"}, {"upgrade", "box"}, {"rollback", "box"}, {"export", "box", (temp_dir() / "box.tar").string()}, {"run", "box", "--", "tool", "--mtest-child", "exit", "0"}, {"enter", "box"}}) {
        const auto said = me(words);
        expect(said.status != 0 && said.err.contains("was not finished") && said.err.contains("luban rm box")) << words.front() << said.status << said.out << said.err;
    }
    expect(!fs::exists(temp_dir() / "box.tar"));
    const auto gone = me({"rm", "box"});
    expect(eq(gone.status, 0) && me.nothing_of("box")) << gone.err;

    // While one is made it says so beside its lock, and is not said to be unfinished.
    write(me.xlings / "waits", "");
    Said made;
    std::jthread makes {[&] { made = me({"new", "two", "--edition", "tiny"}); }};
    expect(eventually([&] { return fs::exists(me.home.systems() / "two.making"); }));
    expect(!me({"ls"}).out.contains("was not finished"));
    makes.join();
    expect(eq(made.status, 0) && !fs::exists(me.home.systems() / "two.making")) << made.err;

    // One that was ended before there was anything of it, an import: what it brought is taken back before anything else is made.
    const auto data = me.domain / "data";
    write(data / "xpkgs/xim-x-left/1/file", "x"), write(data / "left-index/pkgs/x", "x");
    write(me.home.systems() / "gone.making", R"({"brought": ["xpkgs/xim-x-left/1", "left-index"]})");
    expect(me({"ls"}).out.contains("gone"));
    me.makes("three");
    expect(!fs::exists(data / "xpkgs/xim-x-left") && !fs::exists(data / "left-index") && fs::exists(data / "xpkgs/xim-x-shell/1"));
    // And by `rm`, where that comes first.
    write(data / "xpkgs/xim-x-left/1/file", "x");
    write(me.home.systems() / "gone.making", R"({"brought": ["xpkgs/xim-x-left/1"]})");
    expect(eq(me({"rm", "gone"}).status, 0) && !fs::exists(data / "xpkgs/xim-x-left") && me.nothing_of("gone"));
}};

UTest SystemCommands__ADriveIsWrittenOverWhenItIsMeant{"SystemCommands.ADriveIsWrittenOverWhenItIsMeant", tag{"system"}, clause{"SYSTEM-WRITE"}, clause{"SYSTEM-ASK"}, [] {
    const Owner me;
    const auto  image = temp_dir() / "box.img", file = temp_dir() / "drive";
    write(image, "image"), write(file, "kept");
    for (const auto& device : {file.string(), std::string{"/dev/null"}, std::string{"/dev/none"}}) {
        const auto said = me({"write", image.string(), device, "--yes"});
        expect(eq(said.status, 1) && said.err.contains("nothing was written")) << said.out << said.err;
    }
    expect(eq(read(file), "kept"));
    // The files and drives these name are the owner's, whom nobody in a run is.
    for (const auto& words : {Words{"tries", "write", image.string(), "/dev/none"}, {"tries", "export", "box", (temp_dir() / "x.tar").string()}, {"tries", "import", image.string()}}) {
        const auto said = me.does({}, words);
        expect(said.err.contains("not done for a run")) << said.out << said.err;
    }
}};
