# luban-init

The first program of an environment and of a machine, and on a person's system what starts luban's services and sees to them.

| In `src/` | What it holds |
|---|---|
| `main.cpp` | which of them it is, by its arguments |
| `environment.cppm` | the first program where an environment gives only what it names: it starts the run's program and ends as that ended |
| `machine.cppm` | the first program of a machine, reached over the control port |
| `disk.cppm` | a machine whose disk has all its files: prepared once, and there for as long as somebody is |
| `system.cppm` | who somebody is in a system, and its way to have packages changed |
| `services.cppm` | the services of the table in `luban.home.services`: started, started again when one fails, ended |

- It knows nothing of what a service does.
- A service reads its input, which this program holds: it ends when that closes, so none outlasts it.

Its cases are those that run luban for real, in `apps/luban/tests/e2e`.

More: [the architecture](../../docs/91-architecture.md), "The services".
