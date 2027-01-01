// Two nodes of one owner on this computer: what the cases of nodes share.
export module luban.test.nodes;

import std;
export import luban.test;
export import luban.test.terminal;
import mcpplibs.mtest;
import mcpplibs.os.net;
import mcpplibs.os.process;

export namespace testing {

using Words = std::vector<std::string>;

Json answer_in(const Said& said) {
    auto out = Json::parse(said.out, nullptr, false);
    expect(fatal(!out.is_discarded())) << said.out << said.err;
    return out;
}
Json told(const Luban& luban, Words words) {
    words.push_back("--json");
    const auto said = luban(words);
    expect(fatal(eq(said.status, 0))) << said.out << said.err << luban.how_it_stands();
    return answer_in(said);
}

struct Port {
    std::uint16_t is { 0 };
    Port() {
        // One that is free now, and most likely still when the node opens it.
        auto one = os::net::loopback_listener::listen();
        expect(fatal(one.has_value()));
        is = one->port();
    }
};

// Both are one owner's, who is at the second: nobody can come to that one. `by`: where the first listens is reached by another address,
// which this gives.
void become_of_one_owner(const Luban& study, const Luban& lap, const std::function<std::string(std::uint16_t)>& by = {}) {
    const auto is = Port{}.is;
    const auto listens = std::format("127.0.0.1:{}", is), at = by ? by(is) : listens;
    expect(fatal(eq(study({"node", "set", "--called", "study", "--listen", listens, "--at", at, "--link", "no"}).status, 0)));
    expect(fatal(eq(lap({"node", "set", "--called", "lap", "--link", "no"}).status, 0)));
    write(study.here / "lap.card", lap({"node", "card"}).out);
    expect(fatal(eq(study({"node", "add", "lap.card"}).status, 0)));
    write(lap.here / "me.card", study({"node", "card", "--owner"}).out);
    expect(fatal(eq(lap({"node", "join", "me.card", "--yes"}).status, 0)));
    expect(fatal(eventually([&] { return told(lap, {"node"})["nodes"].size() == 2; }, 30s))) << lap.how_it_stands() << study.how_it_stands();
}

struct OfOneOwner {
    const Luban       study;
    const AtATerminal lap;

    explicit OfOneOwner(const std::function<std::string(std::uint16_t)>& by = {}) { become_of_one_owner(study, lap, by); }
    Said there(Words words, std::string_view typed = {}) const {
        words.insert_range(words.begin(), Words{"at", "study"});
        const auto done = os::process::run(lap.how(words), typed);
        expect(fatal(done.has_value()));
        return {done->status.shell_code(), done->out, done->err};
    }
};

}  // namespace testing
