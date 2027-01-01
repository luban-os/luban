# 12 — Systems

**English** | [简体中文](zh/12-systems.md)

A system is a Linux of its own that stays: its packages, its users, its
generations, beside what you have here and seen by nothing else. Whatever runs
in it is a [run](10-runs.md). This page is one path through it: making one, work
in it, go back a step, how runs are in it, an upgrade, the system as a machine,
a desktop, carrying it elsewhere, and cleaning up.

## 0. Before

[xlings](https://github.com/openxlings/xlings) has the packages a system is made
of. The commands are the same on every system; where that is no Linux, a machine
runs one for all of them, and its kernel is a package: `xlings install linux-kernel-virt`.

```bash
luban setup           # once: what this host has to let luban do
luban status          # which luban and xlings these are, and whether a system can be made
```

### Where this system is no Linux

On macOS and Windows your systems are in one Linux of their own ([a Linux with a disk](03-environments.md#a-linux-with-a-disk-of-its-own)):
`~/.luban/environments/linux.toml` says how it is, and its files are on one disk, `~/.luban/disks/linux.qcow2`. The first command
that needs it starts it, in a few seconds, and it ends a minute after the last. Before the first system it is prepared, once.

- **The project** you are in is at `/given/<its name>` there, and what is changed in it is changed here. A large one is faster
  in the system itself.
- **A file you name** to `luban export` and `luban import` is one of this computer's.
- **What runs in a system** is a run of the luban there: `luban run --in linux -- luban ps` lists it. Here there is one run, the
  Linux; `luban stop linux` ends it with all that is in it.
- **A run cannot make a system or work in one there yet**: its owner does.

## 1. A system

```bash
luban new box                           # core, the default: shells, editors, git, compilers
luban new small --edition tiny          # or tiny, nano, tiny-musl, agent-workspace, desktop
luban new mine --xpkg myindex:myos      # a system of any index (02)
luban new box --xpkg xim:jq             # with this package in it; as often as you like
luban new box --dry-run                 # what it would be made of, and nothing is made
luban search                            # what there is: systems, and desktops
```

While it is made one line says what is done and how far that is. Then something
was started in it, and it says what it is and what comes next:

```
box  Luban core 2026.10.24.1, 25 packages, generation 26
  go into it: luban enter box
```

It is made in an environment of its own. xlings works there with the packages, and finds beside them what luban brings: a small shell
and the certificates of the web. Nothing of this computer is in view, so a system is the same wherever it is made, and making one
needs no administrator.

A system that cannot be made, or in which nothing runs, is not there: what was
begun of it is gone, and what was fetched for it stays for the next time. `nano`
has no shell, and nothing is tried in it. One whose making was killed is said not to be finished: nothing runs in it, and
`luban rm` removes it.

What is not luban's own is shown first, with what it brings, and made once you
say yes (`--yes` where nobody is asked). The same thing is not asked about again;
another version or another content of it is.

## 2. Work in it

```bash
luban enter box               # a shell in it; the prompt says where: [luban] user@host:~$
luban run box -- uname -a     # one command in it, from outside
luban run box -- xlings install -y cmake
```

Each is a run ([how](03-environments.md#a-system)): `luban ps` lists it, `luban stop` ends it, and the options of a run hold for it.
A command starts in the project it is asked for in, and that is the project itself; elsewhere in your home there. One line
says where you are and how to leave:

```
luban: in the system box (Luban Core 2026.10.24.1): `exit` leaves it
```

A system shares no package files with what you have here, and what you are
called here appears nowhere in it.

Installing software is xlings, as everywhere: `xlings install <package>` in the
system. It is done by the xlings outside, for that system and no other; asked at
a terminal it runs on one of its own, and what it asks is answered there. A
package is named: `xlings install` for a project is not done in a system yet.

### Who is there

A run needs no user made for it: it is the system's user whose number is yours,
and `user` is written into the system where there is none. One of your own name
for it is made with the system:

```bash
luban new box --user alice                    # asks for a password, typed hidden
luban new box --user alice --no-password      # logs in without one, and sudo asks for none
echo "$word" | luban new box --user alice --password-stdin
```

A password is for `login`, in a machine that starts the system. It is kept as its
hash alone, in the system's own `/etc/shadow`. There is no password nobody chose:
where none is given and none is asked for, nobody logs in with one. The user is in
`wheel`, whose members `sudo` lets act as root.

What is of the system is changed in it, by its own programs: `chsh`, `passwd`,
`ln -s /usr/share/zoneinfo/… /etc/localtime`.

## 3. Go back a step

```bash
luban history box             # its generations: one for each change of its packages
luban rollback box            # to the one before: cmake is gone again
luban rollback box --to 3     # to that one
```

A generation is the packages and what the system is made from: both go back, in
one step. What you and its programs wrote in `/etc`, `/var` and `/home` stays, also
where a newer program wrote it in a form of its own.

A run has the generation it began with until it ends. `luban run --in box@3 -- …`
is a run with the packages of another one, and nothing goes back.

The newest five stay, and each that a run has; `luban history` lists them. Making
and changing systems takes xlings 2026.12.31.1 or later: `xlings self update`.

## 4. How runs are in it

Without a word of yours a run in a system is held to nothing but the system: it
has the host's network, and what it writes stays. Anything else is an environment
you write, called as the system is:

```bash
luban config box              # how runs are in it now, and which file says so
luban config box --write      # begins that file, with what holds now
```

```toml
# ~/.luban/environments/box.toml
like = "system"
[has]
base    = "box"
connect = ["packages"]                    # these hosts; or proxy = "...", the only way out
files   = [{ at = "~/notes" }]
devices = ["gpu"]
[keeps]
changes = "discard"
```

From then on `luban enter box`, `luban run box -- …` and `luban run --in box` are
as it says ([Environments](03-environments.md)). The
file is yours: no program changes it, and it stays when the system is removed.

What was settled of a system before there were such files (`luban config` with a
policy, a proxy, mounts, `persist`) is shown by `luban config` in the words of
one, and `--write` takes it over. Until then nothing starts in such a system,
since what held it would be left out. The system of an edition with a policy,
`agent-workspace`, begins so too.

## 5. Upgrade

```bash
luban upgrade box --dry-run   # what would move, and nothing is moved
luban upgrade box             # one generation more
luban upgrade box --to 2026.10.18.1
```

Each package the edition brought moves with it; one you installed or moved
yourself stays yours, and what the edition no longer has stays installed. The new
generation is made whole beside the one in effect, and something is started in it;
then it takes its place in one step. Until then whatever begins in the system has the
one it had, and so it stays where the new one does not work or the upgrade is
interrupted. Nothing is upgraded for you.

A system from before systems had packages of their own is not worked in any more:
export it with the luban that made it, or make another.

## 6. Run it as a machine

An environment lays a Linux kernel under the system:

```toml
# ~/.luban/environments/boxed.toml
[has]
base   = "box"
kernel = "linux"
[keeps]
changes = "keep"      # without it, what is written to the system goes with the run
```

```bash
xlings install linux-kernel-virt          # the kernel, once
luban run --in boxed -- sh                # the system itself, on a kernel of its own
```

The machine is made of the system itself, not of a copy: what is written there is the system's. It ends with the program it was started
for, and `luban ps`, `luban stop` and the limits of the environment are those of every run. See
[another kernel](03-environments.md#another-kernel).

## 7. A desktop

```bash
luban new desk --edition desktop         # with luban's own desktop, xdesk
luban new desk --desktop lxqt            # or: labwc, compositor, lxqt, kde
```

The desktop is in the system, and `luban enter desk` is its shell. Its screen is
not shown yet.

## Offline

A system's home starts from a copy of your host's index, so it reads the index
without the network. An exported system carries what it runs on:

```bash
luban export box box.luban      # the system, its packages and its index
luban import box.luban          # elsewhere: made again with no network
luban export box box.tar.gz     # for docker or WSL: one tree of files
```

## 8. A boot drive (optional)

A computer starts from a system that has a kernel, with the system's own `/sbin/init`:

```bash
luban run box -- xlings install linux-kernel
luban write box /dev/sdb      # all that is on the drive is lost; it asks first
luban export box box.iso      # or a disc, with all of it in memory
```

[A system elsewhere](05-images.md) has the rest.

## 9. Clean up

```bash
luban rm box                  # says how much is in it, and asks
xlings remove gcc --older-than 16 --dry-run
```

A system goes with every file in it, and not while something runs there (`luban
stop box`). `xlings remove <package> --older-than <version>` removes the versions
of a package nothing uses any more; `--dry-run` lists them first.

## From inside a run

A program in a run gives the same commands, and they are done outside of it. What
you started yourself does them as you. An agent, and a run that has nothing but
what it was given (`--in confined`), waits for your word (`luban may`), and what
you let is that command and no other for the same name. What is not luban's own
you agree to yourself, outside of every run.

In a system, what you started there changes that system as you: its packages,
`upgrade`, `rollback`. Another system, and a new one, wait for your word. An agent
there looks at the system it is in, and waits for the rest.

## The first time on a host

On Ubuntu 23.10 and later, AppArmor keeps programs without a profile from making
the names a system is worked in by. `luban setup` prepares that, for luban and
then for xlings, with one question of the administrator's each.

## More

```bash
luban ls                      # the systems you have; `luban ls b`: those with b in their name
luban status box --check      # what it is made of and who is there, and whether something runs in it
luban help --all              # every command
luban <command> --help        # one of them; --json with any of them: the same for a program
```

[Editions](02-editions.md) · [Runs](10-runs.md) · [Images](05-images.md) · [Environments](03-environments.md)
