# 93 — A Chosen File

**English** | [简体中文](zh/93-desktop-pick.md)

For developers. `desktop/pick`, version 1: a program has a person choose a file, a directory, or where to save. What comes back is a
handle, not a name: a program that is held to what it is given has the one that was chosen, and sees no other. It is a service on
[openbus](https://github.com/openlifa/openbus) and no part of opensal, for it is of no window.

## Asked

A program calls `desktop/pick` at its run's door, the name in `LUBAN_OUTSIDE`. The body is JSON; every field may be left out.

| Field | Is | Without it |
|---|---|---|
| `what` | `file`, `files`, `directory`, or `save` | `file` |
| `title` | what the person reads: why it is asked. This system's chooser has the environment and the run before it, `tool, run 12: Open a letter` | nothing |
| `name` | with `save`: the name that is proposed, of which the last part is taken: where it is saved is the person's to say | nothing |
| `endings` | those the person is shown first, `["txt", "md"]` | all |

## Answered

`{"names": ["letter.txt"]}`, and as many handles in the same order. A name is the last part of a path and is for a person to read.
The handle of a file is open for reading, that of `save` for writing, that of a directory reaches what is beneath it, to be read. **No names: the
person chose none**, which is no error.

A file to save under that is there already keeps what it holds until the program writes. The program gives it its length when it has written:
what was longer before keeps its end otherwise. A program that ends before it writes has lost nothing of it.

The answer comes when they have chosen, which may be long; a call that is taken back ends the question. One that is not answered
in 30 minutes is as one where none was chosen. A run has at most 4 questions open at a time, 16 with virtual windows.

An error says why nobody was asked: the environment of the run has no `windows`, or there is no provider of displays here.

## Who answers

| `windows` of the environment | The question is seen by |
|---|---|
| `true` | whoever is at this computer: the system's own chooser |
| `"virtual"` | whoever started the run, by `luban windows <n>`; `luban windows <n> choose <file>` answers |

What is chosen is given whatever the environment says of files, for the person's own choice is the permission. The journal has that a
file was asked for (`device.use` on `device/windows`), and not which was chosen.
