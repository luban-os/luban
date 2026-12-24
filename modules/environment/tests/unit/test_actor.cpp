// Who does a run, as openas writes it: for whom it is done is never lost, whatever a person or a program is called.
import std;
import luban.environment.choice;
import openas;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {
std::string actor(std::string path, std::string person, std::optional<std::string> agent = {}, bool is_agent = false, const Record* parent = nullptr) {
    Choice c {.record = {.id = 7, .agent = is_agent}, .from = {}, .agent = std::move(agent)};
    return actor_of(c, {.path = std::move(path), .arguments = {}, .through = {}, .work = {}, .person = std::move(person), .line = {}, .file = {}, .environment = {}, .once = {}, .definition = {}, .may = {}}, parent);
}
}  // namespace

UTest Actor__ItSaysWhoAndForWhom{"Actor.ItSaysWhoAndForWhom", tag{"run"}, clause{"RUN-IDENTITY"}, [] {
    expect(eq(actor("/usr/bin/make", "me"), "program:make;via=person:me"));
    expect(eq(actor("/usr/bin/omp", "me", {}, true), "agent:omp-7;via=person:me"));
    expect(eq(actor("/usr/bin/omp", "me", "dev", true), "agent:dev;via=person:me"));
    const Record dev {.id = 3, .actor = "agent:dev;via=person:me"};
    expect(eq(actor("C:/tools/make.exe", "someone else", {}, false, &dev), "program:make;via=person:me,agent:dev"));
    expect(eq(actor("/usr/bin/omp", "me", {}, true, &dev), "agent:omp-7;via=person:me,agent:dev"));
}};

UTest Actor__ItReadsWhateverTheNamesAre{"Actor.ItReadsWhateverTheNamesAre", tag{"run"}, clause{"RUN-IDENTITY"}, [] {
    for (const auto person : {"", "张三", "John Doe", "a;via=person:b", "a,b", "DOMAIN\\me"})
        for (const auto program : {"/usr/bin/[", "/usr/bin/c++", "/x/a b", "/x/程序", "/x/;via=person:other"}) {
            const Record above {.id = 1, .actor = actor(program, person)};
            const auto   first = openas::parse(above.actor);
            expect(fatal(first.has_value())) << person << program << above.actor;
            expect(eq(first->via.size(), 1uz)) << above.actor;
            const auto second = openas::parse(actor(program, "nobody", {}, true, &above));
            expect(fatal(second.has_value()));
            expect(eq(second->via.size(), 2uz) && openas::acts_for(*second, *first));
        }
}};
