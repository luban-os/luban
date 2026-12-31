// What luban reads that somebody else wrote: whatever is in it, it is read or refused, soon, and nothing is written where it does not belong.
// Each reader is given texts that read, changed at random; what a program would break at is asked for more often than chance would. Two
// seconds each, or LUBAN_HOSTILE_SECONDS of them (hostile.yml). A text that ends the program is written to LUBAN_HOSTILE_KEEP before it is read.
import std;
import openas;
import luban.authority.may;
import luban.environment.choice;
import luban.environment.definition;
import luban.environment.links;
import luban.environment.request;
import luban.environment.systems;
import luban.home;
import luban.home.config;
import luban.image.portable;
import luban.image.tar;
import luban.image.listing;
import luban.oferry.letters;
import luban.oferry.pairing;
import luban.run.record;
import luban.runner.format;
import luban.secrets;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;
using namespace luban;
namespace fs = std::filesystem;

namespace {

using Texts = std::vector<std::string>;

// What stands at the edge of what readers expect.
std::string odd(std::mt19937_64& any) {
    static const Texts all {"\"", "'", "\"\"\"", "[", "]", "[[", "{", "}", "=", ",", "\\", "\\u0000", "\\ud800", "\n", "\r\n", std::string(1, '\0'), "\xff", "\xc0\x80", "\xe2\x80\xae", "../", "/", "//", "..", "~", "*", "@", ":", "%", "-", "--", "#",
                            "0", "-1", "1e999", "18446744073709551616", "-9223372036854775809", "9999999999999999999999", "0x", "nan", "true", "null", "1979-05-27T07:32:00Z", "99999d", "=\n=", "\t"};
    return all[any() % all.size()];
}

std::string changed(std::string text, const Texts& seeds, std::mt19937_64& any) {
    constexpr std::size_t kLongest = 256 * 1024;
    const auto at = [&] { return text.empty() ? 0 : any() % (text.size() + 1); };
    for (auto more = 1 + any() % 6; more > 0; --more) {
        const auto from = at(), size = std::min<std::size_t>(any() % 64, text.size() - from);
        switch (any() % 9) {
        case 0: if (from < text.size()) text[from] = static_cast<char>(any()); break;
        case 1: if (from < text.size()) text[from] = static_cast<char>(text[from] ^ (1 << any() % 8)); break;
        case 2: text.erase(from, size); break;
        case 3: text.insert(from, odd(any)); break;
        case 4: text.replace(from, size, odd(any)); break;
        case 5: text.insert(at(), text.substr(from, size)); break;
        case 6: text.resize(from); break;
        case 7: {
            const auto& other = seeds[any() % seeds.size()];
            const auto  part  = other.empty() ? 0 : any() % other.size();
            text.insert(from, other.substr(part, any() % 200));
            break;
        }
        default: {
            // The same many times: what is read by going deeper into itself.
            const auto piece = any() % 2 ? odd(any) : text.substr(from, std::min<std::size_t>(size, 8));
            std::string many;
            for (auto n = std::size_t{1} << any() % 15; n > 0 && many.size() < kLongest; --n) many += piece;
            text.insert(from, many);
        }
        }
        if (text.size() > kLongest) text.resize(kLongest);
    }
    return text;
}

// Each of the texts by itself, which `reads` says is read; then those that come of them.
void feed(const Texts& seeds, const std::function<void(const std::string&)>& given, const std::function<bool(const std::string&)>& reads = {}) {
    for (const auto& s : seeds)
        if (reads) expect(reads(s)) << "what is right is not read: " << s.substr(0, 200);
    const auto* seconds = std::getenv("LUBAN_HOSTILE_SECONDS");
    const auto* begun   = std::getenv("LUBAN_HOSTILE_SEED");
    const auto* keep    = std::getenv("LUBAN_HOSTILE_KEEP");
    const auto  seed    = begun ? std::strtoull(begun, nullptr, 10) : std::random_device{}();
    std::mt19937_64 any {seed};
    const auto  until = std::chrono::steady_clock::now() + std::chrono::seconds{seconds ? std::atoi(seconds) : 2};
    std::size_t n     = 0;
    for (; std::chrono::steady_clock::now() < until; ++n) {
        const auto text = changed(seeds[any() % seeds.size()], seeds, any);
        if (keep) std::ofstream{keep, std::ios::binary} << text;
        const auto from = std::chrono::steady_clock::now();
        given(text);
        if (const auto took = std::chrono::steady_clock::now() - from; took > 3s) {
            expect(false) << "took " << took << " for the " << n << "th of seed " << seed << ", " << text.size() << " bytes that begin with " << text.substr(0, 300);
            return;
        }
    }
    expect(n > 100) << n << " in all, of seed " << seed;
}

const Texts kDefinitions {R"(like = "confined"
[has]
base    = "host"
files   = [{ at = "~/notes" }, { at = "/data", from = "~/data", write = true }]
connect = ["packages", "example.org:443", "*.example.com"]
devices = ["gpu"]
tools   = ["xim:node@22"]
[keeps]
changes = "discard"
[bounds]
memory = "2G"
time   = "30m"
)", R"(name = "made"
like = "system"
[has]
base   = "box"
kernel = "linux"
clock  = "+40d"
link   = "study"
[needs]
hosts = ["api.example.org"]
)"};

}  // namespace

