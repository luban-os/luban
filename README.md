# luban

Luban OS: programs and agents, each in an environment that says what it finds, what it may reach and what becomes of
its changes; systems and machines made from the same. Linux, macOS and Windows.

```bash
luban setup                        # what this system lets luban do, and what an administrator does once for it
luban run -- make test             # a command, as a run: listed, paused, stopped with all it started
luban run --branch -- make test    # on a branch of the project, which stays as it is
luban run omp                      # an agent, with nothing but what it needs
luban diff 3 && luban take 3       # what run 3 changed, and into the project with it
luban admin                        # the agent that looks after the system, with the program you choose for it
luban new box && luban run box -- sh    # a system of its own, in a directory
```

Everything it does: [docs/](docs/README.md) ([中文](docs/zh/README.md)). Runs: [docs/10-runs.md](docs/10-runs.md); agents:
[docs/11-agents.md](docs/11-agents.md).

| Directory | What |
|---|---|
| `run/` | runs and agents: `luban`, `luban-init`, `luban-service` and `luban-agent`, ok images, the same bytes on every system |
| `os/` | systems and machines: stage-0, the service, the runtime of machines, the app's window |
| `host/` | the programs built for a host: `luban-native`, to which `luban` hands what is not of runs, and `luban-os` |
| `adapters/`, `libs/` | a wlroots output as an opensal surface; widgets, a status-area icon, pointers |
| `tests/`, `tools/` | the cases of systems, the lints, what a release is made with |

## What it is made of

- [openkal](https://github.com/openkal-org/openkal): what a program asks of a kernel; every part above runs over it.
- [subos](https://github.com/luban-os/subos) starts a program in an environment, [xfs](https://github.com/luban-os/xfs)
  keeps the versions of a directory, [mvm](https://github.com/luban-os/mvm) gives a kernel its machine,
  [ohal](https://github.com/luban-os/ohal) holds the devices, and [agentsys](https://github.com/luban-os/agentsys) looks
  after agents. None knows another; luban joins them.
- [xlings](https://github.com/openxlings/xlings) installs what runs in an environment;
  [base](https://github.com/luban-os/base) is what several of these share.

## Build and test

```bash
xlings install                                   # mcpp and mtest, as .xlings.json pins them
(cd run && mcpp test --workspace --target x86_64-openkal)    # runs, as the images that are released
mcpp build -p luban-tool && mcpp build -p luban-os           # luban-native, the app
XLINGS_BIN=$(command -v xlings) mtest run --set ci           # the cases of systems
```

How it is built: [docs/91-architecture.md](docs/91-architecture.md).

## License

Apache-2.0.
