// luban.cli.sharing: a device of one computer used by a run at another: sound, a microphone, a screen, what is typed and pointed with. Two
// of these stand between the two, and what they say to each other is openhal's over a stream (openhal.far). The one where the run is has the
// place of the device's provider for one program of it, and asks the other computer (luban.cli.visit); the one where the device is was
// started there for that visit (luban.service.nodes.visits), and has the system's own provider.
export module luban.cli.sharing;

import std;

export namespace luban {

// The words after `kBorrow` and `kLend` (luban.environment.devices).
int borrows(std::span<const std::string> words);
int lends(std::span<const std::string> words);

}  // namespace luban

module :private;

import luban.cli.visit;
import luban.environment.devices;
import luban.home;
import luban.home.devices;
import luban.subos.core;
import mcpplibs.os.interrupt;
import openbus;
import openhal.audio.provider;
import openhal.display.provider;
import openhal.far.displays;
import openhal.far.lends;
import openhal.far.sounds;
import openhal.link;
import openkal.stream;
import openkal.timeout;
import openkal.types;

namespace luban {

namespace {

namespace far = openhal::far;
using namespace std::chrono_literals;

constexpr auto kAnswers = 30s;    // what is asked there; a provider may have a server to find
constexpr auto kSays    = 20s;    // until the device says what it is
constexpr auto kLooks   = 200ms;

std::vector<std::string> split(std::string_view text) {
    return text | std::views::split(',') | std::views::transform([](auto part) { return std::string{part.begin(), part.end()}; })
         | std::views::filter([](const auto& part) { return !part.empty(); }) | std::ranges::to<std::vector>();
}
// What the devices are by openhal's names. A window here is a screen for whoever borrows it.
std::vector<std::string> parts(const std::vector<std::string>& devices) {
    auto out = split(parts_of(*device(devices.front()), devices));
    std::ranges::replace(out, "hosted", "display");
    return out;
}
bool sounds(const std::vector<std::string>& devices) { return device(devices.front())->variable == "OPENHAL_AUDIO"; }

// The streams of the visit: one reads, one writes.
class Theirs final : public far::Way {
public:
    Theirs(luban::xbus::Stream in, luban::xbus::Stream out) : in_(std::move(in)), out_(std::move(out)) {}
    bool send(std::span<const std::byte> bytes) override {
        const std::string_view text {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
        for (std::size_t at = 0; at < text.size();) {
            const auto piece = text.substr(at, kPiece);
            if (over_ || !in_.write(piece, 24h)) return false;
            at += piece.size();
        }
        return true;
    }
    std::size_t receive(std::span<std::byte> into) override {
        while (left_.empty()) {
            if (over_) return 0;
            auto chunk = out_.read(kLooks);
            if (!chunk && out_.ended() && !(chunk = out_.read(0ms))) return 0;
            if (chunk) left_ = std::move(chunk->bytes);
        }
        const auto n = std::min(into.size(), left_.size());
        std::ranges::copy(std::as_bytes(std::span{left_}.first(n)), into.begin());
        left_.erase(0, n);
        return n;
    }
    void shut() override {
        if (!over_.exchange(true)) in_.close();
    }

private:
    static constexpr std::size_t kPiece = std::size_t{1} << 18;
    luban::xbus::Stream in_, out_;    // as the program there has them
    std::string         left_;
    std::atomic<bool>   over_ { false };
};

// The streams of this program.
class Ours final : public far::Way {
public:
    bool send(std::span<const std::byte> bytes) override {
        while (!bytes.empty()) {
            const auto n = over_ ? 0 : kal_stream_write(kal_stdout(), bytes.data(), bytes.size());
            if (n <= 0) return false;
            bytes = bytes.subspan(static_cast<std::size_t>(n));
        }
        return true;
    }
    std::size_t receive(std::span<std::byte> into) override {
        while (!over_) {
            const auto n = kal_timeout_read(kal_stdin(), into.data(), into.size(), std::chrono::nanoseconds{kLooks}.count());
            if (n != -kal_err_again) return n > 0 && !over_ ? static_cast<std::size_t>(n) : 0;
        }
        return 0;
    }
    void shut() override { over_ = true; }

private:
    std::atomic<bool> over_ { false };
};

// In the place of the device's own first word: whoever asked for it is told why there is none.
int refuses(openhal::link::End& user, bool of_sound, const std::string& node, const std::string& why) {
    const std::vector<std::string> reasons {std::format("{}: {}", node, why)};
    of_sound ? openhal::audio::refuse(user, reasons) : openhal::display::refuse(user, reasons);
    return 1;
}
std::string in_a_line(const Problems& why) {
    return why | std::views::transform([](const subos::Problem& p) { return std::format("{} {}{}", p.where, p.what, p.help.empty() ? "" : std::format(" ({})", p.help)); })
         | std::views::join_with(std::string_view{"; "}) | std::ranges::to<std::string>();
}

}  // namespace

int borrows(std::span<const std::string> words) {
    const auto user = openhal::link::End::given();
    if (!user || words.size() != 3) return 2;
    const auto& node = words[0];
    const auto  devices = split(words[1]);
    if (devices.empty() || !device(devices.front())) return 2;
    const bool of_sound = sounds(devices);
    const auto no = [&](const std::string& why) { return refuses(*user, of_sound, node, why); };
    auto outside = Outside::here();
    if (!outside) return no(in_a_line(outside.error()));
    auto visit = Visit::to(*outside, node);
    if (!visit) return no(in_a_line(visit.error()));
    if (const auto lent = visit->ask("lend", {{"devices", devices}, {"by", words[2]}}, kAnswers); !lent) return no(in_a_line(lent.error()));
    auto out = visit->node().open(there("stream"), "1"), in = visit->node().open(there("stream"), "0");
    if (!out || !in) return no("the way there ended");
    const auto way = std::make_shared<Theirs>(std::move(*in), std::move(*out));
    const auto had = [&](auto device, auto serve) {
        if (!device) return no(device.error());
        serve(user, **device, parts(devices));
        return 0;
    };
    const int status = of_sound ? had(far::sounds(way, kSays), openhal::audio::serve) : had(far::displays(way, kSays), openhal::display::serve);
    visit->node().close();
    return status;
}

int lends(std::span<const std::string> words) {
    if (words.size() != 3) return 2;
    const auto devices = split(words[0]);
    const auto home    = Home::of_this_person();
    if (devices.empty() || !device(devices.front()) || !home) return 2;
    const auto& first = *device(devices.front());
    const auto  way   = std::make_shared<Ours>();
    const auto  by    = providing(first.name, devices, {}, home->person_home);
    auto        had   = by ? openhal::link::reach(first.variable, first.provider, by->arguments, by->program) : std::unexpected(by.error().what);
    const bool  of_sound = sounds(devices);
    far::Lending lending {.at = words[1], .parts = parts(devices), .window = std::ranges::contains(devices, "display") ? words[2] : std::string{}};
    // Whoever borrows it is told why there is nothing where its first word would be.
    auto provider = had ? std::move(*had) : openhal::link::Provider{};
    if (!had)
        if (auto two = openhal::link::End::pair()) {
            of_sound ? openhal::audio::refuse(*two->second, {had.error()}) : openhal::display::refuse(*two->second, {had.error()});
            provider.end = two->first;
        }
    auto lent = of_sound ? far::lend_sound(way, std::move(provider), std::move(lending)) : far::lend_displays(way, std::move(provider), std::move(lending));
    if (!lent) return 1;
    const std::stop_callback ends {mcpplibs::os::interrupt::token(), [&] { (*lent)->end(); }};
    static_cast<void>((*lent)->run());
    return 0;
}

}  // namespace luban
