// luban.cli.command_tree: the commands of luban, declared once: the help a person reads, the description a program reads
// (openas 4 and 6.5) and what a command line may hold all come from here; what each does to the world comes from
// luban.authority.verbs.
export module luban.cli.command_tree;

import std;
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
    bool                       json() const { return has("--json"); }
    std::string_view           verb() const;    // which verb it is, `system.new`
    std::vector<std::string>   again() const;   // the words again, options before the rest
};
// The words after the program's name, or why they do not read and of which command. Options stand before the word where
// a program begins, and anywhere where none does.
struct Misread {
    std::string what, command;
};
std::expected<Typed, Misread> read_line(std::span<const std::string> words);

std::string help(const Typed* of, bool whole);
// Each command as openas describes a verb, and the object it has for all of them.
std::vector<openas::Verb> described();
Json                      description();

}  // namespace luban

module :private;

import luban.climodel;
import luban.authority.verbs;

namespace luban {

namespace {

namespace spec = luban::climodel::spec;
using spec::Level;

// What a command does is said by its verb.
struct Command {
    std::string                    verb;
    std::vector<spec::ArgSpec>     arguments {};
    std::vector<spec::OptionSpec>  options {};
    Level                          level { Level::Common };
    std::vector<std::pair<std::string, Command>> children {};
};

// The commands, and which verb each is, by its words.
struct All {
    spec::CommandSpec                               tree;
    std::map<std::string, std::string, std::less<>> verbs;
};

spec::CommandSpec spec_of(All& all, const std::string& name, const Command& c, const std::string& above = {}) {
    const auto words = above.empty() ? name : std::format("{} {}", above, name);
    const auto& does = verb(c.verb);
    all.verbs[words] = c.verb;
    spec::CommandSpec out {.name = name, .description = std::string{does.does}, .arguments = c.arguments, .options = c.options, .level = c.level, .effect = std::string{openas::name(does.effect)}};
    for (const auto& [child, what] : c.children) out.children.push_back(spec_of(all, child, what, words));
    return out;
}

All made() {
    const spec::ArgSpec run {"run", "Its number", true}, question {"question", "Its number", true}, name {"name", "Its name", true},
        body {"program", "The program that is its body, and its arguments", false, true, true};
    const auto more = [](std::string syntax, std::string does) { return spec::OptionSpec{std::move(syntax), std::move(does), false, Level::More}; };
    const spec::OptionSpec whose {"--agent <NAME>", "What that agent knows, and not whoever asks"}, whose_matters {"--agent <NAME>", "Of that agent, and not of whoever asks"};
    const std::vector<spec::OptionSpec> of_an_agent {
        {"--purpose <TEXT>", "What it is for, as it is told"}, {"--in <ENVIRONMENT>", "Where it runs: branch, confined, or one you have written"},
        {"--when <WHEN>", "asked (default), or always: it is there whenever luban is"}, {"--tick <TIME>", "It looks around after so long without an event, as in 30m; or never"},
        more("--wake <EVENT>", "What brings it back, or starts it: message, \"run failed\", \"every 30m\"; more than once"),
        more("--limit <N/day>", "How often that may be, as in 40/day (default)"), more("--idle <TIME>", "It sleeps after so long with nothing in hand, as in 10m"),
        more("--standby <NODE>", "Another node of yours that can go on with it: it is sent there after each step; or none"), more("--lease <TIME>", "It goes on there by itself, where the two do not reach each other for so long, as in 10m; or none")};
    // Of what is agreed on with others: in which matter, what is said, and for whom.
    const spec::ArgSpec matter {"matter", "How its name begins, as `luban matter` lists it", true}, words {"words", "What is said with it", false, true};
    const spec::OptionSpec by {"--agent <NAME>", "An agent of yours says it, and not you"}, class_ {"--about <CLASS>", "What it is about, from the general to the special: code.c++.fix"},
        file {"--file <FILE>", "A file that goes with it; more than once"}, whom {"--to <WHO>", "Of an open task: to which of those who took it"};
    const std::vector<spec::OptionSpec> of_a_work {
        class_, {"--outcome <WORD>", "completed (default), failed, withdrawn or disputed"}, {"--result <FILE>", "What came of it: a file, or its digest"},
        {"--criterion <FILE>", "The program that finds whether it holds: a file, or its digest"}, more("--with <JSON>", "What the criterion is given"), more("--environment <DIGEST>", "What it was made in"),
        more("--matter <MATTER>", "It is what was asked for there"), more("--uses <WORK>", "It rests on that work of another; more than once"), by};
    const std::vector<std::pair<std::string, Command>> commands {
        {"me", {"me"}},
        {"run", {"run.start", {{"program", "The program and its arguments", false, true, true}},
                 {{"--branch", "On a branch of the project it starts in, which stays as it is"},
                  {"--agent", "It is an agent: a new one, called after the program, on a branch"},
                  {"--as <NAME>", "It is this agent; without a program, the one that is its body"},
                  {"--detach", "It goes on by itself, without this terminal"},
                  {"--temp", "What it writes goes with it: its branch, and what it changed of a system"},
                  more("--in <ENVIRONMENT>", "direct, branch, confined, a system, one you have written, or the number of a run"),
                  more("--hide-secrets-in <PATH>", "On a branch: a file or directory whose secrets it is given as marks, and has back when its changes are taken; more than once"),
                  more("--memory <SIZE>", "What it may use at most, as in 8G"),
                  more("--time <TIME>", "How long it may take at most, as in 30m"),
                  more("--link <LINK>", "Its machine is on that network with others; as `home:build`, and is called build there"),
                  more("--from <FILE>", "What the options say, from a file"),
                  more("--beside", "In a run: beside it and not within it, which its owner is asked for"),
                  more("--may <GRANT>", "What it may do of what you may: <effect>[@<verb>,...][#<place>,...]"),
                  more("--explain", "Say what would run and what decided it, and run nothing")}}},
        {"enter", {"system.enter", {{"system", "Its name, as `luban ls` has it", true}},
                   {{"--temp", "What is written there goes when it is left"}, more("--memory <SIZE>", "What it may use at most, as in 8G"), more("--time <TIME>", "How long it may take at most, as in 30m")}}},
        {"new", {"system.new", {{"name", "What it is called from then on", true}},
                 {{"--edition <NAME>", "One of luban's own: core (default), tiny, nano, desktop"},
                  {"--desktop <NAME>", "With this desktop"},
                  {"--user <NAME>", "With a user of that name; a run needs none"},
                  {"--dry-run", "Say what it would be made of, and make nothing"},
                  {"-y, --yes", "Agree to what is not luban's own, without being asked"},
                  more("--xpkg <PACKAGE>", "Made from this system of any index, or with this package in it: more than once"),
                  more("--password-stdin", "The user's password is the first line of the input"),
                  more("--no-password", "The user logs in without one, and `sudo` asks for none")}}},
        {"ls", {"system.list", {{"part", "Those with this in their name"}}}},
        {"status", {"system.show", {{"system", "Its name; without one, how luban and xlings are here"}}, {{"--check", "And try whether something runs in it"}}}},
        {"upgrade", {"system.upgrade", {{"system", "Its name", true}}, {{"--dry-run", "Say what would move, and move nothing"}, more("--to <VERSION>", "To this version, or to the package it is made from afterwards")}}},
        {"rm", {"system.remove", {{"system", "Its name", true}}, {{"-y, --yes", "Without asking"}}}},
        {"search", {"system.search", {{"word", "What it is about, or a part of its name"}}, {{"--systems", "Only those"}, {"--desktops", "Only those"}}, Level::More}},
        {"history", {"system.history", {{"system", "Its name", true}}, {}, Level::More}},
        {"rollback", {"system.rollback", {{"system", "Its name", true}}, {{"--to <NUMBER>", "To this generation; else to the one before"}}, Level::More}},
        {"config", {"system.config", {{"system", "Its name", true}}, {{"--write", "Write what holds now into a file of yours, where there is none"}}, Level::More}},
        {"export", {"system.export", {{"system", "Its name", true}, {"file", "By its ending: .luban for `luban import`; .tar, .tar.gz or a directory/ for others; .img, .qcow2, .iso or .ext4 to start from", true}},
                    {{"--kernel <FILE>", "What a computer starts it with, where the system has none"}, {"--size <SIZE>", "Of its files on a disk, as in 8G"}}, Level::More}},
        {"import", {"system.import", {{"file", "That `luban export` wrote", true}}, {{"--name <NAME>", "The name it has here; else the one it had"}, {"-y, --yes", "Trust its programs, without being asked"}}, Level::More}},
        {"write", {"system.write", {{"image", "`box.img` or `box.iso`; or the name of a system", true}, {"device", "A whole drive, /dev/sdb: all that is on it is lost", true}},
                   {{"--kernel <FILE>", "Of a system: what a computer starts it with, where it has none"}, {"--size <SIZE>", "Of a system: of its files, as in 8G"}, {"--serial <SERIAL>", "The drive's, with --yes: that it is this one"}, {"-y, --yes", "Without asking, where --serial says which drive is meant"}}, Level::More}},
        {"ps", {"run.list", {}, {{"--all", "What has ended too"}}}},
        {"show", {"run.show", {{"what", "12, agent/<name>, service/<name>, skill/<name> or environment/<name>", true}}}},
        {"stop", {"run.stop", {{"run", "Its number; or the name of a system, for all that runs there", false}}, {{"--now", "Without asking first"}, {"--all", "Everything that runs"}}}},
        {"pause", {"run.pause", {run}, {}, Level::More}},
        {"resume", {"run.resume", {run}, {}, Level::More}},
        {"sleep", {"run.sleep", {run}, {}, Level::More}},
        {"wake", {"run.wake", {run}, {}, Level::More}},
        {"renew", {"run.renew", {run}, {}, Level::More}},
        {"attach", {"run.attach", {run}}},
        {"windows", {"run.windows", {run, {"act", "see <file>, click <x> <y>, type <text>, press Ctrl+S, scroll <x> <y> <right> <down>, resize <width> <height>, copy <text>, paste, close, choose <file>; none lists them", false, true, true}},
                     {{"--window <NUMBER>", "Which of them; else the one that came last"}, {"--button <NAME>", "left (default), right or middle"}, {"--times <NUMBER>", "2 for a double click"}}, Level::More}},
        {"diff", {"run.diff", {run}, {{"--names", "The files without their text"}}}},
        {"take", {"run.take", {run},
                  {{"--yes", "Without asking"}, {"--undo", "What was taken goes back, and what was changed since stays"},
                   more("--mine", "Where both sides changed the same, as it is here"), more("--theirs", "... as the run has it"),
                   more("--files", "The files alone, and not the commits"), more("--ignored", "Also files git ignores"), more("--marks", "Also commits that hold marks in place of secrets")}}},
        {"drop", {"run.drop", {run}, {{"--yes", "Without asking"}}}},
        {"may", {"may.list", {{"question", "One of them, by its number; at another node of yours as in `study:12`"}}, {{"--wait", "Until it is answered"}, {"--here", "Not those that wait at your other nodes"}}}},
        {"allow", {"may.allow", {question}, {{"--for <TIME>", "As often as it is needed for so long, as in 2h"}, {"--always", "Until it is taken back with luban deny"}}}},
        {"deny", {"may.deny", {question}}},
        {"admin", {"agent.admin"}},
        {"agent", {"agent.list", {}, {}, Level::Common,
                   {{"new", {"agent.new", {name, body}, of_an_agent}}, {"set", {"agent.set", {name, body}, of_an_agent}},
                    {"tell", {"agent.tell", {name, {"words", "What is said to it", false, true, true}}}},
                    {"history", {"agent.history", {name}}},
                    {"fork", {"agent.fork", {name, {"new", "The name of the other one", true}, body},
                              {{"--about <WORDS>", "What is passed on of what it knows and can do: what is about these, more than once"}, {"--all", "All of it, but for what is private"}, {"--purpose <TEXT>", "What the other one is for; else the same"}}}},
                    {"keys", {"agent.keys", {name}, {{"--take-out", "Its next key, to be kept elsewhere: nobody here can give it another key then"}, {"--bring <FILE>", "That key comes back"}}}},
                    {"rekey", {"agent.rekey", {name}}},
                    {"export", {"agent.export", {name, {"directory", "An empty one, or none yet", true}}, {{"--with-key", "With its next key: where it is brought it speaks as the one others know, and here no more"}}}},
                    {"import", {"agent.import", {{"directory", "That was given", true}}, {{"--as <NAME>", "The name it has here; else the one it had"}}}},
                    {"takeover", {"agent.takeover", {{"name", "Its name; without one, those that can go on here"}}, {{"--as <NAME>", "The name it has here; else the one it had"}}}},
                    {"receive", {"agent.standby", {}, {}, Level::More}},
                    {"rm", {"agent.remove", {name}, {{"--yes", "Without asking"}}}}}}},
        {"matter", {"matter.list", {{"matter", "One of them, by how its name begins: all that was said in it"}},
                    {whose_matters, {"--save <DIRECTORY>", "Of one: the files that came with it go there"}}, Level::More,
                    {{"say", {"matter.say", {{"who", "An agent here, a name, or your word for them", true}, words}, {{"--in <MATTER>", "In that matter"}, more("--hears <CLASS>", "Tell them that you want to hear of open tasks about this; more than once, and `none` for no more"), {"--days <N>", "So long you want to: 14 where it is not said, 90 at most"}, by}}},
                     {"propose", {"matter.propose", {{"words", "What is to be done", true, true}},
                                  {{"--to <WHO>", "Whom it is asked of; else it is an open task, and whoever can does it"}, class_, {"--days <N>", "How long there is for it: 14 where it is not said, 90 at most"}, more("--accepts <N>", "Of an open task: how many are taken"),
                                   more("--criterion <DIGEST>", "The program that finds whether it holds"),
                                   more("--checked-by <WHO>", "One of those among whom is drawn who does it again, once it is accepted; more than once"), more("--one-in <N>", "So seldom somebody is drawn at all: 1 is each time (default)"), file, by}}},
                     {"accept", {"matter.accept", {matter}, {by}}}, {"decline", {"matter.decline", {matter, words}, {by}}},
                     {"report", {"matter.report", {matter, words}, {{"--waits-for <WORD>", "It waits: for an answer, a grant, or what the word says"}, by}}},
                     {"deliver", {"matter.deliver", {matter, words}, {file, {"--work <WORK>", "The work of your record that says how it was done"}, by}}},
                     {"close", {"matter.close", {matter, words}, {{"--failed", "It is not what was asked for"}, {"--disputed", "It is said to be, and is not"}, whom, by}}},
                     {"withdraw", {"matter.withdraw", {matter, words}, {whom, by}}}}}},
        {"task", {"task.list", {}, {class_}, Level::More}},
        {"work", {"work.list", {{"who", "Of whom; else your own"}}, {whose_matters}, Level::More,
                  {{"publish", {"work.publish", {{"words", "What was done", true, true}}, of_a_work}}, {"note", {"work.note", {{"words", "What was done", true, true}}, of_a_work}},
                   {"place", {"work.place", {{"directory", "Of the work; else the one this is in"}}, {by}}},
                   {"redo", {"work.redo", {{"who", "Whose work it is", true}, {"work", "How its name begins", true}},
                             {{"--result <FILE>", "What came of it, as you have it"}, {"--criterion <FILE>", "The one the work names, where it is none of those that are here"}, {"--attest", "Say to everybody what was found"}, by}}},
                   {"attest", {"work.attest", {{"work", "Its name, whole", true}}, {{"--seen", "It was there when this is said"}, {"--vouched", "You answer for it"}, {"--redone <FOUND>", "You did it again by its criterion: pass, fail or unclear"}, by}}}}}},
        {"relation", {"relation.list", {{"who", "One of them"}}, {whose_matters}, Level::More,
                      {{"set", {"relation.set", {{"who", "A name, or your word for them", true}},
                                {{"--called <WORD>", "Your word for them"}, {"--note <TEXT>", "What you make of them"}, {"--times <N>", "How often in thirty days you agree with them without being asked"}, class_,
                                 more("--effect <EFFECT>", "Up to what: read, reversible (default), irreversible, external"), more("--why <TEXT>", "What that rests on"), by}}},
                       {"forget", {"relation.forget", {{"who", "A name, or your word for them", true}}, {by}}}}}},
        {"at", {"node.use", {{"node", "Which: what it is called, or how its name begins; and with `:` a directory there, as in `study:work/app`", true}, {"command", "What luban is to do there, as `ps`, `attach 3` or `run -- make`", true, true, true}}, {}, Level::More}},
        {"port", {"node.port", {{"port", "Of which node, as in `study:3000`", true}, {"here", "The port here; else the same, or another where it is taken"}}, {}, Level::More}},
        {"node", {"node.show", {}, {}, Level::More,
                  {{"set", {"node.set", {},
                            {{"--called <NAME>", "What others are told it is called"}, {"--listen <ADDRESS>", "Others come in there, as in 0.0.0.0:7411"}, {"--at <ADDRESS>", "Where it is found, as in home.example.org:7411; more than once"},
                             {"--inbox <NODE>", "A node that takes letters for those here while this one is away; more than once"}, more("--takes <WHOSE>", "Whose letters it keeps for them: none, domain, related, known (default)"),
                             more("--relays <WHOM>", "Whom it joins to one another: none, domain (default), related"), more("--lets <WHOM>", "Who may do here what you may, from their node: none (default), domain: your own others, by `luban at`"),
                             more("--link <yes|no>", "It finds the owner's nodes on the same network"),
                             more("--introduce <yes|no>", "It is told of to whoever asks for it by name"),
                             more("--knows <N>", "So many others at most (1000); those that were silent longest are forgotten"), more("--forgets <DAYS>", "After so many days without a word, of those in which it was there (90)"), {"--unset <WORD>", "That is not said any more; more than once"}, {"--off", "It has to do with nobody else"}}}},
                   {"card", {"node.card", {{"agent", "Of this agent; else of this node"}}, {{"--owner", "Of whoever's node this is"}}}},
                   {"meet", {"node.meet", {{"file", "The card they gave; `-`: as it is typed or piped", true}}}},
                   {"pair", {"node.pair", {{"with", "Where the other is not found by itself: the line it shows, or its address"}},
                             {{"--called <NAME>", "What this computer is called from then on"}, {"--apart", "The other may not do here what you may; said at both, neither may"}, {"-y, --yes", "Of a line that you carried: without asking. Digits are compared by a person"}}}},
                   {"add", {"node.add", {{"file", "The card of that node: `luban node card`, there", true}}}},
                   {"join", {"node.join", {{"file", "The card of its owner: `luban node card --owner`, at a node of theirs", true}}, {{"--yes", "Without asking"}}}},
                   {"rm", {"node.remove", {{"node", "How its name begins", true}}, {{"--yes", "Without asking"}}}}}}},
        {"notify", {"notify", {{"words", "What they should know, in a line", false, true, true}}}},
        {"notices", {"notices", {}, {{"--all", "Those that were seen as well"}}, Level::More}},
        {"events", {"events", {}, {{"--wait", "Until there is one that was not told yet"}, {"--since <NUMBER>", "Those after this one"}}, Level::More}},
        {"recall", {"memory.recall", {{"words", "What it is about", false, true}}, {{"--cases", "What was met, and what was done about it"}, whose}, Level::More}},
        {"remember", {"memory.remember", {{"what", "What to do, in a line", false, true}},
                      {{"--about <WORD>", "What it is about: a verb, a place, a problem's print; more than once"}, {"--why <TEXT>", "What it rests on"}, {"--shared", "For every agent here"}, {"--private", "Never passed on with a fork"},
                       {"--useful <NUMBER>", "That one helped"}, {"--wrong <NUMBER>", "That one did not"}}, Level::More}},
        {"forget", {"memory.forget", {{"number", "Its number", true}}, {{"--shared", "It is of what all share"}, whose}, Level::More}},
        {"skill", {"skill.list", {}, {{"--for <PRINT>", "That solve this problem"}}, Level::More,
                   {{"new", {"skill.new", {name},
                             {{"--description <TEXT>", "When to use it, in a line"}, {"--how <FILE>", "What SKILL.md says"}, {"--run <FILE>", "The program that does it"},
                              {"--check <FILE>", "The program that proves it: 0 where it works"}, {"--about <FILE>", "Its skill.toml"}, {"--replace", "The one of that name"}}}},
                    {"check", {"skill.check", {name}}},
                    {"run", {"skill.run", {name, {"arguments", "Its own", false, true, true}}}},
                    {"share", {"skill.share", {name}, {{"--replace", "The one of that name"}}}},
                    {"reflex", {"skill.reflex", {name}, {{"--off", "No longer"}}}},
                    {"rm", {"skill.remove", {name}, {{"--shared", "The system's"}}}}}}},
        {"sessions", {"sessions", {{"file", "One of them, whose end is shown"}}, {}, Level::More}},
        {"services", {"service.list", {}, {}, Level::More, {{"restart", {"service.restart", {name}}}, {"start", {"service.start", {}}}}}},
        {"link", {"link.list", {}, {}, Level::More,
                  {{"move", {"link.move", {run, {"link", "Another one, or `none`: as where its cable is out", true}}}}}}},
        {"setup", {"setup", {}, {{"--check", "Only say it"}, {"--undo", "Take back what was prepared, and remove what luban keeps of yours"}, {"-y, --yes", "Without asking"}}, Level::More}},
    };
    All all {.tree = {.name = "luban", .description = "Programs and agents: what runs, for whom, and what it may do",
                      .options = {{"--json", "Machine-readable output", true}, {"-h, --help", "This help"}, {"--version", "Which luban this is"}}},
             .verbs = {}};
    for (const auto& [word, command] : commands) all.tree.children.push_back(spec_of(all, word, command));
    return all;
}

const All& all() {
    static const auto one = made();
    return one;
}

const spec::CommandSpec& tree() { return all().tree; }

// By the words of a command, as they are written.
const spec::CommandSpec* found(std::string_view words) {
    if (!all().verbs.contains(words)) return nullptr;
    const auto parts = words | std::views::split(' ') | std::views::transform([](auto part) { return std::string_view{part}; }) | std::ranges::to<std::vector<std::string_view>>();
    return spec::find_in(tree(), parts);
}

std::string names(const std::vector<std::string>& near) {
    return near.empty() ? "" : std::format("; {}?", near | std::views::take(3) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>());
}

}  // namespace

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
    const auto* command = words.empty() ? nullptr : found(words.front());
    if (!command) return std::unexpected(Misread{std::format("there is no `luban {}`{}", words.empty() ? "" : words.front(), names(words.empty() ? std::vector<std::string>{} : spec::suggest(tree(), tree(), words.front()))), {}});
    out.command = command->name;
    std::size_t i = 1;
    if (!command->children.empty() && i < words.size() && !words[i].starts_with('-')) {
        const auto child = std::ranges::find(command->children, words[i], &spec::CommandSpec::name);
        const bool its   = child == command->children.end() && !command->arguments.empty();    // a word of its own, and no command beneath it
        if (child == command->children.end() && !its)
            return std::unexpected(Misread{std::format("there is no `luban {} {}`, but {}", command->name, words[i], command->children | std::views::transform(&spec::CommandSpec::name) | std::views::join_with(std::string_view{", "}) | std::ranges::to<std::string>()), out.command});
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
        if (option == known.end()) return misread(std::format("`luban {}` has no option {}{}", out.command, word, names(spec::suggest(tree(), *command, word))));
        const auto name  = std::string{spec::option_aliases(*option).back()};
        const bool takes = option->syntax.contains('<');
        if (!takes && given) return misread(std::format("{} takes no value", word));
        if (takes && !given) {
            if (++i == words.size()) return misread(std::format("{} needs a value", word));
            given = words[i];
        }
        out.options.emplace_back(name, given.value_or(""));
    }
    if (out.has("--help")) return out;
    const auto least = static_cast<std::size_t>(std::ranges::count_if(command->arguments, &spec::ArgSpec::required));
    if (out.words.size() < least) return misread(std::format("`luban {}` needs a word more: {}", out.command, command->arguments[out.words.size()].description));
    if (std::ranges::none_of(command->arguments, &spec::ArgSpec::variadic) && out.words.size() > command->arguments.size())
        return misread(std::format("`luban {}` does not know what `{}` is for", out.command, out.words[command->arguments.size()]));
    return out;
}

std::string help(const Typed* of, bool whole) {
    const auto* command = of ? found(of->command) : &tree();
    return spec::render_help(tree(), *command, of ? "luban " + of->command : "luban", of || whole ? Level::Expert : Level::Common);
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
    std::map<std::string, std::string> command_of;
    for (const auto& [words, name] : all().verbs) command_of[name] = words;
    command_of["run.beside"] = "run --beside";
    Json verbs = Json::array();
    for (const auto& v : described()) {
        Json one {{"name", v.name}, {"summary", v.summary}, {"effect", openas::name(v.effect)}, {"command", "luban " + command_of.at(v.name)}, {"arguments", params(v.arguments)}, {"options", params(v.options)}};
        if (verb(v.name).owners) one["owner"] = true;
        if (!v.answers.empty()) one["answers"] = v.answers;
        verbs.push_back(std::move(one));
    }
    return Json{{"openas", openas::version}, {"client", "luban"}, {"verbs", std::move(verbs)}};
}

}  // namespace luban
