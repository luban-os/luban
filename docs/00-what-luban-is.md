# 00 — What Luban Is

**English** | [简体中文](zh/00-what-luban-is.md)

Luban OS is an operating system for people and agents. It uses the kernel that is there, Linux, macOS or Windows, and adds
what that kernel does not know: which program belongs to which piece of work, what that work may reach, what it changed,
and who has the last word.

## A run

Everything luban does begins with a **run**: a program, the environment it is in, and whoever asked for it.

```
 who asks                what runs             in which environment         what is left
 ────────                ─────────             ────────────────────         ───────────
 a person       ──▶      a command      ──▶    direct, branch,       ──▶    a status,
 an agent                an agent              confined, one of             changes that wait
 another run             an image (.oke)       your own, a machine          for a word
```

A run has a number. Every program it starts belongs to it, so it is listed, paused, limited and ended as one thing.

## An environment

An environment is data, a short file or one of the presets, and says three things:

| It says | For example |
|---|---|
| what is there | this project, these tools, these hosts, no other directory |
| how strong the boundary is | agreed; held by the kernel; a kernel of its own |
| what becomes of changes | made at once; kept on a branch until somebody takes them; gone with the run |

What is asked for inside an environment is never wider than the environment. Where the system cannot hold what is asked,
luban says so before anything starts.

## People and agents

An agent is a name with a history. The program that does its work and the model behind it can be exchanged, and it stays the
same agent. People and agents use the same commands; what each may do differs. The **owner** has the last word. The
**admin**, an agent that is always there once a program is chosen for it, looks after the system and asks the owner about
the few things that cannot be undone or that leave its environment.

## Where it stands

```
 programs and agents     your tools, agent programs, images, programs written for another system
 ───────────────────────────────────────────────────────────────────────────────────────────────
 luban                   runs, environments, who may do what, agents, systems
 ───────────────────────────────────────────────────────────────────────────────────────────────
 openkal, openhal        what a program asks of a kernel, and of devices: the same on every system
 ───────────────────────────────────────────────────────────────────────────────────────────────
 Linux, macOS, Windows   the kernel that is there, or a Linux in a machine of the run's own
```

[xlings](https://github.com/openxlings/xlings) stands beside it: it installs what runs. How luban is built, and which
repositories it is made of: [Architecture](91-architecture.md).

## Systems

A whole system, with its own packages and users, is an environment that stays: `luban new box` makes one. It runs in a
sandbox here, becomes an image, or boots a machine ([Systems](12-systems.md)).

## What it is not

- Not a kernel, and not a distribution one has to install: it runs on the system that is there.
- Not a package manager: packages are xlings'.
- Not a container runtime: it runs programs of this system on the files of this system, and shows what changed. Where a
  system is to go to docker or WSL, `luban export` writes it.
- Not a hiding place on a shared kernel: what a shared kernel cannot hide, its version and the processor among it, a
  program sees. A kernel of its own is `kernel = "linux"` in an environment ([Environments](03-environments.md#another-kernel)).
- Not the same strength everywhere: on macOS and Windows no program is confined yet. There a person's `confined` is
  refused and an agent works on a branch, and both are said ([Runs](10-runs.md#this-system)).
