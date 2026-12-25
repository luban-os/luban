// What the agents answer is what is handed on to them, word by word.
import std;
import luban.agentsys.agents;
import luban.authority.verbs;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace luban;

UTest Agents__WhatIsHandedOnIsWhatTheyAnswer{"Agents.WhatIsHandedOnIsWhatTheyAnswer", tag{"run"}, clause{"RUN-AGENTS"}, [] {
    for (const auto word : luban::agentsys::Agents::asks()) expect(ask_of(word) && eq(ask_of(word)->service, "agents")) << word;
    for (const auto& one : asks())
        if (one.service == "agents") expect(std::ranges::contains(luban::agentsys::Agents::asks(), one.asked)) << one.asked;
}};
