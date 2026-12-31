# luban-aflow

The engine of an action flow: the code of one, run to its end in a run that has nothing.

| In `src/` | What it holds |
|---|---|
| `engine.cppm` | the code, the language it is in ([mlibs.ts](https://github.com/meng-engine/mlibs)), and what it finds: `args`, `print`, `wait` and the verbs |
| `main.cpp` | asks the manager of runs for the code, hands on what that asks for, and says how it ended |

- What a flow may do is decided by the manager of runs (`luban.service.runs.flows` and `authority`), and not here.
- What it asks for is done by `luban aflow` (`luban.cli.aflow`), where whoever asked for the flow is.
- No other package depends on it. It is a program of its own, so that the language is in no other.

`mcpp test -p luban-aflow` runs its unit cases; flows for real are `test_flows` in `apps/luban/tests/e2e`.

More: [action flows](../../docs/14-action-flows.md).
