# luban.systems

The systems of a person: which there are, making one, upgrading it, going back to what it was, removing it.

| In `src/` | What it holds |
|---|---|
| `systems.cppm` | the acts: `plan`, `make`, `upgrade`, `go_back`, `remove`; and what stands: `names`, `standing`, `history` |
| `xlings.cppm` | xlings as it is asked: its interface, a JSON object a line |
| `offers.cppm` | what the indexes offer: distributions and desktops |
| `lineage.cppm` | the packages a system is made of one upon the other, and what of them has to be agreed to |
| `accounts.cppm` | `/etc/passwd`, `/etc/group` and `/etc/shadow` of a system |

- Each act ends, and leaves a system whole: one that cannot be made is gone, one whose new generation does not work is on the old one.
- One whose making was killed has `<name>.making` beside its lock and nobody holding that: nothing runs in it, and it is only removed.
- What a system is on the disk is read by `luban.environment.systems`; runs in it are told of there and not here.
- It says nothing to a person and asks nobody: what happens meanwhile goes to a sink, and that something runs in a system is
  tried by whoever is told to (`Tried`).
- luban keeps in `~/.luban/systems` what was agreed to, and which edition each generation was made from.

`mcpp test -p systems` runs its cases; those with commands are `test_system_commands` in `apps/luban/tests/e2e`.

More: [systems](../../docs/12-systems.md).
