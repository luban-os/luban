# luban.machine

A run whose environment asks for a kernel of its own, as the run's supervisor has it: a machine of
[mvm](https://github.com/luban-os/mvm) with `luban-init` as its first program.

| In `src/` | What it holds |
|---|---|
| `machine.cppm` | `Machine`: started, paused, asked to end, and how its program ended |
| `kit.cppm` | what a machine is made of, found here: a loader, a kernel, `mvm`, `openhal-cpu`; what is missing is told with what brings it |
| `hypervisor.cppm` | the other end of the connection `mvm serve` is told over |
| `door.cppm` | the luban outside, as the programs in the machine reach it |

- `mvm` runs in a confined environment, which holds the image and the directories shared; the processors' provider runs outside of it.
- This is the only place that knows of mvm. The run is the same record as any other.

Its cases start machines, `test_machine` in `apps/luban/tests/e2e`, and are skipped where there are no processors to use.

More: [machines](../../docs/06-machine.md) and [programs of other systems](../../docs/12-systems.md).
