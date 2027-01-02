#!/usr/bin/env bash
# The cases of runs (apps/luban/tests/e2e) against an installed package: the luban they start is the
# package's loader with the package's image, so what a run needs beside them is what the package holds.
# A case of a terminal that is skipped is a failure here: the package holds what makes one. On Linux so
# is a skipped case of confinement. What another system cannot do may skip there.
#
#   tests/e2e/luban_package_cases.sh <luban-<version>-<platform>.tar.gz | .zip> <cli-e2e.oke>
#
# okrun, which starts the test image, is on the path (tools/ci/tools.sh okrun).
set -euo pipefail

fail() { echo "[luban-package-cases] FAIL: $*" >&2; exit 1; }
log() { echo "[luban-package-cases] $*"; }

archive=${1:?usage: luban_package_cases.sh <archive> <cli-e2e.oke>}
cases=${2:?usage: luban_package_cases.sh <archive> <cli-e2e.oke>}
[[ -f "$archive" ]] || fail "no archive at $archive"
[[ -f "$cases" ]] || fail "no test image at $cases"
archive=$(cd "$(dirname "$archive")" && pwd)/$(basename "$archive")
cases=$(cd "$(dirname "$cases")" && pwd)/$(basename "$cases")
name=$(basename "$archive"); name=${name%.tar.gz}; name=${name%.zip}

windows=; exe=
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) windows=1; exe=.exe ;; esac
# By its own path: `/tmp` is a link on macOS, and to a program that is held there it is a directory of its own.
# And by its whole one: the directory of temporary files may be named in the short form on Windows, which a program that is held there cannot make whole.
if [[ -z "$windows" ]]; then root=$(cd "$(mktemp -d /tmp/lpc.XXXXXX)" && pwd -P); else root=$(cygpath -u "$(cygpath -l -w "$(mktemp -d)")"); fi
cleanup() {
    if [[ -z "$windows" ]]; then pkill -f "$root" 2>/dev/null || true; fi
    rm -rf "$root" 2>/dev/null || true
}
trap cleanup EXIT

mkdir "$root/install"
if [[ -n "$windows" ]]; then
    python -I -m zipfile -e "$(cygpath -w "$archive")" "$(cygpath -w "$root/install")"
else
    tar -xzf "$archive" -C "$root/install"
fi
top="$root/install/$name"
image="$top/lib/luban.okb"
[[ -f "$image" ]] || fail "the package has no lib/luban.okb"

# The loader for a machine's Linux, which is a program for Linux as any other: the package's own on a Linux.
linux="$top/lib/machine/okrun"; [[ -f "$linux" ]] || linux="$top/bin/okrun"

# What carried the test image here keeps no permissions.
chmod +x "$cases"
if [[ -n "$windows" ]]; then
    MCPP_BIN_LUBAN=$(cygpath -m "$image"); RUN_TEST_LOADER=$(cygpath -m "$top/bin/luban$exe"); LUBAN_LOADER=$(cygpath -m "$linux")
else
    MCPP_BIN_LUBAN=$image; RUN_TEST_LOADER=$top/bin/okrun; LUBAN_LOADER=$linux
fi
export MCPP_BIN_LUBAN RUN_TEST_LOADER LUBAN_LOADER
# The test image is started by the runner's okrun, not by the one the package holds.
runner=$(command -v okrun) || fail "no okrun on the path"
unset LUBAN_HOME LUBAN_SYSTEMS LUBAN_OUTSIDE
# The package's programs on the path, as a person who installed it has them: the cases make the
# person's own terminal themselves, with the package's openhal-terminal.
export PATH="$top/bin:$PATH"

# What a runner starts there has Ctrl-C ignored, and so has all that is started from it: nobody would hear one typed.
command=("$runner" "$cases")
if [[ -n "$windows" ]]; then
    runner=$(cygpath -m "$runner"); [[ "$runner" == *.exe ]] || runner=$runner.exe
    command=(python -I -c 'import ctypes, subprocess, sys; ctypes.windll.kernel32.SetConsoleCtrlHandler(None, False); sys.exit(subprocess.call(sys.argv[1:]))' "$runner" "$(cygpath -m "$cases")")
fi

log "the cases of runs against $name"
status=0
"${command[@]}" 2>&1 | tee "$root/cases.log" || status=$?
if grep -qE 'skip[^A-Za-z]*Terminal\.' "$root/cases.log"; then fail "a case of a terminal was skipped"; fi
grep -qF 'Terminal.' "$root/cases.log" || fail "no case of a terminal was run"
# Linux holds a program to what it is given, so every case of that runs there; only the one that needs
# a package from xlings may find none, and the one about crashes asks for a runner that keeps word of them (openkal-image 0.10.14).
if [[ "$(uname -s)" == Linux ]]; then
    skipped=$(grep -E 'skip[^A-Za-z]*Confined\.' "$root/cases.log" | grep -vF -e 'Confined.ToolsAreThePackagesNamed' -e 'keeps no word of how one ended' || true)
    [[ -z "$skipped" ]] || fail "a case of confinement was skipped on Linux: $skipped"
    grep -qF 'Confined.' "$root/cases.log" || fail "no case of confinement was run"
fi
# Windows that nobody sees are there on every system.
grep -qE '^ *ok +Windows\.AreSeenAndUsedByWhoeverStartedTheRun' "$root/cases.log" || fail "a run has no windows of its own"
# Where a machine can be made, those of one run; they that compare it with a confined run need a system that holds one.
if [[ -n "${LUBAN_E2E_MACHINE:-}" ]]; then
    for one in IsTheSameOnEverySystem ReachesEveryHostWhereItMay AProgramForLinuxRunsHere ATerminalProgramWorksInIt OneThatIsEndedOutrightIsOver; do
        grep -qE "^ *ok +Machine\.$one" "$root/cases.log" || fail "Machine.$one did not pass"
    done
    grep -qE "^ *ok +Disk\.IsOneLinuxForWhoeverWorksThere" "$root/cases.log" || fail "a Linux with a disk of its own did not work"
fi
((status == 0)) || fail "the cases ended with $status"
log "PASS: $name"
