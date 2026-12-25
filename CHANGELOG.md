# Changes

What a person who has luban finds changed, the newest first. A release has the section of its version.

## Next

- **A system is an environment**: `luban enter box`, `luban run box -- make` and `luban run --in box` are runs, with all that a
  run has (`luban ps`, `luban stop`, limits, `--detach`, `--branch`), and start in the project they are asked for in. They start in
  about 0.2 s. `--temp` lets what is written go. One's own environment is laid over a system by `base = "box"`.
- In a system one is its user of the same number, made as `user` where there is none, and no longer root; `luban enter box --user
  root` is. `/tmp`, `/run` and the processes are each run's own; a run has this host's name.
- A system runs on a kernel of its own by `base = "box"` with `kernel = "linux"`: the machine's root is the system itself. It needs
  the package `linux-kernel-virt`, and no longer `qemu-system`; `luban enter box --mode machine` is the old way until this one has all it had.
- `proxy = "..."` in an environment names the only way out.
- A program in an environment that gives only what it names finds its terminal by a name (`tty`, `tmux`).

## 2026.12.25.1

The first preview of luban as it is now: every program is started as a run, with an environment that gives it what is named.
It is for a system without a desktop, Linux first; what is written on the disk may change until the first release that is no
preview, and says so here when it does.

- **`luban run`** starts a program where you are, on a branch of the project (`--branch`), or with nothing else of yours
  (`--in confined`). What it changed waits: `luban diff`, `luban take`, `luban drop`. What was taken goes back:
  `luban take --undo`.
- **An environment is a file** in `~/.luban/environments/`: files, hosts, tools, graphics cards, limits, a Linux of its own.
- **Agents** are programs with a name of their own: `luban agent new`, what they remember, what they may do, who is asked.
- **Graphics cards**: `devices = ["gpu"]` gives a run the cards of this system, by a provider for each program.
- **Linux, macOS and Windows** by the same programs. Another Linux in a machine: Linux with KVM and Windows; on macOS it was
  never started on a Mac yet.
- `luban setup --undo` takes back what was prepared and removes what luban keeps of yours, after it has said what that is.
- Systems of their own (`luban new`, `enter`, `ls` and the others) work as before: `luban help systems`.

Known: a Vulkan program that uses a group of cards may end on NVIDIA's; a program that makes itself a background service leaves
its run where the system gives luban no control group; the first branch of a project of 50,000 files takes some seconds.
