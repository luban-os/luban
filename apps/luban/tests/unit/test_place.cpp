// What lies beside a work, as two who write there leave it.
import std;
import luban.cli.place;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

UTest Place__WhatOthersWroteStays{"Place.WhatOthersWroteStays", tag{"run"}, clause{"RUN-NETWORK"}, [] {
    const auto said = [](std::string_view kind, std::string_view from, int when, std::string_view more = {}) {
        return std::format("{{\"kind\":\"{}\",\"from\":\"{}\",\"when\":{}{}}}\n{}{}\n", kind, from, when, more, from, when);
    };
    const auto a = said("work", "ada", 1), b = said("work", "bea", 2);
    // Each once and in the order it came, whoever writes next.
    expect(eq(together(a, b, 100), a + b) && eq(together(a + b, a, 100), a + b) && eq(together("", a, 100), a));
    // Of one's cards the latest, whichever of the two had it; an old one is better than none.
    const auto old = said("card", "ada", 1, ",\"until\":5"), anew = said("card", "ada", 9, ",\"until\":50"), other = said("card", "bea", 1, ",\"until\":5");
    expect(eq(together(old + other, anew, 20), anew + other) && eq(together(anew, old, 20), anew));
    // What is over goes, and what is no statement.
    const auto task = said("propose", "ada", 1, ",\"until\":50");
    expect(eq(together(task, "", 49), task) && eq(together(task, "", 51), "") && eq(together("words\nof somebody\n{\"kind\":1}\n", a, 100), a) && eq(together("{}", a, 100), a));
}};
