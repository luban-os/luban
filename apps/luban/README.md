# luban, the command

What a person or a program types, and the supervisor of the run it waits for.

```bash
luban run --branch -- make test
luban take 1
```

| In `src/` | What it holds |
|---|---|
| `command_tree.cppm`, `examples.cppm` | every command once: its category, its words and options, examples; the description for programs, and what a command line may hold |
| `help.cppm`, `chinese.cppm`, `chinese_answers.cppm`, `language.cppm` | the pages of help, their Chinese and that of the answers, and which language is the person's |
| `commands.cppm` | the commands of runs |
| `changes.cppm` | `diff`, `take` and `drop` |
| `system.cppm` | the commands about the system: who one is, what waits, what may be done, the agents, what happened |
| `systems.cppm` | the commands of the systems a person has: `new`, `ls`, `upgrade`, `rm` and the others |
| `packages.cppm` | `luban __packages`: xlings for a system, asked for by a run in it |
| `attach.cppm` | a person at the terminal of a run that goes on by itself |
| `output.cppm` | the answers: drawn for a person, plain lines or JSON of the same content for a program, and what can be done next |
| `shared_linux.cppm` | where this system is no Linux: the one the person's systems are in, whose luban does the commands about them |
| `beside.cppm` | a program beside the one of a run that goes on, with this program's streams |
| `git_there.cppm` | `luban __git`: git where a run worked |

- It holds no state: the services do, and they are started when a command needs them.

`tests/unit` tests the commands; `tests/e2e` runs luban for real, in homes of its own.

More: [quick start](../../docs/01-quick-start.md) and [runs](../../docs/10-runs.md).
