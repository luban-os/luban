#!/usr/bin/env bash
# Windows on this system's own desktop, by the installed package alone: a program that is an ok image has them by the package's osal and
# openhal-display, in the person's own environment and, on Linux, held to what it is given, where nothing of the desktop is but
# those. On Linux an X server without a monitor is made, and then a desktop of Wayland that has no X server beside it, GNOME's (mutter).
# The program opens two, draws them, and ends well when they were shown.
#
# Where LUBAN_KERNEL names a Linux, a run with that Linux of its own has a monitor there, which is a window here, with a keyboard, a
# pointer and a touch screen, all of them its programs'.
#
#   tests/e2e/luban_package_desktop.sh <luban-<version>-<platform>.tar.gz | .zip> <letter.oke>
set -euo pipefail

fail() { echo "[luban-package-desktop] FAIL: $*" >&2; exit 1; }
archive=${1:?usage: luban_package_desktop.sh <archive> <letter.oke>}
letter=${2:?usage: luban_package_desktop.sh <archive> <letter.oke>}
[[ -f "$archive" && -f "$letter" ]] || fail "no archive at $archive, or no image at $letter"
name=$(basename "$archive"); name=${name%.tar.gz}; name=${name%.zip}

windows=; exe=
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) windows=1; exe=.exe ;; esac
# A short path: sockets are beneath the home, and a socket's name has a small limit.
if [[ -z "$windows" ]]; then root=$(mktemp -d /tmp/lpd.XXXXXX); else root=$(mktemp -d); fi
server= display= wayland=
cleanup() {
    [[ -z "$server" ]] || kill $server 2>/dev/null || true
    [[ -n "$windows" ]] || pkill -f "$root" 2>/dev/null || true
    rm -rf "$root" 2>/dev/null || true
}
trap cleanup EXIT
mkdir -p "$root/install" "$root/home/.luban/environments" "$root/runtime" "$root/work"
chmod 700 "$root/runtime"
if [[ -n "$windows" ]]; then
    python -I -m zipfile -e "$(cygpath -w "$archive")" "$(cygpath -w "$root/install")"
else
    tar -xzf "$archive" -C "$root/install"
fi
top="$root/install/$name"
cp "$letter" "$root/work/letter.oke"; chmod +x "$root/work/letter.oke"

if [[ "$(uname -s)" == Linux ]]; then
    Xvfb -displayfd 5 -screen 0 1280x800x24 5>"$root/display" >/dev/null 2>&1 & server=$!
    for _ in $(seq 100); do [[ -s "$root/display" ]] && break; sleep 0.1; done
    [[ -s "$root/display" ]] || fail "no X server was made"
    display=":$(tr -d '[:space:]' < "$root/display")"
fi

