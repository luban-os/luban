# 12 — Systems

**English** | [简体中文](zh/12-systems.md)

A system is an environment that stays, with packages and users of its own. This
page is one path through it: making one, work in it, go back a step, an agent's
workspace, an upgrade, the environment as a machine, a desktop, using it
offline, and cleaning up. Each step says what you should see. On the host, in
every system and on every Luban machine `luban` is the same program.

## 0. Before

```bash
xlings install luban luban-os    # the luban command and the Luban OS window
luban status                     # this host: what it can run, and the parts' versions
```

`luban status` says in one line which versions of xlings, luban, Luban OS and
the index you have; where they disagree, each with what to do.

## 1. An environment

```bash
luban new box                           # Luban Core, the default: shells, editors, git, compilers
luban new small --edition tiny          # or an edition: nano, tiny, tiny-musl, core, agent-workspace, desktop
luban new desk --edition desktop --desktop lxqt   # a desktop: xdesk (its own), labwc, compositor, lxqt, kde
luban new mine --xpkg myindex:myos      # any index's system (02)
luban search                            # what the index offers: distributions, desktops by what they bring
```

One is enough. You see two lines while it runs — `▸ making box (core)  58%
fetch ✓ · unpack ✓ · configure ● · verify`, and under it the stage's own
progress, what it is doing and how long it has taken — then `✓ box is ready`,
what it is (`box  core@… · N packages · generation N`) and the next step
(`enter  luban enter box`). The first `luban new` on a host may ask for a
one-time setup first (below). Luban Core is the default: a whole working
system with compilers and build tools; `tiny` is the small one, `desktop` has a
desktop. If it stops halfway, `luban new` says what it left (`luban rm box`
clears it, then make it again); a name being made by another `luban new` is
said, not taken twice.
`nano` has no shell: it says so, and its next step is `luban run box -- …`.

## 2. Work in it

```bash
luban enter box               # a shell in it; the prompt says where: [luban] user@host:~$
luban run box -- uname -a     # one command in it, from outside
luban run box -- xlings install -y cmake
```

Each is a run ([Runs](10-runs.md#a-system)): `luban ps` lists it, `luban stop` ends it, and the options of a run hold for it.
A command starts in the project it is asked for in, and that is the project itself; elsewhere in your home there. One line
says where you are and how to leave:

```
luban: in the system box (Luban Core 2026.10.24.1): `exit` leaves it
```

The prompt's mark says where you are: `[luban]` a system that shares this
host's kernel, `<luban>` one with its own (`--mode machine`), `:temp` or
`:home` when it keeps less than everything (`[luban:temp] user@host:~$`). A
machine has the system's name as its host name; a run has this host's. A view
of your host made with `xlings subos` is marked `(name)` instead.

A Luban system is its own userland: its xlings manages only it (`/xlings`
inside), it shares no package files with your host's SubOS, and your user
name appears nowhere in it. Its users are its own (below).

A regular user installs without root. In a machine, their `xlings` uses their
own `~/.xlings`, with the system's packages (`/xlings`) as the layer below: what
the system has is used, what they install is theirs alone. In a run, an
install is done by the xlings of the host, into the system itself.

Installing software is still xlings: `xlings install <package>` — inside an
environment it installs into that environment. `exit` leaves it.

### Who logs in

`luban enter` is the system's user whose number is yours, and makes one called
`user` where there is none. A desktop always has one: `luban new d --edition desktop` asks for a name (`lubanoser`
by default) and a password, typed hidden (empty: none, it logs in without
one); `-y` takes the defaults. Any edition can have one:

```bash
luban new box --edition core --user alice --no-password
luban enter box --user root   # root this once
```

The password is stored only as its hash, in the system's own `/etc/shadow`.
To act as root inside, enter as root: you own the system from your host.

## 3. Go back a step

```bash
luban history box             # its generations: one per change
luban rollback box            # back one: cmake is gone again
```

A generation is the packages as well as the files they make: going back to it
stays when you enter again.

## 4. An agent's workspace

```bash
luban new agent --edition agent-workspace
luban run agent -- claude
luban status agent            # what it may do: its policy, network and grants
```

An agent's workspace is isolated by its policy; its only network can be a proxy
(`luban config agent --proxy socks5h://127.0.0.1:7897`). See
[Agent workspace](04-agent-workspace.md).

## 5. Upgrade

```bash
luban upgrade box --dry-run   # the plan: the edition, packages added, upgraded and kept
luban upgrade box             # one new generation; rollback undoes it
```

`--dry-run` moves nothing: it says `box is up to date`, or lists what would
move and names `luban upgrade box`. Nothing is upgraded for you: a system
stays as it was made until you upgrade it, and `luban status box` says when an
upgrade has something for it. An upgrade that moves a system into its own
userland keeps what it was before; going back to that is one command:

```bash
luban rollback box --to relayout -y   # the system as it was before its move
```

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
[another kernel](10-runs.md#another-kernel).

## 7. A desktop

```bash
luban new desk --edition desktop         # xdesk: workspaces on WuXian, a status bar, a launcher, a terminal
xlings install luban-os                  # the Luban OS window
luban enter desk --display window
```

The window shows the desktop at its own size and holds the keyboard while it
does: Ctrl+Alt+K lets it go (and takes it back); the Host key (Ctrl+Alt alone)
opens its menu. Super+m changes how the windows are arranged, Super+/ lists the
keys. See [The desktop and the Luban OS window](08-desktop.md).

## Offline

A system's home starts from a copy of your host's index, so it reads the index
without the network. An exported system carries what it runs on:

```bash
luban export box box.luban      # the system, its packages and its index
luban import box.luban          # elsewhere: made again with no network
```

## 8. A boot drive (optional)

```bash
luban write box.iso /dev/sdb  # every byte of the drive is replaced; it asks first
```

## 9. Clean up

```bash
luban rm box                  # asks first, and says how much its home holds
xlings remove gcc --older-than 16 --dry-run
```

`xlings remove <package> --older-than <version>` removes the versions of a
package nothing uses any more; `--dry-run` lists them first.

## The first time on a host

On Ubuntu 23.10 and later, AppArmor keeps programs without a profile from making
the sandbox an environment runs in. The first `luban new` checks the host before
anything is downloaded and asks for a one-time setup: a root-owned bwrap and one
narrow AppArmor profile, for every user of the machine, with one `sudo`.

```bash
luban setup                   # the same setup, and what runs need, whenever you like
```

A host with no bwrap at all gets one from the index first, in the same step.
A session that keeps less than everything (`--temp`, `--persist home`) needs a
bwrap of 0.10 or later; on a host whose own is older (Ubuntu 24.04 ships 0.9)
the index's is installed the first time. An agent (`--agent`) is never asked:
the command exits 2 and names this setup.

## More

```bash
luban                         # one screen: where you are, the environments, what next
luban ls                      # the environments
luban ls b                    # those whose name matches
luban help --all              # every command
luban <command> --help        # one command, and the xlings command it is
```

[Editions](02-editions.md) · [Environments](03-environments.md) · [Images](05-images.md) · [Desktop](08-desktop.md)
