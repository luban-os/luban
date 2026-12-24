# Architecture

**English** | [简体中文](zh/91-architecture.md)

For developers: how Luban is put together. What luban adds over xlings is
small on purpose.

## Where the code is

A directory per role; what Luban, the desktop and xlings share is in [base](https://github.com/luban-os/base):

| Package | What |
|---|---|
| `luban-os/base/specs/opensal` | a surface: given pixels, gives back events; `opensal.wire` across an address space |
| `openlifa.openhal` ([openlifa/openhal](https://github.com/openlifa/openhal)) | devices: which GPUs, displays, audio endpoints and input devices a machine has |
| `openlifa.openas` (mcpp-index) | actors and what they do: the actor and its delegation, effect classes, the envelope of a run |
| `luban-os/base/specs/openbus` | the bus: objects by path and interface, call, publish, stream, event, region, links between routers |
| `luban-os/ohal/modules/host` | openhal's source on Linux, macOS and Windows |
| `luban-os/ohal/modules/emu` | devices that are not there: a virtual display (an opensal provider nobody sees, its picture as PNG), input as steps |
| `adapters/opensal-wlr`, `libs/{imkit,tray,cursor}` | a wlroots compositor as an opensal surface; widgets; a status-area icon; pointers |
| `luban-os/base/libs/telemetry` | what a program says of itself: metrics, a flight recorder, a structured log, profiles, dumps |
| `luban-os/base/services/xbus` | XBus, openbus's implementation: the router, the node library, `xbus` (a service: a process with an endpoint, reached by its library) |
| `luban-os/xdesk/{base,layout,compositor,app}` | the xdesk desktop: its libraries and its program |
| `run` | runs: four programs, `luban`, `luban-init`, `luban-service` and `luban-agent`, each an ok image, over four libraries (below); a workspace of its own |
| `luban-os/agentsys` | the agents of a system: identity, self, body, roster, control, sense, as a library over one interface to the system it is in |
| `os/system` | stage-0 (the first process), boot entries, a machine's `/etc`, archives |
| `os/service` | environments and machines as operations with events; what this computer can do (`luban status`) |
| `os/vm` | machines: supervisor, terminal relay, guest sessions, hypervisors |
| `os/cli` | the `luban` command: one declared tree; each command's effect; `luban interface` for programs |
| `os/window` | the Luban OS app's window (SDL3) and Dear ImGui |
| `os/compat` | what is kept only for a released older part, with when it goes |
| `modules/image` | images, in-process: GPT, FAT, ISO 9660 with El Torito, qcow2 |
| `host/luban` | the program `luban-native`: luban, or stage-0 when started as `luban-init`. A release lays `bin/luban`, what a person types, beside it: the image `lib/<arch>/luban.oke`, with `luban-init.oke`, `luban-service.oke` and `luban-agent.oke` beside it, started by the loader that lies there too (`tools/luban_release.sh`) |
| `host/luban-os` | the Luban OS app: its windows, and its tray (`luban-os __tray`) |
| `os/service` (`luban.service.root`, `.image`) | a root's presenter: its generations, layout, `/etc`, rollback, self-check and image |
| xlings (`src/core/view`) | a root's content: which programs, links and view it has (the content table), what packages a generation restores |

A specification imports only the standard library and itself; a library (`hal/`, `adapters/`,
`libs/`, base's) never imports xlings, Luban or a service; the OS service imports no presentation; nothing in
`luban/` imports the xlings frontend (what is on stage-0's path cannot read
Config). `tools/lint_layer_deps.sh` checks each rule.

## A run

What is of runs is four programs, each an ok image, the same bytes on every system:

| Program | Is | Knows nothing of |
|---|---|---|
| `luban` | what a person or an agent types, and the guard of the run it waits for | how a service does its work |
| `luban-init` | the system's side: the first program in a confined environment and in a machine; for a person, what starts the services, starts again what fails, and ends them | what a service does |
| `luban-service <name>` | one of the services of the system, each a process of its own | who started it, and what an agent is but a name |
| `luban-agent agents` | the service of the agents: `luban-os/agentsys` over this system | how a run is held, and who may do what |

The services are a table (`run/model/src/services.cppm`): a name, the path it answers at on the bus, and when it is
started. A command needs the first two alone; the rest is started when it is asked for.

| Service | Answers at | Holds | There |
|---|---|---|---|
| `bus` | `doors/` | the bus (openbus): who is met by which name, and a door for each run | first, and as long as another is |
| `runs` | `runs/`, `run/<n>/outside/` | the table of runs, who may ask for what, a copy of each unit; it starts the guard of a run asked for elsewhere | while there is a run |
| `versions` | `versions/` | the histories of directories (xfs): branches, what changed, joining | 5 s after the last question |
| `network` | `network/` | connections to the hosts an environment names | while they are used |
| `agents` | `agents/` | who the agents are, their selves, what they are told, what their owner should know | while an agent is always there, else 5 s after the last question |

Any of them may end at any point: each question may be asked again, what is to be known afterwards is on the disk, and
each guard tells the next manager what it holds. A service ends when its input is closed, which `luban-init` holds, so
none outlasts it. What a service writes is in `log/<name>.log`; what it does it tells whoever asks on the bus
(`openbus.telemetry@0.1`). Files and connections of programs do not pass over the bus.

The code is in layers, each a package that depends only on those above it:

| Package | |
|---|---|
| `exec` | what a file is (a format) and what starts it here (a runner); nothing else is known to it |
| `model` | runs, environments, services and what programs need, as data, and the rules between them |
| `link` | how the programs speak: questions, the handles beside them, streams, terminals, hosts |
| `guard` | holds one run: its directories, its start, its machine |
| `service`, `agent`, `init`, `cli` | the four programs; none depends on another |

**A program of any system.** A format is what a file is written for (`linux-x86_64`, `windows-x86_64`, `ok`). A runner
starts formats and is itself of one, so the way from a file to the kernel is the shortest chain of runners that ends in
a format the system starts (`exec/src/runners.cppm`); a kernel in a machine is one of them. The run remains the
program's: the way is part of its description, and `luban run --explain` and `luban show` name it.

**Who may do what** is settled in one place. Every question that comes to the manager is a verb (`model/src/verbs.cppm`, which
the help and the bus have as well) on a place, and `rule()` (`model/src/may.cppm`) is a function of the person's file, the
grants, the chain of whoever asks and the time: done, asked, refused, or not there. `service/src/authority.cppm` keeps the
questions and the answers, which are grants as openas writes them.

**The agents** are `luban-os/agentsys`'s. It knows its system by one interface, which `agent/src/system.cppm` implements by
asking the manager of runs like any other program; to the rest of luban an agent is a name, and a directory. What is asked
about agents comes to the manager as well, which knows who asks, and hands it on; what an agent that has a name was let do
is told on the bus. An agent that is always there has no loop of luban's: its program is started at a terminal, and what
happened is typed there. Without `luban-agent` runs are started, stopped and taken as before.

A run finds a directory with a name in it (`LUBAN_OUTSIDE`): whoever comes by that name is that run, whatever is said.
Luban's own programs work outside of every run, in directories that runs write in: a name there is opened from directory to
directory and never through a link (`luban.xfs.names`), and what a run wrote is no word on what a run is given. git, which
starts what a repository names, is started with words by which it does not (`kGit`, `model/src/project.cppm`).
What an environment is, and what holds it, is subos's (`luban.subos-core`); `model/src/surroundings.cppm` says what a
confined one is given, `facts.cppm` what is known of systems, programs and runners, as TOML. For `kernel = "linux"` the
guard starts `mvm` in a confined environment that holds the shared directories, and the loader with `luban-init` inside
as the machine's first program (`guard/src/machine.cppm`, `init/src/within.cppm`). Where the system is no Linux, that loader
is a package's own for the machine, and the runner of programs for Linux is this kernel (`guard/src/kit.cppm`).

## An environment from an edition

1. The edition's template is read; its ABI and architectures are checked against
   this machine, and the host is checked (the one-time setup asked) — before any
   download.
2. The root is made: luban hands xlings the owner file (a root, presented by
   luban), and xlings installs the edition's `from` chain and its packages as one
   plan (in-process, one terminal), its policy selected and locked. The edition's
   first package is luban, which declares that it presents a root.
3. Each change of the root's packages is presented: xlings writes the content
   table (`content/next.json`: programs, links, view, workspace) and runs
   `luban-native __present <instance>`, which commits /usr's generation, lays the tree
   out, fills `/etc` and its users and refreshes the library cache; a step that
   fails leaves the generation the root had. A rollback switches the generation
   and has xlings restore the packages it recorded (`subos __restore`).
4. `instance.json` records the edition: its reference, the chain, each package as
   installed, the policy. `luban upgrade` plans from that record: what the
   edition brought and you left alone moves, what you moved stays.

## An image

1. The boot profile is installed into the root (its `share/luban/boot.json` names
   the kernel release and the command line).
2. The root is staged: xlings writes the system home the image carries
   (`subos __export-home`), and luban the root around it -- the instance as the
   image's default, its owner file, boot configuration and `/etc`.
3. The image is written in-process by `luban.image`: for a drive, GPT with an EFI
   system partition (FAT, written here) and an ext4 root by PARTUUID; for an ISO,
   ISO 9660 with El Torito entries (BIOS where the machine has one, UEFI always)
   and a hybrid GPT whose EFI system partition is the El Torito image.
4. On x86_64, `limine bios-install` makes it boot on BIOS from a drive.

## A desktop's displays

A running desktop has one supervisor, `luban-native __desktop-session <home> <name>`,
detached like a machine's. It offers the system's virtual display on the bus
(`host/<host>/system/<name>/device/display/<n>`, openhal 0.3) and the
desktop's own service (`.../service/desktop`: status, attach, detach, end),
and starts the desktop in the system as `luban-native __desktop <session> --display
<path>`: through the system's socket on the host's router (a sandbox) or the
machine's agent (a machine), that command opens the display's stream and gives
it to the session as a window's stdin and stdout would be (opensal.wire).
Every display comes the same way -- a Luban OS window asks to be the primary
(the desktop takes its size), another virtual display mirrors or extends it (an
output of xdesk's own beside the primary). Frames go by reference where both
sides map one region (opensal 0.7): a sandbox's frames file bound into it, a
machine's ivshmem memory (the guest maps the PCI device's BAR); only where the
rows are crosses the stream. What drives a desktop -- input, displays,
xdesk's control -- is an agent's only with the system's `desktop-control`
grant, decided by the host's router and recorded.

## The app's processes

Every Luban OS window is a process of its own; one more, `luban-os __tray`,
holds the status-area icon for all of them and draws nothing else. The tray is
one per home: whoever holds `<home>/run/luban-os/tray.lock` is it. Windows
reach it over `tray.sock` (a local stream socket, owner-only; on Windows an
AF_UNIX one), in lines of JSON: a window says who it is and what it shows
(`hello`, `register`), what it is doing (`job`), what to tell the person
(`notify`); the tray asks a window to come forward on a view (`raise`), to ask
whether to quit (`confirm-quit`), to end (`close`). Liveness is a lock -- each
window holds `windows/<pid>.lock` -- never a pid. A window that finds no tray
starts one; the lock keeps it to one. The tray ends when no window, no running
system and no *Always in the tray* need it, and becomes a newer app as soon as
one is installed.

## Versions

luban is released with the xlings beside it, at the same version; editions,
policies and boot profiles are dated on their own, and a published version's
output never changes (the index checks every published version's files).
