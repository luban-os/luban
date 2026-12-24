// The streams of one program with another: what was written is shown.
import std;
import luban.run.wire;
import mcpplibs.mtest;
import mcpplibs.os.channel;
import openkal.types;

using namespace mcpplibs::mtest;
using namespace luban::run;
using namespace std::chrono_literals;

namespace channel = mcpplibs::os::channel;

UTest Lent__WhatWasWrittenIsShownAndNoMoreIsWaitedFor{"Lent.WhatWasWrittenIsShownAndNoMoreIsWaitedFor", tag{"run"}, clause{"RUN-TERMINAL"}, [] {
    auto theirs = channel::stream::pipe(), shown = channel::stream::pipe();
    expect(fatal(theirs.has_value() && shown.has_value()));
    // Somebody holds the writing end still, as one that goes on in the background does.
    const std::string text(3000, 'a');
    expect(theirs->second.write(text).has_value());
    const std::atomic<bool> over {true};
    const auto began = std::chrono::steady_clock::now();
    pass_on(kal_stream{theirs->first.handle()}, kal_stream{shown->second.handle()}, over);
    expect(std::chrono::steady_clock::now() - began < 2s);
    shown->second.close();
    std::string all;
    for (auto piece = shown->first.read(); piece && !piece->empty(); piece = shown->first.read()) all += *piece;
    expect(eq(all, text));
}};
