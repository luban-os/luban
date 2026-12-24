# AGENTS.md of native/

What was before runs ([README.md](README.md)); it is kept working until it is removed, and nothing new is written here.
Paths below are from this directory.

- **It runs xlings, never links it**: no `xlings.*` import, no path or git dependency on xlings; the service talks to the
  `xlings` beside `luban` through its interface and JSON events (`os/service/src/port.cppm`). What it shares with xlings is
  base's; the devices are ohal's; the desktop is xdesk's, taken from the index (`tools/lint.sh`, layers).
- **C headers** only in a binding (`*/*/src/native`, `os/window/src`, `os/vm/src/native`); no preprocessor branch elsewhere:
  `if constexpr` over `mcpplibs.os`' constants.
- **What is kept for a released older part** lives in `os/compat` (`luban::compat`), each entry with its test and when it goes
  (`docs/specs/upgrade-and-compatibility.md`).
- **Default output is the conclusion and the next step**; agent mode never waits for input.
- **Tests** are mcpplibs.mtest programs (`tests/unit`, `tests/e2e`) with `clause{"ID"}` over `tests/ledgers/luban.txt`; e2e
  cases drive an xlings program (`$XLINGS_BIN`) in `luban.testkit`'s isolated homes and never a person's. The workflow
  `native` runs the set `ci`; the scripts that boot systems (`tests/e2e/*.sh`) and the ledger are `native-integration`'s.
- **Releases** are paused: `tools/luban_release.sh` builds luban-native, static on Linux, for the package
  (`tools/ci/luban_package.sh` of the repository); `tools/luban_os_release.sh` and `tools/cursors_release.sh` when they
  resume.
