# 07 — Host Support

**English** | [简体中文](zh/07-host-support.md)

What there is on each system, what has to be there, and what to do when something is not.

## What runs where

| | Linux | macOS | Windows |
|---|---|---|---|
| runs, `direct` and on a `branch` | yes | yes | yes |
| `confined`: nothing but what is named | yes | not yet: refused where a person asks for it | not yet, as on macOS |
| a kernel of its own (`kernel = "linux"`) | with KVM | Apple silicon, macOS 15; never tried on a real Mac yet | x86_64, with the Windows Hypervisor Platform |
| a graphics card for a run (`devices = ["gpu"]`) | x86_64 | yes | yes |
| sound for a run | yes | yes | yes |
| windows, a screen and gamepads for a run | with glibc 2.38 or later (Ubuntu 24.04, Debian 13, Fedora 39) | yes | yes |
| windows nobody sees (`windows = "virtual"`) | yes | yes | yes |
| a run that sleeps, wakes and is renewed | yes | yes | yes |
| agreements with others, here and on other computers | yes | yes | yes |
| one of your computers used from another (`luban at`) | yes | yes | yes |
| what reads what strangers wrote finds no other file of yours | yes | not yet: `luban node` says so | not yet, as on macOS |
| plugins | any | those that came with luban | as on macOS |
| systems (`luban new`) | yes | in a Linux of their own, where a kernel of its own can be had | the same as on macOS |

Luban is for x86_64 and aarch64 on Linux, aarch64 on macOS, and x86_64 on Windows. The same programs run on each of them.

## Where it is checked

Every change runs the cases on Linux (x86_64, aarch64), macOS and Windows, and the package as it is installed on each: a run, a
branch, a day of work, an upgrade, leaving. On x86_64, Linux and Windows, a system is made and worked in as well, and machines are
started. The runners are GitHub's: Ubuntu 24.04, Windows Server 2025, macOS 15; that of macOS starts no machine. The cases run on a Linux
without namespaces too, and a day of work in an application on the emulator of Android 10, 14 and 16 (x86_64). No phone was tried yet.

## What the host must have

Its kernel, and nothing from its package manager. On Linux user namespaces hold a run; a system's packages, the kernel of a
machine and `openhal-gpu` come from [xlings](https://github.com/openxlings/xlings) or with luban. What a run needs git for is done
by the git on the path.

## Where Linux gives no namespace

Some Linuxes give programs no namespace: one that no administrator has set up yet, a container, Android in the place of an app. There
luban's runner gives a run its names itself: it starts the run's programs, and answers what they ask the kernel by a name. A branch is
at the project's own path, and a system is made and worked in, without an administrator (x86_64 and aarch64).

Names are no boundary. What a run was given is all its programs find, and nothing holds them to that. `confined`, and whatever else asks
to be held, is refused there; `luban show <run>` says that a run is held by agreement alone, and `luban setup` brings the boundary where
an administrator can. A start takes about 0.1 to 0.2 ms longer than with a namespace, and a build up to 10 %.

## In an application of Android

An application carries luban as it carries any program: Android 10 and later, x86_64 and aarch64, the same images as elsewhere, no root.

| What the application gives | Where |
|---|---|
| the runner, named `libokrun.so`, and the maker of terminals, `libopenhal-terminal.so`, both of the package for Linux | its native libraries, unpacked at the installation: Android starts files from there alone |
| luban's images, the directory `machine` with them | a directory of its own |
| `HOME`, a directory that is its own | the environment of `libokrun.so <images>/luban.oke <words>` |
| `KAL_ETC`, a directory with `resolv.conf`, written from what Android tells the application of its network | the same |

Runs, branches, terminals and systems are there. No boundary, no kernel of its own and no unit that keeps all its programs is, and
`luban setup --check --json` says so. A program that is no image is started by the runner, also one of the project's own files.

Android 12 and later end programs when applications have more than 32 child processes on the whole device: a command ends with 137 then.
luban itself has about six. A build stays below that with few jobs, and with `MCPP_BMI_SCHEDULE=off` where mcpp's project turns that
schedule on: mcpp was built so by itself in an application on the emulator of Android 14, with 23 at most (`-j 3`), in 23 minutes. A
person can lift the limit in the developer options of Android 14 and later ("Disable child process restrictions").

## The one-time setup

```bash
luban setup --check      # what this system lets luban do, and what is missing for the rest
luban setup              # what is to be prepared by an administrator, once for every user; it asks before
luban setup --undo       # that taken back, and what luban keeps of yours gone, once you agreed
```

Ubuntu 23.10 and later keep programs without an AppArmor profile from user namespaces. The setup installs one profile that lets
one program of luban's have them, and leaves the restriction as it is for all others. Making a system needs nothing more, but by an xlings
from before 2026.12.29.2, which `luban setup` has prepare its own part as well. Unattended, `luban setup -y`.

## When something fails

```bash
luban me                 # who this is, what waits, what happened last
luban show 12            # one run: how it ended, and why
luban show service/runs  # one of luban's services, and the end of its log
luban status box --check # a system: what it is made of, and whether something runs in it
```

| Seen | Meaning | What to do |
|---|---|---|
| exit 125, and a list | the environment asks for what this system does not hold | each line names what, and what would let it |
| exit 2, with a question's number | somebody has to say yes | `luban may`, `luban allow <number>` |
| a branch is found at another path | the system shows a directory at no other name: macOS, Windows, and Linux before `luban setup` | `luban setup --check` says it |
| "one that made itself a background service may have left the run", in `luban show` | the system gives luban no control group | nothing: it is said, so that `luban stop` is not trusted further than it goes |
| `/etc/...` in a system is looked for in `C:/Program Files/Git` | Git Bash on Windows makes such words paths of its own | `MSYS_NO_PATHCONV=1` before the command, or PowerShell |
| "nobody answers", with the name of a file | luban's services did not start | the end of that file; `luban services` |
