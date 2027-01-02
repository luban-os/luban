# 92 — File Formats

**English** | [简体中文](zh/92-file-formats.md)

For developers. The files that repositories of Luban define, where each is described, and what holds for all of them. What others
define is taken as it is: `tar`, ISO 9660, FAT, ext4, GPT, qcow2, PNG.

## Ours

| File | Is | Its shell | Described in |
|---|---|---|---|
| `.oke`, `.okso` | an ok image: a program, or a library or plugin of one, for every system of its processor | ELF | [openkal](https://github.com/openkal-org/openkal), chapter 12; [openkal-image](https://github.com/openkal-org/openkal-image/blob/main/docs/abi.md) |
| `.okb` | the images of one program for several processors | ZIP | [openkal-image](https://github.com/openkal-org/openkal-image/blob/main/docs/okb.md) |
| `.okrun` | which image a program's name starts, and with what | text, a line for each thing | [openkal-image](https://github.com/openkal-org/openkal-image/blob/main/docs/names.md) |
| `.luban` | a system, which another luban makes again from it | tar | [05](05-images.md#for-another-luban), `modules/image/src/portable.cppm` |
| `.qcow2` | a disk of a machine: a part of qcow2, with an identity added to it | qcow2 | [ohal](https://github.com/luban-os/ohal/blob/main/docs/disk-format.md) |
| `versions/` | the versions of directories: a directory, and packs in it | files | [xfs](https://github.com/luban-os/xfs/blob/main/docs/store.md) |
| a card, a matter, a work | statements, each signed by whoever says it | a line of JSON and a line that proves it | [openself](https://github.com/openlifa/openself/blob/main/SPEC.md), 4; [openanet](https://github.com/openlifa/openanet/blob/main/SPEC.md) |
| `environments/`, `programs/`, `runners/`, `may.toml`, `node.toml`, `settings.toml` | what a person writes, or a command for them | TOML | [03](03-environments.md), [11](11-agents.md#maytoml), [13](13-others.md#this-node-and-others) |
| `keys/` | the keys of the owner, the node and the agents, sealed; beside each the line that says which came after which | text | `luban.service.runs.keys` |
| `node/` | what was agreed on and done, files that go with it, whom this node knows, letters on their way | text of openself, files | `luban.oanet.keeper`, `luban.oferry.ferry` |
| `runs/<n>/run.json`, `ending.json`, `journal.ndjson` | what a run was, how it ended, and what was done | JSON | `luban.run.record`, `luban.journal` |
| `tradeoffs.toml`, in the source of whoever owns one | a choice with two sides: what it gives, what it costs, and what it can be | TOML | `modules/tradeoff/tradeoffs.toml` |

Only the first four, a disk and what is signed go from one computer to another. The rest is luban's own, in `~/.luban`.

## What holds for all of them

1. **A name and a version come first.** A reader refuses a higher version, and says what to upgrade.
2. **What a reader does not know is of two kinds**, and the file says which: what has to be known is refused by its name, and what
   may be left out is passed over.
3. **What was written halfway is seen to be so**: lengths and checks, or a mark that is written last.
4. **No name in a file opens another file.** A disk that lies upon another says which by its identity, and whoever opens it gives that one. A path
   in an archive stays within what is made from it.
5. **The ending says what is in it, the beginning what it is wrapped in**: `box.luban` is a system, and a tar.

## One form out of another

Forms of one kind are changed into each other by what they have in common, and there are two kinds here.

| Kind | In common | Forms | By |
|---|---|---|---|
| a disk | bytes at places | raw, qcow2 | `openhal.disk` of ohal |
| a tree of files | files with names, rights and contents | a directory, tar, `.luban`, ext4, ISO 9660 | `luban export`, a table in `modules/image/src/medium.cppm` |

From a tree to a disk there is one way: a file system is made of it, which `luban export box box.img` does. A new form of a kind is one
line of its table and what reads or writes it.

There is no wrapping of our own that all of these would be in. There are few, ELF and tar are read by every tool there is, and one
more around them would be read by none.
