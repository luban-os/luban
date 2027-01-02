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
| `asleep` | it is what it was and has no program: only its record is left, and what its program saved ([below](#what-carries-it)) |
| `stopping` | it was asked to end and starts nothing new |
| `ended` | no program of it is left; `luban ps --all` says how: `returned 0`, `ended: past its memory` |
| `lost` | whether one is left cannot be told; it is never taken for ended |

`luban run -C ../app -- make test` begins in another directory, as if luban were started there: the project is the one there, and a file that
is named is looked for from there.

Every program a run starts belongs to it, and so does every run its programs ask for: each is listed beneath the one
that asked. `luban stop` asks a run to end, waits, and ends what is left, with everything beneath it; `luban pause`
holds all of it still. What a program leaves running goes on as the run until it ends or is stopped; where the system
gives luban no way to keep it, it ends with the program, and that is said.

`luban run` waits and returns the program's own status; 128 and the signal's number where the program was ended; 125
where nothing was started, 2 where that waits for the owner's word, 126 where the file cannot be started, 127 where
there is none. The program is at the terminal of whoever starts it, also where that is a program of another run or the
run is beside one in a machine. What is typed there is the program's, an interrupt too: a command in a shell is stopped
by <kbd>Ctrl</kbd>+<kbd>C</kbd>, and the run goes on. `--detach` starts a run that goes on by itself, on a terminal of
its own. It returns once the program runs, or with 125 to 127 where nothing was started: `luban attach <run>` comes to it, <kbd>Ctrl</kbd>+<kbd>\\</kbd> leaves it; once it has ended, `luban show
<run>` has what it wrote there last, for whoever may come to its terminal: a person, the run itself and those above it,
and whoever may `attach` to it, since seeing that a run is there is not reading what stands on its terminal. What the
run writes is shown as it is, except what would move or size the window of whoever looks.

A system made by `luban new` is named without an option: `luban run box -- make` runs a command in `box`, and `luban stop
box` ends what runs there ([a system](03-environments.md#a-system)). Where a program has the name of a system, `luban run -- <name>` means
the program.

### Several at once

`stop`, `pause`, `resume`, `sleep`, `wake`, `renew`, `take` and `drop` take the numbers of several runs, and `luban ps --ids` prints numbers alone:

```bash
luban stop 3 5 9
luban stop $(luban ps --ids)                # all that runs now
luban take $(luban ps --undecided --ids)    # the changes of every run that waits for your word
```

- Each is done by itself. One that cannot be done is told with why, the others are done, and the status is 1.
- You are asked once, with all of them listed. Where the owner's word is needed it is one question: nothing is done before the answer, and the
  answer lets each of them once, in one command or in several. An agent that takes into files of its own is asked about run by run, for what
  comes there is judged part by part.
- `take` goes in the order given, and `take --undo` in the other one: what was taken last goes back first.

What is done after what, and on which condition, is the shell's: `luban run -- make test && luban take 3`.

### What carries it

A run is not the programs that carry it. One that goes on by itself (`--detach`) may go without any and be the same run
afterwards, with its number, its branch and what it was let:

```bash
luban sleep 12       # nothing is left of it but its record; about 0.1 s
luban wake 12        # it goes on where it was, with a program again
luban renew 12       # it goes on with its program as it is now, a newer one, without an end between
```

This is for programs that can go on. An agent program is started again with the words by which it goes on with its last session of
that directory: luban knows them of `omp`, `claude`, `codex` and `gemini`, and `again` in `programs/<name>.toml` says them of any
other. A program that holds something of its own offers `openbus.handover`
([openbus](https://github.com/luban-os/base/blob/main/specs/openbus/SPEC.md), 13): it saves that, and the next one goes on from
there. One that can do neither is refused, and runs on. So is one that has somebody at its terminal or a run at work in it. Where the
next program does not come to it, the one there was goes on. What a program holds is its own to save: luban gives the next one its
rights and its variables anew, as they are then, and keeps no picture of memory. When an agent sleeps by itself:
[Agents](11-agents.md#it-sleeps).

## Where it runs

`--in` names the environment. Three are there from the start:

| | Files | Everything else |
|---|---|---|
| `direct` | the project itself | as for any program |
| `branch` | a branch of the project, found at the project's path | as for any program |
| `confined` | a branch of the project | nothing but what is named |

A command runs `direct` and an agent on a `branch`, unless something says otherwise; the agents luban knows run
`confined` where the system can hold them to it. That is said once for each of them, at a terminal, with the way to have it run
otherwise: `luban run --in branch -- <agent>`, or `in = "branch"` in `~/.luban/programs/<agent>.toml`. `--branch` is short for `--in branch`; asked for in a run that is
confined it is a branch in `confined`, and no weaker environment is given there. `luban run --in 3 -- git status` runs
beside the programs of run 3, on its files, and is ended with it (137). To luban it is a run of its own: it asks as who it
is. What it writes stays as it does for run 3, so `--temp` is refused for a run that has the environment of the one it is
asked in. `luban run --explain` says what would run and
what decided each part of it, and runs nothing.

The project is the top of the git working tree the run is asked for in, or that directory where there is none.

A **confined** run finds, and has nothing else:

- the project, and what its environment and its program name;
- the directories programs of the system cannot do without, and the tools of the person, read-only; xlings where
  `XLINGS_HOME` has it, and of its environments those the `PATH` leads to; what a tool keeps for itself
  (`~/.cargo/registry`, `~/.npm`, …) is readable, and what is written there goes with the run;
- a home, `/tmp` and `/var/tmp` of its own;
- the hosts that are named, through a proxy on its own loopback (`HTTPS_PROXY` and its like say where). A program that
  does not use the proxy reaches nothing. A run has as many connections to hosts at a time as are left for others: 64 where it is alone;
- a way to luban, so that its programs ask for runs of their own.

A variable that looks like a key is not passed unless it is named, and that is said.

An environment of your own is a file, and so is what a program needs each time it runs: files, hosts, tools, a graphics card, a
kernel of its own ([Environments](03-environments.md)). `luban run app.exe` starts a program that was written for another system by
what runs such programs here ([programs of another system](03-environments.md#a-program-of-another-system)).

## What it changed

A run on a branch works on the project as it is at that moment, uncommitted changes included, and the project stays as
it is. A file luban may not read is left out of the branch, and that is said. When its program has ended luban looks at what changed, which takes its time in a large project: Ctrl-C and
`luban stop` do not wait for that. Where the computer lost its power meanwhile, files of the last seconds may be short or empty on a branch, also those
a program had flushed: look at them before they are taken. The changes wait for a word:

- `luban diff <run>` shows them: commits, then files. A link is shown as one, and one that leads out of the project is said.
- `luban take <run>` brings them into the project: commits by git's own merge, the rest file by file, joined with what
  has changed here meanwhile. What does not join is said before anything is written: `--mine` has it as it is here,
  `--theirs` as the run has it, and only where both changed the same.
  A JSON or TOML file and a list of packages (`Cargo.lock`, `package-lock.json`, …) are joined by what they say, and not by their
  lines; what both changed to something else is a conflict there as well. That is a plugin's, `xfs-data`, which comes with luban.
- `luban take --undo <run>` takes that back, for seven days.
- `luban drop <run>` forgets them.

A taking that is ended half-way, or fails there, is completed by taking again, or goes back whole with `--undo`. Until one of the two is
done the run is not dropped: what was here before is known by it alone.

What of a run's changes comes, and what does not:

| | |
|---|---|
| commits, branches, tags, stashes | come. Where the project is on another branch than the run began on they are refused as long as files come with them: `git switch` first, or `--files` brings the files alone |
| what was in no commit here | is told of where it is in one of the run's commits, or where the run took it back or removed it |
| files git ignores | stay out unless `--ignored` is given, and are gone with the branch: a `.env` the run wrote is one of them. That is said before; where a run changed nothing else, nothing is taken |
| `.git` itself | is never copied, so hooks and settings of a run do not come, by whatever spelling of that name (`.Git`, `git~1`). A repository the run made comes by git, into one that git makes here; where there is one by then, only its files come (`--files`) |
| a branch the run gave another history | comes, and that is said: the commits it had stay at `refs/luban/before-run-<run>/` |
| a commit that changes what was only to be read | is not taken, and with it none: `--files` brings the files |
| a file that cannot be read on the branch | was not removed by the run, and what is here of it stays. Nothing is taken until it can be read, or `--mine` takes the rest |
| who may read a file | is as git has it: the right to be executed comes, and what the run changed of a file only you may read is readable as a new file is |

Commits do not come while you are in the middle of a merge, a rebase or a cherry-pick, nor where something is staged that is in no file and that
the run committed as well: both would be lost. Finish that first, or take the files alone.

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

## Windows nobody sees

In an environment with `windows = "virtual"` a program has its windows in memory, and whoever started the run is at them:

```bash
luban run --in try -- ./editor.oke          # and at another terminal, or by an agent:
luban windows 12                            # which windows it has, and whether it asks for a file
luban windows 12 see window.png             # the last one, as a picture
luban windows 12 click 120 40
luban windows 12 type "dear reader"
luban windows 12 press Ctrl+S
luban windows 12 choose letter.txt          # the file it asked for
```

`scroll`, `resize`, `copy`, `paste` and `close` are the rest; `--window` says which window, `--button` and `--times` how it is pressed.
Places are in the window's own units, from its upper left corner, as `luban windows` gives the size. Text comes as from an input
method, in any script; keys are those of a common keyboard. The clipboard is the run's own. A picture is taken once nothing more is
drawn for a moment, so `see` after `click` shows what that changed. The windows are held outside of the run's own memory: 16 programs of
a run have some at a time, of up to 64 MiB for each.

A person has them on their desktop for as long as this command goes on:

```bash
luban windows 12 attach                     # until Ctrl-C, or until the run has ended
luban windows study:12 attach               # of a run on another of your devices
```

The program is not started again and is not told where it is seen. It goes on when the command ends, and its windows are in memory as
before. Whoever attaches last has them; `see`, `click` and the rest are refused meanwhile, and `luban windows` says at which device they
are. Their titles say which run or device they are of, and what is copied in them is on your clipboard as from any confined program
([environments](03-environments.md)). Where the way to the other device breaks, the windows stay as they were for five minutes, grey, and are
the program's again as soon as it is reached; what was typed meanwhile is not sent. The other device has to let yours do things there, as for
`luban at` ([others](13-others.md)).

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
xlings is installed it has that prepare what it makes the systems of `luban new` with.

| | Linux | macOS | Windows |
|---|---|---|---|
| a branch at the project's own path | after `luban setup` on systems that restrict user namespaces | at another path | at another path |
| `confined` | the same; without it from Linux 6.2 on, with [limits](07-host-support.md#where-linux-gives-no-namespace) | yes, at the paths where things lie ([what differs](07-host-support.md#where-a-directory-has-one-name)) | where a person asks for it, with [limits](07-host-support.md#where-a-container-holds-a-run); agents run on a `branch`, the admin `direct` |
| another kernel | with `/dev/kvm` | with Apple silicon and macOS 15 | on x86_64, with the Windows Hypervisor Platform switched on |
| a unit no program leaves | where the service manager gives one | a background service may leave it, which `luban ps` marks | yes |

## What a run does now

```text
$ luban show 12
  It waits for api.example.org, which has not answered for 12s.
run           12
...
```

The first line of `luban show <run>` says what the run does at this moment, or what it waits for, and there is always one:

| It says | When |
|---|---|
| it waits for an answer to question 7 | it, or a run it started, asked for something that is yours to decide |
| it is at the limit of its memory | it has 95 % of what its environment gives it |
| it computes, on 1.9 processors | its programs took that much while `luban show` looked, for a fifth of a second |
| it waits for a host | that was told something a second ago or longer and is silent; known of hosts that luban connects it to (`connect = [...]`) |
| it is paused, rests, is being made ready, was asked to end, goes on at another node | its state says so |
| it is quiet | none of these: it waits for something that luban does not see, as what is typed |

A program reads the same as `doing` (`--json`).

## Why a program crashed

```text
$ luban show 14
⚠  app.oke ended in sum_of: it reached for memory that is not there.
   A pointer that it uses there is null.
   It ended in the same way before, in run 11.
   The same command went well in run 9, and the program was written since.
   Learnt of it: ask whether there is a next one
   run           14
   ...
   stack         sum_of
                 works, 4 times in a row
                 main
   memory        2.5M as it ended, 80M at most
```

Where a program of a run ended and did not return, the first line says why and in which function, and `stack` from which functions it came there. An exception
that nothing caught is found where it was thrown, and a stack that was used up is called that. Several crashes by the same way are one line, with how many
there were. It is kept with the run; a program reads it as `reports` (`--json`), with the place in the file beside each function.

What may lead to the cause follows, from facts alone: what the address says, the runs of this program that ended in the same way, and the last run of the same
command that went well, with what has changed since. The same way to the same end is one problem, whatever the run, its arguments and the build; it has a name
as `problem-af63b79ae9d5`. What solved it is kept under that name and said where it comes again, whether a person or an agent wrote it:
`luban remember "ask whether there is a next one" --about problem-af63b79ae9d5` ([11](11-agents.md#what-is-learnt)). All of it is there without an agent.

`luban debug` lists the problems of all the runs that are kept, and `luban debug 14` has all that was written down of one run:

```bash
luban debug                         # each problem once: where it was, how often, when last, in which runs, and whether its command went well since
luban debug 14                      # one run: every function with its place in the file, the address, the memory, and how much the computer had left
luban debug problem-af63b79ae9d5    # one problem over all its runs
```

Of a run in the background the end of what it wrote is there as well, the last 4 KB of both outputs, whether it crashed or only failed: nobody else saw it.
What a run wrote that was waited for went to whoever waited, and is not kept.

It is known of images, and of programs built upon openkal: what runs them writes it down as they end, and the program does nothing for it. A program of
the system's own, as its `python3`, and one in a machine leave nothing, and `luban show` says how they ended.

### Once more

`luban debug again 14` runs what run 14 was once more: the same command, in the environment of that name, on a branch that is dropped as it ends. Nothing it
does stays. Where run 14 was on a branch, the files are those it began with, whatever was written since and whatever became of its changes; else they are as
they are now, and that is said. At the end stands whether it ended as the first one did.

```bash
luban debug again 14                # It crashed as run 14 did: cart.oke: it reached for memory that is not there, in total
```

Its input, the network, the clock and the order of its threads are those of now. An agent is not run again: what it was told is not all it knew. Nor is one in
another run's environment.

## Luban's own services

Behind the commands are a few small programs: the bus, the manager of runs, the versions of files, the network, the
agents. They are started where they are needed and end when nothing is asked of them, so there is nothing to start or
to stop. One that fails is started again, and what runs goes on meanwhile. One that cannot serve, for want of room or
of a right, says why to whoever needs it, and `luban services` shows that.

```bash
luban services                     # which run
luban show service/runs            # what one does, how long its answers take, and the end of its log
luban services restart runs        # another in its place
luban services start               # those that are there without being asked for: for what a computer starts with
```

## Files

Everything is beneath `~/.luban`, or `$LUBAN_HOME`: `settings.toml` and `choices.json`, what was chosen and by whom; `tradeoffs.toml` and `rules.json`, rules for trade-offs and how they stand; `environments/`, `links.toml`, `programs/`, `runners/`, `agents/`, `may.toml`,
`secrets.toml`; `systems/`, what was agreed to of systems and what each of their generations was made from; `runs/<number>/` with the description and the end of each run; `versions/`, the histories branches are
made from; `keys/` and `node/`, who speaks for this system and what was agreed on ([13](13-others.md)); `standby/`, agents of your other nodes that can go on here; `secrets.key`, what marks
are told by; `journal.ndjson`, what was asked for and by whom; `log/`, what luban's services write. `versions/` has copies of whole projects, so nobody else may open the directory where the system knows
such rights; what is kept of a project goes once that is gone. The files of its last branch stay there too, so that the next one is
made of what changed since: of a project nobody used for a week they go, and before that where all of them take more than 10 GB or
more than a tenth of what the disk has free.

On Windows, and for a smaller project elsewhere, a branch is a copy of the project's files, and making many files takes Windows
seconds. `luban tradeoff set xfs.spare on` has one made beforehand, while nothing is asked of luban: the next branch takes it, and only what
changed since is written. It takes the room of the project's files once more, within the limits above. It is off until you say so,
and `off` lets the copies go.

## Trade-offs

Some choices have no better side: a copy of a project that is kept ready makes the next branch quick, and takes room on the disk.
`luban tradeoff` lists these, with what each gives, what it costs and how it is:

```bash
luban tradeoff                         # all of them
luban tradeoff xfs.spare               # one: what it gives and costs, what it can be, and who chose it
luban tradeoff set xfs.spare on        # choose
luban tradeoff set xfs.spare default   # as if nobody had chosen
```

| Trade-off | Without a choice | Gives | Costs |
|---|---|---|---|
| `luban.prefer` | `balanced` | `speed`, `latency`, `memory` or `power`, in all of them at once | the others |
| `xfs.spare` | `off` | the next branch of a project is there at once | the room of its files once more |
| `xfs.age` | `7d` | longer: a branch made days later begins with what is there | longer: the room stays taken |
| `xfs.size` | `10G` | more: more projects have a branch soon | more: room |

`luban.prefer` is the one the others follow: with `speed` a copy is kept ready and more of it stays longer, with `memory` less does. One that was chosen by
itself stays as it was chosen. What is started is told as well: an image may read itself in ahead, or not (`KAL_RESOURCES`), and a value of your own there
goes first.

Nothing of this changes by itself. A choice is a line in `settings.toml`; it holds at once, and a person may write it there as well. The admin
agent sees all of them and can suggest one. Before it changes one it asks, unless `may.toml` says otherwise ([11](11-agents.md#maytoml)), and
`luban events` tells of each change and whose it was.

### Chosen by themselves

Where a side is right at some times and not at others, a person writes a rule: when it is looked at, what has to be so, and what is chosen then.

```bash
luban tradeoff rule "large builds" --on run.started --if "run.command is make*" --set xfs.spare=on
luban tradeoff rule "little room" --on disk --if "disk.free < 10%" --for 5m --set xfs.size=1G
luban tradeoff rules                   # each of them: whether it holds, and how many of the last runs it fits
luban tradeoff rule "large builds" --remove
```

They are written into `~/.luban/tradeoffs.toml`, where a person may write them as well:

```toml
[[rule]]
name  = "large builds"
on    = "run.started"
if    = { "run.command" = "make*", "run.environment" = "work" }
set   = { "xfs.spare" = "on" }
until = "run.ended"
```

| `on` | It is looked at | It holds |
|---|---|---|
| `run.started` | as a run starts: `run.command`, `run.program`, `run.environment`, `run.directory`, `run.agent`, where `*` stands for anything | until all such runs have ended |
| `memory`, `disk` | every five seconds while something runs: `memory.free` and `disk.free`, compared with a size (`>= 8G`) or a part (`< 10%`) | as long as it is so; `for` says for how long it has to be so first |

- A rule chooses what `luban tradeoff` lists, and nothing else. What somebody chose themselves stands before it; of two rules the later one counts.
- One that holds stays for half a minute at least. One that goes back and forth three times in an hour is let go, and `luban events` says so.
- An agent asks before it writes one, as before it chooses.

What always has a better side is not in the list: luban does it without asking. The boundary of a run is not in it either, nor is what luban
said it keeps.
