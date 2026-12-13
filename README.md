# luban

Luban OS: environments, systems and machines over [xlings](https://github.com/openxlings/xlings).
C++23 modules; Linux, macOS and Windows hosts. Documents: [docs/](docs/README.md).

| Directory | What |
|---|---|
| `os/` | Luban OS itself: stage-0, the service, machines, the `luban` command, the app's window, compatibility |
| `host/` | the programs on the host: `luban` (and stage-0 as `luban-init`), `luban-os` (the app) |
| `adapters/` | `opensal-wlr`: a wlroots compositor's output as an opensal surface |
| `libs/` | libraries only Luban uses: `cursor` (cursorkit), `imkit`, `tray` |
| `tests/` | `unit/`, `e2e/` (with the app's layout baselines in `e2e/luban-os/`), `support/`, `ledgers/` |
| `tools/` | release scripts (luban, luban-os, the pointer theme) and the app's icon and keyframe tools |
| `docs/` | Luban's user documents (English; Chinese in `docs/zh/`) |

## What it is built from

- [base](https://github.com/luban-os/base): the SubOS subsystem, the host door, the platform layer, the
  bus and the libraries xlings and Luban share; by git and branch until it is released.
- [hal](https://github.com/luban-os/hal): openhal's providers (the host's devices, a machine's emulated ones).
- [xdesk](https://github.com/luban-os/xdesk): the desktop a system's session runs (`luban:xdesk` from the index).
- [xlings](https://github.com/openxlings/xlings): the package manager every system lives in. Luban runs it
  (the `xlings` beside `luban`, `$LUBAN_XLINGS`) and talks to it through its interface and JSON
  events (`os/service/src/port.cppm`); it links nothing of xlings.

## Specifications

The specifications are perspectives on one machine, not layers: openkal
(a kernel's resources; its own repository, a dependency), openhal (which
devices), opensal (a surface), openas (who did what, and who may), opencaps (what
parts provide and need), openwx (the plane a desktop is). They do not
reference one another; implementations connect them.

Luban keeps no specification of its own: openhal and openas are openlifa's (`openlifa.openhal`,
`openlifa.openas`, D70), and those two or more parties use are base's (`luban-os/base/specs/`).

- `opensal` -- a surface: given pixels, gives back events; `opensal.wire` carries one across an address space. It is base's (`luban-os/base/specs/opensal`): Luban and the desktop both use it, as `openbus` (`luban-os/base/specs/openbus`).
- `openhal` -- devices: which GPUs, displays, audio endpoints and input devices a machine has: openlifa's ([openlifa/openhal](https://github.com/openlifa/openhal), by commit until it is indexed).
- `openas` -- actors (people, agents, programs, services), what they did and what they may do: openlifa's (`openlifa.openas` from mcpp-index, D70).
- `opencaps` -- what the parts of a system provide and need, by name and level, so that parts released apart can tell whether they work together. It is base's (`luban-os/base/specs/opencaps`, module `luban.opencaps`): xlings and Luban both read it.
- `openwx` -- open WuXian: the desktop's own (`xdesk/openwx`), until it goes to openlifa.

## adapters/, libs/

- `adapters/opensal-wlr` -- a wlroots compositor's output as an opensal surface.
- `libs/imkit` -- immediate-mode widgets over Dear ImGui.
- `libs/tray` -- a status-area icon and its menu (StatusNotifierItem, the macOS menu bar, the Windows notification area).
- `libs/cursor` (cursorkit) -- pointers drawn from vector shapes at exactly the size asked, Xcursor themes, and the shake that says someone is looking for the pointer; its tool `cursor-make` makes the Luban pointer theme (`os/window/cursors/luban.path`).

## os/

- `system` -- stage-0 (`luban-init`), boot, machines, archives.
- `service` -- environments and machines: their life, their events, what this computer can do.
- `vm` -- the machine runtime: supervisor, terminal relay, guest sessions, hypervisor backends.
- `cli` -- the `luban` command.
- `window` -- the Luban OS app's window (SDL3 as opensal's host provider) and Dear ImGui.
- `compat` -- what is kept only for a released older part, each with when it goes.

## Build and test

```bash
xlings install                      # mcpp and mtest, as .xlings.json pins them
mcpp build -p luban-tool            # luban
mcpp build -p luban-os              # the app
XLINGS_BIN=$(command -v xlings) mtest run --set ci    # tests/unit, tests/e2e (an xlings program to drive)
```

## License

Apache-2.0.
