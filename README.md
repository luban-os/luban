# luban

Luban OS: programs and agents, each in an environment that says what it finds, what it may reach and what becomes of
its changes; systems and machines made from the same.

Four programs and the modules they share, in C++23 over [openkal](https://github.com/openkal-org/openkal): the same
bytes run on Linux, macOS and Windows.

> **Status: a preview.** Linux comes first; where macOS and Windows hold less, luban says so. What it writes on the disk
> may change until the first release that is no preview ([changes](CHANGELOG.md)).

```bash
luban setup                        # what this system lets luban do, and what an administrator does once for it
luban run -- make test             # a command, as a run: listed, paused, stopped with all it started
luban run --branch -- make test    # on a branch of the project, which stays as it is
luban diff 3 && luban take 3       # what run 3 changed, and into the project with it
luban run omp                      # an agent, with nothing but what it needs
luban admin                        # the agent that looks after the system, with the program you choose for it
```

| Directory | What it holds |
|---|---|
| `apps/` | the programs: `luban`, `luban-init`, `luban-service`, `luban-agent` |
| `modules/` | what they share, a module for each thing |

It joins [subos](https://github.com/luban-os/subos) (environments), [xfs](https://github.com/luban-os/xfs) (versions of
a directory), [mvm](https://github.com/luban-os/mvm) with [ohal](https://github.com/luban-os/ohal) (machines and devices),
[osal](https://github.com/luban-os/osal) (windows) and [agentsys](https://github.com/luban-os/agentsys) (agents).

## What it is not

- Not a kernel: it uses the one that is there, or starts a Linux in a machine.
- Not a package manager: [xlings](https://github.com/openxlings/xlings) installs what runs.
- Not an agent or a model: it runs the agent programs that exist, and an agent stays the same with another of them.

## Documents

[All pages](docs/README.md) ([中文](docs/zh/README.md)) | [quick start](docs/01-quick-start.md) | [architecture](docs/91-architecture.md)

## Build and test

```bash
xlings install                                    # mcpp, mtest and okrun, as .xlings.json pins them
mcpp build --workspace --target x86_64-openkal    # the programs, as they are released
mcpp test --workspace --target x86_64-openkal     # their cases
```

## License

Apache-2.0.
