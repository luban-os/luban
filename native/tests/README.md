# Luban's tests

`tests/unit` and `tests/e2e` are mcpplibs.mtest programs (`luban.testkit` from base); every case covers a requirement of
`tests/ledgers/luban.txt` with `clause{"ID"}`. The programs of runs, services and agents have theirs beside them, below
[`apps/`](../../apps) and [`modules/`](../../modules). The e2e cases here drive an xlings program (`$XLINGS_BIN`) and this repository's `luban-native`
(`$LUBAN_BIN`) and `luban-os`. An installed xlings runs only in its own home, so `$XLINGS_BIN` is that release laid out
beside its image:

```bash
export XLINGS_BIN="$(bash tools/ci/xlings_root.sh target/xlings-root)"   # from ~/.xlings
mtest run --set ci
```

## The Luban OS window

**Automated, without a screen** (`tests/e2e/test_luban_os.cpp`, xdesk in `test_luban_os_xdesk.cpp`). The app renders for
real under SDL's offscreen driver, and `luban-os --script <file>` drives it between frames with input as SDL delivers a
person's: `key`, `type`, `click <anchor>`, `resize W H`, `commit`, `clipboard`, `drop <file>`; `wait <view>`, `waitfor`
and `expect <path> <value>`, `see [<n>s] <text>`; `screenshot <file>`, `close`. `--desktop-exec <program>` shows a
program speaking opensal.wire as a desktop, so a desktop's drawing and input are tested without a machine. Checked are:
every view reached by keys and pointer, the highlight following the choice; every control on screen, apart from the
others and big enough to hit, at three sizes in both languages; a desktop's pixels, input and size; and a first-time
user for real (`linux-luban-os-first-use`: the release client, network).

**By eye.** Proportion, hierarchy, density and finish are judged by a person. The key frames are kept in
`target/xtest-artifacts/luban-os/` (CI: the artifact `luban-os-screenshots`), and `python3 tools/luban_os_keyframes.py`
puts them on one page. Look at it before a change to the window is merged.

## Luban as a person meets it

`tests/e2e/fresh-install/luban.sh` holds suites that `.github/workflows/native-fresh.yml` runs against the released
client after every release, daily, and on dispatch (`index_ref` tries an unmerged index):

| suite | hosts | what a person does |
|---|---|---|
| `luban-console` | ubuntu-24.04, -arm, 22.04 | nano, tiny and core made; a session, `--temp`, `--persist home`; C++23 with core's gcc; a package in and rolled back; `rm` |
| `luban-window` | ubuntu-24.04 | the window installed; the quick start; the desktop editions (sandbox, KVM machine) |
| `luban-archive` | ubuntu-24.04, -arm | `.luban` out and in, a directory root that runs alone, a tar |
| `luban-machine` | ubuntu-24.04 (KVM) | the environment as a machine, an exported image booted |
| `luban-upgrade` | ubuntu-24.04 | an environment of the release before, used after `xlings self update` |
| `luban-host` | macOS, Windows | what a computer that cannot run Luban systems says |

To run one against a build of your own (a static xlings, luban-native, luban-init, and `luban` linked to luban-native in
a throwaway home's `bin/`), source `lib.sh` and `luban.sh` and call the suite.
