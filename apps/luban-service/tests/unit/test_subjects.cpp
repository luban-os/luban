// Who speaks for this system, and what is signed for whom: the service that reads what strangers write has a card made, opens what
// was sealed for those here, and has nothing said in their names that nobody here had asked for. And the nodes of one owner, who
// says which they are.
import std;
import luban.service.nodes.settings;
import luban.service.runs.subjects;
import luban.oferry.contacts;
import luban.oferry.letters;
import openself;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

namespace {

namespace fs = std::filesystem;

struct System {
    Home     home {fs::temp_directory_path() / std::format("luban-subjects-{:08x}{:08x}", std::random_device{}(), std::random_device{}())};
    Subjects subjects {home};
    System() = default;
    System(const System&) = delete;
    ~System() { std::error_code ec; fs::remove_all(home.root, ec); }

    Json said(std::string_view asked, const Json& with = Json::object()) {
        auto answer = subjects.answer(asked, with);
        expect(fatal(answer.has_value())) << asked << (answer ? "" : text_of(answer.error()));
        return std::move(*answer);
    }
    std::string why(std::string_view asked, const Json& with = Json::object()) {
        const auto answer = subjects.answer(asked, with);
        return answer ? std::string{} : text_of(answer.error());
    }
    std::string agent(std::string_view called) { return oself::KeyLine::read(said("subject-new", {{"subject", "agent"}, {"called", called}})["keys"].get<std::string>())->name(); }
    std::string card(const std::string& name, const Json& at = Json::array()) { return said("node-card", {{"subject", name}, {"at", at}})["card"]; }
    // A statement as it would be signed, and whether it was.
    std::string signs(const std::string& who, std::string_view kind, const std::string& in = {}, oself::Json body = oself::Json::object()) {
        return signs({.kind = std::string{kind}, .from = who, .to = {}, .in = in, .when = now(), .until = now() + 60'000, .body = std::move(body)});
    }
    std::string signs(const oself::Statement& what) {
        const auto& who = what.from;
        std::string why;
        static_cast<void>(oself::signed_by(what, {.key = {}, .sign = [&](std::string_view text) {
            const auto is = subjects.answer("node-sign", {{"subject", who}, {"text", text}});
            if (!is) why = text_of(is.error());
            return is ? (*is)["signature"].get<std::string>() : std::string{};
        }}));
        return why;
    }
};

}  // namespace

UTest Subjects__NothingIsSaidThatNobodyHereAskedFor{"Subjects.NothingIsSaidThatNobodyHereAskedFor", tag{"agents"}, clause{"RUN-KEYS"}, clause{"RUN-NETWORK"}, [] {
    System     s;
    const auto dev = s.agent("dev"), ops = s.agent("ops");
    const auto is  = s.said("node-who");
    const auto node = is["node"].get<std::string>(), owner = is["owner"].get<std::string>();
    expect(eq(is["subjects"].size(), 4u) && ne(node, owner) && eq(is["domain"]["nodes"], Json{node}));
    // Of its own it says who it is on a path, and that it is where letters for those here go; nothing for another node.
    expect(eq(s.signs(node, "path"), "") && eq(s.signs(dev, "takes", {}, {{"node", node}}), ""));
    expect(s.signs(dev, "path").contains("asked for by nobody") && s.signs(dev, "takes", {}, {{"node", std::string(64, 'a')}}).contains("asked for by nobody"));
    // One that is for the bus, by which others do what the owner may, is for whoever is trusted with that.
    expect(s.signs(node, "path", {}, {{"static", std::string(64, 'a')}, {"for", "bus"}}).contains("asked for by nobody"));
    // What an agent says it may have signed where that was to come, in that matter, and of that kind.
    const std::string matter(64, '1');
    for (const auto* kind : {"say", "propose", "accept", "work", "attest", "domain", "card"}) expect(s.signs(dev, kind).contains("asked for by nobody")) << kind;
    static_cast<void>(s.said("permit", {{"subject", dev}, {"kind", "accept"}, {"in", matter}}));
    expect(eq(s.signs(dev, "accept", matter), "") && s.signs(dev, "accept", std::string(64, '2')).contains("nobody") && s.signs(dev, "deliver", matter).contains("nobody") && s.signs(ops, "accept", matter).contains("nobody"));
    // One that speaks for itself is not let speak for another by what it writes.
    expect(s.why("node-sign", {{"subject", dev}, {"text", "anything"}}).contains("no statement"));
    static_cast<void>(s.said("permit", {{"subject", ""}, {"kind", "say"}, {"in", ""}}));
    expect(eq(s.signs(owner, "say"), "")) << "the owner is meant where nobody is named";
}};

// The service that asks for a signature may be somebody else's by then: what is signed is what was said to come, once.
UTest Subjects__WhatIsSignedIsWhatWasSaid{"Subjects.WhatIsSignedIsWhatWasSaid", tag{"agents"}, clause{"RUN-KEYS"}, clause{"RUN-NETWORK"}, [] {
    System     s;
    const auto dev = s.agent("dev");
    const auto node = s.said("node-who")["node"].get<std::string>();
    const std::string other(64, 'a'), third(64, 'b'), matter(64, '1'), file(64, 'f');
    const auto permit = [&](std::string_view kind, const std::string& in, Json what) { static_cast<void>(s.said("permit", {{"subject", dev}, {"kind", kind}, {"in", in}, {"what", std::move(what)}})); };
    const auto one    = [&](std::string_view kind, std::vector<std::string> to, oself::Json body, const std::string& in = {}, std::vector<oself::Part> parts = {}) {
        return oself::Statement{.kind = std::string{kind}, .from = dev, .to = std::move(to), .in = in, .when = now(), .until = now() + 60'000, .body = std::move(body), .parts = std::move(parts)};
    };
    const auto refused = [&](const oself::Statement& what) { return s.signs(what).contains("nobody"); };
    permit("say", {}, {{"to", {other}}, {"body", {{"text", "yes"}}}});
    expect(refused(one("say", {third}, {{"text", "yes"}})) && refused(one("say", {other, third}, {{"text", "yes"}})) && refused(one("say", {other}, {{"text", "no"}})) && refused(one("say", {other}, {{"text", "yes"}, {"more", 1}}))
           && refused(one("say", {other}, oself::Json::object())) && refused(one("say", {other}, {{"text", "yes"}}, matter)) && refused(one("say", {other}, {{"text", "yes"}}, {}, {{"file", 3, file}})));
    expect(eq(s.signs(one("say", {other}, {{"text", "yes"}})), "") && refused(one("say", {other}, {{"text", "yes"}}))) << "once";
    // What is added by the way: the promise of a number, that number, and the number of a work.
    permit("propose", {}, {{"body", {{"what", "x"}, {"draw", {{"from", {other}}, {"one_in", 2}}}}}});
    expect(refused(one("propose", {}, {{"what", "x"}, {"draw", {{"from", {third}}, {"one_in", 2}, {"of", file}}}})) && eq(s.signs(one("propose", {}, {{"what", "x"}, {"draw", {{"from", {other}}, {"one_in", 2}, {"of", file}}}})), ""));
    permit("work", {}, {{"body", {{"what", "x"}, {"environment", nullptr}, {"hidden", false}, {"agent", "dev"}}}});
    expect(eq(s.signs(one("work", {}, {{"what", "x"}, {"environment", nullptr}, {"n", 3}})), ""));
    // One that is not public says no more than that there is one.
    permit("work", {}, {{"body", {{"what", "x"}}}, {"hidden", true}});
    expect(refused(one("work", {}, {{"what", "x"}, {"n", 4}})) && refused(one("work", {}, {{"n", 4}, {"private", true}, {"of", file}, {"what", "x"}})) && eq(s.signs(one("work", {}, {{"n", 4}, {"private", true}, {"of", file}})), ""));
    // To whom a step goes is said by the matter; those who came too late are told with the one that is accepted, and nobody else is told anything.
    permit("close", matter, {{"to", {other}}, {"body", {{"outcome", "accepted"}}}});
    expect(refused(one("close", {third}, {{"outcome", "failed"}, {"why", "taken"}}, matter)) && eq(s.signs(one("close", {other}, {{"outcome", "accepted"}, {"nonce", file}}, matter)), ""));
    expect(eq(s.signs(one("close", {third}, {{"outcome", "failed"}, {"why", "taken"}}, matter)), "") && refused(one("close", {third}, {{"outcome", "accepted"}}, matter)));
    // Nothing is signed that is for later, or that proves who a node is for longer than a day.
    auto ahead = one("path", {}, oself::Json::object());
    ahead.from = node, ahead.when = now() + 3'600'000, ahead.until = ahead.when + 60'000;
    expect(s.signs(ahead).contains("not of now"));
    ahead.when = now(), ahead.until = now() + 2 * 86'400'000;
    expect(s.signs(ahead).contains("nobody"));
}};

UTest Subjects__ACardIsAnotherWhenWhatItSaysIs{"Subjects.ACardIsAnotherWhenWhatItSaysIs", tag{"agents"}, clause{"RUN-NETWORK"}, [] {
    System     s;
    const auto dev  = s.agent("dev");
    const auto node = s.said("node-who")["node"].get<std::string>(), owner = s.said("node-who")["owner"].get<std::string>();
    const auto first = s.card(dev);
    const auto card  = oself::read_card(first, now());
    expect(fatal(card.has_value()));
    expect(eq(card->called, "dev") && eq(card->answers, owner) && !card->introduce && eq(card->n, 1u) && eq(s.card(dev), first));
    const auto reach = oferry::read_reach(card->statement.body, now());
    expect(fatal(reach.has_value()));
    expect(eq(reach->inbox, std::vector{node}));
    // Where the node is and who takes letters for it is said by the node's own, and by the cards of all.
    const Json at {{{"by", "tcp"}, {"to", "home.example.org:7411"}}};
    const auto of_node = oself::read_card(s.card(node, at), now());
    expect(of_node.has_value() && eq(oferry::read_reach(of_node->statement.body, now())->at.size(), 1u));
    const auto other = std::string(64, 'c');
    const auto moved = oself::read_card(s.said("node-card", {{"subject", dev}, {"inbox", {other, "no name"}}})["card"].get<std::string>(), now());
    expect(moved.has_value() && eq(moved->n, 2u) && eq(oferry::read_reach(moved->statement.body, now())->inbox, (std::vector{node, other})));
    expect(s.why("node-card", {{"subject", other}}).contains("no subject of this system"));
    // What is sealed by it is opened here, and nothing of anybody else's.
    const auto letter = oferry::seal("a word", dev, reach->key, now() + 60'000);
    expect(fatal(letter.has_value()));
    const auto opened = s.said("node-open", {{"to", dev}, {"key", letter->key}, {"bytes", hex_of(letter->bytes)}});
    expect(eq(bytes_in(opened["text"].get<std::string>()).value_or(""), "a word"));
    expect(s.why("node-open", {{"to", dev}, {"key", std::string(64, '0')}, {"bytes", hex_of(letter->bytes)}}).contains("no more"));
}};

// An owner with two nodes: the second is theirs once they say so, and is told what the first knows; one that is gone knows nothing
// of what comes after.
UTest Subjects__TheNodesOfAnOwnerAreWhatTheySay{"Subjects.TheNodesOfAnOwnerAreWhatTheySay", tag{"agents"}, clause{"RUN-NETWORK"}, [] {
    System     home, study, stranger;
    const auto first = home.said("node-who"), second = study.said("node-who");
    const auto owner = home.card(first["owner"]);
    expect(eq(study.said("node-join", {{"cards", owner}})["owner"], first["owner"]));
    expect(study.said("node-who").value("domain", Json{}).is_null()) << "its owner has not said yet that it is theirs";
    expect(study.why("node-add", {{"cards", stranger.card(stranger.said("node-who")["node"])}}).contains("by the owner alone"));
    expect(eq(home.said("node-add", {{"cards", study.card(second["node"])}})["nodes"].size(), 2u));
    const auto told = home.said("node-who")["domain"];
    expect(eq(told["n"], 2) && eq(study.said("node-domain", {{"cards", owner}, {"text", told["text"]}})["anew"], true) && eq(study.said("node-who")["domain"]["nodes"].size(), 2u));
    // The same again, one that was before it, and one that somebody else says.
    expect(eq(study.said("node-domain", {{"cards", owner}, {"text", told["text"]}})["anew"], false));
    expect(eq(study.said("node-domain", {{"cards", owner}, {"text", first["domain"]["text"]}})["anew"], false));
    const auto others = stranger.said("node-who");
    expect(study.why("node-domain", {{"cards", stranger.card(others["owner"])}, {"text", others["domain"]["text"]}}).contains("somebody else"));
    expect(study.why("node-join", {{"cards", stranger.card(others["owner"])}}).contains("other nodes already"));
    expect(stranger.why("node-join", {{"cards", study.card(second["node"])}}).contains("no card of an owner"));

    const auto secret = told["secret"];
    expect(eq(home.said("node-rm", {{"node", second["node"].get<std::string>().substr(0, 12)}})["nodes"].size(), 1u));
    expect(ne(home.said("node-who")["domain"]["secret"], secret));
    expect(home.why("node-rm", {{"node", first["node"]}}).contains("not taken out here") && home.why("node-rm", {{"node", ""}}).contains("none of the owner's"));
}};

UTest Settings__OneWordIsSaidAnew{"Settings.OneWordIsSaidAnew", tag{"agents"}, clause{"RUN-NETWORK"}, [] {
    const auto text = with_setting("# mine\nlisten = \"0.0.0.0:7411\"\n", "at", {"home.example.org:7411"});
    expect(fatal(text.has_value()));
    const auto is = read_node_settings(*text);
    expect(fatal(is.has_value()));
    expect(is->on && text->starts_with("# mine\n") && eq(is->listen, "0.0.0.0:7411") && eq(is->at.size(), 1u) && is->takes == openferry::TakesFor::known && is->relays == openferry::TakesFor::domain && !is->introduce);
    expect(eq(read_node_settings("")->knows, 1000u) && eq(read_node_settings("")->forgets, std::chrono::days{90}));
    const auto more = read_node_settings(with_setting(*with_setting(*text, "knows", {"5000"}), "forgets", {"30"}).value_or(""));
    expect(fatal(more.has_value())) << (more ? "" : more.error().front().what);
    expect(eq(more->knows, 5000u) && eq(more->forgets, std::chrono::days{30}));
    for (const auto* bad : {"knows = 3", "knows = \"many\"", "forgets = 0", "forgets = 1.5"}) expect(!read_node_settings(bad)) << bad;
    expect(!read_node_settings(with_setting("", "knows", {"many"}).value_or("knows = 1")));
    expect(!read_node_settings(*with_setting(*text, "link", {"no"}))->link && read_node_settings(*with_setting(*text, "at", {}))->at.empty());
    // What does not read is said where it stands, and to carry for everybody is not let.
    for (const auto& [wrong, says] : {std::pair{"listen = \"here\"\n", "listen"}, {"takes = \"all\"\n", "takes"}, {"relays = \"known\"\n", "relays"}, {"inbox = [\"x\"]\n", "inbox"}, {"port = 1\n", "port"}, {"link = \"yes\"\n", "link"}}) {
        const auto read = read_node_settings(wrong);
        expect(!read && read.error().front().where.contains(says)) << wrong;
    }
}};
