# 10 — Runs

**English** | [简体中文](zh/10-runs.md)

A **run** is a program and a description of how it runs. `luban run` starts one: an image (`.oke`) or a program of
the system, a command or an agent. From then on luban knows which programs belong to the run, what they use, what they
changed and how they ended. Runs are the same on Linux, macOS and Windows; where a system can do less, `luban setup`
and the run itself say so.

```bash
luban run -- make test             # a command, as a run
luban run --branch -- make test    # on a branch of the project: the project stays as it is
luban run omp                      # an agent, in an environment with nothing but what it needs
luban ps                           # what runs, who asked for it, what it uses
luban diff 3 && luban take 3       # what run 3 changed, and into the project with it
```

## A run

| State | |
|---|---|
| `preparing` | its environment is put together; nothing has started |
| `running`, `paused` | it has a program; paused, its programs are held still |
| `stopping` | it was asked to end and starts nothing new |
| `ended` | no program of it is left; `luban ps --all` says how: `returned 0`, `ended: past its memory` |
| `lost` | whether one is left cannot be told; it is never taken for ended |

Every program a run starts belongs to it, and so does every run its programs ask for: each is listed beneath the one
that asked. `luban stop` asks a run to end, waits, and ends what is left, with everything beneath it; `luban pause`
holds all of it still. What a program leaves running goes on as the run until it ends or is stopped; where the system
gives luban no way to keep it, it ends with the program, and that is said.

`luban run` waits and returns the program's own status; 128 and the signal's number where the program was ended; 125
where nothing was started, 2 where that waits for the owner's word, 126 where the file cannot be started, 127 where
there is none. The program is at the terminal of whoever starts it, also where that is a program of another run or the
run is beside one in a machine. What is typed there is the program's, an interrupt too: a command in a shell is stopped
by <kbd>Ctrl</kbd>+<kbd>C</kbd>, and the run goes on. `--detach` starts a run that goes on by itself, on a terminal of
its own: `luban attach <run>` comes to it, <kbd>Ctrl</kbd>+<kbd>\\</kbd> leaves it; once it has ended, `luban show
<run>` has what it wrote there last, for whoever may come to its terminal: a person, the run itself and those above it,
and whoever may `attach` to it, since seeing that a run is there is not reading what stands on its terminal. What the
run writes is shown as it is, except what would move or size the window of whoever looks.

