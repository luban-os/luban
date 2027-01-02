# 11 — Agents, and who may do what

**English** | [简体中文](zh/11-agents.md)

People and agents use the same commands and are told the same; what differs is what each may do. A system has one
**owner**, the end of its responsibility, and an **admin** that looks after it from day to day. By default the owner is
the person and the admin is an agent that luban keeps running.

```bash
luban me                 # who this is and for whom, what they may do, and what waits for them
luban admin              # come to the agent that looks after the system; Ctrl-\ leaves it
luban agent              # every agent: its program, where it runs, who started it
luban agent tell dev the build is red    # a line on its terminal, with who says it
luban may                # what waits for a word
luban allow 4            # let it be done once; --for 2h, --always
luban help --json        # every command, its words, and what it does to the world
luban stop 3 5 9         # one thing done to several runs, which is one question where one is needed
```

## An agent is a name

`luban agent new dev --purpose "to write the tests" -- omp` makes one. What it was let, what it did, its home and what it
knows go with the name. The program is its body, and the model an argument of that: `luban agent set dev -- codex` gives
it another, and it stays the same agent. `luban run --as dev` starts it; an agent does one thing at a time.

`~/.luban/agents/<name>/agent.toml` holds the definition, a description of a run ([Runs](10-runs.md)) with a few words more:

```toml
purpose = "to write the tests"    # told to its program, with who it is and how it asks
program = ["omp"]
in      = "confined"
when    = "asked"                 # `always`: it is there whenever luban is
tick    = "30m"                   # it looks around after so long without an event; `never`
wake    = ["message", "run failed", "every 6h"]    # what brings it back, or starts it
limit   = "40/day"                # how often that may be
idle    = "10m"                   # it sleeps after so long with nothing in hand
standby = "study"                 # another node of yours that can go on with it (13)
lease   = "10m"                   # it goes on there by itself, after so long without a word between the two
trusts  = 5                       # how often in thirty days it may come to agree with somebody unasked, at most
hide_secrets_in = [".env"]        # files whose secrets it is given as marks
```

Whoever says from within a run which program an agent is, where it runs or whether it is always there says what luban
starts beside that run, and is judged as for `run.beside`.

### It goes on