UTest Hostile__AnEnvironmentIsReadOrRefused{"Hostile.AnEnvironmentIsReadOrRefused", tag{"run"}, clause{"RUN-HOSTILE"}, [] {
    feed(kDefinitions, [](const std::string& text) { static_cast<void>(read_definition(text, "given")); });
}};

UTest Hostile__WhatIsAskedForIsReadOrRefused{"Hostile.WhatIsAskedForIsReadOrRefused", tag{"run"}, clause{"RUN-HOSTILE"}, [] {
    feed({R"(program = ["omp"]
in = "confined"
agent = true
memory = "4G"
time = "2h"
[needs]
hosts = ["api.example.org"]
)", kDefinitions[0]}, [](const std::string& text) {
        static_cast<void>(read_asked(text));
        static_cast<void>(Links::read(text));
        static_cast<void>(read_may(text));
        static_cast<void>(read_secret_rules(text));
    });
}};

UTest Hostile__ALineOfAFileIsChangedAloneOrNot{"Hostile.ALineOfAFileIsChangedAloneOrNot", tag{"run"}, clause{"RUN-HOSTILE"}, [] {
    // What a person wrote is theirs: it has the word afterwards, or it is not touched.
    feed({"language = \"en\"\n# mine\n[runs]\nin = \"branch\"\n", "a = [\"b\", \"c\"]\n"}, [](const std::string& text) {
        const auto made = with_word(text, "language", as_toml(std::string_view{"zh"}));
        if (made) expect(Written{*made}.word("language") == std::optional<std::string>{"zh"}) << text;
        static_cast<void>(without_word(text, "language"));
        static_cast<void>(without_those(text, "a", [](std::string_view one) { return one == "b"; }));
    });
}};

UTest Hostile__ALineOfAnotherProgramIsReadOrRefused{"Hostile.ALineOfAnotherProgramIsReadOrRefused", tag{"run"}, clause{"RUN-HOSTILE"}, [] {
    const Record run {.id = 12, .actor = "agent:dev", .path = "/usr/bin/make", .arguments = {"make", "-j4"}, .work = "/work", .files = "branch"};
    feed({to_json(run).dump(), R"({"arguments":["make"],"work":"/work","line":{"in":"confined","time":60},"file":{"has":{"files":["~/notes"]}}})", R"([{"path":"a","how":"new"},{"path":"b","from":"c"}])"}, [](const std::string& text) {
        const auto json = read_json(text);
        static_cast<void>(read_request(json));
        if (json.is_object()) static_cast<void>(read_record(json));
        // What is said again of it is text once more.
        if (!json.is_discarded()) static_cast<void>(json.dump(-1, ' ', false, Json::error_handler_t::replace));
    });
}};

UTest Hostile__WhatComesFromAnotherComputerIsReadOrRefused{"Hostile.WhatComesFromAnotherComputerIsReadOrRefused", tag{"run"}, clause{"RUN-HOSTILE"}, [] {
    constexpr std::int64_t now = 1'800'000'000;
    const auto line = oferry::text_of(oferry::new_line("oself:abc", {"192.0.2.7:4433", "[2001:db8::1]:4433"}, now));
    feed({line, R"({"to":"oself:abc","until":1800000600,"key":"k1","size":120})"}, [](const std::string& text) {
        static_cast<void>(oferry::read_letter(text, now));
        static_cast<void>(oferry::read_line(text, now));
    });
}};

UTest Hostile__AGrantIsReadOrRefused{"Hostile.AGrantIsReadOrRefused", tag{"run"}, clause{"RUN-HOSTILE"}, [] {
    feed({"agent:dev may file.read on ~/notes until 2027-01-31T00:00:00Z", "run.start on *", "net.connect on example.org:443"}, [](const std::string& text) {
        static_cast<void>(openas::parse_grant(text));
        static_cast<void>(openas::parse_time(text));
        static_cast<void>(read_class(text));
        static_cast<void>(read_time(text));
        static_cast<void>(System::called(text));
    });
}};

