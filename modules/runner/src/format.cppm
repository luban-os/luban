// luban.runner.format: what a file is, told by its first bytes. It is asked after the system has answered that it
// does not start the file: which system that is need not be known, and is not asked.
export module luban.runner.format;

import std;

export namespace luban {

enum class Form : std::uint8_t {
    image,      // an ok image, or several in one file: it runs wherever its loader does
    native,     // a program of one system
    script,     // text that names what reads it
    text,       // and that does not
    unknown
};

struct Kind {
    Form        form { Form::unknown };
    std::string system;         // of a native one: `Linux`, `macOS`, `Windows`, ...
    std::string processor;      // as it is usually called: `x86_64`, `aarch64`; empty: not told, or several
    std::string interpreter;    // of a script
    std::vector<std::string> also {};    // the other processors one file is for
    bool operator==(const Kind&) const = default;
};

// `head`: the first bytes of the file, 4096 or all there are.
Kind recognize(std::span<const std::byte> head);

// The same of the file at a path; nothing where it cannot be read.
std::optional<Kind> kind_of(const std::string& file);

// The system whose programs run here, by its name in `Kind`: the loader of images is one of them. Empty where this program has none.
const std::string& system_here();

// How a program of a system that is no Linux begins, in hexadecimal: what its first bytes are, and which system's it is.
struct Beginning { std::string_view bytes, system; };
inline constexpr Beginning kElsewhere[] = {{"cffaedfe", "macOS"}, {"cafebabe00000001", "macOS"}, {"cafebabe00000002", "macOS"}, {"4d5a", "Windows"}};

// What the file is, for a person: `a program for Windows (x86_64)`.
std::string name_of(const Kind& kind);

}  // namespace luban

module :private;

import mcpplibs.os.env;

namespace luban {

namespace {

struct Head {
    std::span<const std::byte> bytes;