# The package's programs are on the path of a person who installed it.
as_person() {
    if [[ -n "$windows" ]]; then
        (cd "$root/work" && PATH="$top/bin:$PATH" HOME="$root/home" USERPROFILE="$(cygpath -w "$root/home")" \
            LOCALAPPDATA="$(cygpath -w "$root/home")" APPDATA="$(cygpath -w "$root/home")" "$top/bin/luban$exe" "$@" 2>&1)
    else
        (cd "$root/work" && env -i PATH="$top/bin:/usr/bin:/bin" HOME="$root/home" XDG_RUNTIME_DIR="$root/runtime" LANG=C.UTF-8 \
            ${display:+DISPLAY="$display"} ${wayland:+WAYLAND_DISPLAY="$wayland"} ${LUBAN_KERNEL:+LUBAN_KERNEL="$LUBAN_KERNEL"} "$top/bin/luban" "$@" 2>&1)
    fi
}
printf 'like = "direct"\n[has]\nwindows = true\n' > "$root/home/.luban/environments/open.toml"
printf 'like = "confined"\n[has]\nwindows = true\n' > "$root/home/.luban/environments/held.toml"
in=(open); [[ "$(uname -s)" != Linux ]] || in+=(held)
# What is left of a program that had none, for whoever reads this from afar.
failed() {    # its environment, how it ended, what it said
    echo "it ended with $2 and said: $3"
    as_person show 1 || true
    find "$root/home/.luban" -name '*.log' -type f -exec sh -c 'echo "== $1"; tail -n 20 "$1"' _ {} \;
    fail "in $1, a program has no windows"
}
has_windows() {    # on what desktop
    for each in "${in[@]}"; do
        said=$(as_person run --in "$each" -- ./letter.oke --check) || failed "$each" "$?" "$said"
        grep -q 'all was seen' <<<"$said" || { echo "$said"; fail "in $each, what it drew was not shown $1"; }
        echo "in $each, $1: $said"
    done
}
if [[ "$(uname -s)" == Linux ]]; then
    has_windows "on a desktop of X11"
    command -v mutter >/dev/null || fail "there is no mutter, which is a desktop of Wayland here"
    env -u DISPLAY -u WAYLAND_DISPLAY HOME="$root/home" XDG_RUNTIME_DIR="$root/runtime" \
        dbus-run-session -- mutter --headless --wayland --no-x11 --virtual-monitor 1280x720 --wayland-display nobody >"$root/mutter.log" 2>&1 &
    server="$server $!"
    for _ in $(seq 100); do [[ -S "$root/runtime/nobody" ]] && break; sleep 0.1; done
    [[ -S "$root/runtime/nobody" ]] || { cat "$root/mutter.log"; fail "no desktop of Wayland was made"; }
    was=$display display= wayland=nobody
    has_windows "on a desktop of Wayland"
    display=$was wayland=
else
    has_windows "on this system's desktop"
fi
# A program that is started by the package's loader, and not by luban, has them as well.
if [[ -n "$windows" ]]; then
    said=$(cd "$root/work" && PATH="$top/bin:$PATH" HOME="$root/home" USERPROFILE="$(cygpath -w "$root/home")" "$top/bin/okrun$exe" letter.oke --check 2>&1) || { echo "$said"; fail "by okrun alone a program has no windows"; }
else
    said=$(cd "$root/work" && env -i PATH="$top/bin:/usr/bin:/bin" HOME="$root/home" XDG_RUNTIME_DIR="$root/runtime" ${display:+DISPLAY="$display"} "$top/bin/okrun" letter.oke --check 2>&1) \
        || { echo "$said"; fail "by okrun alone a program has no windows"; }
fi
grep -q 'all was seen' <<<"$said" || { echo "$said"; fail "by okrun alone what a program drew was not shown"; }
# An environment that names no windows gives none, whatever is on this desktop.
if [[ "$(uname -s)" == Linux ]]; then
    said=$(as_person run --in confined -- ./letter.oke --check) && fail "an environment that names no windows has some: $said"
fi
if [[ "$(uname -s)" == Linux && -n "${LUBAN_KERNEL:-}" ]]; then
    printf 'like = "confined"\n[has]\nkernel = "linux"\ndevices = ["display", "input"]\n' > "$root/home/.luban/environments/there.toml"
    said=$(as_person run --in there -- /bin/sh -c 'cat /sys/class/drm/card*-*/status; for one in /dev/dri/card0 /dev/input/event0 /dev/input/event1 /dev/input/event2; do [ -O "$one" ] && echo ours; done; grep -c "^N: Name=\"openhal" /proc/bus/input/devices') \
        || { echo "$said"; fail "a Linux of a run's own has no monitor"; }
    [[ "$(tr '\n' ' ' <<<"$said")" == *"connected ours ours ours ours 3 " ]] || { echo "$said"; fail "the monitor there is not its programs', or lacks a part"; }
    echo "in a Linux of its own: a monitor, and what is typed, pointed and touched"
fi
echo "[luban-package-desktop] PASS: $name"
