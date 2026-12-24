# native

What Luban OS was before it was made of runs: programs built for each system, among them `luban-native`, to which `luban`
([apps/luban](../apps/luban)) hands every command it does not know itself. It is kept until those commands are runs' too,
and is then removed as a whole; nothing new is written here.

It is a workspace of its own and no member of the one above: `mcpp build` at the root of the repository builds nothing of
it, and nothing outside of this directory links it. The package of luban holds one program of it, `luban-native`
([tools/ci/luban_package.sh](../tools/ci/luban_package.sh)).

## What is still done here

| Command | What becomes of it |
|---|---|
| `new`, `ls`, `status`, `history`, `config`, `upgrade`, `rollback`, `rm`, `search` | a service of `luban-service` |
| `export`, `import`, `write` | the same service's, over a library of images |
| `enter`, `run <system>`, `stop <system>` | `luban run`, in an environment that is a system |
| `boot` | `luban-init` and [mvm](https://github.com/luban-os/mvm) |
| the app `luban-os`, `display`, `logs` | not kept: the desktop will use luban by its commands and its bus |

Every command and option: [docs/generated/luban-command-reference.md](docs/generated/luban-command-reference.md).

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
