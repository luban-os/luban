// What is left out of a taking because git ignores it.
import std;
import luban.run.branches;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;
using Names = std::vector<std::string>;

UTest Take__ADirectoryGoesWithAllThatIsInIt{"Take.ADirectoryGoesWithAllThatIsInIt", tag{"run"}, clause{"RUN-TAKE"}, [] {
    const Names files {"src/a", "built/x/one", "built/x/two", "built/y/three", "mixed/kept", "mixed/not", "log"};
    const std::set<std::string> ignored {"built/x/one", "built/x/two", "built/y/three", "mixed/not", "log"};
    // Directories that came with the run and hold nothing else are left out as a whole; one that was there is not.
    expect(eq(left_out(files, ignored, {"built", "built/x", "built/y", "mixed"}), Names{"built", "log", "mixed/not"}));
    expect(eq(left_out(files, ignored, {"built/x", "mixed"}), Names{"built/x", "built/y/three", "log", "mixed/not"}));
    expect(eq(left_out(files, ignored, {"empty"}), Names{"built/x/one", "built/x/two", "built/y/three", "log", "mixed/not"}));
    expect(left_out(files, {}, {"built"}).empty());
}};
