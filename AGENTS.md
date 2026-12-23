# AGENTS.md

`luban-os/luban` is Luban OS (README.md): environments, systems and machines over xlings. Design:
xlings' `.agents/docs/2026-12-11-ecosystem-unified-design.md` (supplement three: the split),
`2026-10-12-luban-os-architecture-design.md` and `2026-12-12-luban-repos-and-desktop-design.md`.

## Rules

- **Luban runs xlings, never links it** (D72): no `xlings.*` import, no path or git dependency on
  xlings; the service talks to the `xlings` beside `luban` through its interface and JSON events
  (`os/service/src/port.cppm`). What it shares with xlings is base's; the devices are ohal's; the
  desktop is xdesk's, taken from the index (`tools/lint.sh`, layers).
- **C headers** only in a binding (`*/*/src/native`, `os/window/src`, `os/vm/src/native`); no
  preprocessor branch elsewhere: `if constexpr` over `mcpplibs.os`' constants.
- **What is kept for a released older part** lives in `os/compat` (`luban::compat`), each entry with
  its test and when it goes (`docs/specs/upgrade-and-compatibility.md`).
- **Default output is the conclusion and the next step**; agent mode never waits for input.
- **Tests** are mcpplibs.mtest programs (`tests/unit`, `tests/e2e`) with `clause{"ID"}` over
  `tests/ledgers/luban.txt`; e2e cases drive an xlings program (`$XLINGS_BIN`) in `luban.testkit`'s
  isolated homes and never a person's. Every push runs the set `ci`; the scripts that boot systems
  (`tests/e2e/*.sh`) and the ledger are the integration workflow's.
- **Privacy**: nothing identifies a person (`tools/lint.sh`).
- **Releases** are paused (xlings' design 2026-12-05 §3.6): `tools/luban_release.sh` (luban built
  here, static on Linux, with `luban-init`), `tools/luban_os_release.sh`, `tools/cursors_release.sh`
  when they resume. The integration workflow builds the release's luban and runs it with an xlings
  candidate (`tools/ci/xlings_candidate.sh`), its C++ cases and its host-matrix scenarios.
- Commits: `<type>(<scope>): <description>`; CI passes on Linux x86_64, macOS and Windows (aarch64 when
  xim:mesa has an aarch64 artifact).
