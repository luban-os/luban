// luban.authority.verbs: all that can be asked of luban, said once: what each is called, what it does to the world, and
// whether it is the owner's alone. The help of the commands, what a program reads of them, what the bus tells of them
// and what is judged come from here.
export module luban.authority.verbs;

import std;
import openas;

export namespace luban {

struct Verb {
    std::string_view name;      // as openas writes one
    openas::Effect   effect;    // the highest it may have
    std::string_view does;      // in a line
    bool             owners { false };    // the owner's alone: no grant reaches it
    bool             stops { false };     // it only stops: whoever sees what runs may
    bool             leaves { false };    // what comes of it is had by others than the run that asks, where it is its own as well
};

inline constexpr Verb kVerbs[] = {
    {"me",              openas::Effect::read,         "Who this is and for whom, where it is, what it may do, and what waits for it"},
    {"run.start",       openas::Effect::external,     "Run a program, and know it: what it starts, how it ends"},
    {"run.beside",      openas::Effect::external,     "Start a run beside the one that asks, with what its owner could give it"},
    {"system.enter",    openas::Effect::external,     "Come into a system of yours: its shell, at home there or in the project this is asked for in"},
    {"run.list",        openas::Effect::read,         "What runs, who started it, and what it uses"},
    {"run.show",        openas::Effect::read,         "One thing, whole: a run by its number, agent/<name>, service/<name> or environment/<name>"},
    {"run.pause",       openas::Effect::reversible,   "Hold every program of a run still, and of those it asked for"},
    {"run.resume",      openas::Effect::reversible,   "Let a paused run go on"},
    {"run.sleep",       openas::Effect::reversible,   "Let a run that has nothing in hand go without a program: it is what it was when it is woken"},
    {"run.wake",        openas::Effect::external,     "Let a run that sleeps go on where it was"},
    {"run.renew",       openas::Effect::external,     "Let a run go on with its program as it is now, a newer one: nothing it has in hand is lost"},
    {"run.stop",        openas::Effect::irreversible, "Ask a run to end, and end it: every program of it and of those it asked for", false, true},
    {"run.attach",      openas::Effect::external,     "Come to the terminal of a run that goes on by itself; Ctrl-\\ leaves it"},
    {"run.windows",     openas::Effect::external,     "See the windows of a run that has them in memory, and use them as a person would: `windows = \"virtual\"`"},
    {"run.diff",        openas::Effect::read,         "What a run changed on its branch: its commits, and its files"},
    {"run.take",        openas::Effect::irreversible, "Take what a run changed into the project: its commits by git, the rest by file"},
    {"run.drop",        openas::Effect::irreversible, "Forget what a run changed on its branch"},
    {"connect",         openas::Effect::external,     "Reach a host the run's environment names"},
    {"device.use",      openas::Effect::external,     "Use a device the run's environment names"},
    {"link.list",       openas::Effect::read,         "The networks between machines, and who is on each"},
    {"link.move",       openas::Effect::external,     "Put a machine on another link, as a laptop is carried; or on none"},
    {"system.list",     openas::Effect::read,         "The systems you have"},
    {"system.show",     openas::Effect::read,         "How a system stands: what it is made from, its generation, its packages, its users"},
    {"system.history",  openas::Effect::read,         "The generations of a system: one for each change of its packages"},
    {"system.search",   openas::Effect::read,         "What a system can be made from, and the desktops it can have"},
    {"system.config",   openas::Effect::reversible,   "How runs are in a system, and where that is written"},
    {"system.new",      openas::Effect::external,     "Make a system: a Linux of its own, with packages, generations and users"},
    {"system.upgrade",  openas::Effect::external,     "Move a system to the newest of what it is made from; it goes back by itself where that does not work"},
    {"system.rollback", openas::Effect::reversible,   "Go back to an earlier generation of a system, its packages with it"},
    {"system.remove",   openas::Effect::irreversible, "Remove a system, with every file in it"},
    {"system.export",   openas::Effect::external,     "Write a system into a file, to have it elsewhere or start a computer from"},
    {"system.import",   openas::Effect::external,     "Make a system from a file that another luban exported"},
    {"system.write",    openas::Effect::irreversible, "Write a system, or an image of one, over a drive, which a computer then starts from", true},
    {"system.change",   openas::Effect::reversible,   "Install, remove or choose packages of the system this run is in"},
    {"may.list",        openas::Effect::read,         "What waits for a word, and what was let"},
    {"may.allow",       openas::Effect::reversible,   "Let what a question asks for be done: once, for a time, or always", true},
    {"may.deny",        openas::Effect::reversible,   "Say no to a question, or take back one of your own, or what was let", true},
    {"agent.list",      openas::Effect::read,         "The agents that have a name"},
    {"agent.new",       openas::Effect::reversible,   "Make an agent that has a name: what it is for, and the program that is its body", false, false, true},
    {"agent.set",       openas::Effect::reversible,   "Give an agent another program, purpose or environment; it stays the same agent", false, false, true},
    {"agent.remove",    openas::Effect::irreversible, "Remove an agent, with its home and what it knows"},
    {"agent.admin",     openas::Effect::external,     "Come to the agent that looks after this system"},
    {"agent.tell",      openas::Effect::reversible,   "Say something to an agent, at its terminal: it is told who says it, and does what it may do itself"},
    {"agent.history",   openas::Effect::read,         "Where an agent comes from, and what it lived through"},
    {"agent.fork",      openas::Effect::reversible,   "Make another agent from one: a number of its own, and what is passed on of what the first knows and can do", false, false, true},
    {"agent.export",    openas::Effect::external,     "Give the self of an agent into a directory, to be gone on with on another system", false, false, true},
    {"agent.import",    openas::Effect::reversible,   "Go on here with an agent that was given", false, false, true},
    {"agent.standby",   openas::Effect::external,     "Keep what another node of yours sends of an agent, to go on with it here", true},
    {"agent.takeover",  openas::Effect::irreversible, "Go on here with an agent whose node is lost, or whose standby is: nothing it signs elsewhere is taken any more", true},
    {"agent.keys",      openas::Effect::read,         "The name others know an agent by, and the keys it has had"},
    {"agent.rekey",     openas::Effect::irreversible, "Give an agent its next key: what is signed by the one before is taken from it no more", false, false, true},
    {"relation.list",   openas::Effect::read,         "Whom an agent has to do with, how that went, and how far it goes with each without asking"},
    {"relation.set",    openas::Effect::reversible,   "Say what one makes of somebody: a word for them, a note, and how far one goes with them", false, false, true},
    {"relation.forget", openas::Effect::reversible,   "Have nothing to do with somebody any more"},
    {"matter.list",     openas::Effect::read,         "What was agreed on with others, and how each of it stands; or one matter, with all that was said in it"},
    {"matter.say",      openas::Effect::reversible,   "Say something to somebody", false, false, true},
    {"matter.propose",  openas::Effect::external,     "Ask somebody to do something; or everybody, as an open task", false, false, true},
    {"matter.accept",   openas::Effect::external,     "Take on what was asked", false, false, true},
    {"matter.decline",  openas::Effect::reversible,   "Do not take on what was asked", false, false, true},
    {"matter.report",   openas::Effect::reversible,   "Say how it goes, or what it waits for", false, false, true},
    {"matter.deliver",  openas::Effect::external,     "Give what came of it: words, and files", false, false, true},
    {"matter.close",    openas::Effect::irreversible, "Say how it went: it was accepted, it failed, or there is a dispute", false, false, true},
    {"matter.withdraw", openas::Effect::irreversible, "Go on with it no more", false, false, true},
    {"task.list",       openas::Effect::read,         "Open tasks that are known here: whoever can does them"},
    {"work.list",       openas::Effect::read,         "What somebody did, and what became of it where others did it again"},
    {"work.publish",    openas::Effect::irreversible, "Say that something was done, how, and by what others can check it: it is in one's record from then on", false, false, true},
    {"work.note",       openas::Effect::irreversible, "Keep in one's record that something was done, and tell nobody what it was"},
    {"work.redo",       openas::Effect::reversible,   "Find out by its criterion whether the work of another holds"},
    {"work.place",      openas::Effect::reversible,   "Write what was done in public beside the work itself, with one's open tasks and where one is written to"},
    {"work.attest",     openas::Effect::irreversible, "Say of the work of another that it was there, that one answers for it, or what came of doing it again", false, false, true},
    {"node.show",       openas::Effect::read,         "This node: its name, its owner, the others of the owner, and how it is reached"},
    {"node.card",       openas::Effect::read,         "The card of this node, of its owner or of an agent: whoever has it can write to them"},
    {"node.use",        openas::Effect::external,     "Do at another node of yours what you would do there", true},
    {"node.port",       openas::Effect::external,     "Have a port of another node of yours at one here, for as long as the command goes on", true},
    {"node.set",        openas::Effect::external,     "Have this node reach others, or be reached by them", true},
    {"node.meet",       openas::Effect::reversible,   "Know somebody from then on, by the card they gave", true},
    {"node.add",        openas::Effect::external,     "Have another node be of the same owner as this one", true},
    {"node.join",       openas::Effect::irreversible, "Make this node one of an owner who has others", true},
    {"node.pair",       openas::Effect::external,     "Find another node whose person is at it as well, to be of one owner", true},
    {"node.remove",     openas::Effect::irreversible, "Let a node be the owner's no more", true},
    {"notify",          openas::Effect::reversible,   "Tell the owner something they should know; it waits for no answer"},
    {"notices",         openas::Effect::read,         "What the owner was told, and what agents did that cannot be taken back"},
    {"service.list",    openas::Effect::read,         "Luban's own services: which run, and since when"},
    {"service.restart", openas::Effect::reversible,   "Start a service of luban's again"},
    {"service.start",   openas::Effect::reversible,   "Those that are there without being asked for: as a computer starts them"},
    {"memory.recall",   openas::Effect::read,         "What is known of something: the most useful first"},
    {"memory.remember", openas::Effect::reversible,   "Keep something that was learnt, or say whether it helped"},
    {"memory.forget",   openas::Effect::irreversible, "Forget something that was kept", false, false, true},
    {"events",          openas::Effect::read,         "What has happened that whoever asks may see, the weightiest first"},
    {"sessions",        openas::Effect::read,         "What the agent programs here wrote down, the latest first; or the end of one"},
    {"setup",           openas::Effect::external,     "What this system lets luban do, and what an administrator does once where it asks for that"},
    {"skill.list",      openas::Effect::read,         "The skills that fit: one's own and the system's, the best first"},
    {"skill.new",       openas::Effect::reversible,   "Write a skill as a draft, among one's own"},
    {"skill.check",     openas::Effect::reversible,   "Prove a skill: run its check in a branch"},
    {"skill.run",       openas::Effect::external,     "Run the program of a skill, with the permissions of whoever runs it"},
    {"skill.share",     openas::Effect::irreversible, "Give the system a skill of one's own, for every agent to use", false, false, true},
    {"skill.remove",    openas::Effect::irreversible, "Remove a skill, with what it has done", false, false, true},
    {"skill.reflex",    openas::Effect::reversible,   "Let a skill run by itself when its problem comes, or no longer"},
};

// The verb of that name; a name that is none ends the program: it is written here and not given.
const Verb& verb(std::string_view name);
bool        is_verb(std::string_view name);

// A question somebody may ask of luban, by the word it is asked with. All are asked of the manager of runs, which knows
// who asks; what another service answers it hands on to that one (luban.home.services), with who asked.
struct Ask {
    std::string_view asked, verb;
    std::string_view service { "runs" };
    bool             persons { false };    // only outside of every run
};
std::span<const Ask> asks();
const Ask*           ask_of(std::string_view asked);
// Nothing where it is between luban's own programs.
const Verb*          verb_of(std::string_view asked);

}  // namespace luban

