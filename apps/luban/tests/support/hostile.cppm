// luban.test.hostile: texts that read, changed at random and given to whoever reads them. What a program would break at is asked for more
// often than chance would. For two seconds, or LUBAN_HOSTILE_SECONDS of them (hostile.yml); from LUBAN_HOSTILE_SEED, where it is said. Where
// LUBAN_HOSTILE_KEEP names a file, each text is written there before it is read: the last is the one that ended the program.
export module luban.test.hostile;

import std;
import mcpplibs.mtest;

export namespace testing {

using Texts = std::vector<std::string>;

// Each of the texts by itself, which `reads` says is read; then those that come of them. Each is read within seconds.
void feed(const Texts& seeds, const std::function<void(const std::string&)>& given, const std::function<bool(const std::string&)>& reads = {});

}  // namespace testing

module :private;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;

namespace testing {

namespace {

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

}  // namespace

void feed(const Texts& seeds, const std::function<void(const std::string&)>& given, const std::function<bool(const std::string&)>& reads) {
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

}  // namespace testing
