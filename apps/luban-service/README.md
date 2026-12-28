# luban-service

The services of the system, one program with a process for each: `luban-service <bus|runs|versions|network|windows|nodes|plugins>`.

| In `src/` | What it holds |
|---|---|
| `bus.cppm` | `bus`: who is met by which name (openbus), and a door for each run |
| `runs/` | `runs`, the manager: the table of runs (`manager`, `live_runs`), how many start at once (`gate`), who may ask for what (`admission`, `authority`), their files (`files`), the systems a run asks for (`systems`), the system (`system`), what carries a run while it has a program (`carriers`), and who speaks: keys (`keys`) and who may have what signed (`subjects`) |
| `versions/` | `versions`: the histories of directories over xfs (`versions`), files with their secrets hidden (`hidden_files`, `symlinks`, `git_index`) |
| `network.cppm` | `network`: connections to the hosts an environment names |
| `nodes/` | `nodes`: this node and others, over oanet and oferry (`nodes`), in a place of its own (`apart`); and beside it, one node of an owner used from another (`visits`) |
| `plugins/` | `plugins`: whether a work holds by a criterion, and the versions of a file joined by a plugin, each plugin in a program of its own |
| `windows.cppm` | `windows`: the windows of runs that have them in memory, over osal, and files that are chosen for programs |

- `luban-init` starts them, by the table in `luban.home.services`. Any of them may end at any point: what is to be known afterwards is on the disk.
- A service runs no program of a run: its supervisor does.
- The agents are a service of their own, [luban-agent](../luban-agent).

`mcpp test -p luban-service` runs its unit cases; the rest runs luban for real, in `apps/luban/tests/e2e`.

More: [the architecture](../../docs/91-architecture.md), "The services".
