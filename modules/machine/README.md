# luban.machine

A run whose environment asks for a kernel of its own, as the run's supervisor has it: a machine of
[mvm](https://github.com/luban-os/mvm) with `luban-init` as its first program.

| In `src/` | What it holds |
|---|---|
| `machine.cppm` | `Machine`: started, paused, asked to end, and how its program ended |
| `kit.cppm` | what a machine is made of, found here: a loader, a kernel, `mvm`, `openhal-cpu`, and what a disk begins with; what is missing is told with what brings it |
| `hypervisor.cppm` | the other end of the connection `mvm serve` is told over |
| `door.cppm` | the luban outside, as the programs in the machine reach it |

- A machine with a disk has its files in one file of this system's, which one machine at a time has, and is given directories while
  it runs.
- `mvm` runs in a confined environment, which holds the image and the directories shared; the processors' provider runs outside of it.
- This is the only place that knows of mvm. The run is the same record as any other.

Its cases start machines, `test_machine` and `test_disk` in `apps/luban/tests/e2e`, and are skipped where there are no processors to use.

More: [another kernel](../../docs/03-environments.md#another-kernel).
