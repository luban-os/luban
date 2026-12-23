# Luban OS's tests

`tests/unit` and `tests/e2e` are mcpplibs.mtest programs (`luban.testkit` from base); every case
covers a requirement of `tests/ledgers/luban.txt` with `clause{"ID"}`. The e2e cases drive an xlings
program (`$XLINGS_BIN`) and this repository's `luban-native` (`$LUBAN_BIN`) and `luban-os`. An
installed xlings runs only in its own home, so `$XLINGS_BIN` is that release laid out beside its
image (in CI, the latest release; on Linux, xlings' candidate):

```bash
export XLINGS_BIN="$(bash tools/ci/xlings_root.sh target/xlings-root)"   # from ~/.xlings
mtest run --set ci
```

## A window (the Luban OS app)

A GUI is tested in two halves.

**Automated, headless** (`tests/e2e/test_luban_os.cpp`, xdesk in `test_luban_os_xdesk.cpp`). The app renders for
real under SDL's offscreen driver, and `luban-os --script <file>` drives it
between frames with input injected as SDL delivers a person's:

- `key Down`, `key Ctrl+Alt` (held in order, released in reverse), `type text`
- `click <anchor>`: a named control, clicked once it holds still
- `resize W H`, `close`
- `wait <view>`, `waitfor <path> <value>`, `expect <path> <value>`: the
  state, where every named control was drawn included
- `see [<n>s] <text>`: until the text is shown (a console's lines, a job, a
  notice)
- `commit <text>` (as an input method commits it), `clipboard <text>` (the
  host's clipboard), `drop <file>` (dropped on the window)
- `screenshot <file>` (`.ppm` to read, `.bmp` to look at)

`--desktop-exec <program>` shows a program speaking opensal.wire on its
stdio as a desktop, so a desktop's drawing and input are tested without a
machine; xdesk runs that way with a small Wayland client (Python, the plain
wire) that fills its window with one colour and reports the text and the
clipboard it was given. The tests run under SDL's software renderer, the one
a machine without a GPU has. They check:

- what can be decided: every view reached by keys and pointer;
- the highlight following the choice;
- every control on screen, apart from the others and big enough to hit, at
  three sizes in English and Chinese;
- a desktop's pixels, its input in its own coordinates, and its size;
- what moves changing between frames;
- **a first-time user, for real** (`linux-luban-os-first-use`, the release
  client, network): the quick start makes a system, its console opens and runs
  what is typed; an exported system is imported and has what it carried. On
  macOS and Windows the window's own tests run, and the quick start says what
  that computer can do before anything is tried.

**By eye, key frames.** Proportion, hierarchy, density and finish are judged
by a person. The tests keep every key frame in
`target/xtest-artifacts/luban-os/` (CI: the `luban-os-screenshots` artifact),
and `python3 tools/luban_os_keyframes.py` puts them on one page. Look at it
before a change to the window is merged.

## Luban, as a person meets it (fresh install)

`tests/e2e/fresh-install/luban.sh` holds Luban's suites, run by
`.github/workflows/luban-fresh.yml` against the RELEASED client after
every release, daily, and on dispatch (`index_ref` to try an unmerged index):

| suite | hosts | what a person does |
|---|---|---|
| `luban-console` | ubuntu-24.04, -arm, 22.04 | nano, tiny and core made; a session typed into, `--temp`, `--persist home`; C++23 with core's gcc; a package in and rolled back; upgrade's plan; `rm` |
| `luban-window` | ubuntu-24.04 | the window installed; the quick start; the desktop editions (sandbox, KVM machine) |
| `luban-archive` | ubuntu-24.04, -arm | `.luban` out and in, a directory root that runs alone, a tar |
| `luban-machine` | ubuntu-24.04 (KVM) | the environment as a machine (following the hint for what it needs), an exported image booted |
| `luban-upgrade` | ubuntu-24.04 | an environment made by the release before, used after `xlings self update` |
| `luban-host` | macOS, Windows | what a computer that cannot run Luban systems says |

Run one locally against a build of your own (a static xlings, luban-native,
luban-init and `luban`, a link to luban-native, in a throwaway home's `bin/`): source `lib.sh` and `luban.sh` and
call the suite. They check what is said and what happens, not internals.

