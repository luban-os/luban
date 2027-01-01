// luban.cli.command_tree: the commands of luban, declared once: the help a person reads, the description a program reads
// (openas 4 and 6.5) and what a command line may hold all come from here; what each does to the world comes from
// luban.authority.verbs.
export module luban.cli.command_tree;

import std;
export import luban.climodel;
import luban.run.record;
import openas;

export namespace luban {

bool is_command(std::string_view word);
// Whether the word after an option of a command is that option's value.
bool takes_a_value(std::string_view command, std::string_view option);

// A command line that was read: which command, by its words (`agent new`), what is said of it and its other words.
struct Typed {
    std::string                                      command;
    std::vector<std::pair<std::string, std::string>> options;
    std::vector<std::string>                         words;
    bool                       has(std::string_view name) const;
    std::optional<std::string> value(std::string_view name) const;
    std::vector<std::string>   values(std::string_view name) const;    // of one that may be said more than once
    bool                       json() const { return has("--json") || has("--steps"); }
    std::string_view           verb() const;    // which verb it is, `system.new`
    std::vector<std::string>   again() const;   // the words again, options before the rest
};
// The words after the program's name, or why they do not read and of which command. Options stand before the word where
// a program begins, and anywhere where none does.
struct Misread {
    std::string              what, command;
    std::vector<std::string> near {};    // commands that were meant, perhaps: `enter`, `take --undo`
};
std::expected<Typed, Misread> read_line(std::span<const std::string> words);
// An option of every command that says a program reads: `--json`, and `--steps`.
bool is_for_a_program(std::string_view option);

// The tree itself, for the pages of help (luban.cli.help); a command of it by its words (`agent new`), or null.
const luban::climodel::spec::CommandSpec& tree();
const luban::climodel::spec::CommandSpec* found(std::string_view words);
// The tree as it is listed: without the experiments that are off (luban.home.experiments). Their words are read all the same.
const luban::climodel::spec::CommandSpec& listed();
void list_with(std::vector<std::string> tried);
// What turns on the experiment a command is, where it is one and is off.
std::optional<std::string> turned_on_by(std::string_view command);
// Each command as openas describes a verb, and the object it has for all of them.
std::vector<openas::Verb> described();
Json                      description();
// The words of the command that is this verb, `run --beside`; and all of them as an action flow finds them, in TypeScript.
std::string command_of(std::string_view verb);
std::string declared_for_flows();

}  // namespace luban

module :private;

import luban.authority.verbs;
import luban.home.experiments;
import openas.aflow;
import luban.cli.examples;
import luban.i18n;

