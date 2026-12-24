// luban.run.kit: what a machine is made of, found on this system: a loader of images for Linux, which is the machine's
// first program and starts luban-init, a Linux kernel, `mvm` and a processors' provider, and a program that makes terminals
// inside. On a Linux the loader is the one that is running this program; elsewhere a package of luban has the two Linux
// programs in the directory `machine` beside its images. What is missing is said with what brings it.
export module luban.run.kit;

import std;
export import luban.run.asking;

export namespace luban::run {

struct Kit {
    std::string loader, image;       // okrun ($LUBAN_LOADER where this system is no Linux), and luban-init's image
    std::string kernel;              // $LUBAN_KERNEL, else the newest installed package linux-kernel-virt
    std::string mvm, provider;       // $LUBAN_MVM and $LUBAN_PROVIDER, else beside the loader, installed, or on PATH
    std::string terminal;            // $LUBAN_TERMINAL, else found so, one file that needs no other; empty: none, and programs have pipes
    bool        mvm_is_an_image { true };
    bool        of_a_linux { true }; // this system is one: its programs, variables and names mean the same in the machine
};

// `said`: the variables of the person who asks, where the run is a person's own; else empty. `person`: their
// home directory, where installed packages are.
std::expected<Kit, Problems> kit(const std::vector<std::string>& said, const std::string& person);

}  // namespace luban::run

module :private;

import luban.run.kind;
import luban.run.programs;
import mcpplibs.os.env;

namespace luban::run {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

constexpr std::string_view kKernelPackage = "linux-kernel-virt";

// The numbers in a version, in their order: what one is compared by.
std::vector<std::uint64_t> numbers(std::string_view version) {
    std::vector<std::uint64_t> out;
    for (std::size_t i = 0; i < version.size();) {
        if (version[i] < '0' || version[i] > '9') {
            ++i;
            continue;
        }
        std::uint64_t n = 0;
        for (; i < version.size() && version[i] >= '0' && version[i] <= '9'; ++i) n = n * 10 + static_cast<std::uint64_t>(version[i] - '0');
        out.push_back(n);
    }
    return out;
}

bool there(const fs::path& file) {
    std::error_code ignored;
    return fs::is_regular_file(file, ignored);
}

std::vector<fs::path> entries(const fs::path& directory) {
    std::vector<fs::path> out;
    std::error_code why;
    for (fs::directory_iterator it {directory, why}, end; !why && it != end; it.increment(why)) out.push_back(it->path());
    return out;
}

class Finding {
public:
    Finding(const std::vector<std::string>& said, const std::string& person) : said_(said), person_(person) {}

    std::optional<std::string> set(std::string_view name) const {
        for (const auto& v : said_)
            if (v.size() > name.size() + 1 && v.starts_with(name) && v[name.size()] == '=') return v.substr(name.size() + 1);
        if (auto value = os::env::get(name); value && !value->empty()) return *value;
        return std::nullopt;
    }

    // The installed versions of a package, the newest first.
    std::vector<fs::path> installed(std::string_view package) const {
        const auto home = set("XLINGS_HOME").value_or(person_.empty() ? std::string{} : person_ + "/.xlings");
        if (home.empty()) return {};
        auto all = entries(fs::path{home} / "data/xpkgs" / std::format("xim-x-{}", package));
        std::ranges::sort(all, [](const fs::path& a, const fs::path& b) { return numbers(a.filename().string()) > numbers(b.filename().string()); });
        return all;
    }

    // Beside the loader, as a package of luban has it; in the package of that name; on PATH.
    std::string program(const fs::path& loader, std::string_view package, std::initializer_list<std::string_view> names) const {
        std::vector<fs::path> in {loader.parent_path(), loader.parent_path().parent_path() / "programs"};
        for (const auto& version : installed(package)) in.push_back(version / "bin"), in.push_back(version);
        for (const auto name : names)
            for (const auto& directory : in)
                if (there(directory / name)) return plain((directory / name).string());
        for (const auto name : names)
            if (const auto found = os::env::find_executable(name)) return plain(found->string());
        return {};
    }

private:
    const std::vector<std::string>& said_;
    const std::string&              person_;
};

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

std::expected<Kit, Problems> kit(const std::vector<std::string>& said, const std::string& person) {
    const Finding find {said, person};
    Kit out;
    const auto loader = os::env::loader();
    const auto image  = os::env::image();
    if (!loader || !image) return refused("a machine", "is made by luban as it is released: an image and its loader", "install luban's package");
    out.loader     = plain(loader->string());
    out.image      = file_of(Part::init);
    out.of_a_linux = kind_of(out.loader).value_or(Kind{}).system == "Linux";

    Problems missing;
    const auto of_the_machine = fs::path{out.image}.parent_path() / "machine";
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
        return find.program(*loader, package, names);
    };
    out.mvm = program("LUBAN_MVM", "mvm", {"mvm.oke", "mvm"});
    if (!there(out.mvm))
        missing.push_back({"a machine", "needs mvm, which is not here", "put it beside the loader, or name it in LUBAN_MVM"});
    else out.mvm_is_an_image = kind_of(out.mvm).value_or(Kind{}).form == Form::image;
    // One for each system's hypervisor, and a package has the one that is its system's.
    out.provider = program("LUBAN_PROVIDER", "openhal-cpu", {"openhal-cpu-kvm", "openhal-cpu-hvf", "openhal-cpu-whp.exe"});
    if (!there(out.provider))
        missing.push_back({"a machine", "needs a processors' provider (openhal-cpu-kvm, -hvf or -whp, as the system is), which is not here",
                           "put it beside the loader, or name it in LUBAN_PROVIDER"});
    out.terminal = out.of_a_linux ? program("LUBAN_TERMINAL", "openhal-terminal", {"openhal-terminal"})
                                  : plain(find.set("LUBAN_TERMINAL").value_or((of_the_machine / "openhal-terminal").string()));
    // In the machine it has no other program to load it.
    if (!there(out.terminal) || !stands_alone(out.terminal)) out.terminal.clear();
    if (!missing.empty()) return std::unexpected(std::move(missing));
    return out;
}

}  // namespace luban::run