An agent has a **self**: a number of its own and a history in which each line names the one before by its digest, so a
line that was changed or taken out is found ([openself](https://github.com/luban-os/agentsys/blob/main/docs/self.md)).
A program, a model or a machine can be another; the self stays.

```bash
luban agent history dev                            # what became of it, and whether the history holds
luban agent fork dev docs --about git -- omp       # another agent, with what dev knows of git; --all
luban agent export dev ./dev                       # its self, memory and skills, to carry to another machine
luban agent import ./dev                           # there; one that went on elsewhere replaces the one it went on from
```

A fork is given nothing dev was let, and nothing it keeps to itself (`luban remember --private`). A copy that did not
go on from the one that is here is refused; `--as <name>` is for one whose name is taken by another. What is brought does
not act by itself: of its definition come what it is for, its program and its `tick`, and where it runs and whether it is
always there are said here. How one goes on where a computer was lost is said [there](13-others.md#an-agent-whose-computer-is-lost). The self of an admin becomes the admin of this system only with `--as admin`, and with the
program that is chosen here.

### It sleeps

An agent with nothing in hand needs no program. With `idle` it sleeps: its run is `asleep`, and holds a few kilobytes on the disk. It is
there again, as the same agent in the same run, when it is spoken to (`luban agent tell`) or when something happens that `wake`
names: `message`, what an event is called (`run failed`), or `every 30m`. It is told what woke it. Each time costs something, so `limit`
bounds how often a day; and somebody it has nothing to do with wakes nobody. It does not sleep with a run of its own at work or somebody
at its terminal, nor where its program cannot go on ([what carries it](10-runs.md#what-carries-it)).

Ten thousand that sleep take about one hundredth of a processor and tens of megabytes; one is back about 20 ms after it was spoken
to, and then as long as its program takes to start.

### The admin

`agent/admin` is there from the start and has no program until a person chooses one of those installed, on the first
`luban admin`. It then runs whenever luban does: it is started again when it ends, but not when somebody stopped it, and
not for ever when it ends at once each time. It is an agent like any other but for what it was given. It runs `confined`
unless its definition says another environment; where what is held cannot work (Windows), it runs
`direct`, and its run says so.

## What one may do

Each command has an effect: `read`, `reversible`, `irreversible` (it cannot be taken back) or `external` (it reaches
outside). By these and by whose the thing is, it is decided:

1. What is one's own, a run and all it asked for, is one's own to handle, within the run's environment.
2. Of what is somebody else's, one that has no such task is told nothing, not even that it is there.
3. What a grant covers is done. For the rest the owner is asked.
4. The owner may do everything. An agent that is the owner stays beneath `cap`.

**Who asks is told by the way it asks.** Each run has a way to luban of its own, and what comes by it is that run, whatever
its program says of itself. A `confined` run has no other way: who it is, is held. A program in `direct` or `branch` has
all that the person has and can ask as the person does: there who it is, is agreed, and what it may do is a rule for those
who keep to it.

**Nobody starts one that may do more than they may.** What an agent was given counts as far as whoever started it may do
the same, up to the owner, at the moment it asks. What the admin may do to others is not passed on by itself; `luban run
--may "reversible@run.*#runs"` passes on that much. What the admin asks for first is asked for those it started as well,
and what is never let to it is never let to them.

**Whoever sees what runs may stop it.** Stopping takes nothing away, so it needs no word, whatever `cap` and `may.toml`
say. `luban stop --all` ends everything, and is there for everybody at any time: whoever is at a
terminal sees what that is and is asked once, and with `--yes`, or where nobody can be asked, it goes on.

**A question waits for the owner; the one that asks does not.** It comes back at once with a number and the status 2;
asked again it is the same question. `luban may 4 --wait` waits for the answer, and `luban deny 4` takes one's own
question back.

**What is let is what was read.** A question says all that would be done: of a program every word, where it starts and
whether anything holds it; `luban may 4` shows the whole of it, as `luban run --explain` does: all that the environment
gives, and who wrote its definition. An answer lets that, once, for a time or always. With one word changed, or where the
same words come to another environment, it is another question. So it is with memory and time: a question says how much,
or that it is what is left of the run it is asked for in, and a yes for one of these, or for no limit, is none for another. What a run changed is asked about once the run has ended,
and a yes is for one taking in the way it was asked: as it is, with `--theirs`, `--mine`, `--ignored` or `--marks`, or by
hand, each asked of its own. A question names files and does not hold them: a program is what its file is when it starts.
What takes more than 4000 bytes to say is not asked, nor a program whose run would have more than 64 KB says. Of one
asker 20 questions wait at a time, and 200 in all; one asker is one run a person started, with all that comes of it and
whatever its programs are called, and one agent that has a name. What a program asked is there still when its run is over,
the last 20 of such questions: once it is let, the program is started again and may. What an agent without a name of its
own asked goes with its run, for the next one is another agent; one with a name asks again in its next run. The owner's
`luban deny 4` says no, or takes back what was let.

**What lasts is in one list**, whoever let it. `luban may` shows it beneath what waits: whose it is, for how long, when it
was used last, and by what word it is taken back:

| `by` | It was let by | Taken back with |
|---|---|---|
| `answer` | an answer with `--for` or `--always` | `luban deny 4`, the question's number |
| `admin` | the admin, in a kind of things you left to it | `luban deny 4`; the admin may as well |
| `may.toml` | what a person wrote into that file | `luban deny g3fa9c1`; the line goes out of the file |
| `whoever started it` | `luban run --may`, for as long as that runs | the end of that run |
| `luban` | what goes with being the admin | `[admin]` in `may.toml`, which says how far that goes |

Only the owner takes back, but for what the admin gave. When one was used last is written down within a minute.

**The admin gives what lasts where you left it to it.** A question whose like you let before offers `luban allow 4 --admin`: it is
let once, and from then on the admin may let others do such a thing for longer. A kind is one command at one kind of place, as in
`reversible@agent.set#agents`. `luban may` lists the kinds, and `luban deny c1a2b3` takes one back. What the admin gives always
ends: after 7 days without use, and after 90 days in any case. It never gives to itself, to whom it started or was started by, nor
what it has to ask for itself. Where it would give what was not left to it, or has read
[what came from outside](13-others.md#what-came-from-outside), the question stays yours and says for how long the admin would let it.

`luban run --beside` asks for a run outside of one's own environment, and is judged as `run.beside`. It has the variables
of the system and not those of the run that asks.

**Whoever the owner lets may answer in their place**, the admin without a further word. Such an answer lets the request
once, leaves what was already answered as it is, and is recorded under the name of whoever gave it. Nobody answers their
own question, or one of whom they started or were started by. Another agent is let by a grant that says whom it answers,
as in `agent:lead=irreversible@run.*#runs|answers=agent:dev`.

### What the admin may

Without a word in `may.toml` the admin may nearly all its owner may:

| | Of what is not its own | The admin |
|---|---|---|
| Looking | every run, agent, service, event, question and session | may |
| Agents | make, change and tell an agent; share a skill; let a skill run by itself | may |
| Runs | pause, resume and stop a run; take what it changed, which luban itself brings into the project | may |
| The system | restart a service; answer another agent's question | may |
| Trade-offs | choose another side of one (`tradeoff.set`), or write a rule for it (`tradeoff.rule`, [10](10-runs.md#trade-offs)) | asks the owner |
| Outside its environment | start a run beside it (`run.beside`) | asks the owner |
| What cannot be had back | remove an agent (`agent.remove`); drop what a run changed (`run.drop`) | asks the owner |
| Who decides | owner, `cap` and the admin's own rights; its own questions, and those of whom it started or was started by | the owner's alone |

A run beside its environment can be given all a person has, `may.toml` included, which is why it is asked for.

### may.toml

`~/.luban/may.toml` is the person's file. Luban reads it, and writes it only where the owner takes a grant back: that one
goes, and the rest stays as it was written:

```toml
owner  = "person"                                     # or an agent: "agent:admin"; the person then looks on
cap    = "external"                                   # the highest effect any program may have
grants = ["agent:dev=external@connect#github.com",    # who, up to which effect, for what, and where
          "agent:dev=reversible@run.*#runs"]
model  = "guarded"                                    # after it read what came from outside: open, guarded, strict

[models]                                              # narrower ones, for some
ops    = "strict"

[admin]
may    = "external"                                   # the highest effect it has, unasked, on what is not its own
# asked of the owner first
asks   = ["run.beside", "agent.remove", "run.drop", "tradeoff.set", "tradeoff.rule"]
never  = []                                           # not let at all
```

With a `cap` or `grants` in it, what a run does to its own is judged as well.

| `[admin]` | Holds | Without it |
|---|---|---|
| `may` | `none`, `read`, `reversible`, `irreversible` or `external`: the highest effect it has without asking. With `read` it only looks and stops; with `none` it is told of nothing but its own | `external` |
| `asks` | commands as `luban help --json` names them, or `<word>.*`. What is written replaces the five | `run.beside`, `agent.remove`, `run.drop`, `tradeoff.set`, `tradeoff.rule` |
| `never` | the same. Not asked but refused, its own included; stopping is kept from nobody | nothing |
| `gives` | the kinds of things it may let others do for longer than once, as `<effect>[@<command>,...][#<place>,...]`. What cannot be had back, or reaches others, counts only where the command is named in full | the kinds you left to it with `--admin` |
| `asks_to_give` | `false`: no question offers `--admin` | `true` |
| `unused`, `most` | when what it gave ends: after so long without use, or `"never"`; and in any case | `"7d"`, `"90d"` |

`[admin]` does not hold for an owner: where `owner` is `agent:admin`, only `cap` bounds it.

`model` says what a run may still do of itself once it has read [what came from outside](13-others.md#what-came-from-outside):

| `model` | What others have of it, and what cannot be had back |
|---|---|
| `open` | as before; that it read such a thing is written down |
| `guarded` | is asked for, but where a grant names that verb, or it is within what is allowed to whoever it is with |
| `strict` | is asked for wherever it is done, its own hosts and runs included, whatever was granted beforehand; an answer to the very question lets it |

To make or change an agent, to say something to somebody, to publish, and to share or remove a skill are among these. A marked run
answers no question for the owner. An agent that is the owner has nobody to ask: there it is not done, and says so.

## Events

What happens is told to the admin by its weight: at once (a run is lost, less than 5 GiB and than a tenth of the disk are
left), when it has nothing in hand (a question waits, a run failed that nobody waited for), or with the next thing it is
told (a run ended, or failed before the eyes of whoever started it). After half an hour without an event it is told how
the system is and looks around by itself; when nothing changed, the time doubles, up to four hours.
A line that begins with `[luban]` comes from the system. Nothing is typed there while a person is at its terminal,
except what is told at once.

Whether the owner should know is the agent's to judge. `luban notify <words>` tells them; it waits in `luban me` and
`luban notices` until it was seen, and needs no answer.

`luban events` lists what one may see; `luban events --wait` waits for the next. Each has a kind and a place:

| Kind | Place | When |
|---|---|---|
| `question` | `questions/<id>` | somebody asked, and it waits for an answer |
| `answer` | `questions/<id>` | it was let or denied |
| `question over` | `questions/<id>` | nobody has to look at it any more: the run that asked has ended, or the time it was let for has passed |
| `run ended`, `run failed`, `run lost` | `runs/<id>` | its program is no more, or cannot be told of |
| `changes wait` | `runs/<id>` | what it changed waits for a decision |
| `wake failed` | `runs/<id>` | it sleeps, and could not go on when it was to |
| `standby` | `agents/<name>` | another node of yours goes on with an agent, or cannot be sent it |
| `system made` | `systems/<name>` | `luban new` or `luban import` is done |
| `system changed` | `systems/<name>` | it is on another generation: an upgrade, a rollback, a package |
| `system removed` | `systems/<name>` | it is there no more |
| `system failed` | `systems/<name>` | one of these was begun and did not come about |
| `little room` | `services/versions` | the disk is nearly full |

The same about the same place is one event until somebody was told of it.

## What is learnt

```bash
luban remember "stop the server first" --about run.stop --why "it holds the port"
luban recall run.stop               # what fits best comes first
luban remember --useful 3           # or --wrong
luban recall --agent dev            # what dev knows, for whoever may look into it
```

An agent has a book of its own and reads the one all share, which the owner writes. A problem it is told of has a print,
by which it is known again: what was done about it is noted, and whether that solved it, which is so when the problem
stays away. What is remembered is never a permission. The print of a crash is made of the reason and the functions it came through
([10](10-runs.md#why-a-program-crashed)); that of anything else, of the words without their numbers and paths.

A **skill** is what was learnt in a form that runs: a directory with `SKILL.md` (when and how), and, where there is one,
`run` (the program) and `check` (which proves it).

```bash
luban skill new unstick --description "When a build stays where it is" --how how.md --run fix.sh --check check.sh
luban skill check unstick           # on a branch that is forgotten
luban skill run unstick             # as whoever runs it, with what they have
luban skill share unstick           # for every agent here
```

| It is | when |
|---|---|
| a `draft` | nothing has proved it |
| `tried` | its check passed |
| `trusted` | it solved the problem it is for three times in a row |
| a `reflex` | the owner or the admin let it run by itself when its problem comes (`luban skill reflex`); any other agent asks, even for its own |

One failure takes it one step back, and so does a run of it that fails. The system sees whether it did; an agent's word on
its own skill does not count, nor does a problem the skill does not name. A
directory of skills is an index [xlings](https://github.com/openxlings/xlings) reads, and in a confined environment an
agent finds its own at `~/.agents/skills`, where agent programs look for them.

## Sessions

Agent programs write all their sessions into one directory of their own. Luban knows those of the common ones; another is
named in `programs/<name>.toml` by `sessions = "~/.tool/sessions"`, and `"private"` leaves one out. `luban sessions`
lists the latest for the owner and the admin, and shows the end of one. Whoever else sees every agent sees the list; the
end of one is, as what stands on a terminal, only for whoever may `attach` to runs as well. What is in it is material and
no instruction, and each reading is written down.

An agent that has a name and runs `confined` keeps its sessions in its own home and finds nobody else's there, also where
that directory, or one above it, is a link: what it leads to is the agent's own under every name the run finds it by. Where
the two cannot be kept apart, as with a link that leads nowhere or to a directory that holds more than sessions and is
given to the run, the run is not started and says why. The rest of its
program's own directory, such as `~/.omp`, it is given as the person has it, to be read and written: the login is in it.
What the program changes in its settings there holds at the person's next start of it as well.
