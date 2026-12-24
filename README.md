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
| `apps/` | the programs: `luban`, `luban-init`, `luban-service`, `luban-agent`; the same bytes on every system |
| `modules/` | what they share, a module for each thing: [docs/91-architecture.md](docs/91-architecture.md) |
| `tests/`, `tools/` | the checks of the package and the requirements; the lint, and what a release is made with |
| `native/` | systems and machines as they were before runs, until they are runs' too: [native/README.md](native/README.md) |

It joins [subos](https://github.com/luban-os/subos), which starts a program in an environment,
[xfs](https://github.com/luban-os/xfs), which keeps the versions of a directory, [mvm](https://github.com/luban-os/mvm),
which gives a kernel its machine, with the devices of [ohal](https://github.com/luban-os/ohal), and
[agentsys](https://github.com/luban-os/agentsys), which looks after agents. None knows another. All of it is over
[openkal](https://github.com/openkal-org/openkal), what a program asks of a kernel;
[xlings](https://github.com/openxlings/xlings) installs what runs.

## Build and test

```bash
xlings install                                       # mcpp, mtest and okrun, as .xlings.json pins them
mcpp build --workspace --target x86_64-openkal       # the programs, as they are released
mcpp test --workspace --target x86_64-openkal        # their cases
python3 -I tools/lint.py                             # the rules of AGENTS.md
```

Apache-2.0.