module :private;

namespace luban {

namespace {

constexpr std::string_view kAgents = "agents", kNodes = "nodes", kRuns = "runs";
constexpr Ask kAsks[] = {
    {"me", "me"},             {"start", "run.start"},       {"explain", "run.show"},       {"list", "run.list"},         {"show", "run.show"},      {"wait", "run.show"},
    {"pause", "run.pause"},   {"resume", "run.resume"},     {"stop", "run.stop"}, {"sleep", "run.sleep"}, {"wake", "run.wake"}, {"renew", "run.renew"},         {"connect", "connect"},  {"device", "device.use"}, {"pick", "device.use"}, {"windows", "run.windows"}, {"packages", "system.change"},
    {"links", "link.list", kRuns, true}, {"link-move", "link.move", kRuns, true},
    {"system-list", "system.list"},       {"system-show", "system.show"},       {"system-history", "system.history"}, {"system-search", "system.search"},     {"system-config", "system.config"},
    {"system-new", "system.new"},         {"system-upgrade", "system.upgrade"}, {"system-rollback", "system.rollback"}, {"system-remove", "system.remove"},
    {"changes", "run.diff"},  {"texts", "run.diff"},        {"meet", "run.take"},         {"merge", "run.take"},     {"write", "run.take"}, {"bring", "run.take"},
    {"drop", "run.drop"},     {"may", "may.list"},          {"allow", "may.allow"},       {"deny", "may.deny"},
    {"services", "service.list"},     {"service-restart", "service.restart"},     {"events", "events"},
    {"mine", "me", kAgents},          {"as", "run.start", kAgents},
    {"agents", "agent.list", kAgents},         {"agent-new", "agent.new", kAgents},     {"agent-set", "agent.set", kAgents},
    {"agent-remove", "agent.remove", kAgents}, {"agent-tell", "agent.tell", kAgents},   {"want", "agent.admin", kAgents, true},
    {"agent-history", "agent.history", kAgents}, {"agent-fork", "agent.fork", kAgents}, {"agent-export", "agent.export", kAgents, true}, {"agent-import", "agent.import", kAgents, true},
    {"notify", "notify", kAgents},             {"notices", "notices", kAgents},
    {"recall", "memory.recall", kAgents},      {"cases", "memory.recall", kAgents},     {"remember", "memory.remember", kAgents},
    {"useful", "memory.remember", kAgents},    {"forget", "memory.forget", kAgents},    {"sessions", "sessions", kAgents},
    {"skills", "skill.list", kAgents},         {"skill-new", "skill.new", kAgents},     {"skill-check", "skill.check", kAgents},
    {"skill-run", "skill.run", kAgents},       {"skill-share", "skill.share", kAgents}, {"skill-remove", "skill.remove", kAgents},
    {"skill-reflex", "skill.reflex", kAgents},
    {"agent-keys", "agent.keys", kAgents},     {"agent-rekey", "agent.rekey", kAgents}, {"standby", "agent.standby", kAgents, true}, {"key-out", "agent.rekey", kRuns, true},     {"key-in", "agent.rekey", kRuns, true},
    {"relations", "relation.list", kAgents},   {"relation-set", "relation.set", kAgents}, {"relation-forget", "relation.forget", kAgents},
    {"matters", "matter.list", kAgents},       {"matter-say", "matter.say", kAgents},   {"matter-keep", "matter.deliver", kNodes},   {"matter-part", "matter.list", kNodes},      {"tasks", "task.list", kAgents},
    {"works", "work.list", kAgents},           {"work-did", "work.publish", kAgents},   {"work-attest", "work.attest", kAgents},   {"work-place", "work.place", kAgents},   {"place-read", "task.list", kNodes},
    {"work-redo", "work.redo", "plugins"},
    {"node", "node.show", kNodes, true},       {"card", "node.card", kNodes, true},     {"node-meet", "node.meet", kNodes, true},    {"node-set", "node.set", kRuns, true},
    {"node-reach", "node.use", kNodes, true}, {"pair", "node.pair", kNodes, true},
    {"node-add", "node.add", kRuns, true},     {"node-join", "node.join", kRuns, true}, {"node-rm", "node.remove", kRuns, true},
};

}  // namespace

bool is_verb(std::string_view name) { return std::ranges::contains(kVerbs, name, &Verb::name); }

const Verb& verb(std::string_view name) {
    const auto one = std::ranges::find(kVerbs, name, &Verb::name);
    if (one == std::end(kVerbs)) std::unreachable();
    return *one;
}

std::span<const Ask> asks() { return kAsks; }

const Ask* ask_of(std::string_view asked) {
    const auto one = std::ranges::find(kAsks, asked, &Ask::asked);
    return one == std::end(kAsks) ? nullptr : one;
}

const Verb* verb_of(std::string_view asked) {
    const auto* one = ask_of(asked);
    return one ? &verb(one->verb) : nullptr;
}

}  // namespace luban
