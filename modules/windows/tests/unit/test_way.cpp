// A stream as osal has one: whole in both directions, and over at both ends once it is at one.
import std;
import luban.ipc.ends;
import luban.windows;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace std::chrono_literals;

UTest Way__CarriesAllAndEnds{"Way.CarriesAllAndEnds", clause{"RUN-WINDOWS"}, [] {
    auto two = luban::ends();
    expect(fatal(two.has_value()));
    luban::Handles given;
    given.push_back(std::move(two->theirs));
    const auto other = luban::given_end(std::move(given));
    expect(fatal(other != nullptr));
    const auto here = luban::way_over(luban::side_of(two->mine)), there = luban::way_over(luban::side_of(other));

    std::vector<std::byte> all(3'000'000);
    for (std::size_t i = 0; i < all.size(); ++i) all[i] = static_cast<std::byte>(i * 31 >> 3);
    // Both speak at once, and each is read in pieces that are none of those sent.
    const auto hears = [&](const std::shared_ptr<osal::far::Way>& way) {
        std::vector<std::byte> got, piece(7001);
        while (got.size() < all.size()) {
            const auto n = way->receive(piece);
            if (n == 0) break;
            got.append_range(std::span{piece}.first(n));
        }
        return got == all;
    };
    auto one = std::async(std::launch::async, [&] { return hears(here); }), another = std::async(std::launch::async, [&] { return hears(there); });
    auto says = std::async(std::launch::async, [&] { return there->send(all); });
    expect(here->send(all) && says.get());
    expect(one.get() && another.get());

    std::array<std::byte, 8> left {};
    auto waits = std::async(std::launch::async, [&] { return there->receive(left); });
    here->shut();
    expect(fatal(waits.wait_for(10s) == std::future_status::ready)) << "it waits for one that has gone";
    expect(waits.get() == 0u && here->receive(left) == 0u && !here->send(left));
}};
