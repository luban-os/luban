# luban.environment

Which environment a run is to have, worked out before anything is made: from what was asked, what a person defined, what luban
knows of the program, and the defaults. The first that says a thing decides it, and a refusal has every reason in it.

| In `src/` | What it holds |
|---|---|
| `request.cppm` | how a run is asked for, as data |
| `definition.cppm` | an environment as a person defines it in a file |
| `catalog.cppm` | what luban knows of systems, tools, hosts, programs and runners, as TOML; a person's files are asked first |
| `choice.cppm` | what the request becomes, held against the environment of whoever asks |
| `contents.cppm` | what a run finds where its environment gives only what it names |
| `devices.cppm` | the devices an environment can name, and the program that gives each |
| `systems.cppm` | the systems a person has: where one lies, and where the names in it lead |
| `packages.cppm` | packages a person has installed, with their programs and variables |
| `project.cppm` | the project a directory is in, and what has to be branched of it |
| `launch.cppm` | what starts a file here, by the runners there are |

- It makes no directory and starts nothing: `provision` does what is chosen here.
- It installs nothing: a package that is missing is named, with what brings it.

`mcpp test -p environment` runs its cases.

More: [environments](../../docs/03-environments.md) and [runs](../../docs/10-runs.md).
