# 91 — Architecture

**English** | [简体中文](zh/91-architecture.md)

For developers: how Luban is put together. It is four programs over the modules they share, and the one place where subsystems that
do not know each other are joined. The idea it is built on: whatever is started is a **run**, a program in an environment
for somebody, and there is one place that knows all runs and decides who may what.

## The problem

- A kernel knows processes. It does not know that forty of them are one piece of work, what that work was to reach, or that
  its changes are wanted only once somebody has looked.
- An agent is a program that decides by itself what to start next. What it may do has to be held by something it does not
  control, and what it says of itself proves nothing.
- Linux, macOS and Windows differ in what they can hold. One model has to say on each what is held and what is not.

## The model

| Word | Is |
|---|---|
| run | a program, the environment it is in and whoever asked; with a number, a state and an end. A run asked for in a run is beneath it |
| environment | data: what is there, how strong the boundary is, what becomes of changes ([opensubos](https://github.com/openlifa/opensubos)) |
| carrier | what a run has at a moment to go on: a supervisor with its program. It comes and goes, counted by the run's *term*; a run without one is asleep |
| branch | the project's files as the run has them; what changed waits until it is taken or dropped |
| actor | who asks: a person, an agent, a program, and for whom ([openas](https://github.com/openlifa/openas)) |
| owner, admin | who has the last word; who looks after the system from day to day |
| service | a program of luban's own that answers on the bus, started when it is asked for |

## Parts

```
 apps/        luban             luban-init          luban-service <name>        luban-agent
              command, and      first program;      bus, runs, versions,        the service agents
              supervisor        starts services     network, windows,
                                                    nodes, plugins
 ─────────────────────────────────────────────────────────────────────────────────────────────
 modules/     image  systems  changes  supervisor  machine  provision              do something
              secrets  ipc  standby  windows  lending
              environment  authority  run  runner  tradeoff  home                  data and rules
 ─────────────────────────────────────────────────────────────────────────────────────────────
 joined       subos    xfs    mvm with ohal's devices    agentsys    osal    oself, oanet, oferry
 ─────────────────────────────────────────────────────────────────────────────────────────────
 below        openkal: what a program asks of a kernel          Linux, macOS, Windows
```

Every program is an ok image: the same bytes on every system. Each module depends only on those named before it here:

| Module | What it is about |
|---|---|
| `home` | luban's own: the directory of each person, its programs, its services, the files a person writes |
| `tradeoff` | what has two sides here: what each choice gives, what it costs, and what is chosen. Each is declared by whoever owns it ([10](10-runs.md#trade-offs)) |
| `runner` | what a file is (a format), and what starts it here (a runner) |
| `run` | a run as it is written down: its record, the table of all, what happened, what it uses |
| `authority` | what can be asked of luban (a verb on a place), and who may ask it |
| `environment` | what environment a run is to have: from what is asked, defined and known |
| `ipc` | how the programs speak: questions, the handles beside them, streams, terminals |
| `windows` | the windows of a run upon a person's desktop, here or on another device |
| `lending` | the sound, the screen and what is typed of one computer, for a run at another |
| `secrets` | keys and passwords taken out of text, and put back |
| `standby` | an agent that another node of its owner's can go on with |
| `provision` | that environment as a run is given it: its directories, its network, its variables |
| `machine` | a run in a machine of its own |
| `supervisor` | holds one run from its start to its end |
| `changes` | what a run changed: looked at, taken, taken back, dropped |
| `systems` | the systems of a person: what one can be made from, making, upgrading, going back, removing |
| `image` | a system as one file, and as what a machine or a container starts from |

A module is `luban.<directory>.<file>`; the one that gives a directory its name is `luban.<directory>`. A subsystem is joined
in one place, which `tools/allowed.txt` names and the lint holds to:

| Subsystem | Is | Joined in |
|---|---|---|
| [subos](https://github.com/luban-os/subos) | what an environment is, and what holds a program to it | the words every module uses |
| [xfs](https://github.com/luban-os/xfs) | the versions of a directory | `provision`, and the service `versions` |
| [mvm](https://github.com/luban-os/mvm), with [ohal](https://github.com/luban-os/ohal)'s devices | a machine for a kernel | `machine` |
| [agentsys](https://github.com/luban-os/agentsys) | the agents of a system | `luban-agent` |
| [oself](https://github.com/luban-os/oself) | who says something: names, keys, statements that are signed | the words of all, as openas |
| [oanet](https://github.com/luban-os/oanet), [oferry](https://github.com/luban-os/oferry) | what was agreed on and done; how a letter gets to a name | the service `nodes` |
| [osal](https://github.com/luban-os/osal) | windows, in memory | the service `windows`; on a desktop its program `osal` gives them, a provider like those of devices |
| [ohal](https://github.com/luban-os/ohal)'s `disk` | how a disk lies in a file | `image` |

`docs/` is for who uses luban, `tests/` holds the checks of the installed package and the requirements every case answers for,
`tools/` the lint, what CI makes a release with, and `tools/real/`, which tries a package on a real Mac over SSH and drafts a preview of it. The cases that run luban for real lie with the program they start,
`apps/luban/tests/e2e`.

### The services

A table (`luban.home.services`): a name, the path it answers at on the bus, and when it is started. A command needs the first
two alone.

| Service | Answers at | Holds | There |
|---|---|---|---|
| `bus` | `doors/` | the bus (openbus): who is met by which name, and a door for each run | first, and as long as another is |
| `runs` | `runs/`, `run/<n>/outside/` | the table of runs, who may ask for what, a copy of each unit; it starts the supervisor of a run asked for elsewhere, and for each program that uses a device of its environment (`luban.home.devices`) the provider of that | while there is a run |
| `versions` | `versions/` | the histories of directories (xfs): branches, what changed, joining | 30 s after the last question |
| `network` | `network/` | connections to the hosts an environment names, and between machines on a link | while they are used |
| `windows` | `windows/` | the windows of runs that have them in memory, and files that are chosen for programs ([93](93-desktop-pick.md)) | while a program has one |
| `nodes` | `nodes/` | this node among others: what agents agreed on (oanet), letters and paths to other nodes (oferry) | while it has to do with others, else 5 s after the last question |
| `plugins` | `plugins/` | what a criterion finds | 30 s after the last question |
| `agents` | `agents/` | who the agents are, their selves, what they are told, what their owner should know | while an agent is always there or has a standby, else 5 s after the last question |

`luban-init` starts them, starts again what fails, and holds their input: a service ends when that closes, so none outlasts it. A
bus that has answered nobody for 15 s is ended, and another takes its place. Any of them may end at any point. Each question
may be asked again, what is to be known afterwards is on the disk, and each supervisor tells the next manager what it holds.
What a service does it tells whoever asks on the bus (`openbus.telemetry@0.1`). Files and connections of programs do not pass
over the bus.

## How it goes

### `luban run --branch -- make test`, and `luban take`

1. `luban` reads the words (`luban.cli.command_tree`) and asks the service `runs` to begin one.
2. The manager puts together what is asked: the command line, a file, the person's word for the program, what luban knows of it,
   the defaults; the first that says a thing decides it (`luban.environment.request`, `.catalog`, `.contents`). It asks
   whether whoever asks may (`luban.authority.may`), and writes the record before anything is started.
3. The `luban` that was typed is the run's supervisor. From this moment it answers at `supervisor/<n>`.
4. `luban.provision.places` has the branch made by the service `versions`, and opens every directory the run is given.
5. subos says how the environment is held here, or all that is missing; the program starts as a unit
   (`luban.supervisor`). The manager is given a copy of the unit, so that a run outlives its supervisor.
6. The program ends. The supervisor asks what changed, writes the end down, and returns the program's status.
7. `luban take` compares project, branch and the version both come from (`luban.changes.take`), says what does not join before
   it writes, and lets git merge commits. Of the branch, and of the project before and after, a version is kept for seven days: by
   these `luban take --undo` joins the other way round (`luban.changes.undo`). That the run was taken is written down, and then the
   branch goes: whoever ends between the two leaves something to clear away and no run whose files are not whole.

### A system

A system is an environment whose root is not this one's (`luban.environment.systems`): `luban enter box` is a run in `system:box`,
and `base = "box"` in an environment of a person's lays that over it. Its packages are xlings', in a store of its own: `luban.systems`
has xlings make, change and remove one, and nothing of luban's is there between two commands. A run in it asks for packages through
its door like for anything else, and xlings does it outside, for that system.

xlings and luban share that work at one seam (`luban.systems.domain`). The xlings of the person lays out the directory all systems have
their packages in (`domain_prepare`): its own program, its settings, its index. luban makes the environment, and starts xlings inside
it (`luban-init within`): that directory at `/xlings`, as every system finds it, over a small Linux that luban keeps
(`luban.environment.beginning`). What gives that environment its names is openkal, as for a run, so neither asks this system for a
program that could.

### Who may

Each run finds a directory with a name in it (`LUBAN_OUTSIDE`): whoever comes by that name is that run, whatever is said.
Every question is a verb (`luban.authority.verbs`, which the help and the bus have as well) on a place, and `rule()`
(`luban.authority.may`) is a function of the person's file, the grants, the chain of whoever asks and the time: done, asked,
refused, or not there. `luban.service.runs.authority` keeps the questions and the answers, which are grants as openas writes
them. A question about agents comes to the manager as well, which knows who asks, and hands it on.

### What a person reads

Each command is declared once (`luban.cli.command_tree`): its category, its words, its options and their headings; its sentence and its
effect are its verb's, and its examples are in `luban.cli.examples`. The help (`luban.cli.help`), `luban help --json`, what a command line
may hold and the words that were meant by one that is none come from there. The help is in English and in Chinese (`luban.cli.chinese`, by
the English it stands for); a case asks for every text in both, and has luban read every example.

The answers are in Chinese too (`luban.cli.chinese_answers`). Commands and services write English alone, and `luban.cli.output` finds the
Chinese of a sentence by its form before a person reads it: so nothing changes where something is said, and a service's reason is among them.
A name, a command and what somebody else wrote stay as they are, and a sentence without Chinese is English. `tools/answers.py` holds the two
against each other: whatever a command says and every reason a service gives has its Chinese, and nothing is in the table that nobody says.

What an agent asks the owner for is worded in sentences (`luban.authority.wording`): each is luban's, with what the agent chose in its places. The
reader's side puts each sentence into Chinese by what it is and the chosen words into their places as they are. Nothing an agent wrote is read for
words, so that none of it can pass for something luban says.

What is said is content, and [`mcpplibs.cliui`](https://github.com/mcpplibs/cliui) draws it (`luban.cli.output`): at a person's terminal
with signs, colour and rows broken to the window; in a pipe, in a file and for a coding agent as plain lines of the same words. A number, a
key or a file's text is given as it is. A list has one row for each thing at every width: a column says how much it is looked for, and those
looked for the least are left out where the window has no room; what is cut or left out is whole where the one thing is shown. What follows
from an answer stands beneath it as commands. A case looks at the commands of every day in the terminal of `mcpplibs.cliui.testing`, at
several widths and in both languages, and draws what it saw where `LUBAN_PICTURES` names a directory. With `--json` standard output has one answer and nothing else, and with
`--steps` each step before it, from the same calls that tell a person ([94](94-for-programs.md)).

### What carries a run

The record is the run; a supervisor with its program is what carries it at a moment (`luban.service.runs.carriers`). Each carrier has a
term, one more than the last, and what is said by one of an earlier term is refused, so no two act. To sleep, a program saves what it
holds or is known to go on by itself; its unit is seen to be empty, and then the state is `asleep`. To renew, the next carrier is
started beside the first on a copy of what was saved, says that it is ready, the first ends, and the next is told to begin: whatever
fails before that leaves the first one running. Names on the bus carry the term, handles and rights are given anew, and no memory is
kept. The manager may go while runs sleep; what wakes one asks for it.

### Who says something, and who may have it said

The keys of the owner, the node and the agents are the manager's (`luban.service.runs.keys`), and leave it for nobody. Three programs
are kept apart (`luban.service.runs.subjects`):

| | Has | May |
|---|---|---|
| what strangers write is read by | `nodes`, in one directory, with a door on the bus that has the names it needs and no others | have a path proved, a card made and a letter opened; have a statement signed as it was announced, once |
| what an agent wants to say is judged by | `agents`, with who asks | announce what a subject is about to say, and to whom, for fifteen seconds |
| what is signed is signed by | `runs` | |

A mistake in how a letter is read gives nobody a key or a file, and lets nobody say anything but what somebody here was about to. The
directory is the reader's: the programs beside it write nothing there and take nothing they read there for true. A node alone reads
what lies beside a work the same way. What the reader has beside that is the computer's network, which it needs.

`luban at` uses the same way, and what comes by it does what the owner may do. So the reader of letters only passes its bytes on.
The program beside it, which reads no letter, and the one at the other node prove their names once more inside of the way
(openferry 5.6), by a statement the reader cannot have signed; then the two speak openbus over it (`luban.service.nodes.visits`).

Two nodes are paired by the same division (openferry 10.5). The reader finds the other, holds it to its number and carries what the two
persons say; it has no key and takes nobody in. The command does, at each side, once both said yes, by the manager of runs.

### A part that works something out

A plugin (`openkal.plugin`) is an image that provides an interface and has nothing but what it is handed: two versions of a file to be
joined (`luban.xfs.merging`), a result to be judged (`openlifa.openanet.criterion`). `luban.service.plugins` opens each in a program of its
own that is held to its directory, to 256 MiB and to 20 s; where the system can hold no program so, one that came with luban runs all
the same, and no other does. One that fails is as one that is not there: files are joined by their lines, and a finding is `unclear`.

### A program of any system

A format is what a file is written for (`linux-x86_64`, `windows-x86_64`, `ok`). A runner starts formats and is itself of one,
so the way from a file to the kernel is the shortest chain of runners that ends in a format the system starts
(`luban.runner`); a kernel in a machine is one of them. For `kernel = "linux"` the supervisor starts `mvm` in a confined
environment that holds the shared directories, with `luban-init` as the machine's first program (`luban.machine`,
`luban.init.machine`). The run remains the program's, and `luban run --explain` names the way.

A machine whose environment has a disk (`luban.init.disk`) is a Linux with a luban of its own, the same bytes. It is one run here,
whose program does nothing and ends when nobody else is there; whatever is started in it is started beside that one. Where this
system is no Linux, `luban.cli.shared_linux` has the commands about systems done by the luban there, so there is one way to
make, enter and upgrade a system.

## Decisions

| Decision | Because | Instead of |
|---|---|---|
| a run and what carries it are two things | thousands of agents that wait need no program, and a program that is replaced ends nothing | a process that is the agent |
| a program saves what it holds, in a format it names | that goes on with a newer program, on another kernel, and shows no secret of a memory | a picture of the process |
| what others wrote marks the run that read it | whether a text leads a model cannot be told from the text; what is done afterwards can be held | a filter for bad words |
| nobody is the network's middle | one node is a network, and each knows whom it worked with | an index or an account at somebody's |
| the supervisor of a run is the `luban` that was typed | the program has the person's terminal and streams, and its status comes back, with nothing in between | a service that starts everything |
| services come when they are asked for and may end at any point | a system at rest runs nothing of luban's, and a service that fails loses nothing | one program that is always there |
| changes are compared before and after | every program works on the branch as on any directory, with no library and no hook | catching each write |
| an agent is a name in the runs, and a subsystem beside them | runs work without agents, and an agent program needs no knowledge of luban | a loop of luban's own for agents |
| who asks is told by the way it asks | what a program says of itself cannot be checked | a name in the question |
| what is asked for in a run is never wider than the run | otherwise a run is a way around its own environment | a rule for each kind of question |
| a run writes nothing that decides what a run is given | luban works outside of every run, in directories runs write in: names there are opened from directory to directory and never through a link (`luban.xfs.names`), and git starts nothing a repository names (`kGit`, `luban.environment.project`) | trust in the project's files |

## What holds it

- `tools/lint.py`: which module may use which, one place for each subsystem, no question about which system this is.
- `tests/ledgers/requirements.txt`: the requirements by name; each has cases that say `clause{"RUN-…"}`, and a name without a case
  fails the check.
- `apps/luban/tests/e2e`: luban run for real, on Linux, macOS and Windows; `tests/e2e`: the package as it is installed.
- `tests/nets`: systems of which each has a network, an address, programs and a home of its own. A scene says who is where, what is
  done and what is to be seen, in a few words (`words.sh`); what makes the networks is another file (`by/`): Linux's namespaces with
  a router that translates addresses for each house, in about two minutes for all of them, which is what a lease takes to end; or luban's own links, where each is a Linux
  with a disk that luban starts, so that a cut of its power is one: `tests/nets/nets.sh --by links`.

## Limits

- Who a program is, is held only where the environment is (`confined`, a machine). In `direct` and `branch` it has all the
  person has.
- What a run did outside of its branch is not seen: a file elsewhere, a message to a host.
- On Windows luban confines a run only where a person asks for it. There and on macOS a branch is found at another path
  ([this system](10-runs.md#this-system)).
- A large project is looked through as a whole at the start of a run on a branch, and at its end where the system does not tell what
  was changed.
