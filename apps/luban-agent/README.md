# luban-agent

The service `agents`: [agentsys](https://github.com/luban-os/agentsys), the agents of a system, joined to luban.

| In `src/` | What it holds |
|---|---|
| `agents.cppm` | the service: what it is asked, what it hears of what happened, and when it is there |
| `system.cppm` | luban as the system its agents are in: each of their questions is one to the manager of runs |
| `standbys.cppm` | which of them another node of the owner's can go on with, and those of other nodes that can go on here (`luban.standby`) |
| `network.cppm` | luban as the network they are in: what one has to say to others is let first, then given to the service `nodes` |

- Who the agents are, what they remember and which skills they have is agentsys'.
- It has no way of its own past the rules: it asks as any program does, or in the place of a run, which may do less.
- No other package depends on it, and runs work without it.

`mcpp test -p luban-agent` runs its unit cases; agents for real are `test_agents` in `apps/luban/tests/e2e`.

More: [agents](../../docs/11-agents.md).
