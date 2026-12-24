// What the commands say: text in, text out.
import std;
import luban.run.asking;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;

UTest Asking__WhatAnotherWroteIsReadAsItIsThere{"Asking.WhatAnotherWroteIsReadAsItIsThere", tag{"run"}, clause{"RUN-QUESTIONS"}, [] {
    expect(eq(legible("a b\t\u4f60\u597d \u2014 \u00e9"), "a b\t\u4f60\u597d \u2014 \u00e9"));
    expect(eq(legible("a\x1b[2K\rb\x07\x7f"), "a\\x1b[2K\\x0db\\x07\\x7f"));
    expect(eq(legible("one\ntwo"), "one\\ntwo") && eq(legible("one\ntwo", true), "one\ntwo"));
    // The same controls in two bytes, and the signs that turn a line around.
    expect(eq(legible("a\u009b2Kb"), "a\\x9b2Kb"));
    expect(eq(legible("a\u202egpj.exe\u2066"), "a\\u202egpj.exe\\u2066"));
    // Bytes that are no text stay, and nothing is read past the end.
    for (const std::string_view cut : {"\xc2", "\xe2", "\xe2\x80", "\xff"}) expect(eq(legible(cut), cut));
}};