A system made by `luban new` is named without an option: `luban run box -- make` runs a command in `box`, and `luban stop
box` ends what runs there ([A system](#a-system)). Where a program has the name of a system, `luban run -- <name>` means
the program.

## Where it runs

`--in` names the environment. Three are there from the start:

| | Files | Everything else |
|---|---|---|
| `direct` | the project itself | as for any program |
| `branch` | a branch of the project, found at the project's path | as for any program |
| `confined` | a branch of the project | nothing but what is named |

A command runs `direct` and an agent on a `branch`, unless something says otherwise; the agents luban knows run
`confined` where the system can hold them to it. `--branch` is short for `--in branch`; asked for in a run that is
confined it is a branch in `confined`, and no weaker environment is given there. `luban run --in 3 -- git status` runs
beside the programs of run 3, on its files, and is ended with it (137). `luban run --explain` says what would run and
what decided each part of it, and runs nothing.

The project is the top of the git working tree the run is asked for in, or that directory where there is none.

A **confined** run finds, and has nothing else:

- the project, and what its environment and its program name;
- the directories programs of the system cannot do without, and the tools of the person, read-only; xlings where
  `XLINGS_HOME` has it, and of its environments those the `PATH` leads to; what a tool keeps for itself
  (`~/.cargo/registry`, `~/.npm`, …) is readable, and what is written there goes with the run;
- a home, `/tmp` and `/var/tmp` of its own;
- the hosts that are named, through a proxy on its own loopback (`HTTPS_PROXY` and its like say where). A program that
  does not use the proxy reaches nothing;
- a way to luban, so that its programs ask for runs of their own.

A variable that looks like a key is not passed unless it is named, and that is said.

## Environments of one's own

`~/.luban/environments/<name>.toml`, or a file given to `--in`:

```toml
like = "confined"                              # direct, branch or confined; confined where nothing is said

[has]
files     = [{ at = "~/notes" },               # read; `write = true` to write it
             { at = "~/data", apart = true },  # written, and what is written goes with the run
             { at = "project", hide = ["keys"], read_only = ["docs"] }]
connect   = ["packages", "api.example.org"]    # hosts, `models`, `packages`, or "all"
tools     = ["xim:git", "xim:gcc@16.1.0"]      # packages xlings has installed, first on the path
devices   = ["gpu"]                            # the graphics cards
variables = ["DEPLOY_TOKEN"]                   # passed although it looks like a key
copies    = ["~/.npmrc"]                       # files the run's own home begins with
base      = "host"                             # `none`: without the directories of the host, only `tools`; or a system, by its name
proxy     = "http://127.0.0.1:8080"            # the only way to those hosts

[bounds]
memory = "8G"
time   = "2h"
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
  `/etc/passwd` as `user`, with a home; what a person is called here is not told. To be root there: `luban enter box --user root`.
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

A system for which a policy, `mode = machine` or `persist` is settled (`luban config`), and one whose desktop is shown first,
is entered as before.

### One way out

`proxy = "socks5h://127.0.0.1:1080"` beneath `[has]` names the only way a run reaches hosts: every connection goes through
that proxy, by the run's own loopback as with `connect`, and there is no other network. `connect` beside it says which hosts;
without it, all. `http://` and `socks5://` are understood as well. What the run asks for has the same proxy and no other.

### A graphics card

`devices = ["gpu"]` gives the run the graphics cards of this system. Its programs find no file of the system's driver and need
none: `OPENHAL_GPU` says where a program connects, and [mvulkan](https://github.com/luban-os/mvulkan) is the Vulkan that does,
in an ok image as in a program of the system. Each program has a provider of its own, `openhal-gpu` of
[ohal](https://github.com/luban-os/ohal), which has the driver, is outside of the run and ends with the program. It is found on
`PATH`, beside the loader, or where `OPENHAL_GPU` says when luban's services start; where there is none, nothing is started and
that is said. The memory of a card, and what its provider uses, are not counted against `[bounds]`. A run of an environment
that does not name the device cannot have it, nor can what it asks for. An environment like `direct` or `branch` has the
devices of the system as every program has. A Linux of the run's own is not given one yet.

### Another kernel

`kernel = "linux"` beneath `[has]` gives the run a Linux of its own: a machine, with the places of the environment shared
into it. What the run finds, changes and answers is the same; it is kept from this system by a second kernel, and what
goes wrong in the program that runs the machine is held to those places as well. The kernel is a package,
`xlings install linux-kernel-virt`; the rest comes with luban. A machine has 2 GB and at most 4 processors where
`[bounds]` states nothing. Its first program starts about half a second after it was asked for on Linux with KVM, and
two seconds after on Windows. It ends with that program, and starts no runs of its own yet. It has no network of this
system's: the hosts its environment names, and every host where that says `connect = "all"`, are reached by the proxy at
its own loopback.

With `base = "box"` beside it the system `box` is the root of that machine: its programs, its users and its files, on a kernel of
their own. What lies in memory is gone with the machine, `/tmp` and `/run` among it; the packages of the system are changed from
a run of it on this kernel. `user = "root"` beneath `[has]` makes its programs root there, for what asks for that; the files stay the
person's, and what is only read stays so.

On macOS and Windows the same definition gives the same Linux. This system's own programs are none of that Linux's: it
runs images (`.oke`) and programs for Linux that need no other file, with the variables the environment names and no
others. A path that begins with a drive has a name beneath `/mnt` there: `C:/work` is `/mnt/c/work`.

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

## What it changed

A run on a branch works on the project as it is at that moment, uncommitted changes included, and the project stays as
it is. A file luban may not read is left out of the branch, and that is said. When its program has ended luban looks at what changed, which takes its time in a large project: Ctrl-C and
`luban stop` do not wait for that. The changes wait for a word:

- `luban diff <run>` shows them: commits, then files. A link is shown as one, and one that leads out of the project is said.
- `luban take <run>` brings them into the project: commits by git's own merge, the rest file by file, joined with what
  has changed here meanwhile. What does not join is said before anything is written: `--mine` has it as it is here,
  `--theirs` as the run has it, and only where both changed the same.
- `luban take --undo <run>` takes that back, for seven days.
- `luban drop <run>` forgets them.

A taking that is ended half-way is completed by taking again, or goes back whole.

What of a run's changes comes, and what does not:

| | |
|---|---|
| commits, branches, tags, stashes | come. Where the project is on another branch than the run began on they are refused as long as files come with them: `git switch` first, or `--files` brings the files alone |
| what was in no commit here | is told of where it is in one of the run's commits, or where the run took it back or removed it |
| files git ignores | stay out unless `--ignored` is given, and are gone with the branch: a `.env` the run wrote is one of them. That is said before; where a run changed nothing else, nothing is taken |
| `.git` itself | is never copied, so hooks and settings of a run do not come. A repository the run made comes by git, into one that git makes here |
| a commit that changes what was only to be read | is not taken, and with it none: `--files` brings the files |
| who may read a file | is as git has it: the right to be executed comes, and what the run changed of a file only you may read is readable as a new file is |

**Taking back** brings what was here before against what is here now. What you changed since stays; where that is in the same
lines, it is said, and `--mine` and `--theirs` settle it. Branches and tags go back where nothing goes on from them; else nothing
does, and `--files` takes the files back and leaves the commits. The run's changes wait for a word again after that. What a run
took into its own branch from one it asked for is not taken back.

A project may have come with its repository, whose settings and hooks name programs for git to start. Luban starts none of
them where it starts a run or shows what one changed. In taking, git does its work in the project as the project's settings
say: a filter, a merge driver, a signature. No hook is run then either.

### Secrets

A run is given the files of the project as they are, `.env` with its keys as well: a program often needs the real thing,
to build, to pack or to call a service. Whoever starts an agent names what it is not to read:

```bash
luban run --agent --hide-secrets-in .env --hide-secrets-in deploy omp
```

On the branch each secret of these files is then a mark, such as `<secret:openai:3f9a>`. The program reads the mark and
cannot use the key; the files of the project are untouched. `hide_secrets_in = [".env"]` says the same in a description.
In a file that is named, every value of four characters or more under a name such as `password` is taken for a secret,
however plain it is, and is hidden wherever else it stands in that file: a plain word or a number where it is a word of
its own.

- What it changed of such a file is taken with the keys where their marks are; what it did not touch is no change.
- Taking never removes such a file: the run did not see what goes with it. A secret that is in it no more is said. Where
  the run has a directory of that name, only `--mine` takes the rest.
- A mark carried to another file is taken as a mark, and `luban take` says so, as it does of a mark in a packed file.
- Commits and tags with marks in their files or their message are not taken, unless with `--marks`: the project's history
  would have marks for keys. Each commit counts, also one whose marks the next took out.
- What it asks for in its turn has marks for the same secrets, whatever was written around them meanwhile. One that was
  hidden once stays hidden from all that works on that branch, also when it is in the file no more.
- The start says which files hold marks, and where no secret was found.
- Secrets git has are given as they are, and that is said: they are in every clone. What was written since is hidden.
- `.git` is given as it is. A secret that `git add` or `git stash` was given and no commit has can be read there; the start
  says so. One that `git add` was given and `git reset` took out again is not looked for: git keeps it until it cleans up
  (`git gc --prune=now` in the project does so at once).
- A name that is a link, or leads through one, hides the secrets of the files it leads to; one that leads out of the project
  is said.

What luban writes or shows by itself (the journal, questions, events, memory, sessions) never holds a secret it knows.
`~/.luban/secrets.toml` adds to what it knows: `names = ["licence"]` for the words before a value.

## Agents

`--agent` says that the program acts for itself: a new agent, named after the program. `--as <name>` says that it is
the agent of that name. An agent asks for runs as a person does, with the same command; each is a run beneath its own,
begins from the files as the agent has them, and gives its changes to the agent's branch when the agent takes them.

No run has more than the one that asked for it: not a file, a host, a variable, memory or time. What is asked for
beyond that is refused, with what would let it.

What luban starts to look at a run's files, as git to compare what was committed, is that run's: it has the run's limits
together with the run and not beside them, stands still while the run is paused, and ends when the run or whoever asked
ends. So of one run one such look is at work at a time and the others wait their turn, each with half of what is left of
the run's memory limit. A run that is over has no programs, and a look at it has the run's limits alone. A machine has
all the memory of its run while it runs: one with a memory limit is looked at once it has ended. Agents that have a name, the one that looks after the system, and who may
do what are in [Agents](11-agents.md).

## This system

`luban setup` says what the system lets luban do, and prepares it once, by an administrator, where that takes one. Where
xlings is installed it prepares what the systems of `luban new` need as well.

| | Linux | macOS | Windows |
|---|---|---|---|
| a branch at the project's own path | after `luban setup` on systems that restrict user namespaces | at another path | at another path |
| `confined` | the same | refused where a person asks for it; agents run on a `branch`, the admin `direct` | the same as on macOS |
| another kernel | with `/dev/kvm` | with Apple silicon and macOS 15; not tried on a real Mac yet | on x86_64, with the Windows Hypervisor Platform switched on |
| a unit no program leaves | where the service manager gives one | a background service may leave it, which `luban ps` marks | yes |

## Luban's own services

Behind the commands are a few small programs: the bus, the manager of runs, the versions of files, the network, the
agents. They are started where they are needed and end when nothing is asked of them, so there is nothing to start or
to stop. One that fails is started again, and what runs goes on meanwhile. One that cannot serve, for want of room or
of a right, says why to whoever needs it, and `luban services` shows that.

```bash
luban services                     # which run
luban show service/runs            # what one does, how long its answers take, and the end of its log
luban services restart runs        # another in its place
```

## Files

Everything is beneath `~/.luban`, or `$LUBAN_HOME`: `environments/`, `programs/`, `runners/`, `agents/`, `may.toml`,
`secrets.toml`; `runs/<number>/` with the description and the end of each run; `versions/`, the histories branches are
made from; `secrets.key`, what marks are told by; `journal.ndjson`, what was asked for and by whom; `log/`, what
luban's services write. `versions/` has copies of whole projects, so nobody else may open the directory where the system knows
such rights; what is kept of a project goes once that is gone.
