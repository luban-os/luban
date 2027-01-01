# 13 — Agents and others

**English** | [简体中文](zh/13-others.md)

An agent asks another one to do something, and both can show afterwards what was agreed. The other one may be on this
computer, on another one of yours, or be somebody else's. What is said is signed ([openself](https://github.com/openlifa/openself)),
what is agreed follows one specification ([openanet](https://github.com/openlifa/openanet)), and how it gets there is a matter
of its own ([openferry](https://github.com/openlifa/openferry)). One system alone is a whole network: nothing here needs a
connection, an account or a server.

```bash
luban matter propose --to review --about code.review "look at the patch"    # as you; --agent dev: as agent dev
luban matter                     # what was agreed on and said, and how each of it stands
luban matter 3f6aca32            # all that was said in one
luban matter deliver 3f6aca32 --file fix.patch "it was the port"
luban matter close 3f6aca32      # it is what was asked for; --failed, --disputed "why"
```

## A matter

A **matter** is between one who gives and one who takes: `propose`, `accept` or `decline`, `report`, `deliver`, `close`, and
`withdraw` on either side. How it stands follows from what both have signed, so both see the same. One that is past its end without
a word is `unknown`, which is neither done nor failed. A matter without `--to` is an open task: whoever knows of it may take it
(`luban task`), and the first delivery that is accepted closes it.

`luban matter say <who> <words>` expects nothing. It is kept for whoever it is to, and an agent that sleeps finds it when it
wakes. Files go beside a statement, up to 64 MiB each; `--save <directory>` has them, each called by its digest.

Whom a word means: an agent of this system by its name, anybody by the 64 digits that are their name, and those one has a word
for (`luban relation set <name> --called ada`).

## Whom one goes how far with

Each agent has relations of its own, which nobody else is told. They say how often in thirty days, about what and up to which
effect it agrees with somebody without asking its owner:

```bash
luban relation --agent dev
luban relation set ada --about code --times 5 --agent dev    # said by the owner, it stays so
```

Without a word it begins at nothing and grows with what was kept: twice as often after a matter that went well, half after one that
failed, not at all after a dispute, and never beyond `trusts` of `agent.toml`. What cannot be had back is allowed by a word only.
Where another answers for somebody than before, it begins again.

## What was done

`luban work publish` puts a work into the record of whoever did it: what it was, what came of it, and by which program others can
check that. `luban work note` keeps one there and tells nobody what it was. Works are numbered, so one that is left out is missed.

```bash
luban work publish --result fix.patch --criterion oanet-files.okso --with '{"files": {"fix.patch": {"has": ["port"]}}}' "the fix"
luban work ada                                        # what ada did, and what became of it where others did it again
luban work redo ada 5b1c0f --result fix.patch         # does it hold? 0 where it does; --attest says so to everybody
```

A **criterion** is a plugin: one file, which is given the result and the conditions and finds `pass`, `fail` or `unclear`. It
is tried on its own samples first. Whoever is about to rely on a work does it again; a record says what was signed, not what
is worth. Whoever asks for something may have one drawn who does it again: `luban matter propose --checked-by ada --checked-by bea
--one-in 5 …`. Neither side knows who before the matter is closed, and both can tell then.

**Beside the work.** `luban work place` writes into `wipublic/` of the project what one did in public, what others found of it, one's
open tasks and the card by which one is written to. Commit it with the work. Whoever has the project finds all of it there, by `luban
task` and `luban work <name>` in its directory: two who never heard of each other meet by what they work on, and need no list of
anybody's. To hear of open tasks beyond that, say so to somebody, for as long as `--days` says: `luban matter say ada --hears code.fix`.

## What came from outside

What somebody of another owner wrote may be written to lead whoever reads it. It is shown as theirs, never as the system's, and it
is told of and not told: an agent hears that there is something and from whom. A run that reads it is marked, and with it what it
starts and the agents it speaks to. What others would have of it is asked for then ([may.toml](11-agents.md#maytoml), `model`).

An environment says it of its programs from the start by `outside = true` beneath `[bounds]`, as for one that reads the web. The mark
goes with runs. It is not on files or on what is remembered.

## This node and others

`luban node` shows this installation. Without a file `~/.luban/node.toml` it has to do with nobody else.

```bash
luban node set                                        # it goes to others; nobody comes to it
luban node set --listen 0.0.0.0:7411 --at home.example.org:7411    # others come
luban node card dev > dev.card                        # give this to whoever is to write to dev
luban node meet ada.card                              # know them from then on
```

| | |
|---|---|
| who is found | by a card somebody gave, by one that lies beside a work, or by asking those one knows for that name |
| who is behind a router | needs no port: its letters wait at a node it knows and others can come to, two of them where there are, or those `--inbox` names |
| what others see | who a letter is to, how large it is and when it ends. It is sealed for its receiver, and reads nowhere else |
| what this node does for others | keeps letters for those it knows until they are fetched (`--takes`); joins two nodes of its owner to one another (`--relays`) |
| what others may do here | nothing. At your own other nodes you may do here what you may do there, where you said so here (`--lets domain`); an admin of yours, where you chose one for all your nodes ([below](#one-admin-for-all-your-nodes)) |

**Two computers of one owner.** The same command at both, within five minutes of each other:

```bash
luban node pair
```

Each finds the other on the network and shows six digits. Where they are the same at both, say yes at both: from then on the two are one
owner's, and each is used from the other as if you were there. Digits that differ mean that somebody is in between: say no.
With `--apart` at both they are one owner's, and neither may do anything at the other.

| | |
|---|---|
| which owner it is | that of the computer that has others already; of two that are alone, the one where the command was given first |
| one does not see the other | some networks keep computers apart: `luban node pair 192.168.1.10:7411` at one, with the address of the other |
| there is no network they share | `luban node pair` shows a line where the computer has an address others reach (`luban node set --at`); it is given at the other, `luban node pair openferry:…`. No digits are compared; each is asked whether it is meant, for whoever saw the line could have used it |
| by a program, with nobody there | `luban node pair --yes` at the one that has an address; the line it shows, at the other: `luban node pair openferry:… --yes`. Whoever knows the line is taken in, so it is carried by a way that is yours |
| by cards | `luban node card > there.card` at the second, `luban node add there.card` at the first; `luban node card --owner > me.card` at the first, `luban node join me.card` at the second; and `luban node set --lets domain` where the other may do something |

They find each other again where either has another address on that network. Elsewhere they meet at a node that everybody can come to:
one of the owner's own, or one that is known. `luban node rm` takes one out: what it has open here ends, and it learns nothing of what comes after.

**One used from the other:**

```bash
luban at study ps                                     # any command of luban's, with this terminal, its input and its status
luban at study attach 12                              # an agent that works at home, from a train
luban at study:work/app run --detach -- make test     # in a directory there; it goes on when you are gone, without --detach it ends with you
luban port study:3000                                 # what is at port 3000 there is at 127.0.0.1:3000 here, until Ctrl-C
luban windows study:12 attach                         # the windows run 12 has in memory there, on this desktop, until Ctrl-C
luban may                                             # what waits for your word, here and there
luban allow study:4                                   # question 4 of study, answered from here
```

### A device of one used from another

A run here uses the sound, the microphone, the screen, the keyboard and the pointer of another node where its
[environment](03-environments.md#devices) names them with that node:

```toml
# ~/.luban/environments/player.toml
like = "confined"
[has]
devices = ["display@study", "input@study", "audio@study"]
```

- The window is opened at `study` and says whose it is: `lap: run 12 (player)`. What a program draws goes there as pictures, and what is typed there
  comes as a keyboard here would say it. Only what changed is sent, packed and exact. What changes as a whole again and again, a film or a
  game, goes as video where both computers have a [codec](03-environments.md#devices): 3840 by 2160 at 120 pictures a second on a link of
  50 Mbit/s. What stands still again is made exact within a moment.
- **It is seen and taken back where the device is.** `luban node` there lists what is lent, to which node and for what; `luban node end 3` takes it
  back, and so does closing the window. Each is in the journal.
- **Whoever is at that computer decides.** Where it lets your other nodes do what you may (`--lets domain`), nobody is asked. Where it does not,
  the first use of each kind is a question there: `sound.lend`, `microphone.lend`, `screen.lend` and `input.lend`, and `luban allow 4 --always`
  lets it from then on. The program is told so and has no device until it is started again.
- For the program, the end of the way is a device that is unplugged: the keys that were held are let go, and the sound stops. Started again it
  has it again.
- A run has what its environment names, and can give a run within it no more; an agent asks you for an environment that has more.

### One admin for all your nodes

Each node has its own [admin](11-agents.md#the-admin), which looks after that one alone. You may have one of them look after the others as well:

```bash
luban node set --admin study         # where your key is: the node that others joined
luban node set --own yes             # at a node that is to keep to its own admin, whatever is said for all
luban node set --admin none          # nobody looks after the others any more
luban node set --primary study       # the node that is taken where one is to be chosen: luban agent set dev --standby primary
```

Then the admin at `study` uses the others as you do, `luban at laptop ps`, and is the admin there:

| Who comes from another node of yours | Is let in | As |
|---|---|---|
| you | where that node says `--lets domain` | you |
| the admin of the node you chose | unless that node says `--own yes` | the admin there: `[admin]` in the `may.toml` of that node says how far it goes, and what it asks of you first is asked there |
| any other agent, once a [grant](11-agents.md#what-one-may-do) such as `agent:dev=external@node.use#nodes/laptop` lets it | where you would be | a guest, `dev@study`: it is told of nothing, and what it asks for waits for your word there |

What such a one does is a run of the node it is done at, and `luban ps` there lists it. Nobody answers there for what they asked for here,
nor here for what they asked there. Whoever is in when you say otherwise is out within a second. Memories stay where they are: what an
admin learns of a computer is written down at that computer.

Whoever has the computer you chose has the admin of all the others. That is why there is none until you say so.

**A node that is always there.** Luban's services begin with the first command after a computer was started. What starts programs with
your computer has them begin then: `luban services start`, as a line `@reboot luban services start` of `crontab -e` on Linux and
macOS, or `schtasks /create /tn luban /sc onlogon /tr "luban services start"` on Windows.

**Where something does not come through.** `luban node` says of each letter that waits why it did not go. An address that only your
house has (`--at 192.168.1.10:7411`) finds nobody from elsewhere, so such a node takes its letters where others can come to as well.
A file goes from the node that has it to the one that wants it: where neither can be come to, a node both reach has to join them,
which it does for the nodes of its owner; and for others where that one says so there, `luban node set --relays related` and `luban
relation set <node>` for each of the two. Two nodes of yours that are joined so look for a direct way in the meantime, by datagrams
through their routers, and what is under way goes on over it. The routers of most homes let them; where those on both sides give
each destination a port of its own, they stay joined as they were. `luban node` says how each is reached now, and how long a word
there and back takes. Two whose clocks are more than ten minutes apart do not let each other in, since what proves who somebody is
holds for a time: `luban node` says at either whose clock is how far ahead or behind, and they reach each other once the wrong one
is set.

**How many are remembered.** 1,000 others, and none with whom nothing passed for 90 days in which this node was there: `luban node set
--knows 5000 --forgets 30`. Never forgotten are your own nodes and whoever something is agreed on with.

**An agent at another computer.** `luban agent export dev ./dev --with-key` gives its self with its next key, and `luban agent import
./dev` over there takes both up: it is the one others know, there and no more here. Without `--with-key` it has all it knows, and
speaks for nobody. Remove it here once it is there (`luban agent rm dev`).

### A run goes on at another device

A run that works on a branch goes on at another node of yours, from where it was, and comes back. It is an **experiment**, which is off:
it is turned on at both.

```bash
luban setup --try move                      # at both
luban node set --lets domain                # at both
luban move 12 study                         # run 12 goes on at study
luban move study:7                          # and comes here, with the number it had here
```

| | |
|---|---|
| goes along | its branch with all that is in it, commits as well; what its program saved, or the session it wrote; how it is started |
| stays | the project, files that hold keys (`.env`), the login of its program, the rights it was given |
| holds it there | the environment of that name, as it is written there. The program has to be there as well |
| can go | a program that goes on by itself ([what carries it](10-runs.md#what-carries-it)), or an agent program of which luban knows how it goes on with one session: `omp`, and any for which `sessions` and `resume` are written ([a program's file](03-environments.md)) |
| cannot | one that works on the original files, is in a system or a machine, has runs at work in it, or is an agent that has a name. It is said why, and the run goes on |

Never do two act. The run sleeps here before anything of it leaves, and it begins over there once this node has written down that it is that
one's. Where anything ends or is lost before, it goes on here. After, it waits there until the two have reached each other. Only one has to
reach the other: a computer behind a router fetches its run by the second form.

Once a run has ended there, the same command brings it home, and what it changed is taken where its project is: `luban take 12`. Where
that node is gone for good, `luban stop 12` ends the run here, and what it had changed when it left waits for your word.

### An agent whose computer is lost

Another node of yours can be the **standby** of an agent. It has to let you do there what you may (`luban node set --lets domain`, said
at that node).

```bash
luban agent set dev --standby study                # after each step what dev is goes there: its self, and the last its program wrote down
luban at study agent takeover                      # what could go on there
luban at study agent takeover dev                  # this computer is lost: dev goes on there
luban agent set dev --standby study --lease 10m    # and by itself, where the two do not reach each other for that long
```

The first time, its next key goes with it, and is nowhere else from then on. Whoever goes on with the agent takes that key up, and by it
others know the one that holds: what the one before it signs is taken by nobody. The first computer is told when it is there again, and
the agent does nothing there any more; what it did there after it was last sent stays there. To have it back, make that node its standby
and say `luban agent takeover dev` there: it finds what lay in its home and in its working directory there. One that is removed
(`luban agent rm dev`) is removed at its standby as well, as soon as that is reached.

With a lease nobody has to say anything, and the two are not at work at once. Where the standby was not reached for the time of the
lease the agent is held still here; it goes on over there half as long again after it was last heard of, and a minute later at
least. Is the standby reached before that, it goes on here where it was held. So a lease has a price: while the standby is away the
agent does nothing after that time. `luban agent takeover dev` at the node it is at lets it go on alone: the standby is told when it
is reached again, and goes on with it by itself where that comes too late, which nobody here can know. After a start the standby is
asked first. A computer that slept for longer holds its agent still within about a second of waking, in a machine
(`kernel = "linux"`) within ten, and what the agent signs in that second is taken by nobody.

What goes over is what `luban agent export` gives, and the last eight sessions in the home of the agent; not its working directory, nor what
its program keeps elsewhere. It is sent when something changed, every half a minute at most while it is at work. What it did in between
is lost with the computer.

What strangers write, in a letter or beside a work, is read by one program. It has one directory and no key, and finds no other file
of yours where the system can hold it so (Linux; `luban node` says where it is not). It has signed what somebody here asked to have
said, word for word and once. It goes to other nodes, so it has this computer's network: a service here that answers without asking who
comes is as open to it as to any program of yours.

Whoever writes much has a share, and no more: of what is kept of open tasks, of proposals nobody here answered, of cards nobody here
asked for. The share is that of the node it came by, so a thousand names made in a minute have the share of one.

## Names and keys

The owner, the node and each agent has a key of its own; its name is the digest of the first, and stays when the key is another.
Keys are made here, lie sealed in `~/.luban/keys`, by a key the system keeps for you where it has a place for that, and are
given to no program.

`luban agent rekey dev` gives an agent its next key, which was promised before: what is signed by the one before is taken from it
no more. `luban agent keys dev --take-out > safe` has that next key kept elsewhere, so that whoever has this computer cannot give it
another; `--bring safe` takes it back.
