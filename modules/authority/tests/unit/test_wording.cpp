// What a question says: one text, and its sentences for a reader of another language.
import std;
import luban.authority.wording;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

UTest Wording__ItIsOneTextOfItsSentences{"Wording.ItIsOneTextOfItsSentences", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    auto said = Wording{}.say("start {}", {"npm install"}).say(", in {}", {"/work"}).say(", beside what asks for it");
    expect(eq(said.text(), std::string{"start npm install, in /work, beside what asks for it"}));
    expect(eq(read_wording(to_json(said)).text(), said.text()) && std::ranges::equal(read_wording(to_json(said)).sentences(), said.sentences()));
    // What was chosen is changed, and what luban says is not.
    said.change([](std::string_view chosen) { return chosen == "/work" ? std::string{"/start"} : std::string{chosen}; });
    expect(eq(said.text(), std::string{"start npm install, in /start, beside what asks for it"}));
    expect(eq(Wording{"as it was written"}.text(), std::string{"as it was written"}) && Wording{""}.sentences().empty());
}};

// What somebody chose is never read for a place, and a form with more places than were chosen shows them.
UTest Wording__WhatWasChosenIsNotRead{"Wording.WhatWasChosenIsNotRead", tag{"authority"}, clause{"RUN-QUESTIONS"}, [] {
    expect(eq(Wording{}.say("start {}{}", {"{}", "{1}"}).text(), std::string{"start {}{1}"}));
    expect(eq(filled("{1} of {0}", std::array<std::string, 2>{"a", "b"}), std::string{"b of a"}));
    expect(eq(filled("{} and {}", std::array<std::string, 1>{"a"}), std::string{"a and {}"}) && eq(filled("{7} {", {}), std::string{"{7} {"}));
    for (const auto* text : {"{}", "[1]", "[[]]", "[[1]]", "[[\"start {}\", 7]]", "null"}) expect(read_wording(Json::parse(text)).sentences().empty()) << text;
}};
