// A request of an action flow in the words of a command, and a command held against it.
import std;
import luban.authority.words;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {
using Words = std::vector<std::string>;
}  // namespace

UTest Words__ACommandIsARequestOrAnother{"Words.ACommandIsARequestOrAnother", tag{"flow"}, clause{"FLOW-ASKED"}, [] {
    const auto said = in_words({"box", 3}, {{"to", "2026.12.1"}, {"dryRun", true}, {"yes", false}, {"xpkg", {"fish", "git"}}});
    expect(fatal(said.has_value()));
    expect(said->words == Words{"box", "3"} && said->options.size() == 4uz);
    const Words is {"--dry-run", "--to", "2026.12.1", "--xpkg", "fish", "--xpkg", "git", "box", "3"};
    expect(are_those(is, *said));
    auto told = is;
    told.insert(told.begin(), "--json");
    expect(are_those(told, *said)) << "how it is told is nobody's request";
    // One word more, one less, or another: it is another request.
    for (std::size_t i = 0; i < is.size(); ++i) {
        auto less = is, other = is, more = is;
        less.erase(less.begin() + static_cast<std::ptrdiff_t>(i));
        other[i] += "-prod";
        more.insert(more.begin() + static_cast<std::ptrdiff_t>(i), "--yes");
        for (const auto& one : {less, other, more}) expect(!are_those(one, *said)) << i;
    }
    // A value that is empty is one all the same.
    const auto empty = in_words(Json::array(), {{"to", ""}});
    expect(empty && are_those(Words{"--to", ""}, *empty) && !are_those(Words{"--to"}, *empty));
}};
