# Upgrade and compatibility: Luban OS

What Luban OS keeps working across its releases. xlings' own rules (its home's format, readers that
tolerate the previous layout) are xlings' `docs/specs/upgrade-and-compatibility.md`; a Luban system
lives in an xlings home and follows them.

## Compatibility entries (`os/compat`)

What Luban keeps only for a released older part lives in one package,
`luban.compat`; nothing else in this repository names a frozen edition or a
released version (`tools/lint_compat.sh`). Each entry has a test of the old
behaviour (`tests/unit/test_luban_compat.cpp`) and goes with it:

| Entry | Serves | Since | Removed when |
|---|---|---|---|
| `frozen_edition_names` | systems made from `subos:luban-*` (Luban 2026.10.17.1 and before) | 2026.10.18.1 | no official index lists a `subos:luban-*` edition (design 2026-10-18 §15.1) |
| `legacy_xdesk_pointer` | xdesk 2026.10.19.1 and before: its hello has no `Cursor` and it draws no pointer; the host shows its own default arrow over it | 2026.10.19.2 | no official index offers such a desktop and `luban status` finds none here |
| `unregistered_luban_os` | Luban OS 2026.10.19.1 and before: a tray icon per window, nothing registered; a newer window names them (Linux) and leaves them to be quit from their own icon | 2026.10.19.2 | the next `.0` release |

