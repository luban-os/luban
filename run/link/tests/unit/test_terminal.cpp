// What a terminal was sent, as a person would read it afterwards.
import std;
import luban.run.terminal;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;
using namespace std::string_view_literals;

UTest Terminal__WhatWasWrittenIsLines{"Terminal.WhatWasWrittenIsLines", tag{"run"}, clause{"RUN-DETACHED"}, [] {
    expect(eq(as_text("one\r\ntwo  \r\n\r\n\r\n\r\nthree\r\n"), "one\ntwo\n\nthree"));
    expect(eq(as_text("\x1b[1;31mred\x1b[0m\x1b]0;a title\x07 and\x1b]8;;x\x1b\\ plain\x1b(B\n"), "red and plain"));
    // A line that was written over is what it was last, and what is written elsewhere is another line.
    expect(eq(as_text("10%\r 50%\r100% done\r\nab\bc"), "100% done\nac"));
    expect(eq(as_text("here\x1b[10;1Hthere\x1b[2J\x1b[Hagain"), "here\nthere\nagain"));
    expect(eq(as_text("\u4f60\u597d\b!\x05\x00"sv), "\u4f60!"));
    // One that is cut is no reason to read on.
    for (const std::string_view cut : {"\x1b", "\x1b[", "\x1b[12", "\x1b]0;x", "\x1b(", "\b", "\r", ""}) expect(eq(as_text(cut), "")) << cut;
}};
