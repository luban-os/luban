module luban.service.image;

import std;
import nlohmann.json;
import luban.archive;
import luban.platform;
import luban.platform.stream;
import luban.journal;
import luban.okelf;
import luban.subos.boot;
import luban.subos.caps;
import luban.subos.door;
import luban.subos.home_view;
import luban.subos.image;
import luban.subos.instance;
import luban.subos.located;
import luban.subos.ports;
import luban.subos.root;
import luban.subos.roles;
import luban.subos.rootfs;
import luban.subos.tools;
import luban.service.events;
import luban.service.port;

namespace luban::service::image {

namespace {

namespace rf = luban::subos::rootfs;
namespace bt = luban::subos::boot;
using nlohmann::json;

template <class... A>
void say_(const Sink& sink, std::format_string<A...> f, A&&... a) {
    if (sink) sink(notice(std::format(f, std::forward<A>(a)...)));
}

json read_json_(const fs::path& p) {
    auto text = luban::platform::read_file(p);
    if (!text) return json::object();
    auto j = json::parse(*text, nullptr, false);
    return j.is_object() ? j : json::object();
}

// Where tools are found: this home's payloads, then the machine's (the one table).
luban::subos::Ports ports_(const Sink&) { return {}; }

std::optional<std::string> tool_(const fs::path& home, std::string_view name, const Sink& sink) {
    if (auto found = luban::subos::door::first_tool(name, luban::subos::HomeView{home}, ports_(sink))) return found->bin.string();
    if (sink) sink(error(std::format("{} is not available", name), luban::subos::tools::install_hint(name)));
    return std::nullopt;
}

// The tools that write an image run as root inside a user namespace, so the files they record are
// root's, as on any distribution's image.
std::optional<std::vector<std::string>> as_root_(const fs::path& home, std::vector<std::string> argv, const Sink& sink) {
    auto bwrap = luban::subos::caps::locate_bwrap(luban::subos::HomeView{home}, ports_(sink));
    if (!bwrap || !bwrap->usable) {
        if (sink) sink(error("writing a root image needs a user namespace and bwrap cannot make one here", "luban setup"));
        return std::nullopt;
    }
    std::vector<std::string> a{bwrap->bin.string(), "--unshare-user", "--uid", "0", "--gid", "0", "--dev-bind", "/", "/", "--"};
    a.insert(a.end(), argv.begin(), argv.end());
    return a;
}

// A tool's own output is the operation's side file, not the screen's: a failure says its last 20
// lines and where the rest is.
int run_tool_(const fs::path& home, const std::vector<std::string>& argv, const Sink& sink, std::string_view what) {
    const auto name = argv.empty() ? std::string("tool") : fs::path(argv.front()).filename().string();
    const auto file = home / "logs" / "tools" / (name + ".log");
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream out(file, std::ios::app);
    std::string tail;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes(30);
    const int rc = luban::platform::stream::run(argv, [&](std::string_view, std::string_view bytes) {
        out << bytes;
        tail.append(bytes);
        if (tail.size() > 64 * 1024) tail.erase(0, tail.size() - 32 * 1024);
    }, [&] { return std::chrono::steady_clock::now() > deadline; });
    out.close();
    if (rc != 0 && sink) {
        std::vector<std::string_view> last;
        for (std::string_view rest = tail; !rest.empty();) {
            const auto nl = rest.find('\n');
            last.push_back(rest.substr(0, nl));
            rest = nl == std::string_view::npos ? std::string_view{} : rest.substr(nl + 1);
        }
        if (last.size() > 20) last.erase(last.begin(), last.end() - 20);
        std::string shown;
        for (auto l : last) shown += std::string("\n    ") + std::string(l);
        sink(error(std::format("{} failed (exit {}); the last lines of {}:{}", what, rc, file.string(), shown)));
    }
    return rc;
}

// A machine's /etc with its links followed. Its factory links name files of the system's own instance (a prefix domain's are
// under its /xlings, which this host reaches through the domain's private home) and the image's instance is its own default,
// so a link copied as a link would name what the image does not have; the file it names is what the image carries.
std::expected<void, std::string> copy_followed_(const fs::path& from, const fs::path& to, const luban::subos::Located& at, int depth = 0) {
    std::error_code ec;
    if (fs::is_symlink(fs::symlink_status(from, ec))) {
        if (depth > 32) return std::unexpected("too many links at " + from.string());
        auto target = fs::read_symlink(from, ec);
        if (ec) return std::unexpected(std::format("cannot read the link {}: {}", from.string(), ec.message()));
        if (target.is_relative()) target = from.parent_path() / target;
        // What names the system's own home is, here, the domain's private one.
        if (const auto rel = target.lexically_relative(at.logical); !rel.empty() && *rel.begin() != "..") target = at.home.home / rel;
        return copy_followed_(luban::subos::physical(at, target), to, at, depth + 1);
    }
    const auto status = fs::status(from, ec);
    if (ec || !fs::exists(status)) return {};   // a link to nothing carries nothing
    if (fs::is_directory(status)) {
        fs::create_directories(to, ec);
        if (ec) return std::unexpected(std::format("cannot create {}: {}", to.string(), ec.message()));
        for (fs::directory_iterator it(from, ec), end; !ec && it != end; it.increment(ec))
            if (auto copied = copy_followed_(it->path(), to / it->path().filename(), at, depth + 1); !copied) return copied;
        if (ec) return std::unexpected(std::format("cannot read {}: {}", from.string(), ec.message()));
        return {};
    }
    if (!fs::is_regular_file(status)) return {};
    fs::create_directories(to.parent_path(), ec);
    fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec);
    if (ec) return std::unexpected(std::format("cannot copy {}: {}", from.string(), ec.message()));
    return {};
}

std::expected<void, std::string> copy_tree_(const fs::path& from, const fs::path& to) {
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    if (ec) return std::unexpected("cannot create copy destination: " + ec.message());
    fs::copy(from, to, fs::copy_options::recursive | fs::copy_options::copy_symlinks | fs::copy_options::overwrite_existing, ec);
    if (ec) return std::unexpected(std::format("cannot copy {}: {}", from.string(), ec.message()));
    return {};
}

std::expected<void, std::string> write_json_(const fs::path& path, const json& value) {
    try {
        luban::platform::write_file_atomic(path.string(), value.dump(2) + "\n");
    } catch (const std::exception& e) {
        return std::unexpected(std::format("cannot write {}: {}", path.string(), e.what()));
    }
    return {};
}

// A scratch directory that is this operation's only after exclusive creation, removed with it.
class Scratch {
    fs::path path_;
public:
    explicit Scratch(fs::path p) : path_(std::move(p)) {}
    Scratch(Scratch&& o) noexcept : path_(std::exchange(o.path_, {})) {}
    ~Scratch() {
        if (path_.empty()) return;
        std::error_code ec;
        fs::remove_all(path_, ec);
    }
    const fs::path& path() const { return path_; }
    static std::expected<Scratch, std::string> create(const fs::path& parent) {
        std::error_code ec;
        fs::create_directories(parent, ec);
        if (ec) return std::unexpected("cannot create output directory: " + ec.message());
        for (int attempt = 0; attempt < 100; ++attempt) {
            const auto p = parent / std::format(".luban-stage-{}-{}", std::chrono::steady_clock::now().time_since_epoch().count(), attempt);
            if (fs::create_directory(p, ec)) return Scratch{p};
            if (ec && ec != std::errc::file_exists) return std::unexpected("cannot create staging directory: " + ec.message());
        }
        return std::unexpected("cannot reserve a staging directory");
    }
};

// What a directory of the image has mounted on it when the image runs
// (design 2026-10-16 L §6.2): /usr the generation recorded for it, and a
// generation's directory entry the directory its mounts.tsv names. Nothing
// for any other path.
std::optional<fs::path> mounted_at_(const fs::path& stage, const fs::path& inside) {
    if (inside == "/usr") return rf::usr_target_of(stage);
    for (auto generation = inside.parent_path(); generation.has_relative_path(); generation = generation.parent_path()) {
        if (generation.parent_path().filename() != rf::kGenerations) continue;
        const auto rel = inside.lexically_relative(generation);
        for (const auto& [entry, target] : rf::mounts_of(stage / generation.relative_path()))
            if (entry == rel) return target;
        return std::nullopt;
    }
    return std::nullopt;
}

// A path of the image as the image sees it, resolved component by component
// through the image's own links (an absolute link names a path of the
// image, not of this machine) and its mounts -- what the kernel does inside
// a chroot of the running image.
fs::path inside_stage_(const fs::path& stage, const fs::path& inside, int& hops) {
    fs::path current = "/";
    std::error_code ec;
    for (const auto& part : inside.relative_path()) {
        if (part == ".") continue;
        if (part == "..") { current = current.parent_path(); continue; }
        const auto next = current / part;
        const auto here = stage / next.relative_path();
        if (fs::is_symlink(here, ec) && ++hops < 40) {
            const auto target = fs::read_symlink(here, ec);
            if (ec) return next;
            current = inside_stage_(stage, (target.is_absolute() ? target : current / target).lexically_normal(), hops);
        } else if (const auto mounted = fs::is_directory(here, ec) && fs::is_empty(here, ec) ? mounted_at_(stage, next)
                                                                                            : std::nullopt;
                   mounted && mounted->is_absolute() && ++hops < 40) {
            current = inside_stage_(stage, mounted->lexically_normal(), hops);
        } else {
            current = next;
        }
    }
    return current;
}

fs::path in_stage_(const fs::path& stage, const fs::path& inside) {
    int hops = 0;
    return stage / inside_stage_(stage, inside, hops).relative_path();
}


// Where limine's boot files are: beside the limine this home or this
// machine has (the tool table), a limine payload, the machine's share.
std::optional<fs::path> limine_data_(const fs::path& home, const Sink& sink) {
    std::vector<fs::path> candidates;
    const auto ports = ports_(sink);
    if (auto found = luban::subos::door::first_tool("limine", luban::subos::HomeView{home}, ports))
        candidates.push_back(found->bin.parent_path().parent_path() / "share" / "limine");
    std::error_code ec;
    for (fs::directory_iterator it(home / "data" / "xpkgs" / "xim-x-limine", ec), end; !ec && it != end; it.increment(ec))
        candidates.push_back(it->path() / "share" / "limine");
    candidates.insert(candidates.end(), {"/usr/share/limine", "/usr/local/share/limine"});
    // What this machine boots with: limine's UEFI loader and CD image, and
    // its BIOS stages where the machine has a BIOS.
    const auto& machine = luban::subos::image::native_arch();
    for (const auto& d : candidates) {
        bool all = fs::is_regular_file(d / machine.efi_loader, ec) && fs::is_regular_file(d / "limine-uefi-cd.bin", ec);
        if (machine.bios) all = all && fs::is_regular_file(d / "limine-bios-cd.bin", ec) && fs::is_regular_file(d / "limine-bios.sys", ec);
        if (all) return d;
    }
    return std::nullopt;
}

// The kernel an image boots: --kernel, or the root's own (followed through
// the image's links). None is refused with the route.
// "6.8.0-71-generic" / "5.10" -> {6, 8, 0} / {5, 10}: what is compared.
std::vector<int> version_parts_(std::string_view v) {
    std::vector<int> out;
    for (std::size_t i = 0; i < v.size() && out.size() < 3;) {
        int n = 0;
        auto [p, e] = std::from_chars(v.data() + i, v.data() + v.size(), n);
        if (e != std::errc{}) break;
        out.push_back(n);
        i = static_cast<std::size_t>(p - v.data());
        if (i >= v.size() || v[i] != '.') break;
        ++i;
    }
    return out;
}

// The kernel an image boots: --kernel, or the root's own (followed through
// the image's links). None is refused with the route -- the kernel its
// edition recommends (boot.kernel) when it names one -- and one older than
// what its userland needs (boot.kernel_min) is refused too (§A6).
std::expected<fs::path, std::pair<std::string, std::string>> kernel_of_(const fs::path& stage, const fs::path& given,
                                                                        const nlohmann::json& boot, std::string_view name) {
    std::error_code ec;
    fs::path kernel = given;
    std::string version;
    if (kernel.empty()) {
        // The boot profile's kernel when it names one (a root may hold more).
        if (const auto release = boot.is_object() ? boot.value("release", std::string()) : std::string(); !release.empty()) {
            const auto candidate = in_stage_(stage, fs::path("/usr/lib/modules") / release / "vmlinuz");
            if (fs::is_regular_file(candidate, ec)) { kernel = candidate; version = release; }
        }
    }
    if (kernel.empty()) {
        const auto modules = in_stage_(stage, "/usr/lib/modules");
        for (fs::directory_iterator it(modules, ec), end; !ec && it != end; it.increment(ec)) {
            const auto candidate = in_stage_(stage, fs::path("/usr/lib/modules") / it->path().filename() / "vmlinuz");
            if (fs::is_regular_file(candidate, ec)) { kernel = candidate; version = it->path().filename().string(); break; }
        }
    }
    if (kernel.empty() || !fs::is_regular_file(kernel, ec)) {
        const auto recommended = boot.is_object() ? boot.value("kernel", std::string("linux-kernel")) : std::string("linux-kernel");
        return std::unexpected(std::pair{
            std::string("a bootable image needs a kernel, and this root has none"),
            std::format("install one into it (xlings install {} --subos {}), or give --kernel <vmlinuz>", recommended, name)});
    }
    const auto floor = boot.is_object() ? boot.value("kernel_min", std::string()) : std::string();
    if (!floor.empty() && !version.empty() && version_parts_(version) < version_parts_(floor))
        return std::unexpected(std::pair{
            std::format("its kernel is {}, and its userland needs {} or newer", version, floor),
            std::format("a newer kernel: xlings install {} --subos {}",
                        boot.value("kernel", std::string("linux-kernel")), name)});
    return kernel;
}

// The console and the rest of a kernel command line an image adds to what it
// must say (its root, its init): the boot profile's, or a machine's default.
std::string kernel_args_(const nlohmann::json& boot) {
    std::string line;
    if (auto c = boot.is_object() ? boot.find("cmdline") : boot.end(); boot.is_object() && c != boot.end() && c->is_array())
        for (const auto& a : *c) if (a.is_string()) line += (line.empty() ? "" : " ") + a.get<std::string>();
    return line.empty() ? std::string("console=tty0 console=ttyS0") : line;
}

// "virt" -> xim:luban-boot-virt; a full reference stays as it is.
std::string boot_profile_ref_(std::string_view profile) {
    return profile.find(':') == std::string_view::npos ? std::format("xim:luban-boot-{}", profile) : std::string(profile);
}

// A boot profile (Luban OS design part 2 §2.4) is installed into the root,
// as a kernel is to make an image: its kernel and limine come with it, and
// its share/luban/boot.json says which kernel and what command line.
std::expected<nlohmann::json, std::pair<std::string, std::string>> apply_boot_profile_(
    const fs::path& home, const std::string& name, const std::string& ref, const Port& port, const Sink& sink) {
    say_(sink, "boot profile {} ...", ref);
    if (port.install(std::vector<std::string>{ref}, name, sink) != 0)
        return std::unexpected(std::pair{std::format("the boot profile {} could not be installed into '{}'", ref, name),
                                         std::string("--boot virt or --boot generic, or --kernel <vmlinuz>")});
    // Its payload in the store (<ns>-x-<name>/<version>): the newest that carries share/luban/boot.json.
    const auto key = ref.substr(0, ref.find('@'));
    const auto colon = key.find(':');
    const auto package = home / "data" / "xpkgs"
        / std::format("{}-x-{}", colon == std::string::npos ? "xim" : key.substr(0, colon),
                      colon == std::string::npos ? key : key.substr(colon + 1));
    std::vector<fs::path> versions;
    std::error_code ec;
    for (fs::directory_iterator it(package, ec), end; !ec && it != end; it.increment(ec))
        if (fs::is_regular_file(it->path() / "share" / "luban" / "boot.json", ec)) versions.push_back(it->path());
    if (versions.empty())
        return std::unexpected(std::pair{std::format("{} has no share/luban/boot.json in {}", ref, package.string()), std::string{}});
    std::ranges::sort(versions);
    auto profile = read_json_(versions.back() / "share" / "luban" / "boot.json");
    if (!profile.is_object() || profile.empty())
        return std::unexpected(std::pair{std::format("{} has no share/luban/boot.json", ref), std::string{}});
    return profile;
}

std::uint64_t size_bytes_(std::string_view size) {
    std::uint64_t n = 0;
    auto [p, e] = std::from_chars(size.data(), size.data() + size.size(), n);
    if (e != std::errc{}) return 0;
    switch (p < size.data() + size.size() ? std::toupper(static_cast<unsigned char>(*p)) : 'B') {
    case 'K': return n << 10;
    case 'M': return n << 20;
    case 'G': return n << 30;
    case 'T': return n << 40;
    default: return n;
    }
}

// A drive image of the image in `stage` (Luban design §A9): GPT, a FAT
// system partition with limine (UEFI, and BIOS when limine's tool is here),
// the kernel and limine.conf, and an ext4 root the kernel mounts by its
// PARTUUID -- a drive that boots on a machine as on qemu, and keeps what it
// writes. The GPT and the FAT are written in-process (luban.subos.image).
std::expected<void, std::pair<std::string, std::string>> write_drive_(
    const fs::path& stage, const fs::path& home, const fs::path& logical, const fs::path& kernel_file, const std::string& size,
    const fs::path& scratch, const fs::path& output, const nlohmann::json& boot, std::string_view name,
    const Sink& sink) {
    auto kernel = kernel_of_(stage, kernel_file, boot, name);
    if (!kernel) return std::unexpected(kernel.error());
    auto limine = limine_data_(home, sink);
    std::error_code ec;
    if (!limine)
        return std::unexpected(std::pair{std::string("limine's boot files are not here"), luban::subos::tools::install_hint("limine")});
    const auto& machine = luban::subos::image::native_arch();
    const std::uint64_t esp_bytes = 64ull << 20;
    const std::uint64_t root_bytes = size_bytes_(size);
    if (root_bytes < (64ull << 20)) return std::unexpected(std::pair{"--size " + size + ": too small for a root", std::string{}});
    const auto root_uuid = luban::subos::image::random_guid();
    // BIOS boot (limine's second stage) where the machine has a BIOS, the
    // system partition, the root.
    const std::uint64_t bios_bytes = 1ull << 20;
    std::vector<std::uint64_t> sizes;
    if (machine.bios) sizes.push_back(bios_bytes);
    sizes.insert(sizes.end(), {esp_bytes, root_bytes});
    const auto starts = luban::subos::image::layout(sizes);
    const auto esp_start = starts[machine.bios ? 1 : 0];
    // The root filesystem, as --disk makes it.
    auto mkfs = tool_(home, "mkfs.ext4", sink);
    if (!mkfs) return std::unexpected(std::pair{std::string("mkfs.ext4 is not available"), luban::subos::tools::install_hint("mkfs.ext4")});
    const auto rootfs = scratch / "root.ext4";
    auto argv = as_root_(home, {*mkfs, "-q", "-F", "-L", "luban", "-d", stage.string(), rootfs.string(), size}, sink);
    if (!argv) return std::unexpected(std::pair{std::string("cannot write the root filesystem"), std::string{}});
    if (run_tool_(home, *argv, sink, "writing the root filesystem") != 0)
        return std::unexpected(std::pair{std::string("mkfs.ext4 failed"), std::string{}});
    // The system partition.
    // Stage-0 is luban-init: without it beside the client the image cannot
    // start (xlings-init only hands over to it), so it is not made.
    if (!fs::exists(stage / logical.relative_path() / "boot" / "luban-init", ec))
        return std::unexpected(std::pair{std::format("no luban-init beside {}: a machine starts with it, so the "
                                                     "image would not boot", (logical / "bin" / "xlings").string()),
                                         std::string("xlings self update")});
    const auto init = "luban-init";
    const std::string conf = std::format(
        "# A Luban drive (luban export <name> <file>.img)\ntimeout: 3\n\n/Luban\n    protocol: linux\n"
        "    path: boot():/boot/vmlinuz\n"
        "    cmdline: root=PARTUUID={} rw rootwait {} init={}/boot/{}\n",
        luban::subos::image::to_string(root_uuid), kernel_args_(boot), logical.generic_string(), init);
    std::vector<luban::subos::image::File> files{
        {.path = "EFI/BOOT/" + std::string(machine.efi_loader), .from = *limine / machine.efi_loader},
        {.path = "boot/vmlinuz", .from = *kernel},
        {.path = "boot/limine/limine.conf", .content = conf},
    };
    if (machine.bios) files.push_back({.path = "boot/limine/limine-bios.sys", .from = *limine / "limine-bios.sys"});
    const auto esp = scratch / "esp.fat";
    if (auto w = luban::subos::image::write_fat(esp, esp_bytes, files, static_cast<std::uint32_t>(esp_start), "LUBANESP"); !w)
        return std::unexpected(std::pair{"the system partition: " + w.error(), std::string{}});
    std::vector<luban::subos::image::Partition> parts;
    if (machine.bios)
        parts.push_back({.name = "BIOS boot", .type = luban::subos::image::kBiosBootType,
                         .uuid = luban::subos::image::random_guid(), .content = {}, .bytes = bios_bytes});
    parts.push_back({.name = "EFI system", .type = luban::subos::image::kEspType,
                     .uuid = luban::subos::image::random_guid(), .content = esp, .bytes = esp_bytes});
    parts.push_back({.name = "luban", .type = luban::subos::image::kLinuxType, .uuid = root_uuid,
                     .content = rootfs, .bytes = root_bytes});
    if (auto w = luban::subos::image::write_gpt_disk(output, parts); !w)
        return std::unexpected(std::pair{"the drive: " + w.error(), std::string{}});
    fs::remove(esp, ec);
    fs::remove(rootfs, ec);
    if (!machine.bios) return {};
    const auto ports = ports_(sink);
    if (auto tool = luban::subos::door::first_tool("limine", luban::subos::HomeView{home}, ports)) {
        if (run_tool_(home, {tool->bin.string(), "bios-install", output.string()}, sink, "making it boot on BIOS too") != 0)
            say_(sink, "the drive boots with UEFI; BIOS boot needs `limine bios-install` to work here");
    } else {
        say_(sink, "  boots with UEFI; on BIOS too with limine's tool ({})", luban::subos::tools::install_hint("limine"));
    }
    return {};
}

// A live ISO of the image in `stage` (Luban design §A9): limine boots the
// kernel with the whole root as its initramfs -- the kernel unpacks it into
// memory and runs stage-0 there, nothing to mount and no module to load.
// Written in-process (the aarch64 design §4.2): ISO 9660 with a BIOS El
// Torito entry where the machine has a BIOS and a UEFI one always, and a
// hybrid GPT, so it boots from a disc and from a drive it is written to --
// on BIOS too once `limine bios-install` has run (x86_64).
std::expected<void, std::pair<std::string, std::string>> write_live_iso_(
    const fs::path& stage, const fs::path& home, const fs::path& logical, const fs::path& kernel_file, const fs::path& scratch,
    const nlohmann::json& boot, std::string_view name, const Sink& sink) {
    std::error_code ec;
    auto found = kernel_of_(stage, kernel_file, boot, name);
    if (!found) return std::unexpected(found.error());
    const auto kernel = *found;
    auto limine = limine_data_(home, sink);
    if (!limine)
        return std::unexpected(std::pair{std::string("limine's boot files are not here"),
                                         luban::subos::tools::install_hint("limine")});
    const auto& machine = luban::subos::image::native_arch();
    const auto iso = scratch / "iso";
    for (const auto* d : {"boot/limine", "EFI/BOOT"}) fs::create_directories(iso / d, ec);
    fs::copy_file(kernel, iso / "boot" / "vmlinuz", ec);
    if (ec) return std::unexpected(std::pair{"cannot copy the kernel: " + ec.message(), std::string{}});
    say_(sink, "packing the root as the live system's memory image ...");
    if (auto packed = luban::archive::write_archive(stage, iso / "boot" / "initramfs.img", luban::archive::ArchiveFormat::CpioNewcGz); !packed)
        return std::unexpected(std::pair{"writing the live image: " + packed.error(), std::string{}});
    std::vector<std::string> boot_files{"limine-uefi-cd.bin"};
    if (machine.bios) boot_files.insert(boot_files.end(), {"limine-bios-cd.bin", "limine-bios.sys"});
    for (const auto& f : boot_files) {
        fs::copy_file(*limine / f, iso / "boot" / "limine" / f, ec);
        if (ec) return std::unexpected(std::pair{"cannot copy " + f + ": " + ec.message(), std::string{}});
    }
    fs::copy_file(*limine / machine.efi_loader, iso / "EFI" / "BOOT" / machine.efi_loader, ec);
    // Stage-0 is luban-init: without it beside the client the image cannot
    // start (xlings-init only hands over to it), so it is not made.
    if (!fs::exists(stage / logical.relative_path() / "boot" / "luban-init", ec))
        return std::unexpected(std::pair{std::format("no luban-init beside {}: a machine starts with it, so the "
                                                     "image would not boot", (logical / "bin" / "xlings").string()),
                                         std::string("xlings self update")});
    const auto init = "luban-init";
    {
        std::ofstream conf(iso / "boot" / "limine" / "limine.conf");
        conf << "# A live Luban system (luban export <name> <file>.iso)\n"
             << "timeout: 3\n\n/Luban\n    protocol: linux\n    path: boot():/boot/vmlinuz\n"
             << "    module_path: boot():/boot/initramfs.img\n"
             << std::format("    cmdline: {} rdinit={}/boot/{}\n", kernel_args_(boot), logical.generic_string(), init);
        if (!conf) return std::unexpected(std::pair{std::string("cannot write limine.conf"), std::string{}});
    }
    const auto output = scratch / "output";
    // The El Torito default entry: BIOS where there is one (limine's CD
    // stage, a boot-info table patched in), else the EFI image itself.
    const auto default_boot = machine.bios ? luban::archive::ArchiveOptions{.boot = "boot/limine/limine-bios-cd.bin"}
                                           : luban::archive::ArchiveOptions{.boot = "boot/limine/limine-uefi-cd.bin", .boot_info_table = false};
    if (auto written = luban::archive::write_archive(iso, output, luban::archive::ArchiveFormat::Iso9660, default_boot); !written)
        return std::unexpected(std::pair{"writing the ISO: " + written.error(), std::string{}});
    auto efi = luban::subos::image::iso_find(output, "boot/limine/limine-uefi-cd.bin");
    if (!efi) return std::unexpected(std::pair{"the ISO: " + efi.error(), std::string{}});
    if (auto hybrid = luban::subos::image::make_iso_hybrid(output, *efi, machine.bios); !hybrid)
        return std::unexpected(std::pair{"making the ISO boot on UEFI: " + hybrid.error(), std::string{}});
    if (!machine.bios) return {};
    const auto ports = ports_(sink);
    if (auto tool = luban::subos::door::first_tool("limine", luban::subos::HomeView{home}, ports)) {
        if (run_tool_(home, {tool->bin.string(), "bios-install", output.string()}, sink, "making it boot from a drive on BIOS") != 0)
            say_(sink, "the ISO boots on UEFI and from a CD; from a drive on BIOS it needs `limine bios-install` to work here");
    } else {
        say_(sink, "  boots on UEFI and from a CD; from a drive on BIOS too with limine's tool ({})",
                  luban::subos::tools::install_hint("limine"));
    }
    return {};
}


}  // namespace

