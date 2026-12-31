// What a file is, by its first bytes.
import std;
import luban.runner.format;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {

Kind of(std::string_view bytes) { return recognize(std::as_bytes(std::span{bytes})); }

void put(std::string& bytes, std::size_t at, std::uint32_t value, std::size_t width, bool big = false) {
    if (bytes.size() < at + width) bytes.resize(at + width, '\0');
    for (std::size_t i = 0; i < width; ++i) bytes[at + (big ? width - 1 - i : i)] = static_cast<char>(value >> (8 * i));
}

std::string elf(std::uint8_t system, std::uint16_t machine, bool big = false) {
    std::string b {"\x7f" "ELF\x02", 5};
    b.push_back(big ? '\2' : '\1');
    b.push_back('\1');
    b.push_back(static_cast<char>(system));
    b.resize(64, '\0');
    put(b, 16, 3, 2, big);
    put(b, 18, machine, 2, big);
    return b;
}

// A note of openkal's owner: its size, its type, its name.
std::string note(std::uint32_t type) {
    std::string b;
    put(b, 0, 8, 4);
    put(b, 4, 16, 4);
    put(b, 8, type, 4);
    return b + std::string{"OPENKAL\0", 8} + std::string(16, '\0');
}

std::string pe(std::uint16_t machine) {
    std::string b {"MZ"};
    put(b, 60, 0x80, 4);
    b.resize(0x80, '\0');
    b += std::string{"PE\0\0", 4};
    put(b, 0x84, machine, 2);
    return b;
}

}  // namespace

UTest Kind__ProgramsOfEachSystem{"Kind.ProgramsOfEachSystem", tag{"run"}, clause{"RUN-KIND"}, [] {
    expect(of(elf(0, 62)) == Kind{Form::native, "Linux", "x86_64", {}});
    expect(of(elf(3, 183)) == Kind{Form::native, "Linux", "aarch64", {}});
    expect(of(elf(9, 62)) == Kind{Form::native, "FreeBSD", "x86_64", {}});
    expect(of(elf(0, 243, true)) == Kind{Form::native, "Linux", "riscv64", {}});
    expect(eq(name_of(of(elf(200, 9999))), "a program for another system"));
    expect(of(pe(0x8664)) == Kind{Form::native, "Windows", "x86_64", {}});
    expect(eq(name_of(of(pe(0xaa64))), "a program for Windows (aarch64)"));
    expect(eq(of("MZ and nothing more").system, "DOS"));

    std::string mach;
    put(mach, 0, 0xfeedfacf, 4);
    put(mach, 4, 0x0100000c, 4);
    expect(of(mach) == Kind{Form::native, "macOS", "aarch64", {}});
    std::string several;
    put(several, 0, 0xcafebabe, 4, true);
    put(several, 4, 2, 4, true);
    expect(of(several) == Kind{Form::native, "macOS", {}, {}});
    put(several, 8, 0x01000007, 4, true);
    put(several, 28, 0x0100000c, 4, true);
    expect(of(several) == Kind{Form::native, "macOS", "x86_64", {}, {"aarch64"}} && eq(name_of(of(several)), "a program for macOS (x86_64, aarch64)"));
    std::string java = several;
    put(java, 4, 65, 4, true);
    expect(of(java) == Kind{}) << "a compiled Java class begins with the same bytes";
}};

UTest Kind__AnImageIsNoSystemsProgram{"Kind.AnImageIsNoSystemsProgram", tag{"run"}, clause{"RUN-KIND"}, [] {
    auto marked = elf(0, 62);
    std::ranges::copy(std::string_view{"OPENKAL"}, marked.begin() + 9);
    expect(of(marked) == Kind{Form::image, {}, "x86_64", {}});
    expect(of(elf(0, 183) + note(1)) == Kind{Form::image, {}, "aarch64", {}}) << "an older one, by what it requires";
    expect(of(elf(0, 62) + note(7)) == Kind{Form::native, "Linux", "x86_64", {}}) << "a loader of images is a program of its system";
    expect(eq(of(std::string{"PK\3\4"} + std::string(26, '\0') + "okb.json...").form, Form::image));
    expect(eq(of(std::string{"PK\3\4"} + std::string(26, '\0') + "a.txt").form, Form::unknown));
}};

UTest Kind__AScriptNamesWhatReadsIt{"Kind.AScriptNamesWhatReadsIt", tag{"run"}, clause{"RUN-KIND"}, [] {
    expect(of("#!/bin/sh\necho") == Kind{Form::script, {}, {}, "/bin/sh"});
    expect(eq(of("#! /usr/bin/env python3\n").interpreter, "/usr/bin/env"));
    expect(eq(name_of(of("#!/bin/sh")), "a script for /bin/sh"));
    for (const auto* one : {"#!\n", "echo a\n", "\tname = \"\xe5\x90\x8d\"\r\n"}) expect(eq(name_of(of(one)), "text that does not say what reads it")) << one;
}};

UTest Kind__AnyBytesHaveAnAnswer{"Kind.AnyBytesHaveAnAnswer", tag{"run"}, clause{"RUN-KIND"}, [] {
    std::mt19937 random {20261223};
    const std::string heads[] = {"", "\x7f" "ELF", "MZ", "#!", std::string{"PK\3\4"}, elf(0, 62) + note(1), pe(0x8664)};
    for (int i = 0; i < 20000; ++i) {
        std::string bytes = heads[random() % std::size(heads)];
        bytes.resize(random() % 200, '\0');
        for (int k = 0; k < 4 && !bytes.empty(); ++k) bytes[random() % bytes.size()] = static_cast<char>(random());
        const auto k = of(bytes);
        expect(fatal(!name_of(k).empty()));
    }
    for (const auto& one : {std::string{}, std::string{"a\0b", 3}, std::string{"\1text"}}) expect(eq(name_of(of(one)), "no program that is known here"));
}};

UTest Kind__AFileIsToldByItsFirstBytesHoweverLargeItIs{"Kind.AFileIsToldByItsFirstBytesHoweverLargeItIs", tag{"run"}, clause{"RUN-KIND"}, [] {
    const auto file = std::filesystem::temp_directory_path() / std::format("luban-kind-{:08x}", std::random_device{}());
    for (const std::size_t size : {std::size_t{200}, std::size_t{4096}, std::size_t{100'000}}) {
        auto bytes = pe(0xaa64);
        bytes.resize(size, '\1');
        std::ofstream{file, std::ios::binary} << bytes;
        expect(kind_of(file.string()) == Kind{Form::native, "Windows", "aarch64", {}}) << size;
    }
    std::ofstream{file, std::ios::binary | std::ios::trunc};
    expect(kind_of(file.string()) == Kind{});
    std::filesystem::remove(file);
    expect(!kind_of(file.string()));
}};
