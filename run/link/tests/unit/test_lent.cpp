// The streams of one program with another: what was written is shown.
import std;
import luban.run.lent;
import luban.run.wire;
import mcpplibs.mtest;
import mcpplibs.os.channel;
import openkal.stream;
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

// One that goes on writing keeps nobody who has what they waited for.
UTest Lent__OneThatGoesOnWritingIsNotWaitedFor{"Lent.OneThatGoesOnWritingIsNotWaitedFor", tag{"run"}, clause{"RUN-TERMINAL"}, [] {
    auto theirs = channel::stream::pipe(), shown = channel::stream::pipe();
    expect(fatal(theirs.has_value() && shown.has_value()));
    std::thread writes {[&] {
        while (theirs->second.write("more\n")) {}
    }};
    std::thread reads {[&] {
        for (auto piece = shown->first.read(); piece && !piece->empty(); piece = shown->first.read()) {}
    }};
    std::atomic<bool> over {false}, done {false};
    std::thread shows {[&] {
        pass_on(kal_stream{theirs->first.handle()}, kal_stream{shown->second.handle()}, over);
        done = true;
    }};
    std::this_thread::sleep_for(100ms);
    over = true;
    for (int i = 0; i < 500 && !done; ++i) std::this_thread::sleep_for(20ms);
    expect(done.load()) << "it still shows what is written";
    theirs->first.close();
    for (auto* one : {&writes, &shows}) one->join();
    shown->second.close();
    reads.join();
}};

// Who reads nothing takes nothing of what is typed.
UTest Lent__AnInputThatIsNotLentIsAtItsEnd{"Lent.AnInputThatIsNotLentIsAtItsEnd", tag{"run"}, clause{"RUN-TERMINAL"}, [] {
    const Lent lent {{.input = false}};
    const auto handles = lent.handles();
    expect(fatal(eq(handles.size(), 3uz)));
    char byte = 0;
    expect(eq(kal_stream_read(kal_stream{static_cast<std::uintptr_t>(handles.front().value())}, &byte, 1), kal_intptr{0}));
}};
