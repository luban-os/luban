# luban.supervisor

Holds one run from its start to its end. The `luban` that was typed is the supervisor of its run: the program has the
person's terminal, and its status comes back with nothing between.

```cpp
auto post = luban::Post::open(home);                          // the manager of runs, and each that comes after it
return luban::supervise(home, *post, record, variables);      // the status of the program
```

| In `src/` | What it holds |
|---|---|
| `supervisor.cppm` | `Post`, and `supervise`: the branch, the places, the start, the wait, the end written down |

- It is in no unit of the run, so that pausing or ending the run leaves it running; when it ends itself, the run goes on.
- How the program ended is on the disk before anybody is told.
- It decides nothing: whether the run may start was ruled before.

Its cases are those that run luban for real, in `apps/luban/tests/e2e`.

More: [the architecture](../../docs/91-architecture.md), "How it goes".