UTest Hostile__WhatIsHiddenComesBackAsItWas{"Hostile.WhatIsHiddenComesBackAsItWas", tag{"run"}, clause{"RUN-HOSTILE"}, [] {
    feed({"OPENAI_API_KEY=sk-proj-AbCdEfGhIjKlMnOpQrStUvWx0123456789\n", "Authorization: Bearer eyJhbGciOiJIUzI1NiJ9.eyJzdWIiOiIxMjM0In0.c2lnbmF0dXJl\n", "password = \"hunter2-hunter2\"\n", "{\"token\": \"ghp_0123456789abcdefghijABCDEFGHIJ012345\"}"}, [](const std::string& text) {
        const auto out = hidden(text, "a key of this computer");
        expect(shown_again(out.text, out.found) == text) << text;
        for (const auto& s : out.found) expect(!s.value.empty() && text.contains(s.value));
        static_cast<void>(marks_in(text));
    });
}};

UTest Hostile__AProgramIsKnownByItsBeginningOrNot{"Hostile.AProgramIsKnownByItsBeginningOrNot", tag{"run"}, clause{"RUN-HOSTILE"}, [] {
    using namespace std::string_literals;
    Texts seeds {"\x7f" "ELF\x02\x01\x01\0\0\0\0\0\0\0\0\0\x02\0\x3e\0\x01\0\0\0"s, "\xca\xfe\xba\xbe\0\0\0\x02\x01\0\0\x07"s, "MZ\x90\0"s, "#!/usr/bin/env -S node --x\n"s, "PK\x03\x04"s};
    for (auto& s : seeds) s.resize(4096);
    feed(seeds, [](const std::string& text) { static_cast<void>(recognize(std::as_bytes(std::span{text}))); });
}};

UTest Hostile__AnArchiveWritesNowhereElse{"Hostile.AnArchiveWritesNowhereElse", tag{"run"}, clause{"RUN-HOSTILE"}, [] {
    const auto top = fs::canonical(temp_dir());
    const auto file = top / "given.tar", into = top / "in" / "it";
    std::ostringstream right;
    TarWriter          to {right};
    const auto manifest = Json{{"format", "luban-environment"}, {"version", 2}, {"name", "box"}, {"packages", {"xim:shell@1"}}, {"lineage", {{"layers", {{{"ref", "luban:tiny@2"}, {"index", "xim"}, {"manifest", Json::object()}}}}, {"packages", {"xim:shell@1"}}}}}.dump();
    for (const auto& e : {Entry{.at = "manifest.json", .text = manifest}, Entry{.kind = Entry::Kind::directory, .at = "state/etc", .mode = 0755}, Entry{.at = "state/etc/kept", .text = "text\n"}, Entry{.kind = Entry::Kind::link, .at = "state/etc/link", .text = "kept"}}) expect(to.add(e).has_value());
    expect(to.end().has_value());
    // A header says its own sum: one that is changed says it again, or nothing would be looked at behind it.
    const auto summed = [](std::string text) {
        for (std::size_t at = 0; at + 512 <= text.size(); at += 512) {
            std::string_view block {text.data() + at, 512};
            if (block.substr(257, 5) != "ustar") continue;
            unsigned sum = 8 * ' ';
            for (std::size_t i = 0; i < 512; ++i)
                if (i < 148 || i >= 156) sum += static_cast<unsigned char>(block[i]);
            text.replace(at + 148, 7, std::format("{:06o}", sum) + '\0');
        }
        return text;
    };
    const auto are = [&] {
        std::set<std::string> out;
        for (const auto& e : fs::recursive_directory_iterator{top})
            if (const auto name = e.path().lexically_relative(top).generic_string(); !name.starts_with("in/it")) out.insert(name);
        return out;
    };
    std::ofstream{file, std::ios::binary} << right.str();
    fs::create_directories(into);
    expect(unpack(file, "state", into).value_or(0) == 3) << "what is right is not read";
    const auto was = are();
    feed({right.str()}, [&](const std::string& text) {
        std::ofstream{file, std::ios::binary | std::ios::trunc} << summed(text);
        std::error_code none;
        fs::remove_all(into, none), fs::create_directories(into, none);
        static_cast<void>(unpack(file, "state", into));
        static_cast<void>(read_portable(file));
        expect(are() == was) << "something is written beside it";
    });
}};