namespace luban {

namespace {

namespace spec = luban::climodel::spec;
using spec::Level;

// What a command does is said by its verb.
struct Command {
    std::string                    verb;
    std::vector<spec::ArgSpec>     arguments {};
    std::vector<spec::OptionSpec>  options {};
    std::vector<std::pair<std::string, Command>> children {};
};

// The categories, in the order they are shown, and what is in each: first what is used daily, which `luban --help` lists.
struct Category {
    spec::GroupSpec                is;
    std::vector<std::string_view>  daily, others;
};
const std::vector<Category>& categories() {
    static const std::vector<Category> all {
        {{"runs", "Runs", "Start programs and agents, and see or stop what runs"}, {"run", "ps", "show", "attach", "stop"}, {"pause", "resume", "sleep", "wake", "renew", "move", "windows", "aflow"}},
        {{"changes", "Changes", "What a run changed on its branch: look at it, take it, or drop it"}, {"diff", "take", "drop"}, {}},
        {{"systems", "Systems", "Linux systems of your own: make one, go into it, upgrade it, go back"}, {"new", "enter", "ls", "status", "upgrade", "rm"}, {"search", "history", "rollback", "config", "export", "import", "write"}},
        {{"permissions", "Permissions", "What waits for your answer, and what was allowed"}, {"may", "allow", "deny"}, {}},
        {{"agents", "Agents", "Agents that have a name, what they know and what they can do"}, {"admin", "agent"}, {"skill", "recall", "remember", "forget", "sessions"}},
        {{"devices", "Devices", "Your other computers, and other people and their agents"}, {"node", "at", "port"}, {"matter", "task", "work", "relation"}},
        {{"computer", "This computer", "What luban has to tell you, and how it is set up here"}, {"me", "notify"}, {"notices", "events", "services", "host", "link", "setup"}},
    };
    return all;
}

// The words others use for it, and what it is here.
const std::vector<std::pair<std::string, std::string>> kSynonyms {
    {"start", "run"}, {"exec", "run"}, {"script", "aflow"}, {"flow", "aflow"}, {"list", "ls"}, {"logs", "show"}, {"log", "show"}, {"kill", "stop"}, {"end", "stop"}, {"merge", "take"}, {"apply", "take"}, {"undo", "take --undo"}, {"discard", "drop"},
    {"create", "new"}, {"shell", "enter"}, {"login", "enter"}, {"info", "status"}, {"update", "upgrade"}, {"remove", "rm"}, {"delete", "rm"}, {"find", "search"},
    {"approve", "allow"}, {"yes", "allow"}, {"grant", "allow"}, {"reject", "deny"}, {"no", "deny"}, {"revoke", "deny"}, {"questions", "may"}, {"agents", "agent"}, {"skills", "skill"}, {"pair", "node pair"},
    {"devices", "node"}, {"nodes", "node"}, {"ssh", "at"}, {"whoami", "me"}, {"doctor", "setup --check"}, {"check", "setup --check"}, {"uninstall", "setup --undo"}};

// The commands, and which verb each is, by its words.
struct All {
    spec::CommandSpec                               tree;
    std::map<std::string, std::string, std::less<>> verbs;
};

// What the verbs that are asked for the most give an action flow, in TypeScript: the answers of `--json`. Of the others it is not said.
constexpr std::string_view kTypes = R"ts(/** Milliseconds since 1970. */
type Time = number
/** A program that ran, as `run.start` and `run.beside` give it. `run`: its number, for what is asked of it afterwards. */
interface Ran { run?: number; exitCode: number; out: string; err: string }
interface Run {
  run: number; actor: string; state: string; arguments: string[]; work: string
  asked: Time; started?: Time; over?: Time; parent?: number; environment: { name: string }; ending?: { how: string; status: number }
  /** `undecided`: what it changed waits for a word: `run.diff`, then `run.take` or `run.drop`. */
  outcome?: string
}
interface Change { path: string; what: "added" | "changed" | "removed" | "attributes"; added?: number; removed?: number; text?: string }
interface Diff { run: number; at: string; files: Change[]; commits: { at: string; commit: string }[] }
interface System { name: string; [more: string]: unknown }
)ts";
constexpr std::pair<std::string_view, std::string_view> kGiven[] = {
    {"run.start", "Ran"}, {"run.beside", "Ran"}, {"run.list", "Run[]"}, {"run.show", "Run"}, {"run.diff", "Diff"}, {"system.list", "{ systems: System[] }"}};

spec::CommandSpec spec_of(All& all, const std::string& name, const Command& c, const std::string& above = {}) {
    const auto words = above.empty() ? name : std::format("{} {}", above, name);
    const auto& does = verb(c.verb);
    all.verbs[words] = c.verb;
    spec::CommandSpec out {.name = name, .description = std::string{does.does}, .arguments = c.arguments, .options = c.options, .effect = std::string{openas::name(does.effect)}, .examples = examples_of(words)};
    for (const auto& [child, what] : c.children) out.children.push_back(spec_of(all, child, what, words));
    return out;
}

All made() {
    using Options = std::vector<spec::OptionSpec>;
    const spec::ArgSpec run {"run", "Its number, as `luban ps` lists it", true}, runs {"run", "Its number, as `luban ps` lists it; several are done together", true, true}, question {"question", "Its number, as `luban may` lists it; `study:12` at another node", true}, name {"name", "Its name", true},
        system {"system", "Its name, as `luban ls` lists it", true}, body {"program", "The program that is its body, and its arguments", false, true, true};
    // One that is shown with `--all` only.
    const auto more = [](std::string syntax, std::string does) { return spec::OptionSpec{std::move(syntax), std::move(does), false, Level::More}; };
    // Options beneath a heading of their own; and all of a command's.
    const auto under = [](std::string_view heading, Options those) {
        for (auto& o : those) o.group = heading;
        return those;
    };
    const auto together = [](std::initializer_list<Options> parts) { return parts | std::views::join | std::ranges::to<Options>(); };
    const spec::OptionSpec yes {"-y, --yes", "Without asking"}, memory {"--memory <SIZE>", "The most memory it may use, as in 8G"}, time {"--time <TIME>", "The longest it may take, as in 30m"};
    const spec::OptionSpec whose {"--agent <NAME>", "What that agent knows, instead of what you know"}, whose_matters {"--agent <NAME>", "Those of that agent, instead of yours"};
    const auto of_an_agent = together({
        under("What it is", {{"--purpose <TEXT>", "What it is for; its program is told"}, {"--in <ENVIRONMENT>", "Where it runs: branch, confined, or one you have written"},
                             {"--when <WHEN>", "`asked` (default), or `always`: it runs whenever luban does"}}),
        under("What wakes it", {{"--tick <TIME>", "It looks around after so long without an event, as in 30m; or `never`"},
                                more("--wake <EVENT>", "What wakes or starts it: `message`, `run failed`, `every 30m`; more than once"),
                                more("--limit <N/day>", "How often that may be, as in 40/day (default)"), more("--idle <TIME>", "It sleeps after so long with nothing to do, as in 10m")}),
        under("When its computer is lost", {more("--standby <NODE>", "Another node of yours that can go on with it: it is sent there after each step; `primary`, or `none`"),
                                            more("--lease <TIME>", "It goes on there by itself once the two have not reached each other for so long, as in 10m; or `none`")})});
    // Of what is agreed on with others: in which matter, what is said, and for whom.
    const spec::ArgSpec matter {"matter", "How its name begins, as `luban matter` lists it", true}, words {"words", "What is said with it", false, true};
    const spec::OptionSpec by {"--agent <NAME>", "In the name of that agent of yours, instead of your own"}, class_ {"--about <CLASS>", "What it is about, from the general to the special: code.c++.fix"},
        file {"--file <FILE>", "A file that goes with it; more than once"}, whom {"--to <WHO>", "Of an open task: which of those who took it"};
    const Options of_a_work {
        class_, {"--outcome <WORD>", "completed (default), failed, withdrawn or disputed"}, {"--result <FILE>", "What came of it: a file, or its digest"},
        {"--criterion <FILE>", "The program that checks it: a file, or its digest"}, more("--with <JSON>", "What the criterion is given"), more("--environment <DIGEST>", "What it was made in"),
        more("--matter <MATTER>", "The matter in which it was asked for"), more("--uses <WORK>", "The work of another that it rests on; more than once"), by};
    const spec::ArgSpec done {"words", "What was done", true, true};
    const std::map<std::string, Command, std::less<>> commands {
        // runs
        {"run", {"run.start", {{"program", "The program and its arguments", false, true, true}}, together({
                 under("Where it runs", {{"--branch", "On a branch of the project here: the project stays as it is"},
                                         {"--in <ENVIRONMENT>", "In direct, branch or confined, a system, an environment you have written, or beside a run by its number"},
                                         {"--temp", "What it writes is dropped when it ends"},
                                         {"-C, --directory <DIRECTORY>", "Begin in this directory, as if luban were started there"},
                                         more("--link <LINK>", "Its machine is on that network with others; `home:build` names it build there"),
                                         more("--host <LEVEL>", "What it may have of this computer: none, ask (default), common or all; in the environment's file: `host`"),
                                         more("--beside", "Asked in a run: beside that run and not within it; its owner is asked")}),
                 under("As whom", {{"--agent", "The program is an agent: a new one, named after it, on a branch"},
                                   {"--as <NAME>", "As the agent of that name; without a program, with the one it has"}}),
                 under("What it may do", {more("--may <GRANT>", "What it may do of what you may: <effect>[@<verb>,...][#<place>,...]"),
                                          more("--hide-secrets-in <PATH>", "On a branch: the secrets in this file or directory are hidden from it; more than once")}),
                 under("How much, how long", {memory, time}),
                 under("How it is started", {{"--detach", "It goes on by itself, without this terminal"}, {"--explain", "Say what would run and what decided it, and run nothing"},
                                             more("--from <FILE>", "Read these options from a file")})})}},
        {"ps", {"run.list", {}, {{"--all", "Those that have ended as well"}, {"--undecided", "Those whose changes wait for your word"}, {"--ids", "Their numbers alone, one a line: for another command, as in `luban stop $(luban ps --ids)`"}}}},
        {"show", {"run.show", {{"what", "12, agent/<name>, service/<name>, skill/<name> or environment/<name>", true}}}},
        {"attach", {"run.attach", {run}}},
        {"stop", {"run.stop", {{"run", "Its number, or those of several; or the name of a system, for all that runs there", false, true}}, {{"--now", "End it at once, instead of asking it first"}, {"--all", "Everything that runs"}}}},
        {"pause", {"run.pause", {runs}}},
        {"resume", {"run.resume", {runs}}},
        {"sleep", {"run.sleep", {runs}}},
        {"wake", {"run.wake", {runs}}},
        {"renew", {"run.renew", {runs}}},
        {"move", {"run.move", {{"run", "Its number, as `luban ps` lists it; of one at another device that is to come here, as in study:12", true}, {"device", "Where it goes on; without it, here"}}}},
        {"windows", {"run.windows", {{"run", "Its number, as `luban ps` lists it; with `attach` also one at another device, as in study:12", true}, {"act", "attach, see <file>, click <x> <y>, type <text>, press Ctrl+S, scroll <x> <y> <right> <down>, resize <width> <height>, copy <text>, paste, close, choose <file>; without one they are listed. `attach` shows them on this desktop until it ends", false, true, true}},
                     {{"--window <NUMBER>", "Which of them; else the newest"}, {"--button <NAME>", "left (default), right or middle"}, {"--times <NUMBER>", "2 for a double click"}}}},
        {"aflow", {"aflow.run", {{"file", "The code, TypeScript; `-` to type or pipe it", true}}, together({
                   under("How far it goes", {{"--may <BOUND>", "What it does at most beside reading: <effect>[@<verb>,...][#<place>,...]; more than once"},
                                             more("--requests <N>", "How many things it asks for at most: 100 where it is not said"), more("--time <TIME>", "The longest it may take, as in 5m; else a minute"),
                                             more("--memory <SIZE>", "The most memory its code may use, as in 128M; else 64M")}),
                   {{"--args <JSON>", "What the code finds as `args`"}, {"--try", "Read, and only say what else would be done"}},
                   under("Whoever answers for the owner", {{"--ask", "Ask about the whole of it before it begins"}, {"--say <TEXT>", "What it is for, in a line; whoever is asked reads it"}})})}},
        // changes
        {"diff", {"run.diff", {run}, {{"--names", "The names of the files, without their text"}}}},
        {"take", {"run.take", {runs}, together({
                  {{"-y, --yes", "Without asking"}, {"--undo", "Put back what was taken; what you changed since stays"}},
                  under("Where both sides changed the same lines", {{"--mine", "Keep what is here"}, {"--theirs", "Take what the run has"}}),
                  under("What is taken", {more("--files", "The files alone, without the commits"), more("--ignored", "Files git ignores as well"), more("--marks", "Commits that hold marks in place of secrets as well")})})}},
        {"drop", {"run.drop", {runs}, {yes}}},
        // systems
        {"new", {"system.new", {{"name", "What it is to be called", true}}, together({
                 under("What it is made of", {{"--edition <NAME>", "One of luban's own: core (default), tiny, nano, desktop"}, {"--desktop <NAME>", "With this desktop"},
                                              more("--xpkg <PACKAGE>", "Made from this system of any index, or with this package in it; more than once")}),
                 under("Its user", {{"--user <NAME>", "With a user of that name; runs work without one"},
                                    more("--password-stdin", "The user's password is the first line of the input"), more("--no-password", "The user logs in without a password, and `sudo` asks for none")}),
                 {{"--dry-run", "Say what it would be made of, and make nothing"}, {"-y, --yes", "Trust what is not luban's own, without being asked"}}})}},
        {"enter", {"system.enter", {system}, {{"--temp", "What is written there is dropped when you leave"}, {"--host <LEVEL>", "What it may have of this computer: none, ask (default), common or all"}, memory, time}}},
        {"ls", {"system.list", {{"part", "Those with this in their name"}}}},
        {"status", {"system.show", {{"system", "Its name; without one, luban and xlings here"}}, {{"--check", "Try as well whether something runs in it"}}}},
        {"upgrade", {"system.upgrade", {system}, {{"--dry-run", "Say what would change, and change nothing"}, more("--to <VERSION>", "To this version, or to the package it is made from afterwards")}}},
        {"rm", {"system.remove", {system}, {yes}}},
        {"search", {"system.search", {{"word", "What it is about, or a part of its name"}}, {{"--systems", "Only systems"}, {"--desktops", "Only desktops"}}}},
        {"history", {"system.history", {system}}},
        {"rollback", {"system.rollback", {system}, {{"--to <NUMBER>", "To this generation; else to the one before"}}}},
        {"config", {"system.config", {system}, {{"--write", "Write what holds now into a file you can change, where there is none"}}}},
        {"export", {"system.export", {system, {"file", "Its ending says what it is for: .luban for `luban import`; .tar, .tar.gz or a directory/ for other programs; .img, .qcow2, .iso or .ext4 to start a computer from", true}},
                    {{"--kernel <FILE>", "The kernel a computer starts it with, where the system has none"}, {"--size <SIZE>", "The size of its files on a disk, as in 8G"}}}},
        {"import", {"system.import", {{"file", "One that `luban export` wrote", true}}, {{"--name <NAME>", "What it is called here; else what it was called"}, {"-y, --yes", "Trust its programs, without being asked"}}}},
        {"write", {"system.write", {{"image", "`box.img` or `box.iso`; or the name of a system", true}, {"device", "A whole drive, as /dev/sdb: everything on it is lost", true}},
                   {{"--kernel <FILE>", "Of a system: the kernel a computer starts it with, where it has none"}, {"--size <SIZE>", "Of a system: the size of its files, as in 8G"}, {"--serial <SERIAL>", "With --yes: the serial number the drive must have"}, {"-y, --yes", "Without asking, where --serial says which drive is meant"}}}},
        // permissions
        {"may", {"may.list", {{"question", "A question by its number, `study:12` at another node; or a permission by its word"}}, {{"--wait", "Until it is answered"}, {"--here", "Without those that wait at your other nodes"}}}},
        {"allow", {"may.allow", {question}, {{"--for <TIME>", "As often as it is asked for so long, as in 2h"}, {"--always", "Until you take it back with `luban deny`"}, {"--admin", "And the admin may let others do the like from now on, for a time"}}}},
        {"deny", {"may.deny", {{"question", "The number of a question, or the word of what lasts, as `luban may` lists them; `study:12` at another node", true}}}},
        // agents
        {"admin", {"agent.admin"}},
        {"agent", {"agent.list", {}, {},
                   {{"new", {"agent.new", {name, body}, of_an_agent}}, {"set", {"agent.set", {name, body}, of_an_agent}},
                    {"tell", {"agent.tell", {name, {"words", "What is said to it", false, true, true}}}},
                    {"history", {"agent.history", {name}}},
                    {"fork", {"agent.fork", {name, {"new", "The name of the new one", true}, body},
                              {{"--about <WORDS>", "Pass on what it knows and can do about these; more than once"}, {"--all", "Pass on all of it, except what is private"}, {"--purpose <TEXT>", "What the new one is for; else the same"}}}},
                    {"keys", {"agent.keys", {name}, {{"--take-out", "Give out its next key, to be kept elsewhere: nobody here can change its key then"}, {"--bring <FILE>", "Take that key back"}}}},
                    {"rekey", {"agent.rekey", {name}}},
                    {"export", {"agent.export", {name, {"directory", "An empty one, or one that is not there yet", true}}, {{"--with-key", "With its next key: it speaks for itself where it is brought, and no longer here"}}}},
                    {"import", {"agent.import", {{"directory", "One that `luban agent export` wrote", true}}, {{"--as <NAME>", "What it is called here; else what it was called"}}}},
                    {"takeover", {"agent.takeover", {{"name", "Its name; without one, those that can go on here"}}, {{"--as <NAME>", "What it is called here; else what it was called"}}}},
                    {"receive", {"agent.standby"}},
                    {"rm", {"agent.remove", {name}, {yes}}}}}},
        {"skill", {"skill.list", {}, {{"--for <PRINT>", "Those that solve the problem of this print"}},
                   {{"new", {"skill.new", {name},
                             {{"--description <TEXT>", "When to use it, in a line"}, {"--how <FILE>", "What its SKILL.md says"}, {"--run <FILE>", "The program that does it"},
                              {"--check <FILE>", "The program that proves it: 0 where it works"}, {"--about <FILE>", "Its skill.toml"}, {"--replace", "Replace the one of that name"}}}},
                    {"check", {"skill.check", {name}}},
                    {"run", {"skill.run", {name, {"arguments", "Its own", false, true, true}}}},
                    {"share", {"skill.share", {name}, {{"--replace", "Replace the one of that name"}}}},
                    {"reflex", {"skill.reflex", {name}, {{"--off", "No longer"}}}},
                    {"rm", {"skill.remove", {name}, {{"--shared", "The one every agent here has"}}}}}}},
        {"recall", {"memory.recall", {{"words", "What it is about", false, true}}, {{"--cases", "The problems that were met, and what was done about each"}, whose}}},
        {"remember", {"memory.remember", {{"what", "What to do, in a line", false, true}}, together({
                      {{"--about <WORD>", "What it is about: a verb, a place, a problem's print; more than once"}, {"--why <TEXT>", "What it rests on"}, {"--shared", "For every agent here"}, {"--private", "Never passed on to a fork"}},
                      under("Whether it helped", {{"--useful <NUMBER>", "That one helped"}, {"--wrong <NUMBER>", "That one did not"}})})}},
        {"forget", {"memory.forget", {{"number", "Its number, as `luban recall` lists it", true}}, {{"--shared", "From what every agent here knows"}, whose}}},
        {"sessions", {"sessions", {{"file", "One of them, to see its end"}}}},
        // devices
        {"node", {"node.show", {}, {},
                  {{"pair", {"node.pair", {{"with", "Where the other is not found by itself: the line it shows, or its address"}},
                             {{"--called <NAME>", "What this computer is called from then on"}, {"--apart", "The other may not do here what you may; said at both, neither may"}, {"-y, --yes", "Do not ask, for a line you carried yourself; digits are always compared by a person"}}}},
                   {"set", {"node.set", {}, together({
                            under("How it is found", {{"--called <NAME>", "What others are told it is called"}, {"--listen <ADDRESS>", "Where others come in, as in 0.0.0.0:7411"}, {"--at <ADDRESS>", "Where it is found, as in home.example.org:7411; more than once"},
                                                      {"--inbox <NODE>", "A node that keeps letters for those here while this one is away; more than once"},
                                                      more("--link <yes|no>", "Whether it finds your nodes on the same network"), more("--introduce <yes|no>", "Whether it is told to whoever asks for it by name")}),
                            under("What others may do here", {{"--lets <WHOM>", "Who may do here what you may, from their node: none (default), or domain: your own other nodes"},
                                                              {"--admin <NODE>", "Of all your nodes, the one whose admin looks after the others as well; or `none` (default)"},
                                                              {"--own <yes|no>", "Whether the admin of this node alone looks after it, whatever is said for all (no)"},
                                                              more("--takes <WHOSE>", "Whose letters it keeps for them: none, domain, related, known (default)"),
                                                              more("--relays <WHOM>", "Whom it joins to one another: none, domain (default), related")}),
                            under("Of all your nodes", {{"--primary <NODE>", "The one that is taken where one is to be chosen: `--standby primary`; or `none` (default)"}}),
                            under("What it remembers", {more("--knows <N>", "So many others at most (1000); those that were silent longest are forgotten"), more("--forgets <DAYS>", "Whoever said nothing for so many days on which it ran (90)")}),
                            under("Taking it back", {{"--unset <WORD>", "This is not said any more; more than once"}, {"--off", "It has to do with no other node"}})})}},
                   {"card", {"node.card", {{"agent", "Of this agent; else of this node"}}, {{"--owner", "Of the owner of this node"}}}},
                   {"meet", {"node.meet", {{"file", "The card they gave; `-` to type or pipe it", true}}}},
                   {"add", {"node.add", {{"file", "The card of that node: `luban node card`, there", true}}}},
                   {"join", {"node.join", {{"file", "The card of its owner: `luban node card --owner`, at a node of theirs", true}}, {yes}}},
                   {"end", {"node.end", {{"number", "Of one of this computer's devices that another uses, as `luban node` lists it", true}}}},
                   {"rm", {"node.remove", {{"node", "How its name begins", true}}, {yes}}}}}},
        {"at", {"node.use", {{"node", "What it is called, or how its name begins; with a directory there after `:`, as in study:work/app", true}, {"command", "What luban is to do there, as in `ps`, `attach 3` or `run -- make`", true, true, true}}}},
        {"port", {"node.port", {{"port", "Of which node, as in study:3000", true}, {"here", "The port here; else the same, or a free one where it is taken"}}}},
        {"matter", {"matter.list", {{"matter", "One of them, by how its name begins: all that was said in it"}}, {whose_matters, {"--save <DIRECTORY>", "Of one: write the files that came with it there"}},
                    {{"propose", {"matter.propose", {{"words", "What is to be done", true, true}},
                                  {{"--to <WHO>", "Who is asked; without it, an open task: whoever can does it"}, class_, {"--days <N>", "How long there is for it: 14 where it is not said, 90 at most"}, more("--accepts <N>", "Of an open task: how many are accepted"),
                                   more("--criterion <DIGEST>", "The program that checks the result"),
                                   more("--checked-by <WHO>", "One of those who may be drawn to do it again once it is accepted; more than once"), more("--one-in <N>", "Somebody is drawn once in so many times: 1 is each time (default)"), file, by}}},
                     {"accept", {"matter.accept", {matter}, {by}}}, {"decline", {"matter.decline", {matter, words}, {by}}},
                     {"report", {"matter.report", {matter, words}, {{"--waits-for <WORD>", "It waits: for an answer, a grant, or what the word says"}, by}}},
                     {"deliver", {"matter.deliver", {matter, words}, {file, {"--work <WORK>", "The work of your record that says how it was done"}, by}}},
                     {"close", {"matter.close", {matter, words}, {{"--failed", "It is not what was asked for"}, {"--disputed", "The two of you do not agree whether it is"}, whom, by}}},
                     {"withdraw", {"matter.withdraw", {matter, words}, {whom, by}}},
                     {"say", {"matter.say", {{"who", "An agent here, a name, or your word for them", true}, words},
                              {{"--in <MATTER>", "In that matter"}, more("--hears <CLASS>", "Tell them you want to hear of open tasks about this; more than once, and `none` for no more"), more("--days <N>", "For so many days: 14 where it is not said, 90 at most"), by}}}}}},
        {"task", {"task.list", {}, {class_}}},
        {"work", {"work.list", {{"who", "Whose; else your own"}}, {whose_matters},
                  {{"publish", {"work.publish", {done}, of_a_work}}, {"note", {"work.note", {done}, of_a_work}},
                   {"place", {"work.place", {{"directory", "Of the work; else the one this is in"}}, {by}}},
                   {"redo", {"work.redo", {{"who", "Whose work it is", true}, {"work", "How its name begins", true}},
                             {{"--result <FILE>", "What came of it, as you have it"}, {"--criterion <FILE>", "The one the work names, where it is not here yet"}, {"--attest", "Tell everybody what was found"}, by}}},
                   {"attest", {"work.attest", {{"work", "Its whole name", true}}, {{"--seen", "It was there when this is said"}, {"--vouched", "You answer for it"}, {"--redone <FOUND>", "You did it again by its criterion: pass, fail or unclear"}, by}}}}}},
        {"relation", {"relation.list", {{"who", "One of them"}}, {whose_matters},
                      {{"set", {"relation.set", {{"who", "A name, or your word for them", true}},
                                {{"--called <WORD>", "Your word for them"}, {"--note <TEXT>", "What you make of them"}, {"--times <N>", "How often in thirty days something may be agreed on with them without asking the owner"}, class_,
                                 more("--effect <EFFECT>", "Up to which effect: read, reversible (default), irreversible, external"), more("--why <TEXT>", "What that rests on"), by}}},
                       {"forget", {"relation.forget", {{"who", "A name, or your word for them", true}}, {by}}}}}},
        // computer
        {"me", {"me"}},
        {"notify", {"notify", {{"words", "What they should know, in a line", false, true, true}}}},
        {"notices", {"notices", {}, {{"--all", "Those that were seen as well"}}}},
        {"events", {"events", {}, {{"--wait", "Until there is one that was not told yet"}, {"--since <NUMBER>", "Those after this one"}}}},
        {"services", {"service.list", {}, {}, {{"restart", {"service.restart", {name}}}, {"start", {"service.start"}}}}},
        {"host", {"host.show", {{"command", "What is to be run there, as in `git push`; without one, what is let", false, true, true}}, {},
                  {{"open", {"host.open", {{"what", "A link, or a file to look at", true}}}},
                   {"copy", {"host.copy", {{"text", "What is to be copied there; else what is typed or piped", false, true}}}},
                   {"paste", {"host.paste"}},
                   {"port", {"host.ports", {{"port", "One that something there listens at", true}, {"here", "The port here; else the same"}}}}}}},
        {"link", {"link.list", {}, {}, {{"move", {"link.move", {run, {"link", "Another one; or `none`, as if its cable were out", true}}}}}}},
        {"setup", {"setup", {}, {{"--check", "Say what this system can do, and change nothing"}, {"--language <WORD>", "The language of the help and the answers: en, zh, or auto: the system's"},
                                 {"--spare <WORD>", "Keep a copy of each project there, so that the next branch is made at once: on or off"},
                                 {"--try <WHAT>", "The experiments that are on: move, aflow, or both as in move,aflow; none (default)"},
                                 {"--completion <SHELL>", "Print what that shell reads to complete the words of luban: bash, zsh, fish or powershell"},
                                 {"--undo", "Take back what was prepared, and remove what luban keeps of yours"}, {"-y, --yes", "Without asking"}}}},
    };
    All all {.tree = {.name = "luban", .description = "Starts programs and agents, and keeps track of what runs, for whom, and what it may do",
                      .options = {{"--json", "The answer as JSON, for a program", true}, {"--steps", "The same, with each step before it as a line of its own", true}, {"-h, --help", "This help"}, {"--version", "Which luban this is"}}, .synonyms = kSynonyms},
             .verbs = {}};
    for (const auto& c : categories()) {
        all.tree.groups.push_back(c.is);
        for (const auto& [words, level] : {std::pair{&c.daily, Level::Common}, std::pair{&c.others, Level::More}})
            for (const auto word : *words) {
                auto one = spec_of(all, std::string{word}, commands.find(word)->second);
                one.group = c.is.name, one.level = level;
                all.tree.children.push_back(std::move(one));
            }
    }
    return all;
}

const All& all() {
    static const auto one = made();
    return one;
}

struct {
    spec::CommandSpec        tree;
    std::vector<std::string> tried;
    bool                     made { false };
} as_listed;

bool is_off(std::string_view command) { return std::ranges::contains(kExperiments, command) && !std::ranges::contains(as_listed.tried, command); }

// In the person's language, as the help is.
template <class... A> std::string say(std::string_view text, const A&... a) { return i18n::trf(text, a...); }

std::string names(const std::vector<std::string>& near) {
    return near.empty() ? "" : std::format("; {}?", near | std::views::take(3) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
}

// The commands that may be meant by a word that is none.
std::vector<std::string> meant(std::string_view word) {
    std::vector<std::string> out;
    for (const auto& [other, ours] : all().tree.synonyms)
        if (other == word && !is_off(ours)) out.push_back(ours);
    for (auto& near : spec::suggest(listed(), listed(), word) | std::views::take(3))
        if (!std::ranges::contains(out, near)) out.push_back(std::move(near));
    return out;
}

}  // namespace

const spec::CommandSpec& tree() { return all().tree; }

void list_with(std::vector<std::string> tried) {
    as_listed.tried = std::move(tried);
    as_listed.tree  = tree();
    as_listed.made  = true;
    std::erase_if(as_listed.tree.children, [](const auto& c) { return is_off(c.name); });
}
const spec::CommandSpec& listed() {
    if (!as_listed.made) list_with({});
    return as_listed.tree;
}
std::optional<std::string> turned_on_by(std::string_view command) { return is_off(command) ? std::optional{turns_on(as_listed.tried, command)} : std::nullopt; }

const spec::CommandSpec* found(std::string_view words) {
    if (!all().verbs.contains(words)) return nullptr;
    const auto parts = words | std::views::split(' ') | std::views::transform([](auto part) { return std::string_view{part}; }) | std::ranges::to<std::vector<std::string_view>>();
    return spec::find_in(tree(), parts);
}

bool is_for_a_program(std::string_view option) { return option == "--json" || option == "--steps"; }

bool is_command(std::string_view word) { return !word.contains(' ') && found(word) != nullptr; }

bool takes_a_value(std::string_view command, std::string_view option) {
    const auto* is = found(command);
    return is && std::ranges::any_of(is->options, [&](const auto& o) { return o.syntax.contains('<') && std::ranges::contains(spec::option_aliases(o), option); });
}

bool Typed::has(std::string_view name) const { return std::ranges::contains(options | std::views::keys, name); }
std::optional<std::string> Typed::value(std::string_view name) const {
    for (const auto& [n, v] : options)
        if (n == name) return v;
    return std::nullopt;
}

std::vector<std::string> Typed::values(std::string_view name) const {
    return options | std::views::filter([&](const auto& o) { return o.first == name; }) | std::views::values | std::ranges::to<std::vector>();
}

std::vector<std::string> Typed::again() const {
    std::vector<std::string> out {command};
    for (const auto& [option, value] : options) {
        out.push_back(option);
        if (!value.empty()) out.push_back(value);
    }
    out.append_range(words);
    return out;
}
std::string_view Typed::verb() const {
    const auto it = all().verbs.find(command);
    return it == all().verbs.end() ? std::string_view{} : std::string_view{it->second};
}

std::expected<Typed, Misread> read_line(std::span<const std::string> words) {
    Typed out;
    if (!words.empty() && words.front().starts_with('-')) return std::unexpected(Misread{say("`luban` has no option {}", words.front()), {}});
    const auto* command = words.empty() ? nullptr : found(words.front());
    if (!command) return std::unexpected(Misread{say("there is no `luban {}`", words.empty() ? std::string{} : words.front()), {}, words.empty() ? std::vector<std::string>{} : meant(words.front())});
    out.command = command->name;
    std::size_t i = 1;
    if (!command->children.empty() && i < words.size() && !words[i].starts_with('-')) {
        const auto child = std::ranges::find(command->children, words[i], &spec::CommandSpec::name);
        const bool its   = child == command->children.end() && !command->arguments.empty();    // a word of its own, and no command beneath it
        if (child == command->children.end() && !its)
            return std::unexpected(Misread{say("there is no `luban {} {}`, but {}", command->name, words[i], command->children | std::views::transform(&spec::CommandSpec::name) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()), out.command});
        if (!its) {
            command = &*child;
            out.command += " " + command->name;
            ++i;
        }
    }
    const auto misread  = [&](std::string what) { return std::unexpected(Misread{std::move(what), out.command}); };
    const auto trailing = std::ranges::find_if(command->arguments, &spec::ArgSpec::trailing);
    const auto before   = static_cast<std::size_t>(trailing - command->arguments.begin());    // words that are not the program's
    const bool begins   = trailing != command->arguments.end();
    auto known = command->options;
    known.append_range(tree().options | std::views::filter([](const spec::OptionSpec& o) { return o.syntax != "--version"; }));    // luban's own
    for (; i < words.size(); ++i) {
        std::string word = words[i];
        if (word == "--") {
            out.words.insert(out.words.end(), words.begin() + static_cast<std::ptrdiff_t>(i) + 1, words.end());
            break;
        }
        if (word.size() < 2 || word.front() != '-') {
            if (begins && out.words.size() >= before) {
                out.words.insert(out.words.end(), words.begin() + static_cast<std::ptrdiff_t>(i), words.end());
                break;
            }
            out.words.push_back(std::move(word));
            continue;
        }
        std::optional<std::string> given;
        if (const auto equals = word.find('='); word.starts_with("--") && equals != word.npos) {
            given = word.substr(equals + 1);
            word.resize(equals);
        }
        const auto option = std::ranges::find_if(known, [&](const auto& o) { return std::ranges::contains(spec::option_aliases(o), word); });
        if (option == known.end()) return misread(say("`luban {}` has no option {}{}", out.command, word, names(spec::suggest(tree(), *command, word))));
        const auto name  = std::string{spec::option_aliases(*option).back()};
        const bool takes = option->syntax.contains('<');
        if (!takes && given) return misread(say("{} takes no value", word));
        if (takes && !given) {
            if (++i == words.size()) return misread(say("{} needs a value", word));
            given = words[i];
        }
        out.options.emplace_back(name, given.value_or(""));
    }
    const auto least = static_cast<std::size_t>(std::ranges::count_if(command->arguments, &spec::ArgSpec::required));
    if (out.words.size() < least) return misread(say("`luban {}` needs a word more: {}", out.command, i18n::tr(command->arguments[out.words.size()].description)));
    if (std::ranges::none_of(command->arguments, &spec::ArgSpec::variadic) && out.words.size() > command->arguments.size())
        return misread(say("`luban {}` does not know what `{}` is for", out.command, out.words[command->arguments.size()]));
    return out;
}

std::vector<openas::Verb> described() {
    std::vector<openas::Verb> out;
    const auto one = [&](this auto&& self, const spec::CommandSpec& c, const std::string& above) -> void {
        const auto  words = above.empty() ? c.name : std::format("{} {}", above, c.name);
        const auto& does  = verb(all().verbs.at(words));
        openas::Verb v {.name = std::string{does.name}, .summary = std::string{does.does}, .effect = does.effect};
        for (const auto& a : c.arguments) v.arguments.push_back({a.name, a.description, a.required, a.variadic, false});
        for (const auto& o : c.options) {
            const auto name = std::string{spec::option_aliases(o).back()};
            v.options.push_back({name, o.description, false, o.description.contains("more than once"), !o.syntax.contains('<')});
            if (name == "--yes") v.answers.push_back(name);
        }
        out.push_back(std::move(v));
        for (const auto& child : c.children) self(child, words);
    };
    for (const auto& c : tree().children) one(c, {});
    // `run --beside` is judged as a verb of its own, and is described as one, with what `run` takes.
    const auto& does   = verb("run.beside");
    auto        beside = *std::ranges::find(out, "run.start", &openas::Verb::name);
    beside.name = does.name, beside.summary = does.does, beside.effect = does.effect;
    std::erase_if(beside.options, [](const openas::Param& p) { return p.name == "--beside"; });
    out.push_back(std::move(beside));
    return out;
}

std::string command_of(std::string_view name) {
    if (name == "run.beside") return "run --beside";
    const auto it = std::ranges::find(all().verbs, name, &std::pair<const std::string, std::string>::second);
    return it == all().verbs.end() ? std::string{} : it->first;
}

std::string declared_for_flows() {
    auto those = described();
    std::erase_if(those, [](const openas::Verb& v) { return !for_a_flow(verb(v.name)); });
    for (auto& v : those) {
        const auto it = std::ranges::find(kGiven, std::string_view{v.name}, &std::pair<std::string_view, std::string_view>::first);
        if (it != std::end(kGiven)) v.result = it->second;
    }
    return openas::aflow::declaration(those, kTypes);
}

Json description() {
    const auto param = [](const openas::Param& p) {
        Json one {{"name", p.name}, {"description", p.description}};
        if (p.required) one["required"] = true;
        if (p.repeated) one["repeated"] = true;
        if (p.flag) one["flag"] = true;
        return one;
    };
    const auto params = [&](const std::vector<openas::Param>& those) {
        Json out = Json::array();
        for (const auto& p : those) out.push_back(param(p));
        return out;
    };
    Json verbs = Json::array();
    for (const auto& v : described()) {
        if (is_off(command_of(v.name))) continue;
        Json one {{"name", v.name}, {"summary", v.summary}, {"effect", openas::name(v.effect)}, {"command", "luban " + command_of(v.name)}, {"arguments", params(v.arguments)}, {"options", params(v.options)}};
        if (verb(v.name).owners) one["owner"] = true;
        if (!v.answers.empty()) one["answers"] = v.answers;
        if (const auto words = command_of(v.name); const auto* is = found(words)) {
            const auto* above = found(words.substr(0, words.find(' ')));
            one["category"] = above->group;
            for (const auto& e : is->examples) one["examples"].push_back({{"command", e.command}, {"purpose", e.purpose}});
        }
        verbs.push_back(std::move(one));
    }
    Json groups = Json::array();
    for (const auto& g : tree().groups) groups.push_back({{"name", g.name}, {"heading", g.heading}, {"description", g.description}});
    Json options = Json::array();    // of luban itself: before any command, or behind it
    for (const auto& o : tree().options) options.push_back({{"name", std::string{spec::option_aliases(o).back()}}, {"description", o.description}, {"flag", true}});
    return Json{{"openas", openas::version}, {"client", "luban"}, {"options", std::move(options)}, {"categories", std::move(groups)}, {"verbs", std::move(verbs)}};
}

}  // namespace luban
