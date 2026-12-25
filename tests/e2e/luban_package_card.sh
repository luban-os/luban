#!/usr/bin/env bash
# A graphics card in a run, by the installed package alone: its openhal-gpu gives the card of the driver VK_DRIVER_FILES names
# to a program whose environment has nothing of the system's but that. The program is an ok image that draws and checks what
# it has drawn (tools/ci/draws.sh); in an environment that does not name the device it finds no card.
#
#   VK_DRIVER_FILES=<a driver's manifest> tests/e2e/luban_package_card.sh <luban-<version>-<platform>.tar.gz> <draws.oke>
#
# Where LUBAN_KERNEL names a Linux, a run with that Linux of its own has the card as well, by Mesa's driver for a machine's,
# which this system has installed (mesa-vulkan-drivers), and its `vulkaninfo` (vulkan-tools) says whose it is.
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
        VK_DRIVER_FILES="$VK_DRIVER_FILES" ${LUBAN_KERNEL:+LUBAN_KERNEL="$LUBAN_KERNEL"} "$top/bin/luban" "$@" 2>&1)
}
said=$(as_person run --in draws -- ./draws.oke 'Driver.*') || { echo "$said"; fail "what draws did not pass"; }
echo "$said"
grep -qE '^[1-9][0-9]* passed, 0 failed, 0 skipped' <<<"$said" || fail "a case was skipped with a card there"
said=$(as_person run --in confined -- ./draws.oke 'Driver.ThreadsRecordAndWaitBesideEachOther') || true
grep -q '^  skip' <<<"$said" || { echo "$said"; fail "an environment that names no device has one"; }

if [[ -n "${LUBAN_KERNEL:-}" ]]; then
    printf 'like = "confined"\n[has]\nkernel = "linux"\ndevices = ["gpu"]\n' > "$root/home/.luban/environments/draws-there.toml"
    printf 'like = "confined"\n[has]\nkernel = "linux"\n' > "$root/home/.luban/environments/there.toml"
    # The card is its programs', which are no administrator there, and no screen comes with it.
    said=$(as_person run --in draws-there -- /bin/sh -c 'uname -r; [ -O /dev/dri/renderD128 ] && echo ours; vulkaninfo --summary') || { echo "$said"; fail "a Linux of a run's own has no card"; }
    echo "$said"
    grep -q '^ours$' <<<"$said" || fail "the card is not its programs' there"
    grep -qE 'deviceName += Virtio-GPU Venus \(' <<<"$said" || fail "the card there is not the machine's"
    said=$(as_person run --in there -- /bin/sh -c 'ls /dev/dri 2>/dev/null || echo none') || { echo "$said"; fail "a Linux of a run's own does not run"; }
    grep -q '^none$' <<<"$said" || { echo "$said"; fail "an environment that names no device has one in its machine"; }
fi
echo "[luban-package-card] PASS: a run has the graphics card its environment names, and no other run has"
