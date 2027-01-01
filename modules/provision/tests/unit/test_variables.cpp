// What a program in a run is told by its variables.
import std;
import luban.provision.variables;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

UTest Variables__OneThatWasNotGivenADeviceIsLedToNobody{"Variables.OneThatWasNotGivenADeviceIsLedToNobody", tag{"run"}, clause{"RUN-CONFINED"}, [] {
    const auto told = [](std::vector<std::string> has) { return without_others({"HOME=/home/me"}, has); };
    // Several devices of one provider are found by one variable, which is left to luban where one of them was given.
    expect(eq(told({}), std::vector<std::string>{"HOME=/home/me", "OPENHAL_GPU=local:/not-given/gpu", "OPENHAL_DISPLAY=local:/not-given/display",
                                                 "OPENHAL_AUDIO=local:/not-given/audio", "OPENHAL_CODEC=local:/not-given/codec", "OPENSAL=local:/not-given/windows"}));
    expect(eq(told({"gamepad", "windows=virtual"}), std::vector<std::string>{"HOME=/home/me", "OPENHAL_GPU=local:/not-given/gpu", "OPENHAL_AUDIO=local:/not-given/audio", "OPENHAL_CODEC=local:/not-given/codec"}));
}};
