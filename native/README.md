# native

What Luban OS was before it was made of runs: programs built for each system, among them `luban-native`. On Linux nothing of it is
used any more. On macOS and Windows the package of luban still has that one program, and `luban` hands what is of systems to it
([apps/luban/src/native.cppm](../apps/luban/src/native.cppm)), until a system is made there in a machine of luban's own. Then this
directory is removed as a whole; nothing new is written here.

It is a workspace of its own and no member of the one above: `mcpp build` at the root of the repository builds nothing of
it, and nothing outside of this directory links it. The package of luban holds one program of it, `luban-native`
([tools/ci/luban_package.sh](../tools/ci/luban_package.sh)).

## What is done here, on macOS and Windows alone

`new`, `ls`, `search`, `status`, `config`, `history`, `upgrade`, `rollback`, `rm`, `export`, `import`, `write`, and `enter`, `run` and `stop` with the
name of a system. Every command and option: [docs/generated/luban-command-reference.md](docs/generated/luban-command-reference.md);
[environments](docs/environments.md), [the agent workspace](docs/agent-workspace.md), [the machine](docs/machine.md),
[the desktop](docs/desktop.md), [the bus](docs/bus.md).

## What is in it

| Directory | What |
|---|---|
| `os/` | systems and machines: the first process, the service, the runtime of machines, the commands, the app's window |
| `host/` | the programs: `luban-native`, and the app `luban-os` |
| `adapters/`, `libs/` | a wlroots output as an opensal surface; widgets, a status-area icon, pointers |
| `tests/`, `tools/` | its cases ([tests/README.md](tests/README.md)), its lints, how its programs are released |

## Build and test

In this directory:

```bash
mcpp build -p luban-tool                         # luban-native
mcpp build -p luban-os                           # the app
XLINGS_BIN=$(command -v xlings) mtest run --set ci
```

Its workflows, `.github/workflows/native*.yml`, run where a change touches this directory.
