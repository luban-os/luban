// luban.service.runs.host: what is done on this computer for a run that is held, beside starting a command: a link or a file is opened by
// the program this system has for it, and what is copied is read or replaced. Whether the run may is asked before (luban.run.host).
export module luban.service.runs.host;

import std;
export import luban.home.terms;

export namespace luban {

// A thing to be opened, as the system is told it: a link, or a file or directory by its name on this computer.
//
// To open is not to run. A link is one a browser or a mail program reads; and of a file it is one that is looked at, by what its name ends
// with, whatever other names lead there: this system may start one of any other kind. Nothing where it is no such thing, with why.
std::expected<std::string, Problems> openable_link(std::string_view text);
std::expected<std::string, Problems> openable_file(const std::string& path);
bool is_a_link(std::string_view text);    // `https:…`, and not `C:\…`

std::expected<void, Problems> open_here(const std::string& what);

inline constexpr std::size_t kMostCopied = std::size_t{1} << 20;
std::expected<std::string, Problems> copied_here();
std::expected<void, Problems>        copy_here(const std::string& text);

}  // namespace luban

module :private;

import mcpplibs.os.env;
import mcpplibs.os.process;

namespace luban {

namespace {

namespace os = mcpplibs::os;
namespace fs = std::filesystem;

std::unexpected<Problems> no(std::string where, std::string what, std::string help = {}) { return std::unexpected(Problems{{std::move(where), std::move(what), std::move(help)}}); }

std::string small(std::string text) {
    for (char& c : text) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    return text;
}

constexpr std::string_view kLinks[] = {"http", "https", "mailto"};
constexpr std::string_view kLookedAt[] = {".txt", ".md", ".log", ".csv", ".tsv", ".json", ".toml", ".yaml", ".yml", ".xml", ".html", ".htm", ".pdf", ".epub", ".png", ".jpg", ".jpeg", ".gif", ".webp", ".bmp", ".svg",
                                          ".ico", ".tif", ".tiff", ".avif", ".heic", ".mp3", ".wav", ".flac", ".ogg", ".opus", ".m4a", ".mp4", ".mkv", ".webm", ".mov", ".avi", ".diff", ".patch"};

// The first of these that is here, with its words.
using Command = std::vector<std::string>;
std::optional<Command> first_here(std::initializer_list<Command> all) {
    for (const auto& one : all)
        if (const auto file = os::env::find_executable(one.front())) {
            auto out = one;
            out.front() = file->string();
            return out;
        }
    return std::nullopt;
}

// What each system has for it; a name is on one of them alone.
std::optional<Command> opens() { return first_here({{"xdg-open"}, {"open"}, {"rundll32.exe", "url.dll,FileProtocolHandler"}}); }
bool on_wayland() { return !os::env::get("WAYLAND_DISPLAY").value_or("").empty(); }
std::optional<Command> pastes() {
    if (on_wayland())
        if (auto one = first_here({{"wl-paste", "--no-newline"}})) return one;
    return first_here({{"pbpaste"}, {"powershell.exe", "-NoProfile", "-NonInteractive", "-Command", "[Console]::OutputEncoding=[Text.Encoding]::UTF8; Get-Clipboard -Raw"}, {"xclip", "-selection", "clipboard", "-out"}, {"xsel", "--clipboard", "--output"}});
}
std::optional<Command> copies() {
    if (on_wayland())
        if (auto one = first_here({{"wl-copy"}})) return one;
    return first_here({{"pbcopy"}, {"powershell.exe", "-NoProfile", "-NonInteractive", "-Command", "[Console]::InputEncoding=[Text.Encoding]::UTF8; Set-Clipboard -Value ([Console]::In.ReadToEnd())"}, {"xclip", "-selection", "clipboard", "-in"}, {"xsel", "--clipboard", "--input"}});
}

os::process::spawn_options how(const Command& command) { return {.program = command.front(), .args = {command.begin() + 1, command.end()}}; }

}  // namespace

bool is_a_link(std::string_view text) {
    const auto end = text.find(':');
    if (end == text.npos || end < 2) return false;
    return std::ranges::all_of(text.substr(0, end), [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '+' || c == '.' || c == '-'; });
}

std::expected<std::string, Problems> openable_link(std::string_view text) {
    const auto scheme = small(std::string{text.substr(0, text.find(':'))});
    if (!std::ranges::contains(kLinks, scheme)) return no(std::format("a link that begins with `{}:`", scheme), "may start any program that is here for it, and is not opened for a run", "http, https and mailto are");
    if (text.size() > 8192 || std::ranges::any_of(text, [](unsigned char c) { return c <= 0x20 || c == 0x7f || c == '"' || c == '`'; })) return no("the link", "has signs a link has not", "write them as %20 and the like");
    return std::string{text};
}

std::expected<std::string, Problems> openable_file(const std::string& path) {
    std::error_code none;
    const auto real = fs::canonical(path, none);
    if (none) return no(path, "is not there");
    if (fs::is_directory(real, none)) {
        // One with a name such as `Tool.app` is a program on some systems.
        if (real.has_extension()) return no(path, "is a directory that a system may take for a program");
        return real.string();
    }
    if (!fs::is_regular_file(real, none)) return no(path, "is no file");
    for (const auto& one : {fs::path{path}, real})
        if (!std::ranges::contains(kLookedAt, small(one.extension().string()))) return no(path, "may be a program for this system, and is not opened for a run", "luban host -- <program> <file>   says which program is to have it");
    return real.string();
}

std::expected<void, Problems> open_here(const std::string& what) {
    auto command = opens();
    if (!command) return no("this computer", "has no program that opens things (xdg-open)");
    command->push_back(what);
    auto as = how(*command);
    as.in = as.out = as.err = os::process::stdio::null;
    as.own_unit = true;
    auto started = os::process::process::spawn(as);
    if (!started) return no(command->front(), std::format("cannot be started: {}", started.error().message()));
    std::thread([p = std::make_shared<os::process::process>(std::move(*started))] { static_cast<void>(p->wait()); }).detach();
    return {};
}

std::expected<std::string, Problems> copied_here() {
    const auto command = pastes();
    if (!command) return no("this computer", "has no program that reads what is copied (wl-paste, xclip or xsel)");
    const auto done = os::process::run(how(*command));
    if (!done) return no(command->front(), std::format("cannot be started: {}", done.error().message()));
    if (done->out.size() > kMostCopied) return no("what is copied", std::format("is {} bytes: at most {} are given", done->out.size(), kMostCopied));
    // Nothing is copied, or nothing that is text: these programs say so by their status.
    return done->status.shell_code() == 0 ? done->out : std::string{};
}

std::expected<void, Problems> copy_here(const std::string& text) {
    const auto command = copies();
    if (!command) return no("this computer", "has no program that copies (wl-copy, xclip or xsel)");
    if (text.size() > kMostCopied) return no("what is to be copied", std::format("is {} bytes: at most {} are taken", text.size(), kMostCopied));
    auto as = how(*command);
    // On X11 and Wayland the program stays as long as nothing else is copied, and holds whatever stream it is given.
    as.in = os::process::stdio::pipe, as.out = as.err = os::process::stdio::null;
    as.own_unit = true;
    auto started = os::process::process::spawn(as);
    if (!started) return no(command->front(), std::format("cannot be started: {}", started.error().message()));
    const bool given = started->write(text).has_value();
    started->close_input();
    std::thread([p = std::make_shared<os::process::process>(std::move(*started))] { static_cast<void>(p->wait()); }).detach();
    return given ? std::expected<void, Problems>{} : no(command->front(), "did not take it");
}

}  // namespace luban
