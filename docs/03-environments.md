# 03 — Environments

**English** | [简体中文](zh/03-environments.md)

An environment says what a run finds, what it may reach and what becomes of its changes. It is data: the same file says the
same on every system, and `luban run --explain` shows what it comes to. Three are there from the start, `direct`, `branch` and
`confined` ([Runs](10-runs.md#where-it-runs)); every system of `luban new` is one by its name; and any other is a file you write.

## One of your own

`~/.luban/environments/<name>.toml`, or a file given to `--in`:

```toml
like = "confined"                              # direct, branch or confined; confined where nothing is said

[has]
files     = [{ at = "~/notes" },               # read; `write = true` to write it
             { at = "~/data", apart = true },  # written, and what is written goes with the run
             { at = "project", hide = ["keys"], read_only = ["docs"] }]
connect   = ["packages", "api.example.org"]    # hosts, `models`, `packages`, or "all"
tools     = ["xim:git", "xim:gcc@16.1.0"]      # packages xlings has installed, first on the path
devices   = ["gpu", "audio"]                   # what of this computer it can use (below)
windows   = true                               # its windows, on this desktop; "virtual": seen by whoever started it alone
variables = ["DEPLOY_TOKEN"]                   # passed although it looks like a key
copies    = ["~/.npmrc"]                       # files the run's own home begins with
base      = "host"                             # `none`: without the directories of the host, only `tools`; or a system, by its name
proxy     = "http://127.0.0.1:8080"            # the only way to those hosts

[bounds]
memory  = "8G"
time    = "2h"
outside = true                                # its programs read what others wrote: more is asked for (11, may.toml)
```

`hide` and `read_only` name parts of the project: a name of one part wherever it stands (`keys`, `*.pem`), one of several
from the top (`docs/api`), with `*` for any letters of a part and `?` for one. What is hidden is not in the run's branch,
and stays in the project whatever the run does or commits; what git has committed of it is in the repository, which the
run has, and its start says so. What is only read is not taken when the run changed it, and a directory that is there is
held so by the system. Whatever a run asks for is without the same parts. In another directory nothing can be hidden; a
place of its own covers one that is in it: `{ at = "~/notes/private", from = "own:nothing" }`.

The repository of a project may lie elsewhere, as that of a worktree and of a submodule does. A run with only what is named
is given it where the repository itself says that the project is a working tree of its. Where only the project says so,
which may be anybody's, nothing is started, and the refusal has the git command by which the repository says it.

`luban run --in <name> --explain -- true` shows what a definition comes to. Everything that is wrong with one is said
at once, each with its line. A definition or a description of more than 64 KB, and a list of more than 1000 entries,
the words of a program among them, is not taken; a run has room for 60 directories.

A file given to `--in` does not take the name of another environment: it is refused where it is called as a preset is, or
as a file of `~/.luban/environments/` that says something else. A question about a run in it says that whoever asks has
written it, and what it gives beyond the preset it is like.

### A system

A system that `luban new` made ([Systems](12-systems.md)) is an environment by its name:

```bash
luban enter box                    # its shell
luban run box -- make              # a command there; the same is luban run --in box -- make
luban run box --temp -- ./try-it   # what it writes goes with it
luban stop box                     # ends every run that is in it
```

The run finds what the system's own programs find: its `/`, its users, and the packages of the generation in effect. Of the
host it has the project it is asked for in, at the project's own path, and the network. Nothing else of the host is there, and
no other system.

- **What is written there stays**: the system is as it is left. The project is the one here (`--branch`: a branch of it).
  With `--temp` both go with the run.
- **Whoever comes is somebody there**: the system's user of the same number. Where it has none, one is written into its
  `/etc/passwd` as `user`, with a home; what a person is called here is not told.
  The files of the system are yours, whoever you are there.
- **Where the system has something of its own at the project's path**, or there is no project, the run begins in that home,
  and the first is said.
- **`/tmp`, `/var/tmp`, `/run` and the processes are the run's own.** What is to be found by another is started beside it:
  `luban run --in 12 -- …`.
- **Packages are installed from inside**: `xlings install jq`. The store is only read there; the xlings of the host does
  it, for that system alone, and the program is found at once. A version that is changed is the next run's. An agent asks
  its owner first (`system.change`). A run whose changes go with it (`--temp`) cannot: a package would stay.

An environment of one's own is laid over a system by `base`:

```toml
# ~/.luban/environments/try.toml
like = "confined"
[has]
base    = "box"
connect = ["packages"]
```

`box` is then what each such run begins with: what is written to it goes with the run, unless `[keeps]` says `changes =
"keep"`. The tools are those the system has; `tools` and `copies` have no meaning there, and are refused.

The one that is called as the system is, `environments/box.toml`, is how `luban enter box` and `luban run box` are; `luban config
box` shows it, and begins it with `--write` ([Systems](12-systems.md#4-how-runs-are-in-it)). For a system of which a policy, `mode =
machine` or `persist` was settled before there were such, nothing starts until it is there.

### A server in a run

A run whose hosts are named, or that has none, has a network of its own: what listens in it is reached by its own programs, and not by a
browser on this desktop. With `connect = "all"`, as in `direct` and `branch`, its network is this computer's, and so are its ports,
unless it has a [kernel of its own](#another-kernel). A server to be looked at from outside runs in one of those:
`luban run --branch -- npm run dev`.

### One way out

`proxy = "socks5h://127.0.0.1:1080"` beneath `[has]` names the only way a run reaches hosts: every connection goes through
that proxy, by the run's own loopback as with `connect`, and there is no other network. `connect` beside it says which hosts;
without it, all. `http://` and `socks5://` are understood as well. What the run asks for has the same proxy and no other; asked for in a
run without one whose hosts are named, it can name none, for a proxy is an address as well.

### The computer outside

A run that is held may still use some of the computer it was started on, its **host**, where you let it. What it may is said outside, when
it is started; nothing within changes it.

```bash
luban host                         # what is let here, and by which file
luban host -- git push             # a command there, with the terminal, the input and the status that are here
luban host open https://example.org    # a link, or a file to look at, by the program there
luban host port 5432               # what listens at port 5432 there is at 127.0.0.1:5432 of this run, until Ctrl-C
luban host copy "some text"        # and `luban host paste`: what is copied there
```

```toml
[has]
host = "common"                    # none, ask, common or all; without it, ask

[has.host_may]                     # where one of the five is to be otherwise
run   = ["git", "code"]            # those commands, and no other; "yes" or "*" is any
ports = ["5432"]
```

| | What it is | `none` | `ask` | `common` | `all` |
|---|---|---|---|---|---|
| `notify` | tell you something | no | yes | yes | yes |
| `open` | open a link or a file with a program there | no | ask | yes | yes |
| `clipboard` | read what is copied there, and replace it | no | ask | ask | yes |
| `ports` | reach what listens there at its loopback | no | ask | ask | yes |
| `run` | run commands there | no | ask | ask | yes |

- **ask** is a [question](11-agents.md#what-one-may-do) the first time, and its yes holds for that kind until the run is over; with
  `luban allow 4 --always`, for every run of whoever asked. **yes** is asked about by nobody, an agent's requests included. What is not
  among those that are named is refused, and not asked about.
- For one run: `luban run --in confined --host=none -- make`, `luban enter box --host=common`. A file that lies in a project says nothing of
  it: a program in the run could write that file. A run within another has no more than that one.
- A command runs as you, where the run is as the host has that directory: on the project itself, where the run has a branch of it. It is a
  run of its own beside the one that asked, `luban ps` lists it, and it ends with that one.
- To open is not to run. Links of `http`, `https` and `mailto` are opened, directories, and files that are looked at, by what their name ends
  with; for all else `luban host -- <program> <file>` says which program.
- With `none` the ports of the host are out of reach as well: a system, which has the host's network otherwise, has one of its own then, on
  which programs reach hosts through the proxy that luban sets.

**Whoever may run any command there is held by nothing.** One command can change what is let here, and what luban keeps; `git`, `docker` and
an editor run others for whoever asks. So `yes` for `run`, and a list with one of those in it, is for a program you would run without luban
as well. The environment of an agent has neither until you write it.

### Windows

`windows = true` lets the programs of the run have windows on this desktop, and nothing else of it. A program that is held to what it is
given cannot look at another's windows, press their buttons or read what a person types elsewhere; its title says where it is held,
`[tool] A letter`; it is given the clipboard when a person pastes, and what it puts there needs an act of theirs as well. A file they
choose for it is given to it by that choice, whatever the environment says of files. The windows are those of
[opensal](https://github.com/openlifa/opensal), drawn by [osal](https://github.com/luban-os/osal): a program is written for them and
runs on every system. Programs for X11 or Wayland have none by this.

`windows = "virtual"` has the same windows in memory. Nobody sees them but whoever started the run, by `luban windows`: an agent tries a
program that way, and so does a test, with nothing on the person's screen and nothing taken from their keyboard
([Runs](10-runs.md#windows-nobody-sees)).

### Devices

| `devices` | The run can use |
|---|---|
| `gpu` | the graphics cards |
| `display`, `input` | a screen, which is a window here, and the keyboard, the pointer, touch and pen that are used on it: for a program that draws all of a screen itself, as a desktop does |
| `gamepad` | the gamepads |
| `audio` | sound that is played |
| `microphone` | sound that is recorded |
| `codec` | video that is encoded and decoded, by the hardware of a graphics card or a Mac where there is some: HEVC, and VP9 by a program everywhere |

Each is there for a run whose environment names it, and for no other. A program finds it as
[openhal](https://github.com/openlifa/openhal) has it, by `OPENHAL_GPU`, `OPENHAL_DISPLAY`, `OPENHAL_AUDIO` or `OPENHAL_CODEC`, and never the driver
itself: a provider of [ohal](https://github.com/luban-os/ohal) has that, is outside of the run, is started for that one program and ends
with it. The providers come with luban; where one is missing nothing is started, and that is said. An environment like `direct` or
`branch` has the devices of the system as every program has.

#### A graphics card

`devices = ["gpu"]` gives the run the graphics cards of this system. Its programs find no file of the system's driver and need
none: [mvulkan](https://github.com/luban-os/mvulkan) is the Vulkan that reaches them, in an ok image as in a program of the system.
The memory of a card, and what its provider uses, are not counted against `[bounds]`.

#### Of another computer of yours

With `@` and the name of [a node of yours](13-others.md#a-device-of-one-used-from-another) behind it a device is that computer's: `devices = ["audio@study"]`. The
sound is heard at `study`, `microphone@study` records there, and `display@study` with `input@study` is a window there with what is typed and pointed
with in it. The program finds it as it finds one of this computer. All that is heard and recorded is of one computer, and so are the
screen, the input and the gamepads. A card is used where it is: the run goes there (`luban at study run`).

#### In a Linux of the run's own

There (below) a run has its devices as a machine has them. The screen is a window here and a monitor there, with `/dev/dri` and
`/dev/input`, on which a desktop of Linux runs; sound is a sound card, which the kernel has from `6.12.112-r4` on. The cards are
`virtio-gpu`'s: its programs use Mesa's Vulkan for that, which this system has installed (`mesa-vulkan-drivers` of Debian and
Ubuntu). A system whose pages of memory are larger than 4 KiB, as those of Apple's processors, gives it no card. `windows`,
`gamepad` and `codec` are not given there. What is not given is said before anything starts.

### Another kernel

`kernel = "linux"` beneath `[has]` gives the run a Linux of its own: a machine, with the places of the environment shared
into it. What the run finds, changes and answers is the same; it is kept from this system by a second kernel, and what
goes wrong in the program that runs the machine is held to those places as well. The kernel is a package,
`xlings install linux-kernel-virt`; the rest comes with luban. A machine has 2 GB and at most 4 processors where
`[bounds]` states nothing. Its first program starts about 0.6 seconds after it was asked for on Linux with KVM, and
two seconds after on Windows, half a second on a Mac. It ends with that program, and starts no runs of its own yet.

It has a network card, and any program in it connects as it does anywhere, `ssh` and `git` among them. Each connection comes to
luban by the name of its host, and is made here where the environment names that host, or says `connect = "all"`; a host that is
not named is refused, and written down. A number is a host like any other, which `"all"` has and a list has where it is written
there. This computer itself is reached by none but one that is named: `connect = ["127.0.0.1"]` is what listens here, which the
machine has at `10.0.2.2`. There are no other packets: `ping` is not answered, no UDP leaves but the questions for names, and
nothing connects to it but the machines it is [on a link with](#machines-on-a-network-with-one-another).

With `base = "box"` beside it the system `box` is the root of that machine: its programs, its users and its files, on a kernel of
their own. What lies in memory is gone with the machine, `/tmp` and `/run` among it; the packages of the system are changed from
a run of it on this kernel. `user = "root"` beneath `[has]` makes its programs root there, for what asks for that; the files stay the
person's, and what is only read stays so.

Its clock is this computer's. `clock = "+40d"` beneath `[has]` sets it forty days ahead, `"-90m"` ninety minutes behind, so that what
happens after some days can be seen now: a certificate that has run out, or what a program does that was not used for a month. The
time of its Linux is brought back to that clock within ten seconds where the two are apart, as after this computer slept. The time of
day there, and in a [system](12-systems.md), is that of this computer's zone, unless the system says one itself (`/etc/localtime`).

On macOS and Windows the same definition gives the same Linux. This system's programs are none of that Linux's, so neither they
nor the directories they are in are there: it has a shell and the common tools of its own (busybox) at `/bin` and `/usr/bin`, and a
`luban`. It runs images (`.oke`) and programs for Linux; one for macOS or Windows says that it is for that system. More comes from
packages, on [a disk](#a-linux-with-a-disk-of-its-own). Its programs are told the variables of yours that name no path of this
system, and those the environment names. A path that begins with a drive has a name beneath `/mnt` there: `C:/work` is `/mnt/c/work`.

### A Linux with a disk of its own

`disk = true` beside `kernel = "linux"` gives that Linux files of its own, which stay: a disk, one file of this system's,
`~/.luban/disks/<name>.qcow2`, with room for 1 TB that takes what was written on it.

```toml
# ~/.luban/environments/lab.toml
[has]
kernel  = "linux"
disk    = true
connect = "all"
[bounds]
memory = "8G"          # half of this computer's and at most this, where nothing is said
```

```bash
luban run --in lab -- sh       # starts it, or joins whoever is there; a second is beside the first
luban stop lab                 # ends it, once what was written is on the disk
```

It is one machine for whoever works in it, and ends a minute after the last program did. `luban ps` has it as one run. Its files
are none of this system's: no `files`, `tools`, `copies` or `base` go with it. The project a program is started from is given to
it while it runs, at `/given/<its name>`, and what is written there is written here. Before the first program the disk is prepared, once: the
usual small tools, certificates and xlings, from the web. Its user has a home there, `/home/user`, and a luban of their own: `luban run
--in lab -- luban ps`. A second machine cannot have the disk meanwhile, and one that is ended outright leaves it usable, as a
computer that lost its power does. `rm` of the file with nobody there is all there is to beginning anew.

On macOS and Windows the systems of `luban new` are in such a Linux, `linux` ([Systems](12-systems.md#where-this-system-is-no-linux)).

### Machines on a network with one another

`link = "home"` beneath `[has]`, or `luban run --link home`, puts a machine on the link `home`: a network with the others there, on
any system luban makes machines on, and with no right of an administrator.

```bash
luban run --in lab --link home:server -- serve 8080     # it is called server there
luban run --in try --link home -- curl http://server:8080
luban link                                              # the links, who is on each, and their addresses
luban link move 12 cafe                                 # run 12 is carried to another; or to none, as where its cable is out
```

A machine is found by its name, which is that of its environment where none is said, and by its address. Every port of it can be
come to; one below 1024 is taken by root there, as on any Linux. A datagram gets to one on the same link or to all of them
(`255.255.255.255`). Hosts outside are reached by what `connect` says, link or none. Inside, a machine sees the address `10.0.2.15`;
the one others see is the link's, and moves with it.

What a link is like is said in `~/.luban/links.toml`; one that is not in it is a network by itself.

```toml
[home]
behind  = "city"       # its router is on that link: from here one gets there, and nobody comes in
delay   = 20           # milliseconds, for whatever crosses it
forgets = "5m"         # its router forgets a connection nothing passed on for so long
[cafe]
behind  = "city"
apart   = true         # who is on it sees nobody else there, as the guests of a network
range   = "192.168.1"  # its addresses; without it luban gives it some
```

One that is moved has another address, and what it had open says nothing any more, without a word to either end. So a program for
several computers is tried on one: how it finds the others, what it does when one is carried elsewhere or loses its power, and what
nobody behind a router can do. `tests/nets` of luban does that with luban itself.

## What a program needs

`~/.luban/programs/<name>.toml` says what holds each time a program of that name runs; `--from <file>` says the same
for one run. What the command line says comes first, then the file, then the program's own, then what luban knows
(`omp`, `codex`, `gemini`, `opencode`, `claude`); needs add up.

```toml
in     = "confined"
agent  = true
memory = "16G"

[needs]
files   = [{ at = "~/.config/tool", write = true }]
connect = ["models"]
```

`own_sandbox = ["--no-sandbox"]` says by which words the program makes no sandbox of its own for the commands it starts. On macOS, on
Windows, and on Linux where programs get no namespace, a program in a `confined` run can make none: it is started with these words then, and
the run says so. Its commands are held as the run is, and can read what the program was given, its login too. Luban knows the words of
`codex`; the other agents make a sandbox only where you turn it on.

`sessions = "~/.tool/sessions"` says where an agent program writes down its work, and `resume = ["--resume", "${session}"]` by which words it
goes on with one of them, wherever that lies: such a run can [go on at another device](13-others.md#a-run-goes-on-at-another-device).

What is given to be written is written for everybody who reads it later. An agent program is given the directory of its login
and its settings (`~/.omp`): what it puts there, an extension among it, is there for the next start of that program, also
for one without luban.

### A program of another system

`luban run app.exe` starts a program that was written for another system as it starts any other: through what runs such
programs here. Which that is follows from the file; the run is the program's, with its number, its files and its status.
`luban run --explain app.exe` and `luban show <run>` name what it goes through, and where there is nothing, what would.

| A program for | on Linux | on macOS | on Windows |
|---|---|---|---|
| openkal (`.oke`) | the loader | the loader | the loader |
| Linux | the system; on x86_64 that of another processor by `qemu` | a Linux of the run's own, for this processor | a Linux of the run's own, for this processor |
| Windows | `wine`, on x86_64 | not yet | the system |

`~/.luban/runners/<name>.toml` states one of one's own:

```toml
runs    = ["windows-x86_64"]    # the formats it starts
on      = "linux-x86_64"        # and the one it is of itself
program = "wine"                # found as any program is; `kernel = "linux"` instead: a machine
package = "xim:wine"            # what is said to be missing where it is not found
```

