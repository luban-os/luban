# luban.home

Luban's own: the directory of each person, the programs luban consists of, its services as a table, and the files a
person writes. Every other module stands on it.

| In `src/` | What it holds |
|---|---|
| `home.cppm` | `Home`: where luban keeps what it keeps, with a directory for each run |
| `programs.cppm` | the four programs, and how one of them starts another by the same loader |
| `services.cppm` | the table of services: a name, the path it answers at, when it is started |
| `devices.cppm` | the table of devices a run can have: a name, who gives it, which part of what that gives, how a program finds it |
| `finding.cppm` | programs luban does not consist of and uses, where they are: said by a variable, beside the loader, in a package, on `PATH` |
| `config.cppm` | `Written`: a TOML file read by asking for words; what is mistyped or unknown is told with its place, all at once |
| `settings.cppm` | `settings.toml`: what a person chose for all of luban, read whenever it is asked about |
| `version.cppm` | which luban this is, said once |
| `terms.cppm` | words every module uses: the number of a run, JSON, `Problems` |

- It starts no service: `luban-init` does, by the table.
- It decides nothing a file says; whoever knows the words asks for them.

It has no cases of its own: the modules that read files by it test what they read.

More: [the architecture](../../docs/91-architecture.md).
