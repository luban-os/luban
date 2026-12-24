# luban.runner

What a file is, and what starts it here. A program is of a format, `linux-x86_64`, `windows-x86_64` or `ok`; a runner starts
formats and is itself of one; so the way to start a file is the shortest chain of runners that ends in a format the
system starts.

```cpp
auto format = luban::format_of(kind);                       // kind: what the first bytes of the file say
auto chain  = luban::way(format, here, runners, usable);    // empty: it needs none; nothing: there is no way
```

| In `src/` | What it holds |
|---|---|
| `format.cppm` | what a file is, told by its first bytes |
| `runner.cppm` | `Runner`, `format_of`, and `way` over the runners there are |

- Both are functions of their arguments: nothing is started, looked for or installed.
- A kernel in a machine is a runner too, and taken only where no other leads here.

`mcpp test -p runner` runs its cases.

More: [the architecture](../../docs/91-architecture.md), "A program of any system", and [programs of other systems](../../docs/12-systems.md).
