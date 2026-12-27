// luban.ipc.wire: what passes between the two sides of a machine. The control port is one stream of bytes and carries
// one connection of the bus at a time, so each piece is said with its length, and a length of nothing says that the
// connection it carried is gone. A program's streams are streams of the bus, copied from and to streams of openkal.
export module luban.ipc.wire;

import std;
export import luban.ipc.relay;
export import luban.xbus.node;
export import openkal.stream;
export import openkal.types;

export namespace luban {

// One piece as it goes over the port; nothing in it: the connection is gone.
std::string framed(std::string_view bytes);
// The pieces of what came, in order.
class Frames {
public:
    void feed(std::string_view bytes) { held_ += bytes; }
    // Nothing: none is whole yet. An empty one: the connection is gone.
    std::optional<std::string> next();

private:
    std::string held_;
};

// Bytes among words, two letters each; what is none of that is nothing.
std::string in_letters(std::string_view bytes);
std::string from_letters(std::string_view letters);

// Writes all of it; false where it cannot be written.
bool write_all(kal_stream to, std::string_view bytes);
// What a program writes to `from`, written to `to`, until either ends. Once `over` is said, what is there still goes and
// no more is waited for. `to` is closed, which says the end.
void pour(kal_stream from, luban::xbus::Stream to, const std::atomic<bool>& over);
// What is typed or fed to `from`, written to `to`, until either ends or `over` is said. A read is waited for a moment
// at a time, so that whoever reads a terminal lets go of it. `says_end`: at the end of `from`, `to` is closed; a
// terminal's input has none that is said so.
void type(kal_stream from, luban::xbus::Stream to, const std::atomic<bool>& over, bool says_end);
// What comes on `from`, written to `to`, until it ends. Where `to` takes no more, `from` is closed.
void drain(luban::xbus::Stream from, kal_stream to);
// The same from one stream to another, which is then closed.
void carry(luban::xbus::Stream from, luban::xbus::Stream to);
// What `from` gives, written to `to`, until either ends. Once `over` is said, what is there still goes and no more is
// waited for, also where somebody goes on writing.
void pass_on(kal_stream from, kal_stream to, const std::atomic<bool>& over);
// A stream of the bus as one end of a relay. Its ending ends both ways.
Side side_of(luban::xbus::Stream stream);

}  // namespace luban

module :private;

import openkal.timeout;

