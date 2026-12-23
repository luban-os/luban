// Which keys ask to leave a run's terminal, however the terminal tells them.
import std;
import luban.run.attach;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;

UTest Attach__OneKeyLeavesHoweverItIsTold{"Attach.OneKeyLeavesHoweverItIsTold", tag{"run"}, clause{"RUN-TERMINAL"}, [] {
    // By itself, in kitty's form with and without the locks and the event, and in xterm's.
    for (const auto keys : {"\x1c", "\x1b[92;5u", "\x1b[92;69u", "\x1b[92;133u", "\x1b[92;5:1u", "\x1b[92:124;5u", "\x1b[27;5;92~"}) {
        expect(eq(leaves(keys).value_or(99), 0uz)) << std::string{keys}.substr(1);
        expect(eq(leaves(std::string{"ab"} + keys + "cd").value_or(99), 2uz)) << std::string{keys}.substr(1);
    }
    // Another key, another modifier, or the key let go.
    for (const auto keys : {"", "\\", "\x1b[92u", "\x1b[92;2u", "\x1b[92;7u", "\x1b[92;5:3u", "\x1b[93;5u", "\x1b[27;5;93~", "\x1b[27;2;92~", "\x1b[92;5", "\x1b[5~", "\x1b[A", "\x1b[;u", "\x1b"})
        expect(!leaves(keys).has_value()) << std::string{keys}.substr(std::string_view{keys}.empty() ? 0 : 1);
}};

UTest Attach__AnyKeysAreRead{"Attach.AnyKeysAreRead", tag{"run"}, clause{"RUN-TERMINAL"}, [] {
    std::mt19937 random {20261224};
    constexpr std::string_view parts[] = {"\x1b[", "\x1b", "92", "27", ";", ":", "5", "u", "~", "99999999999999999999", "\xff", "a"};
    for (int round = 0; round < 50'000; ++round) {
        std::string keys;
        for (auto n = random() % 10; n > 0; --n) keys += parts[random() % std::size(parts)];
        if (const auto at = leaves(keys)) expect(*at < keys.size() && keys[*at] == '\x1b') << round;
    }
}};
