// luban.service.placed: Luban's own programs, as a system in its own userland has them: in the `bin` of its home, where
// everything of that home is found and goes along with it, into a machine and into an image.
export module luban.service.placed;

import std;

export namespace luban::service {

// Beside `native`, the program luban-native, into `bin`: luban-native; luban-init, the same program, which is a
// machine's first process; and `luban`, what a person types. As it is released `luban` is an image: its loader, the
// launch record of its name, the images it starts and the programs it finds beside its loader come with it. Elsewhere it is what lies beside
// luban-native, or that program again. A file that is the same stays; another is replaced whole. What could not be
// placed is said.
std::expected<void, std::string> place_luban(const std::filesystem::path& native, const std::filesystem::path& bin);

}  // namespace luban::service

module :private;

import luban.platform;

namespace luban::service {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kRecord = "# luban: the loader beside this record starts the image beside it.\nimage luban.oke\n";

bool same(const fs::path& a, const fs::path& b) {
    std::error_code ec;
    if (fs::is_symlink(b, ec) || !fs::is_regular_file(b, ec) || fs::file_size(a, ec) != fs::file_size(b, ec)) return false;
    return luban::platform::read_file_to_string(a.string()) == luban::platform::read_file_to_string(b.string());
}

// Made beside its place by `make`, then put there in one step.
std::expected<void, std::string> replace(const fs::path& target, auto&& make) {
    const fs::path  staged {target.string() + ".luban.new"};
    std::error_code ec;
    fs::remove(staged, ec);
    make(staged, ec);
    if (!ec) fs::rename(staged, target, ec);
    if (!ec) return {};
    const auto why = ec.message();
    fs::remove(staged, ec);
    return std::unexpected(std::format("{} could not be placed: {}", target.string(), why));
}

std::expected<void, std::string> put(const fs::path& from, const fs::path& to) {
    if (same(from, to)) return {};
    return replace(to, [&](const fs::path& staged, std::error_code& ec) {
        fs::copy_file(from, staged, ec);
        if (!ec) fs::permissions(staged, fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec | fs::perms::others_read | fs::perms::others_exec, ec);
    });
}

// Luban's images: what is typed last, for it starts the others.
constexpr std::string_view kImages[] = {"luban-service.oke", "luban-agent.oke", "luban-init.oke", "luban.oke"};

// Where they lie: beside the `bin` of a release, in a directory for each processor's architecture.
std::optional<fs::path> images_of(const fs::path& bin) {
    std::error_code ec;
    const auto whole = [&](const fs::path& at) { return std::ranges::all_of(kImages, [&](auto name) { return fs::is_regular_file(at / name, ec); }); };
    for (const auto& one : fs::directory_iterator{bin.parent_path() / "lib", ec})
        if (whole(one.path())) return one.path();
    if (whole(bin)) return bin;    // this one was placed so itself
    return std::nullopt;
}

}  // namespace

std::expected<void, std::string> place_luban(const fs::path& native, const fs::path& bin) {
    std::error_code ec;
    const auto here = native.parent_path();
    const auto beside = [&](std::string_view name) {
        const auto file = here / name;
        return fs::is_regular_file(file, ec) ? std::optional{file} : std::nullopt;
    };
    for (const auto name : {"luban-native", "luban-init"})
        if (auto placed = put(beside(name).value_or(native), bin / name); !placed) return placed;

    const auto loader = beside("okrun"), record = beside("luban.okrun");
    const auto images = images_of(here);
    if (!loader || !record || !images) return put(beside("luban").value_or(native), bin / "luban");
    // What starts the others comes last, so `luban` is never a name with something missing behind it.
    for (const auto name : {"mvm.oke", "openhal-cpu-kvm", "openhal-terminal"})
        if (const auto file = beside(name))
            if (auto placed = put(*file, bin / name); !placed) return placed;
    for (const auto name : kImages)
        if (auto placed = put(*images / name, bin / name); !placed) return placed;
    if (auto placed = put(*loader, bin / "okrun"); !placed) return placed;
    const auto name = bin / "luban.okrun";
    if (!fs::is_regular_file(name, ec) || luban::platform::read_file_to_string(name.string()) != kRecord)
        if (auto placed = replace(name, [](const fs::path& staged, std::error_code& why) {
                if (!(std::ofstream{staged, std::ios::binary} << kRecord)) why = std::make_error_code(std::errc::io_error);
            }); !placed)
            return placed;
    if (fs::is_symlink(bin / "luban", ec) && fs::read_symlink(bin / "luban", ec) == "okrun") return {};
    return replace(bin / "luban", [](const fs::path& staged, std::error_code& why) { fs::create_symlink("okrun", staged, why); });
}

}  // namespace luban::service
