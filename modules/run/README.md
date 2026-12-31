# luban.run

A run as it is written down: who asked, which program, in which environment, how it stands. What the services and the
supervisor of a run agree on is this record.

| In `src/` | What it holds |
|---|---|
| `record.cppm` | `Record`, and the only ways its state changes |
| `table.cppm` | the records of a home, in files that are whole at every moment |
| `events.cppm` | what happened: what it is about, how much it weighs, when it is told |
| `usage.cppm` | what a run uses now, as whoever has a hand on its unit reads it |
| `host.cppm` | what a run may have of the computer that started it: five kinds, four levels |
| `shown.cppm` | what a run has, in rows for a person |

- It starts and ends nothing: that is `supervisor` and the service `runs`.
- One program writes the table, the manager of runs; how a program ended its supervisor writes, in a file of the run's own.

`mcpp test -p run` runs its cases.

More: [runs](../../docs/10-runs.md).
