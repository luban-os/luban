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
| what others may do here | nothing. Your own other nodes what you may, where you said so here (`--lets domain`) |

**Two computers of one owner.** `luban node card > there.card` at the second, `luban node add there.card` at the first; then
`luban node card --owner > me.card` at the first, `luban node join me.card` at the second. They find each other on the same
network by themselves, and again where either has another address there. Elsewhere they meet at a node that everybody can come to:
one of the owner's own, or one that is known. `luban node rm` takes one out, and it learns nothing of what comes after.

From one of them the other is used as if you were there, once `luban node set --lets domain` was said at that one:

```bash
luban at study ps                                     # any command of luban's, with this terminal, its input and its status
luban at study attach 12                              # an agent that works at home, from a train
luban at study run --detach -- make test              # it goes on when you are gone; without --detach it ends with you
```

**A node that is always there.** Luban's services begin with the first command after a computer was started. What starts programs with
your computer has them begin then: `luban services start`, as a line `@reboot luban services start` of `crontab -e` on Linux and
macOS, or `schtasks /create /tn luban /sc onlogon /tr "luban services start"` on Windows.

**Where something does not come through.** `luban node` says of each letter that waits why it did not go. An address that only your
house has (`--at 192.168.1.10:7411`) finds nobody from elsewhere, so such a node takes its letters where others can come to as well.
A file goes from the node that has it to the one that wants it: where neither can be come to, a node both reach has to join them, which
it does for the nodes of its owner; and for others where that one says so there, `luban node set --relays related` and `luban relation
set <node>` for each of the two.

**How many are remembered.** 1,000 others, and none with whom nothing passed for 90 days in which this node was there: `luban node set
--knows 5000 --forgets 30`. Never forgotten are your own nodes and whoever something is agreed on with.

**An agent at another computer.** `luban agent export dev ./dev --with-key` gives its self with its next key, and `luban agent import
./dev` over there takes both up: it is the one others know, there and no more here. Without `--with-key` it has all it knows, and
speaks for nobody. Remove it here once it is there (`luban agent rm dev`).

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
