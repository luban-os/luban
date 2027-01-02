# Changes

What a person who has luban finds changed, the newest first. A release has the section of its version.

## Next

- **`luban show <run>` begins with what the run does now, or what it waits for**: an answer of yours, a host that is silent, the end of its memory, or that it
  computes, and on how many processors ([10](docs/10-runs.md#what-a-run-does-now)).
- **`luban show <run>` says why a program crashed and where**: the reason, the function and those it came through, also of an exception that nothing
  caught. It says in which runs it was the same, when the command last went well and what has changed since, and what was learnt of it. An agent knows a crash
  again by where it was, not by the words it is told in. `luban debug` lists the problems of all runs, each once, and says whether the command went well since
  ([10](docs/10-runs.md#why-a-program-crashed)).
- **`luban debug again <run>` runs it once more with the files it began with**, on a branch that is dropped, and says whether it ends in the same way
  ([10](docs/10-runs.md#once-more)).
- **`luban tradeoff` lists the choices that have no better side**, with what each gives and what it costs: a copy of each project kept ready for its next
  branch, how long what is kept for branches stays, and how much it may take. `luban tradeoff set xfs.age 30d` chooses, and `luban tradeoff set luban.prefer speed` has all
  of them lean to one side: speed, latency, memory or power. Without a choice all is as it was. An
  agent sees them and asks before it changes one. A rule chooses by itself where you write one: `luban tradeoff rule "large builds" --on run.started --if
  "run.command is make*" --set xfs.spare=on` ([10](docs/10-runs.md#trade-offs)).
- **A system that is written into a file leaves out what is in a cache**, `.cache` of each person as well as `/var/cache`: it can be made again.
- **One command takes several runs**: `luban stop 3 5 9`, and `pause`, `resume`, `sleep`, `wake`, `renew`, `take` and `drop` likewise. Each is done by
  itself, and whoever has to agree is asked once, with all of them. `luban ps --ids` and `luban ps --undecided` give the numbers to a shell:
  `luban take $(luban ps --undecided --ids)` ([10](docs/10-runs.md#several-at-once)).
- **`luban stop --all` shows what it would end and asks once**, as does `luban stop <system>` where several runs are in it. `--yes` leaves the question
  out, and where nobody is at a terminal nothing is asked. A run that is named by its number ends at once, as before.
- **A large picture from another computer holds nothing up**: a window of 3840 by 2160 is seen after 0.3 to 0.5 s over a slow Wi-Fi, where it took 1.6 to
  3.6 s, and becomes exact part by part.
- **Every reason is in Chinese for whoever reads Chinese**: 559 that the services give, as of a run that cannot be taken back or a directory that
  cannot be given, were said in English. What an agent asks the owner for is in Chinese too, sentence by sentence, with what the agent chose as it
  wrote it.
- **A file chosen to save under keeps what it holds until the program writes**: a program that fails before then has lost nothing of it. The program gives
  the file its length ([93](docs/93-desktop-pick.md#answered)).
- **An agent is told at its start that several steps are one script** of luban's commands.
- **`luban run -C <directory>`** begins in another directory.
- **Experiments are off until they are turned on**, in one place: `luban setup --try move`, `--try none`. Until then they are in no list, and
  `luban node set --try` is no more.
- **Action flows are gone**: `luban aflow`, `luban help --types` and the program `luban-aflow`. In two trials with a real model every task came out
  right with them and without. With them a task took 15 to 30 % longer and cost 1.6 to 2.8 times as much, and in a task that asks several times they
  saved about one question to the owner. What they were for is done by commands that take several runs at once, `luban ps --ids`, `luban run -C` and a
  script of ordinary commands ([94](docs/94-for-programs.md#several-steps-at-once)).
- **A run uses the devices of another computer of yours**: its sound, its microphone, its screen with what is typed and pointed with there.
  `devices = ["display@study", "audio@study"]` in an environment is all there is to write. The window there says whose it is, is listed by
  `luban node`, and is closed by whoever is there ([13](docs/13-others.md#a-device-of-one-used-from-another)). What changes as a whole again and again,
  as a film or a game does, goes as video and is exact once it stands still: 3840 by 2160 at 120 pictures a second on a link of 50 Mbit/s with a
  GeForce RTX 4080 at both ends, at 86 with an Apple M1 Pro.
- **What a held run may have of the computer it was started on is said outside**, when it is started: `--host=none`, `ask`, `common` or `all`, or
  `host` in an environment. Within it `luban host -- git push` runs a command there, `luban host open` opens a link, and the prompt says so
  ([03](docs/03-environments.md#the-computer-outside)).
- **One admin looks after all your computers**, where you choose so: `luban node set --admin study`. An agent of one may be a guest at another.
- **A run goes on at another computer of yours**, an experiment: with its branch and the session of its agent, and at one of the two alone
  ([13](docs/13-others.md#a-run-goes-on-at-another-device)).
- **Two computers behind routers come to reach one another directly**, by datagrams, where a third one joined them before; what is under way goes
  on over it. `luban node` says how each is reached and how long a word there and back takes. Where something is lost on the way, a file no longer
  holds up what is typed.
- **`devices = ["codec"]`** gives a run video, encoded and decoded by the system's hardware where there is some.
- **What a run is given beneath your home it finds beneath its own** (`HOME`), on every system.

## 2027.1.1.1

- **`confined` on macOS.** A run has the files, the programs and the network it was given and nothing else, held by the system's sandbox:
  no other file, no list of what runs, no clipboard, no keys. Agents luban knows run so by themselves, as on Linux. Directories are at their
  own paths there, and Xcode is given where an environment names it. Plugins that did not come with luban run as well.
- **`confined` without an administrator on Linux 6.2 and later**, where programs get no namespace. Known of it: a part of a directory that
  is written cannot be hidden there. A run that asks for that is refused with the part's name, and an agent luban knows works on a branch.
- **`confined` on Windows**, where a person asks for it: `luban run --in confined`. The system holds a run in a container of its own. `git` and
  `node` do not work in one for a person who is no administrator, so agents work on a branch there as before.
- **A Linux of the run's own is a Linux on macOS and Windows too** (`kernel = "linux"`). It had this system's `/usr` and `/bin`, whose
  programs it cannot start: `cat` was a program for macOS, and a script found no `/bin/sh`. It has a shell, the common tools and a `luban`
  of its own now, and says of a program for another system what it is. Your variables that name no path of this system are passed.
- **On a Mac the machines were tried for the first time**, on Apple silicon with macOS 15.5: the first program starts after half a second.
- **A program beside a run begins where the run did**, where you ask from a directory the run does not have. It was refused.
- **`luban setup` asks for an administrator only where the kernel holds nothing without one**, and `luban setup --check --json` says of
  files, programs and the network whether each is held.
- **A directory whose changes cannot be kept apart is only read**, as was said of it. The run was refused instead, and so was a run that
  one started.
- **`luban diff` says what a run left that is not recorded**: a socket, a file that may not be read, and directories more than 1,024 levels
  deep. Before, only `luban take` said it, and a directory of some thousand levels kept both busy for minutes.
- **`codex` works in a `confined` run on macOS**, and on Linux where programs get no namespace: it is started without the sandbox it makes
  itself, for none can be made within the run's. `own_sandbox` in `programs/<name>.toml` says the same of another program.
- **The admin can give permissions that last**, in the kinds of things you left to it: `luban allow 4 --admin`, offered once you let the
  like before. They end after 7 days without use and after 90 days at most. `luban may` lists them, and `luban deny` takes them back.
- **Machines on a link find each other** also where one of them has sent nothing yet.
- **An upgrade of a system is one step.** The new generation is made whole beside the one in effect and tried there; until it takes its
  place nothing begins in it, and an upgrade that fails or is interrupted leaves the system as it was. A run keeps the generation it
  began with, `luban run --in box@3` has the packages of another, and `luban rollback` leads to what the present one was made from.
  Takes xlings 2026.12.31.1: `xlings self update`.
- **The Tab key completes luban's commands** in bash, zsh, fish and PowerShell, with the numbers of runs and questions and the names of
  agents and environments: `luban setup --completion <shell>`.
- **What luban answers is in Chinese as well**, where the help is: what a command did, how a run stands, why something was refused, and
  what can be done next. Names, commands and what others wrote stay as they are, some of the rarer reasons are still in English, and a program
  (`--json`) is told the same as before.
- **The windows of a run on your desktop for a while, also from another of your devices**: `luban windows 12 attach`, `luban windows study:12 attach`.
  The program goes on where it runs and is not started again. A connection that breaks is taken up again, and until then the windows stay.
- **Action flows**, an experiment: `luban aflow tidy.ts --may irreversible@run.stop` runs code that asks for one thing after another, within bounds stated
  before; whoever is asked is asked once, about all of it, and `--try` says what it would do. They are gone in the release after this one.
- **An agent luban knows says once that it is held**: the first time it runs `confined` at a terminal, with the way to run it otherwise. While the
  size of a download is not known, no total is told.
- **Homebrew's `/opt` is a person's own on macOS**: a `confined` run has it where the environment names it,
  `files = [{ at = "/opt/homebrew" }]`.
- **Several runs started at the same moment all begin at once.** One in some sixty waited for five seconds, and could not reach luban afterwards.
- **Luban is one file for every system**: `luban.okb` has all its programs, for x86_64 and for arm64, and each plugin is one file as well. A
  release has it alone beside the packages, which hold the same with what belongs to one system.
- **On Windows programs know your time zone.** Every ok image showed universal time.
- **A Linux of a run's own that has the screen or sound begins at once.** It waited ten seconds for them.
- **A service of luban's that cannot be started is tried seldom**, after 1 second, then 2, 4 and at most 30. Where there was no memory for it, it
  was tried some sixteen times a second and took what the others needed.

## 2026.12.31.1

- **Luban works where Linux gives no namespace**: on a computer no administrator has set up, and in a container. A branch is at the project's
  own path, and systems are made, entered and worked in there. Nothing holds a program to what it was given then: `confined` is refused as
  before, and `luban show <run>` says that a run is held by agreement alone. `luban setup` still brings the boundary where an administrator
  can. x86_64 and aarch64.
- **A branch is made where the system refuses a second name for a file**, by copying it.

## 2026.12.30.1

- **The help is ordered.** `luban help` has the commands in seven categories, `luban help changes` one of them, a row for each command, and
  `luban run --help` examples first and the options by what they are for. What a command does to the world, and whether that can be taken
  back, is said there, and with `--all` in the lists as well.
- **In Chinese as well.** The help is in the language of the system; `luban setup --language zh`, or `en`, says otherwise.
- **Drawn at a terminal**: signs for what was done and what was not, colour, and rows that keep to the window. In a pipe, and for a coding
  agent, the same words are plain lines. `NO_COLOR` is heeded. **What a script reads is `--json`**: the lines for a person changed.
- **A list has one row for each thing, however wide the window is.** Where it is narrow, `luban ps`, `agent`, `may`, `search` and the others
  leave out the columns that are looked for the least. All of one thing is where that is shown: `luban show 12`, `luban may g123456`.
- **What can be done next stands beneath the answer, as commands.** `luban ps` ends with the runs whose changes wait for you, `luban diff`
  with `take` and `drop`, and a run on a branch, at a terminal, with what looks at its changes and what takes them.
- **`luban new` says from the start what it is at**, on one line with one share that only rises. A system another command is making is said to
  be made now, by `luban ls` and `luban status`.
- **A command that is none names the one that was meant**: `luban list` says `luban ls`, `luban undo` says `luban take --undo`.
- **Two computers become yours with one command.** `luban node pair` at both: they find each other, show the same six digits, and once you
  said yes at both, each is used from the other. It took four commands and two files before, which still do.
- **`luban at study:work/app run -- make`** runs in a directory of the other computer.
- **`luban port study:3000`** has a port of the other computer here, for as long as the command goes on.
- **Questions of your other computers are answered here.** `luban may` shows what waits there as well, and `luban allow study:4` answers it.
- **Where another computer was found is kept.** One that was reached by an address you gave, and does not say it by itself, is found
  there again after a start, and gone to where nobody can come here.
- **An answer that is not as it should be ends the connection and nothing else.** Another node, also one that is not yours, could end
  this computer's service of the network by it. Known of 2026.12.28.1 and 2026.12.29.1.
- **Other settings of the node hold at once**: `luban node set` took between five and six seconds, and takes less than one.
- **`luban node rm` ends what is open to that computer**: a command that runs there, or a port. It went on until it ended by itself.
- **What lasts is in one list.** `luban may` shows every grant that holds for longer than one answer, whoever let it: whose it is, for how
  long, when it was used last, and by what word it is taken back. `luban deny` takes back one of `may.toml` as well, and changes nothing
  else of that file. For a program it is `lasting` in `luban may --json`.
- **A question that is over is an event**, `question over`: the run that asked has ended, or the time it was let for has passed.
- **What becomes of a system is an event**: `system made`, `system changed` (another generation), `system removed`, `system failed`, also where
  the systems are in a Linux of their own.
- **What a program may count on is written down** ([docs/94-for-programs.md](docs/94-for-programs.md)). With `--json` standard output has one
  answer, whatever the command and however it ends: words that do not read, a refusal and a command that has nothing to say to a person are
  JSON as well. `luban --version --json` has `interface`, a number that rises only when something a program reads goes away or changes its
  meaning; `luban setup --check --json` says of each ability whether it is there, what is missing and what brings it.
- **`--steps` is for a program that shows how far something is**: a line of JSON for each step as it begins and ends, with how much of it is
  done where that is known, and the answer in the last. `luban new`, `upgrade`, `rollback`, `rm`, `import`, `export` and `write` have such steps.
- **`luban --json agent new dev`** reads as it is meant: `--json` before a command of two words was taken for the end of the first.

## 2026.12.29.1

- **On Windows luban starts from every shell.** Installed with xlings, 2026.12.28.1 answered `okrun: run cannot be opened` in PowerShell
  and in Git Bash, from the second start on: the name it was started under was that of what xlings puts on the path, and what luban
  starts with was looked for beside that.
- **A node knows whom it knew after a loss of power.** Its cards were written again whenever something passed with whoever's they
  are, and a file that is written so may hold nothing but zeros where the power goes in that moment: rarely, a node forgot another and
  got no letters by it. Known of 2026.12.28.1. The record of a run is kept in the same way now.

## 2026.12.28.1

The second preview: agents that sleep, sign, and agree with others; systems that are environments; windows and a network for what
runs in a machine. What is written on the disk may still change until the first release that is no preview. It takes the place of
2026.12.25.1 and can go back to it.

- **An agent sleeps when it has nothing in hand**, and is there again as the same one when it is spoken to or when something happens
  that it is woken by: `wake`, `limit` and `idle` in `agent.toml`, or `--wake`, `--limit`, `--idle`. `luban sleep`, `wake` and `renew`
  do it by hand for a run that goes on by itself; `renew` goes on with a newer program, and nothing it has in hand is lost.
- **Agents agree with others** ([docs/13-others.md](docs/13-others.md)): `luban matter` asks somebody to do something, takes it on, gives
  what came of it and says how it went; `luban task` has open tasks, `luban work` a record others can check, `luban relation` how far an
  agent goes with somebody unasked. Two agents of one system do it without any connection.
- **`luban node`**: this installation among others. Two that know each other's card need no server, though nobody can come to one of
  them; what goes between them is sealed for whoever it is to.
- **`luban at study ps`**: any command of luban's at another computer of yours, with this terminal, once `luban node set --lets domain` was
  said there. An agent goes to another computer with its key: `luban agent export dev ./dev --with-key`, `luban agent import ./dev`.
- **An agent goes on elsewhere when its computer is lost**: `luban agent set dev --standby study` keeps another node of yours ready for it,
  `luban at study agent takeover dev` lets it go on there. With `--lease 10m` it does so by itself, once it is held still here.
- **What was done in public lies beside the work**: `luban work place` writes `wipublic/` into the project, and whoever has the project
  finds its open tasks, its works and whom to write to.
- **What came from outside is told as that**, and whoever read it asks for what others would have of it: `model` in `may.toml` is `open`,
  `guarded` (without a word) or `strict`, and `[models]` narrower for one agent. `outside = true` in an environment says it from the start.
- The owner, the node and each agent sign by keys of their own: `luban agent keys` and `rekey`.
- A JSON or TOML file and a list of packages that both sides changed are joined by what they say when a run is taken.
- `luban ps` answers in the time of a glance with thousands of runs.
- **A system is an environment**: `luban enter box`, `luban run box -- make` and `luban run --in box` are runs, with all that a
  run has (`luban ps`, `luban stop`, limits, `--detach`, `--branch`), and start in the project they are asked for in. They start in
  about 0.2 s. `--temp` lets what is written go; a run that has the environment of the one it is asked in has no `--temp`. One's own environment is laid over a system by `base = "box"`.
- In a system one is its user of the same number, made as `user` where there is none, and no longer root. `/tmp`, `/run` and the
  processes are each run's own; a run has this host's name.
- A system runs on a kernel of its own by `base = "box"` with `kernel = "linux"`: the machine's root is the system itself, and
  `user = "root"` makes one root there. It needs the package `linux-kernel-virt`, and no longer `qemu-system`.
- `proxy = "..."` in an environment names the only way out.
- **`luban new`, `ls`, `search`, `status`, `config`, `history`, `upgrade`, `rollback` and `rm` are luban's own commands now**, with one
  help, `--json` for each of them, and from inside a run by the same rules as everything else: an agent waits for your word. A system
  that cannot be made, or in which nothing runs, leaves nothing; an upgrade that does not work is undone, and one that is gone back
  from can be made again.
- **`luban export`, `import` and `write` are luban's own commands now** ([docs/05-images.md](docs/05-images.md)). A `.luban` file carries
  the packages of a system and makes the same system without a network; before it is made you are asked whether you trust it, and
  `--yes` answers. A computer starts from an image with the system's own `/sbin/init`: a system without one is not written as such, and
  the kernel is the one in the system, or `--kernel`. A `.iso` and a `.img` hold the system as it is in effect, and no generations.
  An export waits until nothing runs in the system. An import says how many packages it adds to the store your systems
  share. `write` looks at the drive again right before it writes, and takes its serial number from udev.
  `--boot` and boot profiles are gone, and so is the choice of a system at boot. None of the three is done for a run.
- How runs are in a system is an environment you write, `~/.luban/environments/<system>.toml`. `luban config <system>` shows it, and
  begins it with `--write`; what was settled before is taken over there. `luban config` has no other options: the login shell, the
  time zone and the users are changed in the system by its own programs.
- **No password you did not choose**: a user made without one cannot log in with one. `--password-stdin` takes the place of
  `--password-file`. A desktop is made without a user of its own where none is named.
- Gone: systems on another carrier (`--carrier`, WSL, ssh), `mode`, `persist`, `on-close`, `enter`, policies and presets as settings of
  a system, `luban boot`, `display`, `logs` and `interface`, `--as` before a command, `enter --user`, `config --mode`, and the window of a desktop. A
  desktop can still be made, and is entered at its console.
- luban is no longer put into a system: a run in it is given luban by the one who starts it.
- **On macOS and Windows systems are luban's own as well**: they are in one Linux, a machine of luban's, whose files are on a disk of
  its own ([docs/12-systems.md](docs/12-systems.md#where-this-system-is-no-linux)). Those of the older program are not taken over, and
  that program is gone from the package: export them with the luban that has it. It needs the package `linux-kernel-virt`.
- `disk = true` beside `kernel = "linux"` in an environment gives that Linux files of its own, which stay; whoever works in it is in
  one machine.
- **A machine has a network card**: any program in it connects, `ssh`, `git` and those that know no proxy among them, and luban makes
  each connection by the name of its host. It has the graphics cards where the environment names them.
- **Machines are on a network with one another**: `link = "home"` in an environment, or `luban run --link home`; `luban link` shows who is
  on it, and moves a machine to another as a computer is carried elsewhere. `~/.luban/links.toml` gives a link its router, delay and loss.
- `clock = "+40d"` in an environment sets a machine's clock forty days ahead. The time of day in a machine and in a system is that of
  this computer's zone.
- **What luban says is done is there after a loss of power**, the number of a run among it. It was said before the disk had it.
- **Programs have windows**: `windows = true` in an environment gives its programs windows on this desktop, on Linux (Wayland or X11),
  macOS and Windows, and nothing else of the desktop; a file a person chooses for one is given to it by that. `windows = "virtual"` has them in memory,
  and `luban windows <run>` shows them as pictures and uses them: an agent tries a program that way, with nothing on your screen.
- `devices` names a screen (`display`, `input`), `gamepad`, `audio` and `microphone` beside `gpu`; their providers come with luban. In a Linux of
  a run's own the screen is a monitor, on which a desktop runs.
- A second branch of a project that has not changed takes no time for its files, and one after a few changes that of those. When a run
  on a branch ends, only what it changed is looked at, where the system tells (Linux).
- A file that takes the place of another when a run is taken is read and written by whoever could use that one (Linux, macOS, Windows).
- After an upgrade the services are those of the new luban from its first command on, and what runs goes on. The older ones answered
  until nothing was asked of them.
- What a project holds that is an ok image starts on a branch of it: `luban run --branch -- ./tool.oke` (Linux).
- A project that an editor or `git gc` is writing is waited for, up to ten seconds, where a run on a branch was refused.
- A run asked for in one whose hosts are named reaches them as that one does: its variables and its environment name no other proxy.
- A run has as many connections to hosts at a time as are left for others, and waits for at most 256 answers of luban's: one that
  asks without end holds up no other.
- The name of an environment is one that a file can have: no `/`, `\` or `:` in it.
- A bus that stands still holds up no command: that is said within seconds, and another takes its place. No run is taken for lost
  meanwhile, as it was on macOS.
- What is left on a branch is found out though a service ended at that moment, or the branch was held still: nobody was told of it before,
  and `luban show` had no number of files.
- A branch of a project is made while others work in that, `git gc` among them: it was refused where a directory went meanwhile.
- A system from before systems had packages of their own is not moved any more, and the first one that a luban up to 2026.12.5.2 made on
  a computer is such a one. It comes over as a file, with what is in it: `xlings install luban@2026.12.5.2`, `luban export box`, then with
  this luban `luban import box.luban --name box-2`. The others are worked in as they are, and by the older luban still.
- A program in an environment that gives only what it names finds its terminal by a name (`tty`, `tmux`).
- What a run closes behind it, as Go does with the modules it fetches, goes with the run. Its files stayed in `~/.luban` for ever before.
- **Many runs begin at once**: as many are started together as there are processors, and the others wait for their turn; 500 at once
  all run, where some were given up after ten seconds. `luban run --detach` returns once the program runs, and says with its status where
  nothing was started.

Known: on macOS and Windows no run is `confined` yet, and luban refuses it where a person asks for it; no machine was started on a
real Mac yet. xlings 2026.12.28.2 may end at its start in a run that is `confined`; 2026.12.29.1 does not. A system in a machine,
which it is on macOS and Windows, needs `linux-kernel-virt` 6.12.112-r4 or later, and so does sound in a machine. As before, a
Vulkan program that uses a group of cards may end on NVIDIA's, a program that makes itself a background service leaves its run where
the system gives luban no control group, and the first branch of a project of 50,000 files takes some seconds.

## 2026.12.25.1

The first preview of luban as it is now: every program is started as a run, with an environment that gives it what is named.
It is for a system without a desktop, Linux first; what is written on the disk may change until the first release that is no
preview, and says so here when it does.

- **`luban run`** starts a program where you are, on a branch of the project (`--branch`), or with nothing else of yours
  (`--in confined`). What it changed waits: `luban diff`, `luban take`, `luban drop`. What was taken goes back:
  `luban take --undo`.
- **An environment is a file** in `~/.luban/environments/`: files, hosts, tools, graphics cards, limits, a Linux of its own.
- **Agents** are programs with a name of their own: `luban agent new`, what they remember, what they may do, who is asked.
- **Graphics cards**: `devices = ["gpu"]` gives a run the cards of this system, by a provider for each program.
- **Linux, macOS and Windows** by the same programs. Another Linux in a machine: Linux with KVM and Windows; on macOS it was
  never started on a Mac yet.
- `luban setup --undo` takes back what was prepared and removes what luban keeps of yours, after it has said what that is.
- Systems of their own (`luban new`, `enter`, `ls` and the others) work as before: `luban help systems`.

Known: a Vulkan program that uses a group of cards may end on NVIDIA's; a program that makes itself a background service leaves
its run where the system gives luban no control group; the first branch of a project of 50,000 files takes some seconds.
