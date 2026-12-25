# 05 — A system elsewhere

**English** | [简体中文](zh/05-images.md)

`luban export` writes a system into a file, and the name of the file says which kind. Nothing may run in the
system meanwhile, since what runs there could change what is read: `luban stop box` first. What is written is what a run
of the system finds: a link in it leads nowhere else.

```bash
luban export box box.luban            # for another luban, which makes the same system from it
luban export box box.tar.gz           # for a container or for WSL; also .tar, .tar.xz, .tar.zst
luban export box box-root/            # one directory
luban export box box.img              # a disk a computer starts from; .qcow2: the same for a virtual machine
luban export box box.iso              # a disc a computer starts from, with all of it in memory
```

A file is written whole or not at all, one that is there stays as it is, and it is yours alone until you say
otherwise: the accounts of the system and the files of its users are in it. While it is written there is
`<file>.partial` or `<file>.making` beside it. One that is there already is left as it is, and nothing is exported.

## For another luban

```bash
luban import box.luban                # what is in it is shown, and you are asked
luban import box.luban --name other   # called otherwise here
```

In `box.luban` are what the system is made from, `/etc`, `/root`, `/home`, `/var`, `/opt` and `/srv`, the packages
it stands on and the index that names them. The system is made again from these without a network, as the
first generation of a new one; the generations before it are not carried. How your runs are in it
(`~/.luban/environments/box.toml`) is yours and not the system's, and stays with you.

Its programs come from that file and from nowhere else, so you are asked whether you trust whoever gave it to
you. An archive that names a file outside of the system, or one name twice, makes nothing; nor does one that carries
a package or an index under a name that no package or index of a store has.

The packages it brings go into the store all your systems share, and a system made later is built from them where it
wants the same ones. The question says how many of them are not here yet. An index that was not here before is removed
once the system is made. Where the import fails, everything it brought is removed. A system that was imported with no
network has no index until there is one: it runs, and a `.luban` file exported from it meanwhile makes a system only
where there is a network.

## For others

In every other form a system is one tree. The generation in effect is `/usr`, the packages it stands on are at
`/xlings/data/xpkgs`, and nothing else of xlings is there: neither other systems nor what can be gone back to.
Whoever works on it installs into a home of their own.

```bash
docker import box.tar.gz box && docker run -it box /bin/sh
wsl --import box C:\wsl\box box.tar.gz
```

The files belong to root, and those in a home to its user. In a directory (`box-root/`) they are all yours,
since nobody but root can give a file away.

## To start a computer from

| | starts on | |
|---|---|---|
| `.img` | BIOS and UEFI on x86_64, UEFI on aarch64 | a disk: what is written to it stays. `--size 8G` is the size of its files |
| `.qcow2` | the same | the disk for a virtual machine, without what is empty |
| `.iso` | the same, from a disc or from a drive it is written to | all of it is in memory, and nothing stays |
| `.ext4` | — | the files of the system alone, for a machine that brings its own kernel |

The firmware starts limine, limine the kernel, and the kernel the `/sbin/init` of the system itself. So a system needs

- **a first program**: luban's editions have busybox's;
- **a kernel**: `luban run box -- xlings install linux-kernel`, or `linux-kernel-virt` for a virtual machine.
  `--kernel <file>` takes another.

On the computer that writes it, limine (`xlings install limine`) and, but for an `.iso`, the programs of
e2fsprogs are needed. What is missing is said, with the command that installs it.

```bash
qemu-system-x86_64 -m 1024 -drive file=box.qcow2,if=virtio
```

## Onto a drive

```bash
luban write box.iso /dev/sdb          # an image as it is
luban write box /dev/sdb              # a system: the disk is made, and written
```

All that was on the drive is lost. It is a whole drive, and one that nothing uses: a partition, a drive with one
that is mounted or swapped to, a drive of a btrfs that is mounted, one whose partitions the kernel will not read again
because something holds it (a ZFS pool), and the one your computer runs from are refused. This is looked at again right before writing.
You are asked to type its name; a program says `--yes --serial <serial number>`, with the serial number udev has for
the drive. A drive without one is written only by a person at a terminal. What was written is read back.

Exporting, importing and writing name files and drives of your computer, so nothing in a run can do them for you.

[Systems](12-systems.md) · [Editions](02-editions.md)
