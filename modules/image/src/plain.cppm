// luban.image.plain: a system as others have theirs: one tree of files, with nothing beside it that a run would lay over it. In it are its
// root, the generation of `/usr` in effect as files at `/usr`, and at `/xlings` the packages these lead to. No other system, no generation
// but this and nothing xlings keeps of its own is there.
export module luban.image.plain;

import std;
export import luban.environment.systems;
export import luban.systems.xlings;
export import luban.image.listing;

export namespace luban {

struct Plain {
    Listing     files;     // each after the directory it is in
    std::string init;      // its first program, `/sbin/init`; empty where it has none
    std::string machine;   // which its programs are for, `x86_64`
};
std::expected<Plain, Problems> plain_of(const System& system, const Sink& tell, std::stop_token over);

// What it needs where nobody has prepared anything for its first program: the kernel's own directories are mounted by what it says itself.
void starts_by_itself(Plain& plain, const System& system);

// An address of one of its users, by `/etc/passwd`: whose the files beneath a home are.
struct Resident {
    std::string   home;    // `home/ann`
    std::uint32_t user, group;
};
std::vector<Resident> residents(std::string_view passwd);

}  // namespace luban

module :private;

import luban.home;
import luban.image.carried;

namespace luban {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kXlings = "/xlings";
constexpr int              kDeepest = 8;    // links that lead to directories with links, and so on

std::unexpected<Problems> no(const System& of, std::string what, std::string help = {}) { return std::unexpected(Problems{{std::format("the system {}", of.name()), std::move(what), std::move(help)}}); }

// Nothing for what is no file: whoever reads a pipe that was left there waits for ever.
std::string text_at(const System& system, std::string_view name) {
    std::error_code none;
    const auto      here = system.leads_to(name);
    const auto      text = here && fs::is_regular_file(*here, none) ? read_file(*here) : std::expected<std::optional<std::string>, std::string>{std::nullopt};
    return text && *text ? std::move(**text) : std::string{};
}

class Gathering {
public:
    Gathering(const System& system, std::stop_token over) : system_(system), over_(std::move(over)) {}

    std::expected<Plain, Problems> all() {
        const fs::path root {system_.here("/")};
        // What is of the moment is empty when it starts.
        Adding how {.without = {"usr", "xlings", "proc", "sys", "dev", "run", "tmp", "var/tmp", "etc/resolv.conf", "etc/machine-id"}, .never = {}};
        if (auto done = tree(root, "", how); !done) return done_not(done);
        for (const auto* name : {"proc", "sys", "dev", "run"}) directory(name, 0755);
        for (const auto* name : {"tmp", "var/tmp"}) directory(name, 01777);
        // Which machine it is, is decided when it starts first.
        files_["etc/machine-id"] = {.at = "etc/machine-id", .mode = 0444};
        if (auto done = tree(system_.here("/usr"), "usr"); !done) return done_not(done);
        for (const auto& place : system_.places())
            if (place.at.starts_with("/usr/"))
                if (auto done = tree(system_.here(place.at), place.at.substr(1)); !done) return done_not(done);
        std::error_code none;
        // What the loaders and libraries of each kind are found by.
        if (const auto abi = system_.here("/xlings/abi"); fs::is_directory(abi, none))
            if (auto done = tree(abi, "xlings/abi"); !done) return done_not(done);

        std::set<std::string> leads;
        for (const auto& e : files_ | std::views::values)
            if (e.kind == Entry::Kind::link) leads.insert(target(e));
        const auto packages = packages_of(system_, leads, {});
        if (!packages) return std::unexpected(Problems{packages.error()});
        for (const auto& p : *packages)
            if (auto done = tree(p.here, p.at.substr(1)); !done) return done_not(done);

        Plain out;
        out.files = std::move(files_) | std::views::values | std::ranges::to<Listing>();
        if (auto done = read_modes(out.files, over_); !done) return done_not(done);
        for (const auto& r : residents(text_at(system_, "/etc/passwd")))
            for (auto& e : out.files)
                if (e.at == r.home || e.at.starts_with(r.home + "/")) e.user = r.user, e.group = r.group;
        for (const auto* init : {"/sbin/init", "/usr/bin/init", "/usr/lib/systemd/systemd"})
            if (const auto here = system_.leads_to(init); here && out.init.empty()) out.init = init, out.machine = machine_of(*here);
        if (out.machine.empty())
            if (const auto shell = system_.program(system_.shell()).and_then([&](const auto& s) { return system_.leads_to(s); })) out.machine = machine_of(*shell);
        return out;
    }

private:
    std::unexpected<Problems> done_not(const std::expected<void, std::string>& why) const { return no(system_, why.error()); }

    void directory(const std::string& name, unsigned mode) {
        if (const auto above = name.rfind('/'); above != name.npos && !files_.contains(name.substr(0, above))) directory(name.substr(0, above), 0755);
        files_.insert_or_assign(name, Entry{.kind = Entry::Kind::directory, .at = name, .mode = mode});
    }

    // Where a link leads, from the root.
    static std::string target(const Entry& e) {
        const auto name = "/" + e.at;
        return e.text.starts_with('/') ? e.text : beneath(e.text, name.substr(0, std::max<std::size_t>(name.rfind('/'), 1)));
    }

