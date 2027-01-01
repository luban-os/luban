// What another computer sends, which anybody may have: it is read or refused, soon (luban.test.hostile).
import std;
import luban.oferry.letters;
import luban.oferry.pairing;
import luban.test.hostile;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;
using namespace testing;

UTest Hostile__WhatComesFromAnotherComputerIsReadOrRefused{"Hostile.WhatComesFromAnotherComputerIsReadOrRefused", tag{"run"}, clause{"RUN-HOSTILE"}, [] {
    constexpr std::int64_t now = 1'800'000'000;
    const auto line = oferry::text_of(oferry::new_line("oself:abc", {"192.0.2.7:4433", "[2001:db8::1]:4433"}, now));
    feed({line, R"({"to":"oself:abc","until":1800000600,"key":"k1","size":120})"}, [](const std::string& text) {
        static_cast<void>(oferry::read_letter(text, now));
        static_cast<void>(oferry::read_line(text, now));
    });
}};
