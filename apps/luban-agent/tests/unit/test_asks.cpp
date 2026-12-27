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
        // What nodes say to each other of an agent the service answers itself.
        if (one.service == "agents" && one.asked != "standby") expect(std::ranges::contains(luban::agentsys::Agents::asks(), one.asked)) << one.asked;
}};
