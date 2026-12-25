#!/usr/bin/env bash
# A graphics card in a run, by the installed package alone: its openhal-gpu gives the card of the driver VK_DRIVER_FILES names
# to a program whose environment has nothing of the system's but that. The program is an ok image that draws and checks what
# it has drawn (tools/ci/draws.sh); in an environment that does not name the device it finds no card.
#
#   VK_DRIVER_FILES=<a driver's manifest> tests/e2e/luban_package_card.sh <luban-<version>-<platform>.tar.gz> <draws.oke>
set -euo pipefail

fail() { echo "[luban-package-card] FAIL: $*" >&2; exit 1; }
archive=${1:?usage: luban_package_card.sh <archive> <draws.oke>}
draws=${2:?usage: luban_package_card.sh <archive> <draws.oke>}
[[ -f "$archive" && -f "$draws" ]] || fail "no archive at $archive, or no image at $draws"
[[ -f "${VK_DRIVER_FILES:?names no driver}" ]] || fail "no driver at $VK_DRIVER_FILES"

# A short path: sockets are beneath the home, and a socket's name has a small limit.
root=$(mktemp -d /tmp/lpc.XXXXXX)
trap 'pkill -f "$root" 2>/dev/null || true; rm -rf "$root" 2>/dev/null || true' EXIT
mkdir -p "$root/install" "$root/home/.luban/environments" "$root/runtime" "$root/work"
chmod 700 "$root/runtime"
tar -xzf "$archive" -C "$root/install"
top=$(echo "$root"/install/luban-*)
cp "$draws" "$root/work/draws.oke"; chmod +x "$root/work/draws.oke"
printf 'like = "confined"\n[has]\ndevices = ["gpu"]\n' > "$root/home/.luban/environments/draws.toml"

as_person() {
    (cd "$root/work" && env -i PATH=/usr/bin:/bin HOME="$root/home" XDG_RUNTIME_DIR="$root/runtime" LANG=C.UTF-8 \
        VK_DRIVER_FILES="$VK_DRIVER_FILES" "$top/bin/luban" "$@" 2>&1)
}
said=$(as_person run --in draws -- ./draws.oke 'Driver.*') || { echo "$said"; fail "what draws did not pass"; }
echo "$said"
grep -qE '^[1-9][0-9]* passed, 0 failed, 0 skipped' <<<"$said" || fail "a case was skipped with a card there"
said=$(as_person run --in confined -- ./draws.oke 'Driver.ThreadsRecordAndWaitBesideEachOther') || true
grep -q '^  skip' <<<"$said" || { echo "$said"; fail "an environment that names no device has one"; }
echo "[luban-package-card] PASS: a run has the graphics card its environment names, and no other run has"
