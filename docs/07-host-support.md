# 07 — Host Support

**English** | [简体中文](zh/07-host-support.md)

What there is on each system, what has to be there, and what to do when something is not.

## What runs where

| | Linux | macOS | Windows |
|---|---|---|---|
| runs, `direct` and on a `branch` | yes | yes | yes |
| `confined`: nothing but what is named | yes | yes ([where names are its own](#where-a-directory-has-one-name)) | where a person asks for it, with [limits](#where-a-container-holds-a-run) |
| a kernel of its own (`kernel = "linux"`) | with KVM | Apple silicon, macOS 15 | x86_64, with the Windows Hypervisor Platform |
| a graphics card for a run (`devices = ["gpu"]`) | x86_64 | yes | yes |
| sound for a run | yes | yes | yes |
| windows, a screen and gamepads for a run | with glibc 2.38 or later (Ubuntu 24.04, Debian 13, Fedora 39) | yes | yes |
| windows nobody sees (`windows = "virtual"`) | yes | yes | yes |
| a run that sleeps, wakes and is renewed | yes | yes | yes |
| agreements with others, here and on other computers | yes | yes | yes |
| one of your computers used from another (`luban at`) | yes | yes | yes |
| what reads what strangers wrote finds no other file of yours | yes | yes | not yet: `luban node` says so |
| plugins | any | any | those that came with luban |
| systems (`luban new`) | yes | in a Linux of their own, where a kernel of its own can be had | the same as on macOS |

Luban is for x86_64 and aarch64 on Linux, aarch64 on macOS, and x86_64 on Windows. The same programs run on each of them.

## Where it is checked

Every change runs the cases on Linux (x86_64, aarch64), macOS and Windows, and the package as it is installed on each: a run, a
branch, leaving. On x86_64, Linux and Windows, a system is made and worked in as well, and machines are started; on Linux x86_64 a
day of work, and an upgrade from the last release and back. The runners are GitHub's: Ubuntu 24.04, Windows Server 2025, macOS 15; that of macOS starts no machine,
and the cases of machines were run on a Mac by hand (macOS 15.5). The cases run on a Linux
without namespaces too, and a day of work in an application on the emulator of Android 14 and 16 (x86_64). No phone was tried yet.

## What the host must have

Its kernel, and nothing from its package manager. On Linux user namespaces hold a run; a system's packages, the kernel of a
machine and `openhal-gpu` come from [xlings](https://github.com/openxlings/xlings) or with luban. What a run needs git for is done
by the git on the path.

## Where Linux gives no namespace

Some Linuxes give programs no namespace: one that no administrator has set up yet, a container, Android in the place of an app. There
luban's runner gives a run its names itself: it starts the run's programs, and answers what they ask the kernel by a name. A branch is
at the project's own path, and a system is made and worked in, without an administrator (x86_64 and aarch64).

Names are no boundary. From Linux 6.2 on the kernel holds a run to its files, its programs and its network all the same (Landlock and
seccomp), and `confined` is there. Before that nothing does: `confined` is refused, and `luban show <run>` says that a run is held by
agreement alone. A start takes about 0.1 to 0.2 ms longer than with a namespace, and a build up to 10 %.

A directory is held there with all that is in it. An environment in which a part of a directory that is written is hidden, or only read, is
refused with the name of that part. A program luban knows by itself runs on a `branch` then, and says why. What is written to a system, or
to a directory beside the project (`apart`), cannot be kept beside it: a system is worked in as it is, and such a directory is only read.
Of what a person chooses for a program while it runs, a file is of use and a directory is refused.
`luban setup` brings the rest where an administrator can.

## Where a directory has one name

macOS shows a directory at no other name than its own. A run that is confined there is held by the system's sandbox: to its files, its
programs and its network, and off the clipboard, the keys, and the services that start programs. What differs is names:

- a branch is at another path, and `HOME`, `TMPDIR` and the `XDG_` variables of the run name the directories where they lie;
- beneath `HOME` the run finds what it is given of yours, by links: a login is where its program looks for it. Where an agent has a part of
  such a directory for itself, its sessions say, a file that is written new beside that stays in the agent's home;
- most programs find `~`, `/tmp` and the project at their usual names as well: luban's library answers for them. The programs in `/bin`
  and `/usr/bin` take no library, so a script writes to `$TMPDIR` and not to `/tmp`;
- `/tmp` is the run's own. What lies in this computer's `/tmp`, a project say, is at `/private/tmp`, which is its name on macOS;
- a directory given under two names is one directory, held to the narrower of the two, and what may be written under one name may be under both;
- the system's judge of certificates is there with `connect = "all"` alone: it fetches what a certificate names, from anywhere. A program that asks
  it, as those written in Go do, refuses a connection to a host that is named in `connect`.

Tools are packages of xlings there as well. `git`, `clang`, `python3` and `make` in `/usr/bin` only start those of Xcode, which a run has
where a person gives it to it: `files = [{ at = "/Applications/Xcode.app" }, { at = "/Library/Developer" }]` in the environment.
`/opt`, where Homebrew is, is a person's own and none of the system's: `files = [{ at = "/opt/homebrew" }]` gives it.

## Where a container holds a run

Windows holds a confined run in a container of its own (AppContainer): to its files, its programs and its network, and off the
clipboard and the programs outside. Luban asks for one only where a person does, `--in confined` or an environment: `git` and `node`
cannot look at the directories theirs lie in there, and do not work for a person who is no administrator. An agent works on a
`branch`, and luban says why.

- What a run is given has an entry for it in its access list, taken back afterwards. Ten thousand files take about a second;
- a file moved into a directory while the run is on is not read; a file or a directory a person chooses meanwhile is of use;
- a run reaches no server on this computer at `127.0.0.1` but its own;
- luban gives a run no windows, sound or cards that its environment does not name; a program made for Windows can still show a window
  of its own on your desktop, which the container does not refuse;
- nothing is confined while a volume without access lists (FAT, exFAT) has a letter: a run is refused, with the reason;
- no part of a directory that is written can be hidden, as on [Linux without a namespace](#where-linux-gives-no-namespace).

## In an application of Android

An application carries luban as it carries any program: Android 14 and later, x86_64 and aarch64, the same images as elsewhere, no root.

| What the application gives | Where |
|---|---|
| the runner, named `libokrun.so`, and the maker of terminals, `libopenhal-terminal.so`, both of the package for Linux | its native libraries, unpacked at the installation: Android starts files from there alone |
| luban's images, the directory `machine` with them | a directory of its own |
| `HOME`, a directory that is its own | the environment of `libokrun.so <images>/luban.oke <words>` |
| `KAL_ETC`, a directory with `resolv.conf`, written from what Android tells the application of its network | the same |

Runs, branches, terminals and systems are there. No boundary, no kernel of its own and no unit that keeps all its programs is, and
`luban setup --check --json` says so. A program that is no image is started by the runner, also one of the project's own files.

Android ends programs when applications have more than 32 child processes on the whole device: a command ends with 137 then.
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
luban show 12            # one run: what it does or waits for; how it ended, and why
luban show service/runs  # one of luban's services, and the end of its log
luban status box --check # a system: what it is made of, and whether something runs in it
```

| Seen | Meaning | What to do |
|---|---|---|
| "Operation not permitted" in a run on macOS | the program named a file the run was not given, or `/tmp` from a program of the system | `$TMPDIR`; or the directory in the environment, `luban run --in <file>` |
| exit 125, and a list | the environment asks for what this system does not hold | each line names what, and what would let it |
| exit 2, with a question's number | somebody has to say yes | `luban may`, `luban allow <number>` |
| a branch is found at another path | the system shows a directory at no other name: macOS, Windows, and Linux before `luban setup` | `luban setup --check` says it |
| a branch of a large project takes seconds on Windows | it is a copy of every file, and the system is slow to make files | `luban tradeoff set xfs.spare on` |
| "one that made itself a background service may have left the run", in `luban show` | the system gives luban no control group | nothing: it is said, so that `luban stop` is not trusted further than it goes |
| `/etc/...` in a system is looked for in `C:/Program Files/Git` | Git Bash on Windows makes such words paths of its own | `MSYS_NO_PATHCONV=1` before the command, or PowerShell |
| "nobody answers", with the name of a file | luban's services did not start | the end of that file; `luban services` |
