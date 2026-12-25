# luban.image

A system carried elsewhere. The commands `luban export`, `luban import` and `luban write` use it; the service does not.

| Module | What it has |
| --- | --- |
| `luban.image` | All that the commands use |
| `luban.image.portable` | `box.luban`: one file another luban makes the same system from, without a network |
| `luban.image.plain` | A system as one tree of files, with nothing beside it that a run would lay over it |
| `luban.image.medium` | That tree as a directory, an archive, a file system, a disk or a disc |
| `luban.image.drive` | Which drive may be written over, and writing it |
| `luban.image.carried` | The packages a system stands on |
| `luban.image.listing` | Files as they are written into an archive or onto a disk, with their permissions |
| `luban.image.tar` | Archives, written and read; one that is read may be anybody's |
| `luban.image.disk` | What a firmware and a kernel read: GPT, FAT16, ISO 9660, cpio, qcow2 |

Partitions, the firmware's file system, discs and `qcow2` are written here, byte for byte. Three programs of others are
started: those of e2fsprogs for the files of a disk, limine's for a BIOS, and `gzip`, `xz` or `zstd` where a name asks for it.

It answers with data and with reasons, tells how far it is through a sink, and prints nothing.