int write(const fs::path& home, const Request& r, const Port& port, const Sink& sink) {
    const auto fail = [&](std::string message, std::string hint = {}) {
        if (sink) sink(error(std::move(message), std::move(hint)));
        return 1;
    };
    if constexpr (!luban::platform::is_linux) return fail("exporting a root needs Linux", "export it on a Linux machine");
    const bool bootable = r.flag == "--iso" || r.flag == "--drive" || r.flag == "--qcow2";
    if (!r.kernel.empty() && !bootable) return fail("--kernel names the kernel an ISO or a drive boots; a --disk boots the kernel given to it");
    if (!r.boot.empty() && !bootable) return fail("--boot names how an ISO or a drive boots");
    if (!r.boot.empty() && !r.kernel.empty()) return fail("--boot and --kernel both say which kernel: give one");
    const auto out = fs::absolute(r.out.has_filename() ? r.out : r.out.parent_path());
    std::error_code ec;
    if (fs::exists(fs::symlink_status(out, ec))) return fail("output already exists: " + out.string(), "choose a new output path");
    auto kind = luban::subos::root::read_kind(home, r.name);
    if (!kind) return fail(kind.error());
    auto role = luban::subos::root::read_role(home, r.name);
    if (!role) return fail(role.error());
    if (const auto v = luban::subos::roles::check(luban::subos::roles::Op::Export, *kind, *role, r.name); !v.allowed)
        return fail(std::format("cannot export '{}': {}", r.name, v.reason), v.next);

    // How an image boots: --boot, else the edition's profile; else the root's own kernel (or --kernel).
    // A system in a prefix domain keeps its files in the domain's private home, seen inside as `logical` (base's locate).
    const auto at = luban::subos::locate(luban::subos::HomeView{home}, r.name);
    // Where the system's store and tools are: its own home (the domain's private one for a system in a
    // prefix domain), where an install into it puts its packages.
    const auto& store = at.home.home;
    auto boot = read_json_(at.home.instance_file(r.name)).value("boot", json::object());
    auto profile_name = r.boot;
    if (profile_name.empty() && r.kernel.empty() && bootable) profile_name = boot.value("profile", std::string());
    if (!profile_name.empty()) {
        auto profile = apply_boot_profile_(store, r.name, boot_profile_ref_(profile_name), port, sink);
        if (!profile) return fail(profile.error().first, profile.error().second);
        for (const auto* k : {"release", "cmdline"})
            if (profile->contains(k)) boot[k] = (*profile)[k];
    }

    auto scratch = Scratch::create(out.parent_path());
    if (!scratch) return fail(scratch.error());
    const auto stage = scratch->path() / "rootfs";
    const auto logical = r.logical.empty() ? home : r.logical;
    // The system home it carries, written by its content owner at the home's path.
    std::vector<std::string> words{"__export-home", r.name, "--into", stage.string()};
    if (r.flag == "--tar" || r.flag == "--rootfs") words.push_back("--linked");
    if (const int rc = port.subos(words, false, sink); rc != 0) return rc;
    const auto image_home = stage / logical.relative_path();
    // Its owner file and its boot configuration: the image's own default, a root presented by luban.
    if (auto w = luban::subos::instance::write(luban::subos::HomeView{image_home}, "default",
                                               json{{"kind", "rootfs"}, {"owner", "luban"}}); !w)
        return fail(w.error());
    if (auto saved = bt::save(image_home / "boot.json", bt::Config{}); !saved) return fail(saved.error());

    // The root around it. An image that boots through stage-0 (a drive, an ISO, a disk) has /usr as
    // the mount point stage-0 mounts; a tarball or a directory is started by another init (WSL, a
    // container) and keeps the link.
    const auto usrForm = (r.flag == "--tar" || r.flag == "--rootfs") ? rf::UsrForm::Link : rf::UsrForm::Mount;
    const auto tree = luban::subos::root::tree_of(at.home.home, r.name);
    if (auto copied = copy_followed_(tree / "etc", stage / "etc", at); !copied) return fail("cannot copy the root's /etc: " + copied.error());
    if (r.with_data)
        for (auto d : {"root", "home", "var", "srv", "opt"})
            if (auto copied = copy_tree_(tree / d, stage / d); !copied) return fail(copied.error());
    if (auto l = rf::lay_out(stage, rf::usr_of(luban::subos::HomeView{logical}.instance("default")), logical, usrForm); !l)
        return fail(l.error());
    fs::create_directories(stage / "etc" / "xlings", ec);
    if (auto w = write_json_(stage / "etc" / "xlings" / "root.json", json{{"home", logical.generic_string()}}); !w) return fail(w.error());
    if (!fs::exists(stage / "etc" / "resolv.conf", ec)) {
        std::ofstream resolver(stage / "etc" / "resolv.conf");
        resolver.close();
        if (!resolver) return fail("cannot create resolver configuration");
    }

    if (r.flag == "--tar") {
        // In-process, root-owned entries: no host tar, no user namespace.
        if (auto written = luban::archive::write_tar_gz(stage, scratch->path() / "output", luban::archive::ArchiveOwner::Root); !written)
            return fail("writing the tarball: " + written.error());
    } else if (r.flag == "--disk") {
        auto mkfs = tool_(store, "mkfs.ext4", sink);
        if (!mkfs) return 1;
        auto argv = as_root_(store, {*mkfs, "-q", "-F", "-L", "luban", "-d", stage.string(), (scratch->path() / "output").string(), r.size}, sink);
        if (!argv) return 1;
        if (run_tool_(store, *argv, sink, "writing the disk image") != 0) return 1;
    } else if (r.flag == "--drive" || r.flag == "--qcow2") {
        const auto raw = scratch->path() / (r.flag == "--drive" ? "output" : "drive.raw");
        if (auto made = write_drive_(stage, store, logical, r.kernel, r.size, scratch->path(), raw, boot, r.name, sink); !made)
            return fail(made.error().first, made.error().second);
        if (r.flag == "--qcow2")
            if (auto q = luban::subos::image::write_qcow2(raw, scratch->path() / "output"); !q) return fail("writing the qcow2: " + q.error());
    } else if (r.flag == "--iso") {
        if (auto made = write_live_iso_(stage, store, logical, r.kernel, scratch->path(), boot, r.name, sink); !made)
            return fail(made.error().first, made.error().second);
    }
    const auto from = r.flag == "--rootfs" ? stage : scratch->path() / "output";
    if (auto published = luban::platform::rename_no_replace(from, out); !published) return fail(published.error());
    luban::journal::append(luban::subos::HomeView{home}.logs_dir(r.name) / "events.ndjson", luban::journal::Event{
        .kind = luban::journal::Kind::Lifecycle,
        .fields = {{"event", "export"}, {"instance", r.name}, {"to", out.string()}, {"with_data", r.with_data}}});
    say_(sink, "'{}' exported to {} (its system home: {})", r.name, out.string(), logical.string());
    return 0;
}

}  // namespace luban::service::image
