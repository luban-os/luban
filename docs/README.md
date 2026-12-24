# Luban

**English** | [简体中文](zh/README.md)

Luban is the smallest operating system model that holds together: a kernel, and on top of it only two things that
must be there — **xlings** (packages) and **luban** (the system). Everything else is chosen: the libc, the init, the
tools, the policy. The same environment runs on your machine as a sandbox, becomes an image, and boots a machine.

## The model

```mermaid
graph TD
    K[a kernel] --> N[luban-nano: xlings + luban]
    N --> T[luban-tiny: busybox, glibc, certificates]
    N --> TM[luban-tiny-musl: busybox, musl]
    T --> C[luban-core: shells, editors, git, gcc, mcpp]
    C --> A[luban-agent-workspace: core + an agent, private]
```

An **edition** is a template: a list of packages, a policy, how it boots. Each starts `from` the one below it, and each
version is dated and never changes once published. An **environment** is made from an edition and then lives its own
life: install into it, roll it back, move it to the edition's newest. Installing software stays `xlings install`; luban
adds what exists only when an environment is a system: editions by name, images, drives, the machine's boot.

## Read in this order

- [00 — What Luban Is](00-what-luban-is.md) — the model, and what it is for
- [01 — Quick Start](01-quick-start.md) — one path through it: an environment, rollback, an agent, an upgrade, a machine
- [02 — Editions](02-editions.md) — what each has, and how a version is chosen
- [03 — Environments](03-environments.md) — settings, grants, upgrade, rollback
- [04 — The Agent Workspace](04-agent-workspace.md) — a private place for an agent
- [05 — Images](05-images.md) — ISO, drive, qcow2, tar; boot profiles; booting one; writing a drive
- [06 — The Machine](06-machine.md) — Luban as a machine's system: stage-0, boot entries, rollback at boot
- [07 — Host Support](07-host-support.md) — what runs where, the one-time setup, what to do when it fails
- [08 — The Desktop and the Luban OS Window](08-desktop.md) — the window, desktops, your own compositor
- [09 — The Bus](09-bus.md) — what a system talks to: its objects, the host's, seen and used
- [10 — Runs](10-runs.md) — `luban run`: a program and how it runs, on a branch, in an environment, as an agent
- [11 — Agents](11-agents.md) — an agent is a name; who may do what, and who is asked; events, memory, skills
- [91 — Architecture](91-architecture.md) — for developers: how it is built

Every luban command and option: [the generated reference](../native/docs/generated/luban-command-reference.md).
Every key of the xdesk desktop: [the generated table](https://github.com/luban-os/xdesk/blob/main/docs/generated/xdesk-keys.md).
Writing an edition: the index's [Luban packages](https://github.com/openxlings/xim-pkgindex/blob/main/docs/12-luban-packages.md).