namespace luban {

std::string in_letters(std::string_view bytes) {
    constexpr std::string_view kLetters = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (const auto b : bytes) out += kLetters[static_cast<unsigned char>(b) >> 4], out += kLetters[static_cast<unsigned char>(b) & 15];
    return out;
}

std::string from_letters(std::string_view letters) {
    std::string out;
    out.reserve(letters.size() / 2);
    for (std::size_t i = 0; i + 1 < letters.size(); i += 2) {
        unsigned one = 0;
        if (std::from_chars(letters.data() + i, letters.data() + i + 2, one, 16).ptr != letters.data() + i + 2) return {};
        out += static_cast<char>(one);
    }
    return out;
}

namespace {

using namespace std::chrono_literals;

constexpr std::size_t kLength = 4;                 // bytes of a piece's length, the least significant first
constexpr std::size_t kMost = 1u << 24;            // of one piece; more is not this protocol
constexpr kal_u64     kMoment = 50'000'000;        // nanoseconds
constexpr auto        kRest = 2s;                  // for what is still there of a program that is over

// The next of what `from` gives, waited for a moment where that can be said: a count, 0 at its end, less where there
// is none now (`-kal_err_again`) or none at all.
kal_intptr next_of(kal_stream from, std::span<char> into, bool& bounded) {
    if (bounded) {
        const auto n = kal_timeout_read(from, into.data(), into.size(), kMoment);
        if (n != -kal_err_not_supported) return n;
        bounded = false;
    }
    return kal_stream_read(from, into.data(), into.size());
}

// What `from` gives, until it ends or `takes` takes no more, which is asked with nothing while there is nothing. Once `over`
// is said, what is there still, for as long as that may take at most.
void read_on(kal_stream from, const std::atomic<bool>& over, const std::function<bool(std::string_view)>& takes) {
    std::array<char, 32 * 1024> piece;
    bool bounded = true;
    std::optional<std::chrono::steady_clock::time_point> until;
    while (takes({})) {
        if (over && !until) until = std::chrono::steady_clock::now() + kRest;
        if (until && (!bounded || std::chrono::steady_clock::now() > *until)) return;
        const auto n = next_of(from, piece, bounded);
        if (n == -kal_err_again && !until) continue;
        if (n <= 0 || !takes({piece.data(), static_cast<std::size_t>(n)})) return;
    }
}

}  // namespace

std::string framed(std::string_view bytes) {
    std::string out(kLength, '\0');
    for (std::size_t i = 0; i < kLength; ++i) out[i] = static_cast<char>(bytes.size() >> (8 * i));
    out += bytes;
    return out;
}

std::optional<std::string> Frames::next() {
    if (held_.size() < kLength) return std::nullopt;
    std::size_t n = 0;
    for (std::size_t i = 0; i < kLength; ++i) n |= static_cast<std::size_t>(static_cast<unsigned char>(held_[i])) << (8 * i);
    if (n > kMost) {
        held_.clear();    // what follows cannot be told apart
        return std::string{};
    }
    if (held_.size() < kLength + n) return std::nullopt;
    auto piece = held_.substr(kLength, n);
    held_.erase(0, kLength + n);
    return piece;
}

bool write_all(kal_stream to, std::string_view bytes) {
    while (!bytes.empty()) {
        const auto n = kal_stream_write(to, bytes.data(), bytes.size());
        if (n <= 0) return false;
        bytes.remove_prefix(static_cast<std::size_t>(n));
    }
    return true;
}

void pour(kal_stream from, xbus::Stream to, const std::atomic<bool>& over) {
    read_on(from, over, [&](std::string_view piece) { return piece.empty() ? !to.ended() : to.write(piece, std::chrono::hours{24}); });
    to.close();
}

void type(kal_stream from, xbus::Stream to, const std::atomic<bool>& over, bool says_end) {
    std::array<char, 32 * 1024> piece;
    bool bounded = true;
    while (!over && !to.ended()) {
        const auto n = next_of(from, piece, bounded);
        if (n == -kal_err_again) continue;
        if (n <= 0) {
            if (says_end) to.close();
            return;
        }
        if (!to.write({piece.data(), static_cast<std::size_t>(n)}, std::chrono::hours{24})) return;
    }
}

void drain(xbus::Stream from, kal_stream to) {
    for (;;) {
        auto chunk = from.read(200ms);
        if (!chunk) {
            if (!from.ended()) continue;
            // What came with the end.
            if (chunk = from.read(0ms); !chunk) break;
        }
        if (!write_all(to, chunk->bytes)) {
            from.close();
            break;
        }
    }
}

void carry(xbus::Stream from, xbus::Stream to) {
    for (;;) {
        auto chunk = from.read(200ms);
        if (!chunk) {
            if (!from.ended()) continue;
            if (chunk = from.read(0ms); !chunk) break;
        }
        if (!to.write(chunk->bytes, std::chrono::hours{24})) break;
    }
    to.close();
}

void pass_on(kal_stream from, kal_stream to, const std::atomic<bool>& over) {
    read_on(from, over, [&](std::string_view piece) { return write_all(to, piece); });
}

Side side_of(xbus::Stream stream) {
    return {.read =
                [stream](std::chrono::milliseconds wait) mutable -> std::optional<std::string> {
                    auto chunk = stream.read(wait);
                    if (chunk) return std::move(chunk->bytes);
                    if (!stream.ended()) return std::nullopt;
                    if (chunk = stream.read(0ms); chunk) return std::move(chunk->bytes);
                    return std::string{};
                },
            .write  = [stream](std::string_view bytes) mutable { return stream.write(bytes, std::chrono::hours{24}); },
            .finish = [stream]() mutable { stream.close(); }};
}

}  // namespace luban
