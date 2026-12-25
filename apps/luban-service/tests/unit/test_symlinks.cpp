// A name leads to the files it is of: through a link, through one on the way, and through as many as there are.
import std;
import luban.service.versions.symlinks;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {

using Words = std::vector<std::string>;
using Links = std::map<std::string, std::string>;
const Words kTops {"/work/app", "/mnt/app"};

Words to(const Words& names, const Links& links) { return led(names, links, kTops).to | std::views::keys | std::ranges::to<Words>(); }

}  // namespace

UTest Links__ANameLeadsToTheFileItIsOf{"Links.ANameLeadsToTheFileItIsOf", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    expect(eq(to({"link.env"}, {{"link.env", "keys/real.env"}}), Words{"/keys/real.env"}));
    // One that lies in a directory that is named, and one that a word with `*` names.
    expect(eq(to({"conf"}, {{"conf/app.env", "../private/real.env"}, {"src/x", "y"}}), Words{"/private/real.env"}));
    expect(eq(to({"prod*"}, {{"a/prod.env", "/work/app/keys/1"}, {"prod2", "/mnt/app/keys/2"}}), Words{"/keys/1", "/keys/2"}));
    // Through a directory that is a link, and on through what that leads to.
    expect(eq(to({"conf/app.env"}, {{"conf", "private"}}), Words{"/private/app.env"}));
    expect(eq(to({"conf/*.env"}, {{"conf", "a/b"}, {"a", "c"}, {"c/b", "./d/."}}), Words{"/c/b/*.env", "/c/d/*.env"}));
    expect(eq(to({"one"}, {{"one", "two"}, {"two", "three"}}), Words{"/three", "/two"}));
    // What is above a directory that is a link is above what that leads to, as the system has it.
    expect(eq(to({"app.env"}, {{"app.env", "cur/../real.env"}, {"cur", "private/sub"}}), Words{"/private/real.env"}));
    expect(eq(to({"app.env"}, {{"app.env", "a/../x"}, {"a", "b"}, {"b", "one/two/three"}}), Words{"/one/two/x"}));
    const auto by = led(Words{"conf/app.env", "x"}, {{"conf", "private"}, {"private/app.env", "../k"}}, kTops);
    expect(eq(by.to.at("/k"), std::string{"conf/app.env"})) << "it is known which name led there";
}};

UTest Links__WhereNothingLeads{"Links.WhereNothingLeads", tag{"run"}, clause{"RUN-SECRETS"}, [] {
    expect(to({".env"}, {}).empty() && to({}, {{"a", "b"}}).empty() && to({"a"}, {{"b", "c"}, {"b/a2", "c"}}).empty());
    // A word is at any depth, and is no beginning of anything.
    expect(to({"conf/app.env"}, {{"x/conf", "private"}, {"conf2", "private"}}).empty());
    const auto outside = led(Words{"out.env", "abs", "up/x"}, {{"out.env", "../beside.env"}, {"abs", "/etc/keys"}, {"up", ".."}, {"near", "/work/app2/x"}}, kTops);
    expect(outside.to.empty() && eq(outside.out, Links{{"abs", "/etc/keys"}, {"out.env", "../beside.env"}, {"up", ".."}}));
    // Links that lead to one another, to themselves, and to the top.
    expect(eq(to({"a"}, {{"a", "b"}, {"b", "a"}}), Words{"/a", "/b"}));
    expect(eq(to({"a"}, {{"a", "a"}}), Words{"/a"}) && to({"a"}, {{"a", "."}}).empty());
    expect(to({"a/x"}, {{"a", "a/a"}}).size() < 100u) << "one that leads into itself ends";
    const auto round = led(Words{"a"}, {{"a", "b/../x"}, {"b", "c"}, {"c", "b"}}, kTops);
    expect(round.to.empty() && round.out.contains("a")) << "it leads nowhere, and is said";
    expect(led(Words{"a"}, {{"a", "b/../x"}, {"b", "../beside"}}, kTops).out.contains("a"));
}};
