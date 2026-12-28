// luban.ipc.files: a file with a question or an answer, as a handle beside it: a message holds a mebibyte, and a file is as long as
// it is. Whoever has the handle reads that file and nothing else.
export module luban.ipc.files;

import std;
export import luban.ipc.client;

export namespace luban {

std::expected<Handle, std::string> to_be_read(const std::filesystem::path& file);
// Each piece of it after the other, until `into` says no.
std::expected<void, std::string>        read_through(const Handle& file, const std::function<bool(std::string_view)>& into);
std::expected<std::string, std::string> read_whole(const Handle& file, std::size_t most);

}  // namespace luban

module :private;

import openkal.fs;
import openkal.types;

namespace luban {

std::expected<Handle, std::string> to_be_read(const std::filesystem::path& file) {
    const auto name = file.string();
    const auto at   = kal::fs::locate(name.data(), name.size());
    const auto rest = std::string_view{name}.substr(at.rest);
    kal_file   one {};
    if (at.base.h == 0) return std::unexpected("is not there");
    const int  r = kal_fs_open(at.base, rest.data(), rest.size(), kal::fs::open::read.bits, &one);
    if (r != kal_ok) return std::unexpected(r == kal_err_not_found ? "is not there" : r == kal_err_permission ? "is not yours to open" : r == kal_err_again ? "is held by another program" : "cannot be opened");
    return Handle{static_cast<std::intptr_t>(one.h), kal::kind::file};
}

std::expected<void, std::string> read_through(const Handle& file, const std::function<bool(std::string_view)>& into) {
    if (file.kind() != kal::kind::file) return std::unexpected("is no file");
    std::vector<char> piece(1 << 18);
    for (kal_u64 at = 0;;) {
        const auto n = kal_fs_read_at(kal_file{static_cast<kal_uintptr>(file.value())}, piece.data(), piece.size(), at);
        if (n < 0) return std::unexpected("cannot be read");
        if (n == 0) return {};
        if (!into({piece.data(), static_cast<std::size_t>(n)})) return std::unexpected("is not read to its end");
        at += static_cast<kal_u64>(n);
    }
}

std::expected<std::string, std::string> read_whole(const Handle& file, std::size_t most) {
    std::string out;
    bool        fits = true;
    const auto  done = read_through(file, [&](std::string_view piece) {
        fits = piece.size() <= most - out.size();
        if (fits) out += piece;
        return fits;
    });
    if (!fits) return std::unexpected(std::format("is larger than {} bytes", most));
    if (!done) return std::unexpected(done.error());
    return out;
}

}  // namespace luban
