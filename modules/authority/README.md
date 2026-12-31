# luban.authority

What can be asked of luban, and who may ask it. Everything that can be asked is a verb on a place, and whether it is done,
is asked of the owner or is refused is a function of the rules, the grants, who asks and the time.

| In `src/` | What it holds |
|---|---|
| `verbs.cppm` | every verb once: its name, what it does to the world, whether it is the owner's alone; the help, the bus and the ruling read it here |
| `words.cppm` | what a request of an action flow is as a command, and whether a command is that request |
| `may.cppm` | `read_may` for a person's file, and `rule`: what is ruled of an act, by the rules of openas, and by the model of one that has read what others wrote |

- It keeps nothing: the questions that wait and the grants given are the service `runs`'.
- What a program can reach is settled by its environment; no rule here widens that.
- Nobody gives another more than they have.

`mcpp test -p authority` runs its cases.

More: [the architecture](../../docs/91-architecture.md), "Who may", and [runs](../../docs/10-runs.md).
