# Architecture

**English** | [简体中文](zh/91-architecture.md)

For developers: how Luban is put together. It is four programs over eleven modules, and joins subsystems that do not
know each other.

## Where the code is

| Directory | What |
|---|---|
| `apps/` | the programs, each by its name: `luban`, `luban-init`, `luban-service`, `luban-agent` |
| `modules/` | what they share: a package each, with its unit tests |
| `tests/` | the checks of the package that is installed (`e2e/`), and the requirements every case answers for (`ledgers/`) |
| `docs/`, `tools/` | these pages; the lint, and what CI and a release are made with |
| `native/` | what was before runs, a workspace of its own, until it is removed ([native/README.md](../native/README.md)) |

A module is `luban.<directory>.<file>`; the one that gives a directory its name is `luban.<directory>`. The cases that
run luban for real lie with the program they start, `apps/luban/tests/e2e`.

Each module depends only on those above it:

| Module | What it is about |
|---|---|
| `home` | luban's own: the directory of each person, its programs, its services, the files a person writes |
| `runner` | what a file is (a format), and what starts it here (a runner) |
| `run` | a run as it is written down: its record, the table of all, what happened, what it uses |
| `authority` | what can be asked of luban (a verb on a place), and who may ask it |
| `environment` | what environment a run is to have: from what is asked, defined and known |
| `ipc` | how the programs speak: questions, the handles beside them, streams, terminals |
| `secrets` | keys and passwords taken out of text, and put back |
| `provision` | that environment as a run is given it: its directories, its network, its variables |
| `machine` | a run in a machine of its own |
| `supervisor` | holds one run from its start to its end |
| `changes` | what a run changed: looked at, taken, dropped |

The first five are data and rules: they start nothing and connect to nothing. What another subsystem does is joined in
one place, which `tools/allowed.txt` names and the lint holds to:

| Subsystem | Is | Joined in |
|---|---|---|
| [subos](https://github.com/luban-os/subos) | what an environment is, and what holds a program to it | the words every module uses |
| [xfs](https://github.com/luban-os/xfs) | the versions of a directory | `provision`, and the service `versions` |
| [mvm](https://github.com/luban-os/mvm), with [ohal](https://github.com/luban-os/ohal)'s devices | a machine for a kernel | `machine` |
| [agentsys](https://github.com/luban-os/agentsys) | the agents of a system | `luban-agent` |
| [openkal](https://github.com/openkal-org/openkal) | what a program asks of a kernel | below all of it |

## A run

What is of runs is four programs, each an ok image, the same bytes on every system:

| Program | Is | Knows nothing of |
|---|---|---|
| `luban` | what a person or an agent types, and the supervisor of the run it waits for | how a service does its work |
| `luban-init` | the system's side: the first program in a confined environment and in a machine; for a person, what starts the services, starts again what fails, and ends them | what a service does |
| `luban-service <name>` | one of the services of the system, each a process of its own | who started it, and what an agent is but a name |
| `luban-agent agents` | the service of the agents: `luban-os/agentsys` over this system | how a run is held, and who may do what |

The services are a table (`luban.home.services`): a name, the path it answers at on the bus, and when it is started. A
command needs the first two alone; the rest is started when it is asked for.

| Service | Answers at | Holds | There |
|---|---|---|---|
| `bus` | `doors/` | the bus (openbus): who is met by which name, and a door for each run | first, and as long as another is |
| `runs` | `runs/`, `run/<n>/outside/` | the table of runs, who may ask for what, a copy of each unit; it starts the supervisor of a run asked for elsewhere | while there is a run |
| `versions` | `versions/` | the histories of directories (xfs): branches, what changed, joining | 5 s after the last question |
| `network` | `network/` | connections to the hosts an environment names | while they are used |
| `agents` | `agents/` | who the agents are, their selves, what they are told, what their owner should know | while an agent is always there, else 5 s after the last question |

Any of them may end at any point: each question may be asked again, what is to be known afterwards is on the disk, and
each supervisor tells the next manager what it holds. A service ends when its input is closed, which `luban-init` holds,
so none outlasts it. What a service writes is in `log/<name>.log`; what it does it tells whoever asks on the bus
(`openbus.telemetry@0.1`). Files and connections of programs do not pass over the bus.

**A program of any system.** A format is what a file is written for (`linux-x86_64`, `windows-x86_64`, `ok`). A runner
starts formats and is itself of one, so the way from a file to the kernel is the shortest chain of runners that ends in
a format the system starts (`luban.runner`); a kernel in a machine is one of them. The run remains the program's: the
way is part of its description, and `luban run --explain` and `luban show` name it.

**Who may do what** is settled in one place. Every question that comes to the manager is a verb
(`luban.authority.verbs`, which the help and the bus have as well) on a place, and `rule()` (`luban.authority.may`) is a
function of the person's file, the grants, the chain of whoever asks and the time: done, asked, refused, or not there.
`luban.service.runs.authority` keeps the questions and the answers, which are grants as openas writes them.

**The agents** are `luban-os/agentsys`'s. It knows its system by one interface, which `luban.agent.system` implements by
asking the manager of runs like any other program; to the rest of luban an agent is a name, and a directory. What is
asked about agents comes to the manager as well, which knows who asks, and hands it on; what an agent that has a name
was let do is told on the bus. An agent that is always there has no loop of luban's: its program is started at a
terminal, and what happened is typed there. Without `luban-agent` runs are started, stopped and taken as before.

A run finds a directory with a name in it (`LUBAN_OUTSIDE`): whoever comes by that name is that run, whatever is said.
Luban's own programs work outside of every run, in directories that runs write in: a name there is opened from directory
to directory and never through a link (`luban.xfs.names`), and what a run wrote is no word on what a run is given. git,
which starts what a repository names, is started with words by which it does not (`kGit`, `luban.environment.project`).
What an environment is, and what holds it, is subos's (`luban.subos-core`); `luban.environment.contents` says what a
confined one is given, `luban.environment.catalog` what is known of systems, programs and runners, as TOML. For `kernel
= "linux"` the supervisor starts `mvm` in a confined environment that holds the shared directories, and the loader with
`luban-init` inside as the machine's first program (`luban.machine`, `luban.init.machine`). Where the system is no
Linux, that loader is a package's own for the machine, and the runner of programs for Linux is this kernel
(`luban.machine.kit`).
