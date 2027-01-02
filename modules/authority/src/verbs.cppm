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
    {"me",              openas::Effect::read,         "Who you are here, and what waits for you; with what you may do"},
    {"run.start",       openas::Effect::external,     "Run a program, and keep track of all it starts"},
    {"run.beside",      openas::Effect::external,     "Start a run beside the one that asks, with what its owner could give it"},
    {"system.enter",    openas::Effect::external,     "Go into a system, at its shell"},
    {"run.list",        openas::Effect::read,         "What runs, who started it, and what it uses"},
    {"run.show",        openas::Effect::read,         "All about one run, agent, service or environment"},
    {"run.debug",       openas::Effect::read,         "The crashes of programs; where each was, in which runs, and what is known of it"},
    {"run.again",       openas::Effect::external,     "Run it once more, and say whether it ends as it did; nothing it changes stays"},
    {"run.pause",       openas::Effect::reversible,   "Hold a run still, with all it started"},
    {"run.resume",      openas::Effect::reversible,   "Let a paused run go on"},
    {"run.sleep",       openas::Effect::reversible,   "Keep a run without its program; woken, it goes on where it was"},
    {"run.wake",        openas::Effect::external,     "Let a run that sleeps go on where it was"},
    {"run.renew",       openas::Effect::external,     "Go on with the newest version of a run's program; nothing it has in hand is lost"},
    {"run.move",        openas::Effect::external,     "Go on with a run at another device (experiment)"},
    {"run.stop",        openas::Effect::irreversible, "End a run, with all it started", false, true},
    {"run.attach",      openas::Effect::external,     "Go to the terminal of a run; Ctrl-\\ leaves it, and it goes on"},
    {"run.windows",     openas::Effect::external,     "See and use the windows a run has in memory"},
    {"run.diff",        openas::Effect::read,         "What a run changed on its branch"},
    {"run.take",        openas::Effect::irreversible, "Take what a run changed into the project"},
    {"run.drop",        openas::Effect::irreversible, "Drop what a run changed on its branch"},
    {"connect",         openas::Effect::external,     "Reach a host the run's environment names"},
    {"device.use",      openas::Effect::external,     "Use a device the run's environment names"},
    {"sound.lend",      openas::Effect::external,     "Have what runs at another node heard at this one"},
    {"microphone.lend", openas::Effect::external,     "Have the microphone of this node heard by what runs at another"},
    {"screen.lend",     openas::Effect::external,     "Have what runs at another node seen at this one, in a window"},
    {"input.lend",      openas::Effect::external,     "Have what is typed and pointed with here used by what runs at another node"},
    {"host.show",       openas::Effect::read,         "What a run may have of the computer outside; and who says so"},
    {"host.run",        openas::Effect::external,     "Run a command on the computer outside"},
    {"host.open",       openas::Effect::external,     "Open a link or a file of the run outside"},
    {"host.paste",      openas::Effect::external,     "Read what is copied on the computer outside"},
    {"host.copy",       openas::Effect::external,     "Copy something there"},
    {"host.ports",      openas::Effect::external,     "Have a port of the computer outside here; until Ctrl-C"},
    {"link.list",       openas::Effect::read,         "The networks between machines; and who is on each"},
    {"link.move",       openas::Effect::external,     "Put a machine on another link; or on none, as a laptop is carried"},
    {"system.list",     openas::Effect::read,         "The systems you have"},
    {"system.show",     openas::Effect::read,         "The packages, users and generation of a system"},
    {"system.history",  openas::Effect::read,         "The generations of a system; one for each change of its packages"},
    {"system.search",   openas::Effect::read,         "What systems can be made from; and the desktops they can have"},
    {"system.config",   openas::Effect::reversible,   "How runs are in a system, and which file says so"},
    {"system.new",      openas::Effect::external,     "Make a Linux system of your own"},
    {"system.upgrade",  openas::Effect::external,     "Upgrade a system; it goes back by itself where that does not work"},
    {"system.rollback", openas::Effect::reversible,   "Go back to an earlier generation of a system"},
    {"system.remove",   openas::Effect::irreversible, "Remove a system, with every file in it"},
    {"system.export",   openas::Effect::external,     "Write a system into a file; for another computer, or to start one from"},
    {"system.import",   openas::Effect::external,     "Make a system from a file that `luban export` wrote"},
    {"system.write",    openas::Effect::irreversible, "Write a system over a whole drive; or an image of one, to start a computer from", true},
    {"system.change",   openas::Effect::reversible,   "Install, remove or choose packages of the system this run is in"},
    {"may.list",        openas::Effect::read,         "What waits for an answer, and what was allowed"},
    {"may.allow",       openas::Effect::reversible,   "Allow what a question asks for; once, for a time, or always", true},
    {"may.deny",        openas::Effect::reversible,   "Say no to a question, or take back what was allowed", true},
    {"agent.list",      openas::Effect::read,         "The agents that have a name"},
    {"agent.new",       openas::Effect::reversible,   "Make an agent that has a name; with what it is for, and its program", false, false, true},
    {"agent.set",       openas::Effect::reversible,   "Change an agent's program, purpose or environment; it stays the same agent", false, false, true},
    {"agent.remove",    openas::Effect::irreversible, "Remove an agent, with its home and what it knows"},
    {"agent.admin",     openas::Effect::external,     "Go to the agent that looks after this system"},
    {"agent.tell",      openas::Effect::reversible,   "Say something to an agent; it is told who says it"},
    {"agent.history",   openas::Effect::read,         "Where an agent comes from, and what it lived through"},
    {"agent.fork",      openas::Effect::reversible,   "Make a new agent from one; with what is passed on of what it knows", false, false, true},
    {"agent.export",    openas::Effect::external,     "Write an agent into a directory; to go on with it on another system", false, false, true},
    {"agent.import",    openas::Effect::reversible,   "Go on here with an agent that was exported", false, false, true},
    {"agent.standby",   openas::Effect::external,     "Take in an agent that another node of yours sends; it can go on here then", true},
    {"agent.takeover",  openas::Effect::irreversible, "Go on here with an agent whose computer is lost; what it signs there counts no more", true},
    {"agent.keys",      openas::Effect::read,         "The name others know an agent by, and its keys"},
    {"agent.rekey",     openas::Effect::irreversible, "Give an agent its next key; what the one before signs counts no more", false, false, true},
    {"relation.list",   openas::Effect::read,         "Whom an agent deals with, and how that went; and what it agrees to without asking"},
    {"relation.set",    openas::Effect::reversible,   "Say who somebody is to you; and how far you go with them", false, false, true},
    {"relation.forget", openas::Effect::reversible,   "Have nothing to do with somebody any more"},
    {"matter.list",     openas::Effect::read,         "What was agreed with others, and how it stands; or all that was said in one matter"},
    {"matter.say",      openas::Effect::reversible,   "Say something to somebody", false, false, true},
    {"matter.propose",  openas::Effect::external,     "Ask somebody to do something; or everybody, as an open task", false, false, true},
    {"matter.accept",   openas::Effect::external,     "Take on what was asked", false, false, true},
    {"matter.decline",  openas::Effect::reversible,   "Turn down what was asked", false, false, true},
    {"matter.report",   openas::Effect::reversible,   "Say how it goes, or what it waits for", false, false, true},
    {"matter.deliver",  openas::Effect::external,     "Hand over what came of it: words, and files", false, false, true},
    {"matter.close",    openas::Effect::irreversible, "Say how it went: accepted, failed or disputed", false, false, true},
    {"matter.withdraw", openas::Effect::irreversible, "Go no further with it", false, false, true},
    {"task.list",       openas::Effect::read,         "Open tasks that are known here; whoever can does them"},
    {"work.list",       openas::Effect::read,         "What somebody did; and what others found who did it again"},
    {"work.publish",    openas::Effect::irreversible, "Put on your record what was done; how, and how others can check it", false, false, true},
    {"work.note",       openas::Effect::irreversible, "Keep on your record that something was done; and tell nobody what"},
    {"work.redo",       openas::Effect::reversible,   "Find out whether the work of another holds; by its criterion"},
    {"work.place",      openas::Effect::reversible,   "Put what you did in public beside the work itself; with your open tasks"},
    {"work.attest",     openas::Effect::irreversible, "Bear witness to another's work; that it was there, that you answer for it, or what came of doing it again", false, false, true},
    {"node.show",       openas::Effect::read,         "This node, your other nodes, and how they are reached"},
    {"node.card",       openas::Effect::read,         "The card of this node, its owner or an agent; whoever has it can write to them"},
    {"node.use",        openas::Effect::external,     "Do something at another node of yours"},
    {"node.port",       openas::Effect::external,     "Have a port of another node of yours here; until Ctrl-C", true},
    {"node.set",        openas::Effect::external,     "How this node is found, and what others may do here", true},
    {"node.meet",       openas::Effect::reversible,   "Know somebody from now on, by the card they gave", true},
    {"node.add",        openas::Effect::external,     "Take in another node as one of yours", true},
    {"node.join",       openas::Effect::irreversible, "Make this node one of an owner who has others", true},
    {"node.pair",       openas::Effect::external,     "Make two computers one person's; with one command at each", true},
    {"node.remove",     openas::Effect::irreversible, "Let a node be yours no more", true},
    {"node.end",        openas::Effect::reversible,   "Take back a device here that another node uses", true},
    {"notify",          openas::Effect::reversible,   "Tell the owner something; no answer is waited for"},
    {"notices",         openas::Effect::read,         "What the owner was told; and what agents did that cannot be taken back"},
    {"service.list",    openas::Effect::read,         "Luban's own services; and since when each runs"},
    {"service.restart", openas::Effect::reversible,   "Start a service of luban's anew"},
    {"service.start",   openas::Effect::reversible,   "Start the services that are always there; as when a computer starts"},
    {"tradeoff.list",   openas::Effect::read,         "The choices with no better side; what each gives, what it costs, and how it is"},
    {"tradeoff.set",    openas::Effect::reversible,   "Choose for one of them; until then it is as luban has it"},
    {"tradeoff.rule",   openas::Effect::reversible,   "Have one chosen by itself; where something is so, until it is not"},
    {"tradeoff.rules",  openas::Effect::read,         "Your rules for trade-offs; and which of them hold"},
    {"memory.recall",   openas::Effect::read,         "What is known about something; the most useful first"},
    {"memory.remember", openas::Effect::reversible,   "Keep what was learnt, or say whether it helped"},
    {"memory.forget",   openas::Effect::irreversible, "Forget something that was kept", false, false, true},
    {"events",          openas::Effect::read,         "What happened, the weightiest first"},
    {"sessions",        openas::Effect::read,         "What agent programs wrote down here; the latest first, or the end of one"},
    {"setup",           openas::Effect::external,     "What this system lets luban do; and what an administrator does once"},
    {"skill.list",      openas::Effect::read,         "The skills that fit, the best first"},
    {"skill.new",       openas::Effect::reversible,   "Write a skill, as a draft of yours"},
    {"skill.check",     openas::Effect::reversible,   "Try whether a skill works; its check runs on a branch"},
    {"skill.run",       openas::Effect::external,     "Run the program of a skill, with your own rights"},
    {"skill.share",     openas::Effect::irreversible, "Give a skill of yours to every agent here", false, false, true},
    {"skill.remove",    openas::Effect::irreversible, "Remove a skill, with its record", false, false, true},
    {"skill.reflex",    openas::Effect::reversible,   "Let a skill run by itself when its problem comes up"},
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
    {"me", "me"},             {"start", "run.start"},       {"explain", "run.show"},       {"list", "run.list"},         {"show", "run.show"},      {"wait", "run.show"}, {"crashes", "run.debug"},
    {"pause", "run.pause"},   {"resume", "run.resume"},     {"stop", "run.stop"}, {"sleep", "run.sleep"}, {"wake", "run.wake"}, {"renew", "run.renew"}, {"move", "run.move"},         {"connect", "connect"},  {"device", "device.use"}, {"pick", "device.use"}, {"windows", "run.windows"}, {"packages", "system.change"},
    {"host", "host.show"},    {"host-open", "host.open"}, {"host-copy", "host.copy"}, {"host-paste", "host.paste"}, {"host-port", "host.ports"},
    {"links", "link.list", kRuns, true}, {"link-move", "link.move", kRuns, true},
    {"system-list", "system.list"},       {"system-show", "system.show"},       {"system-history", "system.history"}, {"system-search", "system.search"},     {"system-config", "system.config"},
    {"system-new", "system.new"},         {"system-upgrade", "system.upgrade"}, {"system-rollback", "system.rollback"}, {"system-remove", "system.remove"},
    {"changes", "run.diff"},  {"texts", "run.diff"},        {"meet", "run.take"},         {"merge", "run.take"},     {"write", "run.take"}, {"bring", "run.take"},
    {"drop", "run.drop"},     {"may", "may.list"},          {"allow", "may.allow"},       {"deny", "may.deny"},
    {"services", "service.list"},     {"service-restart", "service.restart"},     {"events", "events"},
    {"tradeoffs", "tradeoff.list"},   {"tradeoff-set", "tradeoff.set"},    {"rules", "tradeoff.rules"},    {"rule-add", "tradeoff.rule"},    {"rule-rm", "tradeoff.rule"},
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
    {"node", "node.show", kNodes},       {"card", "node.card", kNodes, true},     {"node-meet", "node.meet", kNodes, true},    {"node-set", "node.set", kRuns, true},
    {"node-reach", "node.use", kNodes}, {"lent", "node.show", kNodes, true}, {"lent-end", "node.end", kNodes, true}, {"pair", "node.pair", kNodes, true},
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
