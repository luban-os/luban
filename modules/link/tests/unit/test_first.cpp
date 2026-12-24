// What the luban outside a machine says to the one in it.
import std;
import luban.run.first;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban::run;

UTest First__APathHasANameInAMachine{"First.APathHasANameInAMachine", tag{"run"}, clause{"RUN-MACHINE"}, [] {
    expect(eq(in_a_machine("C:/Users/me/app"), "/mnt/c/Users/me/app") && eq(in_a_machine("d:"), "/mnt/d") && eq(in_a_machine("D:/"), "/mnt/d"));
    for (const std::string_view same : {"/home/me/app", "/", "", "c", "app", "C:app", "//server/share", "1:/x"}) expect(eq(in_a_machine(same), same));
}};
