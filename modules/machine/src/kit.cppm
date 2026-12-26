// luban.machine.kit: what a machine is made of, found on this system: a loader of images for Linux, which is the machine's
// first program and starts luban-init, a Linux kernel, `mvm` and a processors' provider, and a program that makes terminals
// inside. On a Linux the loader is the one that is running this program; elsewhere a package of luban has the two Linux
// programs in the directory `machine` beside its images, and what a Linux with a disk of its own begins with. What is missing
// is said with what brings it.
export module luban.machine.kit;

import std;
export import luban.ipc.client;

export namespace luban {

struct Kit {
    std::string loader, image;       // okrun ($LUBAN_LOADER where this system is no Linux), and luban-init's image
    std::string kernel;              // $LUBAN_KERNEL, else the newest installed package linux-kernel-virt
    std::string mvm, provider;       // $LUBAN_MVM and $LUBAN_PROVIDER, else beside the loader, installed, or on PATH
    std::string terminal;            // $LUBAN_TERMINAL, else found so, one file that needs no other; empty: none, and programs have pipes
    bool        mvm_is_an_image { true };
    bool        of_a_linux { true }; // this system is one: its programs, variables and names mean the same in the machine
    std::string begins;              // $LUBAN_MACHINE, else `machine` beside the images: a directory with what follows
};
// What a Linux with a disk of its own begins with: the disk, with an ext4 and nothing in it; a busybox, the certificates of the
// web, and the release of xlings for a Linux, by which it is prepared.
inline constexpr std::string_view kBeginsDisk = "linux.qcow2", kBeginsBusybox = "busybox", kBeginsCertificates = "ca-certificates.crt",
                                  kBeginsXlings = "xlings";
// What is said of an environment's disk while another machine has it.
inline constexpr std::string_view kDiskTaken = "is another machine's now";
// What of these is not there.
std::expected<void, Problems> can_begin(const Kit& kit);

// `said`: the variables of the person who asks, where the run is a person's own; else empty. `person`: their
// home directory, where installed packages are.
std::expected<Kit, Problems> kit(const std::vector<std::string>& said, const std::string& person);

// Whether this system is a Linux.
bool on_a_linux();

}  // namespace luban

module :private;

import luban.runner.format;
import luban.home.finding;
import luban.home.programs;
import mcpplibs.os.env;

namespace luban {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

constexpr std::string_view kKernelPackage = "linux-kernel-virt";

// Whether a system can start the program with nothing else there: it asks for no other program to load it.
bool stands_alone(const std::string& program) {
    std::ifstream in {program, std::ios::binary};
    std::array<unsigned char, 64> head {};
    if (!in.read(reinterpret_cast<char*>(head.data()), head.size()) || head[4] != 2 || head[5] != 1) return false;
    const auto number = [](const unsigned char* at, int bytes) {
        std::uint64_t n = 0;
        for (int i = bytes - 1; i >= 0; --i) n = n << 8 | at[i];
        return n;
    };
    const auto table = number(head.data() + 32, 8), size = number(head.data() + 54, 2), count = number(head.data() + 56, 2);
    for (std::uint64_t i = 0; i < count; ++i) {
        std::array<unsigned char, 4> type {};
        in.seekg(static_cast<std::streamoff>(table + i * size));
        if (!in.read(reinterpret_cast<char*>(type.data()), type.size())) return false;
        if (number(type.data(), 4) == 3) return false;    // it names the program that loads it
    }
    return true;
}

}  // namespace

bool on_a_linux() {
    static const bool is = [] {
        const auto loader = os::env::loader();
        return loader && kind_of(plain(loader->string())).value_or(Kind{}).system == "Linux";
    }();
    return is;
}

std::expected<void, Problems> can_begin(const Kit& kit) {
    Problems missing;
    for (const auto name : {kBeginsDisk, kBeginsBusybox, kBeginsCertificates, kBeginsXlings}) {
        std::error_code none;
        if (!fs::exists(fs::path{kit.begins} / name, none))
            missing.push_back({"a Linux with a disk", std::format("begins with {}, and {} is not there", name, plain((fs::path{kit.begins} / name).string())), "luban's package for macOS and Windows has them; or name a directory with them in LUBAN_MACHINE"});
    }
    if (!missing.empty()) return std::unexpected(std::move(missing));
    return {};
}

std::expected<Kit, Problems> kit(const std::vector<std::string>& said, const std::string& person) {
    const Finding find {said, person};
    Kit out;
    const auto loader = os::env::loader();
    const auto image  = os::env::image();
    if (!loader || !image) return refused("a machine", "is made by luban as it is released: an image and its loader", "install luban's package");
    out.loader     = plain(loader->string());
    out.image      = file_of(Part::init);
    out.of_a_linux = on_a_linux();

    Problems missing;
    const auto of_the_machine = fs::path{out.image}.parent_path() / "machine";
    out.begins = plain(find.set("LUBAN_MACHINE").value_or(of_the_machine.string()));
    if (!out.of_a_linux) {
        out.loader = plain(find.set("LUBAN_LOADER").value_or((of_the_machine / "okrun").string()));
        if (!there(out.loader))
            missing.push_back({"a machine", std::format("needs a loader of images for Linux, and {} is not there", out.loader), "name okrun for Linux in LUBAN_LOADER"});
    }
    if (there(out.loader) && !stands_alone(out.loader))
        return refused("a machine", std::format("cannot be given the loader {}: it needs the system's C library", out.loader),
                       "xlings install okrun");

    if (const auto named = find.set("LUBAN_KERNEL")) out.kernel = plain(*named);
    else
        for (const auto& version : find.installed(kKernelPackage)) {
            for (const auto& release : entries(version / "lib/modules"))
                if (there(release / "vmlinuz")) out.kernel = plain((release / "vmlinuz").string());
            if (!out.kernel.empty()) break;
        }
    if (!there(out.kernel))
        missing.push_back({"a machine", out.kernel.empty() ? "has no Linux kernel here" : std::format("has no Linux kernel: {} is not there", out.kernel),
                           std::format("xlings install {}", kKernelPackage)});

    const auto program = [&](std::string_view variable, std::string_view package, std::initializer_list<std::string_view> names) {
        if (const auto named = find.set(variable)) return plain(*named);
        return find.program(package, names);
    };
    out.mvm = program("LUBAN_MVM", "mvm", {"mvm.oke", "mvm"});
    if (!there(out.mvm))
        missing.push_back({"a machine", "needs mvm, which is not here", "put it beside the loader, or name it in LUBAN_MVM"});
    else out.mvm_is_an_image = kind_of(out.mvm).value_or(Kind{}).form == Form::image;
    out.provider = program("LUBAN_PROVIDER", "openhal-cpu", {"openhal-cpu", "openhal-cpu.exe"});
    if (!there(out.provider))
        missing.push_back({"a machine", "needs a processors' provider, openhal-cpu, which is not here",
                           "put it beside the loader, or name it in LUBAN_PROVIDER"});
    out.terminal = out.of_a_linux ? program("LUBAN_TERMINAL", "openhal-terminal", {"openhal-terminal"})
                                  : plain(find.set("LUBAN_TERMINAL").value_or((of_the_machine / "openhal-terminal").string()));
    // In the machine it has no other program to load it.
    if (!there(out.terminal) || !stands_alone(out.terminal)) out.terminal.clear();
    if (!missing.empty()) return std::unexpected(std::move(missing));
    return out;
}

}  // namespace luban
