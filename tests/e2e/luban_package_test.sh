#!/usr/bin/env bash
# The package `luban` (tools/ci/luban_package.sh), installed from an empty directory: what a person
# gets by unpacking it, with a home of their own that holds nothing and only the system's programs on
# the path. It answers its version, runs a program, leaves one running, lists it and stops it; and it
# does the same started through a link to it, as a person puts a program on their path.
#
#   tests/e2e/luban_package_test.sh <luban-<version>-<platform>.tar.gz | .zip>
set -euo pipefail

fail() { echo "[luban-package] FAIL: $*" >&2; exit 1; }
log() { echo "[luban-package] $*"; }

archive=${1:?usage: luban_package_test.sh <archive>}
[[ -f "$archive" ]] || fail "no archive at $archive"
archive=$(cd "$(dirname "$archive")" && pwd)/$(basename "$archive")
name=$(basename "$archive"); name=${name%.tar.gz}; name=${name%.zip}
version=$(cut -d- -f2 <<<"$name")

windows=; exe=; python=python3
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) windows=1; exe=.exe; python=python ;; esac

# A short path: the manager's socket is under the home, and a socket's name has a small limit (macOS's
# temporary directory alone takes half of it).
if [[ -z "$windows" ]]; then root=$(mktemp -d /tmp/lp.XXXXXX); else root=$(mktemp -d); fi
mkdir -p "$root/install" "$root/home" "$root/runtime" "$root/work"
chmod 700 "$root/runtime"
# What this test started ends with it: the manager keeps running after the run it was started for.
cleanup() {
    if [[ -z "$windows" ]]; then pkill -f "$root" 2>/dev/null || true; fi
    rm -rf "$root" 2>/dev/null || true
}
trap cleanup EXIT

if [[ -n "$windows" ]]; then
    "$python" -I -m zipfile -e "$(cygpath -w "$archive")" "$(cygpath -w "$root/install")"
else
    tar -xzf "$archive" -C "$root/install"
fi
top="$root/install/$name"
for file in "bin/luban$exe" bin/luban.okrun "bin/luban-native$exe" "bin/openhal-terminal$exe"; do
    [[ -f "$top/$file" ]] || fail "the package has no $file: $(cd "$root/install" && find . -type f)"
done
image=$(sed -n 's/^image \.\.\/lib\/\([a-z0-9_]*\)\/luban\.oke$/\1/p' "$top/bin/luban.okrun")
[[ -n "$image" && -f "$top/lib/$image/luban.oke" ]] || fail "the launch record names no image of the package"

# A person with nothing: an empty home, and the system's own programs.
as_person() {
    if [[ -n "$windows" ]]; then
        (cd "$root/work" && HOME="$root/home" USERPROFILE="$(cygpath -w "$root/home")" \
            LOCALAPPDATA="$(cygpath -w "$root/home")" APPDATA="$(cygpath -w "$root/home")" "$@")
    else
        (cd "$root/work" && env -i PATH=/usr/bin:/bin HOME="$root/home" XDG_RUNTIME_DIR="$root/runtime" \
            LANG=C.UTF-8 "$@")
    fi
}
luban="$top/bin/luban$exe"

log "luban --version"
out=$(as_person "$luban" --version 2>&1) || fail "luban --version: $out"
echo "$out"
grep -qF "$version" <<<"$out" || fail "luban --version does not say $version: $out"

log "luban run -- true"
out=$(as_person "$luban" run -- true 2>&1) || fail "luban run -- true (exit $?): $out"
echo "$out"

# A run that outlives the command: its manager and its guard are this program started by itself.
log "luban run --detach -- sleep 300"
out=$(as_person "$luban" run --detach -- sleep 300 2>&1) || fail "luban run --detach (exit $?): $out"
echo "$out"
run=$(tr -d '\r' <<<"$out" | tail -n 1)
[[ "$run" =~ ^[0-9]+$ ]] || fail "luban run --detach does not say the run's number: $out"

log "luban ps"
out=$(as_person "$luban" ps 2>&1) || fail "luban ps (exit $?): $out"
echo "$out"
grep -q "sleep 300" <<<"$out" || fail "luban ps does not list the run it was left with: $out"
# The person's environment names no other openhal-terminal: the run's terminal is the package's.
out=$(as_person "$luban" ps --json 2>&1) || fail "luban ps --json (exit $?): $out"
grep -qE '"terminal"[[:space:]]*:[[:space:]]*true' <<<"$out" || fail "the run that goes on by itself has no terminal: $out"

log "luban stop $run"
out=$(as_person "$luban" stop "$run" 2>&1) || fail "luban stop $run (exit $?): $out"
echo "$out"
for ((i = 0; ; i++)); do
    out=$(as_person "$luban" ps 2>&1) || fail "luban ps after stop (exit $?): $out"
    grep -q "sleep 300" <<<"$out" || break
    ((i < 30)) || fail "luban stop $run left it running: $out"
    sleep 1
done

# A link from somewhere on a person's path to the package's program (Windows gives an ordinary user none).
if [[ -z "$windows" ]]; then
    log "started through a link"
    mkdir -p "$root/home/bin"
    ln -s "$luban" "$root/home/bin/luban"
    out=$(as_person "$root/home/bin/luban" --version 2>&1) || fail "through a link, luban --version: $out"
    grep -qF "$version" <<<"$out" || fail "through a link, luban --version does not say $version: $out"
    out=$(as_person "$root/home/bin/luban" run -- true 2>&1) || fail "through a link, luban run -- true: $out"
    out=$(as_person "$root/home/bin/luban" run --detach -- sleep 300 2>&1) || fail "through a link, luban run --detach: $out"
    run=$(tr -d '\r' <<<"$out" | tail -n 1)
    out=$(as_person "$root/home/bin/luban" stop "$run" 2>&1) || fail "through a link, luban stop $run: $out"
fi

if [[ -z "$windows" ]]; then
    log "openhal-terminal --check"
    as_person "$top/bin/openhal-terminal" --check || fail "openhal-terminal cannot make a terminal here"
fi
log "PASS: $name, installed from an empty directory"