    // A directory of this computer at a name there, and what its links lead to that is not there itself.
    std::expected<void, std::string> tree(const fs::path& here, const std::string& at, const Adding& how = {}, int deep = 0) {
        if (over_.stop_requested()) return std::unexpected(std::string{kNoMore});
        if (deep > kDeepest) return std::unexpected(std::format("leads on without an end at /{}", at));
        Listing found;
        if (auto done = add_tree(found, here, at, how); !done) return done;
        if (!at.empty()) {
            directory(at, 0755);
            std::error_code none;
            if (const auto itself = fs::canonical(here, none); !none) files_[at].from = itself;
        }
        for (auto& e : found) {
            const auto to = e.kind == Entry::Kind::link ? target(e) : std::string{};
            if (!to.starts_with(kXlings) || to.starts_with(system_.store() + "/") || to.starts_with("/xlings/abi")) {
                files_.insert_or_assign(e.at, std::move(e));
                continue;
            }
            // `/xlings/subos/box/root/usr/...` is `/usr/...`: the generation in effect, which is the only one there.
            const auto root = std::format("/xlings/subos/{}/root/", system_.name());
            if (to.starts_with(root + "usr/")) {
                e.text = to.substr(root.size() - 1);
                files_.insert_or_assign(e.at, std::move(e));
                continue;
            }
            const auto      real = system_.resolved(to);
            std::error_code none;
            // The programs of xlings's are the xlings of the computer it was made on: there is none in it.
            if (!real || to.starts_with("/xlings/bin/")) continue;
            const fs::path is = system_.here(*real);
            if (fs::is_directory(is, none)) {
                // What the whole store lies beneath, copied as it is, would be no part of this system.
                if (*real == "/" || *real == system_.store() || system_.store().starts_with(*real + "/")) continue;
                if (auto done = tree(is, e.at, {}, deep + 1); !done) return done;
                continue;
            }
            Entry file {.at = e.at, .from = is, .size = fs::file_size(is, none), .time = e.time};
            if (!none) files_.insert_or_assign(file.at, std::move(file));
        }
        return {};
    }

    // As its first bytes say.
    static std::string machine_of(const fs::path& program) {
        std::error_code none;
        if (!fs::is_regular_file(program, none)) return {};
        std::array<char, 20> head {};
        std::ifstream {program, std::ios::binary}.read(head.data(), head.size());
        if (std::string_view{head.data(), 4} != "\x7f" "ELF") return {};
        const auto n = static_cast<unsigned char>(head[18]);
        return n == 62 ? "x86_64" : n == 183 ? "aarch64" : std::format("a machine of another kind ({})", n);
    }

    const System&                system_;
    std::stop_token              over_;
    std::map<std::string, Entry> files_;
};

}  // namespace

std::vector<Resident> residents(std::string_view passwd) {
    std::vector<Resident> out;
    for (const auto line : passwd | std::views::split('\n')) {
        const auto f = std::string_view{line} | std::views::split(':') | std::views::transform([](auto part) { return std::string_view{part}; }) | std::ranges::to<std::vector<std::string_view>>();
        if (f.size() < 6) continue;
        const auto number = [](std::string_view text) { std::uint32_t n = 0; return std::from_chars(text.data(), text.data() + text.size(), n).ptr == text.data() + text.size() ? n : 0; };
        const auto user = number(f[2]), group = number(f[3]);
        // Those that are people have a home beneath `/home`; `nobody` has `/`.
        if (user != 0 && f[5].starts_with("/home/") && stays_beneath(f[5].substr(1))) out.push_back({std::string{f[5].substr(1)}, user, group});
    }
    return out;
}

std::expected<Plain, Problems> plain_of(const System& system, const Sink& tell, std::stop_token over) {
    if (tell) tell({.kind = Progress::Kind::step, .text = std::format("reading {}", system.name())});
    return Gathering{system, std::move(over)}.all();
}

void starts_by_itself(Plain& plain, const System& system) {
    const auto put = [&](std::string at, std::string text) {
        const auto it = std::ranges::find(plain.files, at, &Entry::at);
        Entry      e {.at = at, .text = std::move(text)};
        if (it != plain.files.end()) *it = std::move(e);
        else plain.files.insert(std::ranges::find_if(plain.files, [&](const Entry& f) { return f.at > e.at; }), std::move(e));
    };
    auto       table = text_at(system, "/etc/fstab");
    const auto said  = [](std::string_view line) { return !line.empty() && line.find_first_not_of(" \t") != line.npos && line[line.find_first_not_of(" \t")] != '#'; };
    if (std::ranges::none_of(table | std::views::split('\n'), [&](auto line) { return said(std::string_view{line}); })) {
        if (!table.empty() && !table.ends_with('\n')) table += '\n';
        put("etc/fstab", table + "proc     /proc  proc      defaults         0 0\nsysfs    /sys   sysfs     defaults         0 0\ndevtmpfs /dev   devtmpfs  defaults         0 0\ntmpfs    /run   tmpfs     mode=0755,nosuid 0 0\n");
    }
    // systemd and its like mount these themselves; busybox does what its table says, and the first thing there is a script that wants them.
    const auto init = system.leads_to(plain.init);
    if (!init || !fs::path{*init}.string().contains("busybox")) return;
    const auto steps = text_at(system, "/etc/inittab");
    if (std::ranges::none_of(steps | std::views::split('\n'), [](auto line) { return std::string_view{line}.starts_with("::sysinit:") && std::string_view{line}.contains("/mount -a"); })) put("etc/inittab", "::sysinit:/bin/mount -a\n" + steps);
}

}  // namespace luban
