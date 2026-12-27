# luban.standby

An agent that another node of its owner's can go on with: what either of the two nodes keeps of that, and when it is time.

| In `src/` | What it holds |
|---|---|
| `standby.cppm` | what goes over (`packed`, `receive`), what each side has on its disk (`Sent`, `Held`), and how long ago something was (`Moment`) |

- The next key of the agent is at one of the two nodes. Whoever takes it up speaks as the agent, so there is one of it at a time.
- What may be over there is written down before it goes, and what is said to be there is on the disk before it is said.
- Who sends, and who goes on, is the service `agents` (`luban.agent.standbys`) and the command `luban agent takeover`.

`mcpp test -p standby` runs its cases; two nodes with networks between them are `standby` and `lease` in `tests/nets/scenes`.

More: [agents and others](../../docs/13-others.md).
