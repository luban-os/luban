# luban.changes

What a run changed on its branches: looked at, taken into the directory of whoever asked for the run, or dropped.

| In `src/` | What it holds |
|---|---|
| `branches.cppm` | a run that has branches: its record, its repositories, what changed |
| `diff.cppm` | the files that differ and the commits |
| `take.cppm` | `take`, which says what does not join before it writes, and `drop` |
| `git.cppm` | the commits of a run, fetched by the git of whoever takes them |

- It says nothing to a person: what is to be told is in what it answers, and the commands `diff`, `take` and `drop` tell it.
- Settings and hooks of a run's repository do not come along, and files git ignores stay behind unless they are asked for.
- The versions and their comparison are xfs', asked of the service `versions`.

`mcpp test -p changes` runs its cases; those with branches for real are `test_branches` in `apps/luban/tests/e2e`.

More: [runs](../../docs/10-runs.md).