    std::string_view text() const { return {reinterpret_cast<const char*>(bytes.data()), bytes.size()}; }
    bool has(std::size_t at, std::string_view what) const { return at <= bytes.size() && text().substr(at).starts_with(what); }
    std::uint32_t number(std::size_t at, std::size_t width, bool big = false) const {
        if (at + width > bytes.size()) return 0;
        std::uint32_t value = 0;
        for (std::size_t i = 0; i < width; ++i)
            value = value << 8 | std::to_integer<std::uint32_t>(bytes[at + (big ? i : width - 1 - i)]);
        return value;
    }
};

struct Named { std::uint32_t number; std::string_view name; };

template <std::size_t N>
std::string named(const Named (&names)[N], std::uint32_t number) {
    const auto it = std::ranges::find(names, number, &Named::number);
    return it == std::end(names) ? std::string{} : std::string{it->name};
}

constexpr Named kElfMachine[] = {{3, "i686"}, {40, "arm"}, {62, "x86_64"}, {183, "aarch64"}, {243, "riscv64"}, {258, "loongarch64"}};
constexpr Named kElfSystem[]  = {{0, "Linux"}, {3, "Linux"}, {2, "NetBSD"}, {6, "Solaris"}, {9, "FreeBSD"}, {12, "OpenBSD"}};
constexpr Named kMachMachine[] = {{0x01000007, "x86_64"}, {0x0100000c, "aarch64"}, {7, "i686"}, {12, "arm"}};
constexpr Named kPeMachine[]  = {{0x14c, "i686"}, {0x8664, "x86_64"}, {0xaa64, "aarch64"}, {0x1c4, "arm"}};

// Whether an image's note is there: what it requires (openkal clause 12.4), which no other program states. A
// loader of images has a note of the same owner and another type.
bool requires_openkal(const Head& h) {
    constexpr std::string_view owner {"OPENKAL\0", 8};
    for (auto at = h.text().find(owner); at != std::string_view::npos; at = h.text().find(owner, at + 1))
        if (at >= 12 && h.number(at - 12, 4) == owner.size() && h.number(at - 4, 4) == 1) return true;
    return false;
}

Kind elf(const Head& h) {
    const bool big = h.number(5, 1) == 2;
    const auto machine = named(kElfMachine, h.number(18, 2, big));
    // The mark of an image, where a system's program has nothing (openkal clause 12.2); older ones have the note.
    if (h.has(9, "OPENKAL") || requires_openkal(h)) return {Form::image, {}, machine, {}};
    const auto system = named(kElfSystem, h.number(7, 1));
    return {Form::native, system.empty() ? "another system" : system, machine, {}};
}

std::optional<Kind> mach(const Head& h) {
    for (const auto& [magic, big] : {std::pair{0xfeedfacfu, false}, {0xfeedfaceu, false}, {0xfeedfacfu, true}, {0xfeedfaceu, true}})
        if (h.number(0, 4, big) == magic) return Kind{Form::native, "macOS", named(kMachMachine, h.number(4, 4, big)), {}};
    // Several in one file. A compiled Java class begins with the same four bytes and has a large number next.
    // Each has a row in a table: the processor first, in 20 bytes, or in 32 where a part may lie further than 4 GB.
    for (const auto& [magic, row] : {std::pair{0xcafebabeu, 20uz}, {0xcafebabfu, 32uz}}) {
        const auto many = h.number(4, 4, true);
        if (h.number(0, 4, true) != magic || many >= 20) continue;
        Kind out {Form::native, "macOS", {}, {}};
        for (std::size_t i = 0; i < many; ++i)
            if (auto one = named(kMachMachine, h.number(8 + i * row, 4, true)); !one.empty()) (out.processor.empty() ? out.processor : out.also.emplace_back()) = std::move(one);
        return out;
    }
    return std::nullopt;
}

Kind pe(const Head& h) {
    const auto at = h.number(60, 4);
    if (!h.has(at, std::string_view{"PE\0\0", 4})) return {Form::native, "DOS", {}, {}};
    return {Form::native, "Windows", named(kPeMachine, h.number(at + 4, 2)), {}};
}

// Text of any encoding that keeps the letters of ASCII: nothing in it but what is written, and what moves the place.
bool text(const Head& h) {
    return !h.bytes.empty() && std::ranges::none_of(h.text(), [](char c) { return static_cast<unsigned char>(c) < 0x20 && !std::string_view{"\t\n\r\f\x1b"}.contains(c); });
}

Kind script(const Head& h) {
    std::string line;
    for (const auto b : h.bytes.subspan(2)) {
        const char c = static_cast<char>(b);
        if (c == '\n' || c == '\r' || c == '\0') break;
        line.push_back(c);
    }
    const auto from = line.find_first_not_of(" \t");
    if (from == line.npos) return {text(h) ? Form::text : Form::unknown, {}, {}, {}};
    return {Form::script, {}, {}, line.substr(from, line.find_first_of(" \t", from) - from)};
}

// Several images in one file: an archive that lists them, or holds one first.
bool bundle(const Head& h) {
    return h.has(0, "PK\x03\x04") && (h.text().contains("okb.json") || h.text().contains(".oke"));
}

}  // namespace

Kind recognize(std::span<const std::byte> head) {
    const Head h {head};
    if (h.has(0, "\x7f" "ELF")) return elf(h);
    if (bundle(h)) return {Form::image, {}, {}, {}};
    if (h.has(0, "MZ")) return pe(h);
    if (h.has(0, "#!")) return script(h);
    if (const auto m = mach(h)) return *m;
    if (text(h)) return {Form::text, {}, {}, {}};
    return {};
}

const std::string& system_here() {
    static const auto system = mcpplibs::os::env::loader().and_then([](const auto& loader) { return kind_of(loader.string()); }).value_or(Kind{}).system;
    return system;
}

std::string name_of(const Kind& kind) {
    auto on = kind.processor.empty() ? std::string{} : std::format(" ({}", kind.processor);
    for (const auto& one : kind.also) on += ", " + one;
    if (!on.empty()) on += ")";
    switch (kind.form) {
        case Form::image:  return "an ok image" + on;
        case Form::native: return std::format("a program for {}{}", kind.system, on);
        case Form::script: return std::format("a script for {}", kind.interpreter);
        case Form::text:   return "text that does not say what reads it";
        case Form::unknown: break;
    }
    return "no program that is known here";
}

std::optional<Kind> kind_of(const std::string& file) {
    std::ifstream in {file, std::ios::binary};
    if (!in) return std::nullopt;
    std::string head(4096, '\0');
    in.read(head.data(), static_cast<std::streamsize>(head.size()));
    head.resize(static_cast<std::size_t>(in.gcount()));
    return recognize(std::as_bytes(std::span{head}));
}

}  // namespace luban
