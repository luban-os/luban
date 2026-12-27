// Who somebody is in a system: the lines of its own files.
import std;
import luban.systems.accounts;
import mcpplibs.mtest;
import mcpplibs.os.env;

using namespace mcpplibs::mtest;
using namespace luban;
namespace fs = std::filesystem;

namespace {
std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}
fs::path root() {
    if (!mcpplibs::os::env::find_executable("chmod")) skip("nothing here keeps a file from others");
    const auto at = temp_dir() / "root";
    fs::create_directories(at / "etc");
    std::ofstream{at / "etc/passwd", std::ios::binary} << "root:x:0:0:root:/root:/bin/sh\nold:x:1000:1000::/home/old:/bin/sh\n";
    std::ofstream{at / "etc/group", std::ios::binary} << "root:x:0:\nwheel:x:10:old\nold:x:1000:\n";
    return at;
}
}  // namespace

UTest Accounts__OneIsAddedToTheFilesOfTheSystem{"Accounts.OneIsAddedToTheFilesOfTheSystem", tag{"systems"}, clause{"SYSTEM-USER"}, [] {
    const auto at = root();
    expect(fatal(add_account(at, {.name = "ann", .password = "a word"}, "/usr/bin/fish", 1000).has_value()));
    expect(read(at / "etc/passwd").ends_with("ann:x:1001:1001::/home/ann:/usr/bin/fish\n")) << read(at / "etc/passwd");
    expect(read(at / "etc/group").contains("wheel:x:10:old,ann\n") && read(at / "etc/group").contains("\nann:x:1001:\n"));
    const auto shadow = read(at / "etc/shadow");
    expect(shadow.starts_with("root:!:") && shadow.contains("\nann:$6$") && !shadow.contains("a word"));
    expect(fs::is_directory(at / "home/ann") && !fs::exists(at / "etc/sudoers.d/luban-ann"));
    // With no word, nobody logs in with one; with none asked for, `sudo` asks for none either.
    expect(fatal(add_account(at, {.name = "ben"}, "/bin/sh", 1234).has_value()));
    expect(fatal(add_account(at, {.name = "cat", .open = true}, "/bin/sh", 0).has_value()));
    expect(read(at / "etc/shadow").contains("\nben:!:") && read(at / "etc/shadow").contains("\ncat::") && read(at / "etc/passwd").contains("\nben:x:1234:"));
    expect(read(at / "etc/sudoers.d/luban-cat").contains("NOPASSWD"));
    expect(eq(accounts_in(at), std::vector<std::string>{"old", "ann", "ben", "cat"}));
    // One of a name that is there, or that is none, changes nothing.
    const auto before = read(at / "etc/passwd");
    for (const auto* bad : {"ann", "Ann", "a b", "a:b", "", "1a", "../x"}) expect(!add_account(at, {.name = bad}, "/bin/sh", 0).has_value()) << bad;
    expect(eq(read(at / "etc/passwd"), before));
    expect(set_shell(at, "root", "/usr/bin/bash").has_value() && read(at / "etc/passwd").starts_with("root:x:0:0:root:/root:/usr/bin/bash\n") && !set_shell(at, "nobody", "/bin/sh"));
}};

UTest Accounts__AFileThatLeadsElsewhereIsNotWritten{"Accounts.AFileThatLeadsElsewhereIsNotWritten", tag{"systems"}, clause{"SYSTEM-USER"}, [] {
    const auto at = root();
    const auto outside = temp_dir() / "outside";
    std::ofstream{outside, std::ios::binary} << "root:x:0:0:root:/root:/bin/sh\n";
    fs::remove(at / "etc/passwd");
    std::error_code links;
    fs::create_symlink(outside, at / "etc/passwd", links);
    if (links) skip("no link can be made here");
    expect(!add_account(at, {.name = "ann"}, "/bin/sh", 1000).has_value());
    expect(eq(read(outside), "root:x:0:0:root:/root:/bin/sh\n") && !fs::exists(at / "home/ann"));
}};

UTest Accounts__ADirectoryThatLeadsElsewhereIsNotRead{"Accounts.ADirectoryThatLeadsElsewhereIsNotRead", tag{"systems"}, clause{"SYSTEM-USER"}, [] {
    const auto at = root(), outside = temp_dir() / "outside";
    fs::create_directories(outside);
    std::ofstream{outside / "passwd", std::ios::binary} << "who:x:1000:1000::/home/who:/bin/sh\n";
    std::error_code links;
    fs::rename(at / "etc", at / "etc.was");
    fs::create_symlink(outside, at / "etc", links);
    if (links) skip("no link can be made here");
    // A program of the system replaced its `/etc`: what is at the other end is not of this system.
    expect(accounts_in(at).empty() && !set_shell(at, "who", "/bin/false") && !add_account(at, {.name = "ann"}, "/bin/sh", 1000));
}};
