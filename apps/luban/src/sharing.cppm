// luban.cli.sharing: the two programs between a run and a device of another computer (luban.lending), as luban starts them: where the run is, in
// the place of the device's provider for one program of it, which asks the other computer (luban.cli.visit); and where the device is, for that
// visit, by its own streams (luban.service.nodes.visits).
export module luban.cli.sharing;

import std;

export namespace luban {

// The words after `kBorrow` and `kLend` (luban.environment.devices).
int borrows(std::span<const std::string> words);
int lends(std::span<const std::string> words);

}  // namespace luban

module :private;

import luban.cli.visit;
import luban.home;
import luban.ipc.wire;
import luban.lending;
import luban.subos.core;
import mcpplibs.os.interrupt;
import openbus;
import openkal.timeout;

namespace luban {

namespace {

using namespace std::chrono_literals;

constexpr auto kAnswers = 30s;    // what is asked there: a provider may have a server to find

std::string in_a_line(const Problems& why) {
    return why | std::views::transform([](const subos::Problem& p) { return std::format("{} {}{}", p.where, p.what, p.help.empty() ? "" : std::format(" ({})", p.help)); })
         | std::views::join_with(std::string_view{"; "}) | std::ranges::to<std::string>();
}

// The streams of this program as one side.
Side own_streams() {
    return {.read =
                [](std::chrono::milliseconds wait) -> std::optional<std::string> {
                    std::string piece(1 << 16, '\0');
                    const auto  n = kal_timeout_read(kal_stdin(), piece.data(), piece.size(), static_cast<kal_u64>(std::chrono::nanoseconds{wait}.count()));
                    if (n == -kal_err_again) return std::nullopt;
                    piece.resize(static_cast<std::size_t>(std::max<kal_intptr>(n, 0)));
                    return piece;
                },
            .write  = [](std::string_view bytes) { return write_all(kal_stdout(), bytes); },
            .finish = [] {}};
}

}  // namespace

int borrows(std::span<const std::string> words) {
    const auto devices = words.size() == 3 ? read_lent(words[1]) : std::nullopt;
    const auto home    = Home::of_this_person();
    if (!devices || !home) return 2;
    std::optional<Visit> visit;
    return borrow(*devices, words[0], home->person_home, [&]() -> std::expected<Side, std::string> {
        const auto no = [](const Problems& why) { return std::unexpected(in_a_line(why)); };
        auto outside = Outside::here();
        if (!outside) return no(outside.error());
        auto reached = Visit::to(*outside, words[0]);
        if (!reached) return no(reached.error());
        visit = std::move(*reached);
        if (const auto lent = visit->ask("lend", {{"devices", *devices}, {"by", words[2]}}, kAnswers); !lent) return no(lent.error());
        auto out = visit->node().open(there("stream"), "1"), in = visit->node().open(there("stream"), "0");
        if (!out || !in) return std::unexpected("the way there ended");
        return Side{.read = side_of(*out).read, .write = side_of(*in).write, .finish = side_of(*in).finish};
    });
}

int lends(std::span<const std::string> words) {
    const auto devices = words.size() == 3 ? read_lent(words[0]) : std::nullopt;
    const auto home    = Home::of_this_person();
    return devices && home ? lend(*devices, words[1], words[2], home->person_home, own_streams(), mcpplibs::os::interrupt::token()) : 2;
}

}  // namespace luban
