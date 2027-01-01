#!/usr/bin/env bash
# The package `luban` (tools/ci/luban_package.sh), installed from an empty directory: what a person
# gets by unpacking it, with a home of their own that holds nothing and only the system's programs on
# the path. It answers its version, runs a program, leaves one running, lists it and stops it; and it
# does the same started through a link to it, as a person puts a program on their path. On Linux, an
# environment with a Linux of its own (`kernel = "linux"`) finds the package's mvm and provider.
#
# PREPARE lets it prepare a system that asks for that (`luban setup`), by sudo and for good.
#   tests/e2e/luban_package_test.sh <luban-<version>-<platform>.tar.gz | .zip>
#
# KERNEL_HOME, an xlings home with linux-kernel-virt installed, also runs a program in such an
# environment where /dev/kvm can be used. REQUIRE_MACHINE fails where either is not there.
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

# A short path: the bus's socket is under the home, and a socket's name has a small limit (macOS's
# temporary directory alone takes half of it).
if [[ -z "$windows" ]]; then root=$(mktemp -d /tmp/lp.XXXXXX); else root=$(mktemp -d); fi
mkdir -p "$root/install" "$root/home" "$root/runtime" "$root/work"
chmod 700 "$root/runtime"
# What this test started ends with it: the services stay a few seconds after the run they were started for.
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
for file in "bin/luban$exe" "bin/okrun$exe" bin/luban.okrun "bin/osal$exe" bin/osal.okrun "bin/openhal-terminal$exe"; do
    [[ -f "$top/$file" ]] || fail "the package has no $file: $(cd "$root/install" && find . -type f)"
done
# The loader goes by its own name, and `luban` is a link to it that holds wherever the package is put.
if [[ -z "$windows" ]]; then
    [[ -f "$top/bin/okrun" && ! -L "$top/bin/okrun" ]] || fail "the package has no bin/okrun"
    [[ -L "$top/bin/luban" && "$(readlink "$top/bin/luban")" == okrun ]] || fail "bin/luban is no link to okrun beside it"
fi
grep -qx 'image ../lib/luban.okb' "$top/bin/luban.okrun" || fail "the launch record names no file of the package"
for file in luban.okb plugins/luban.xfs.merging.Merging/xfs-data.okb plugins/openanet.Criterion/oanet-files.okb; do
    [[ -f "$top/lib/$file" ]] || fail "the package has no lib/$file"
done
# Every program luban consists of is in the one file, for every processor.
for file in luban luban-init luban-service luban-agent okplug mvm osal; do
    for arch in x86_64 aarch64; do
        "$python" -I -m zipfile -l "$(if [[ -n "$windows" ]]; then cygpath -w "$top/lib/luban.okb"; else echo "$top/lib/luban.okb"; fi)" | grep -q "^$arch/$file.oke " || fail "luban.okb has no $file for $arch"
    done
done
# What makes a system, and what makes a machine: where the system is no Linux, the machine's own programs as well, and what a Linux with
# a disk of its own begins with.
parts=("bin/openhal-cpu$exe" lib/machine/busybox lib/machine/ca-certificates.crt)
if [[ "$name" != *-linux-* ]]; then
    for file in okrun openhal-terminal linux.qcow2 xlings/.xlings.json xlings/bin/xlings; do parts+=("lib/machine/$file"); done
fi
# What gives a run its windows, a screen and sound.
parts+=("bin/openhal-display$exe" "bin/openhal-audio$exe" "bin/openhal-codec$exe")
# What gives a run the graphics cards; Linux on arm64 has none yet.
[[ "$name" == *-linux-aarch64 ]] || parts+=("bin/openhal-gpu$exe")
for file in "${parts[@]}"; do
    [[ -f "$top/$file" ]] || fail "the package has no $file: $(cd "$root/install" && find . -type f)"
done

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

# The programs are one file, and each name of the package starts its own: osal, which a person has no use for, says what it is.
out=$(as_person "$top/bin/osal$exe" 2>&1 < /dev/null) && fail "bin/osal does as if a program had started it: $out"
[[ "$out" == "osal: "* ]] || fail "bin/osal is another program: $out"

log "luban run -- true"
out=$(as_person "$luban" run -- true 2>&1) || fail "luban run -- true (exit $?): $out"
echo "$out"

# A run that outlives the command: its supervisor is this program started by itself, and the manager of runs one of the
# services luban-init started.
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

log "luban services"
out=$(as_person "$luban" services --json 2>&1) || fail "luban services (exit $?): $out"
runs() { tr -d ' \r\n' <<<"$out" | grep -oE '\{[^{}]*\}' | grep "\"name\":\"$1\"" | grep -q '"running":true'; }
runs bus && runs runs || fail "the services of a run that goes on do not run: $out"

log "luban stop $run"
out=$(as_person "$luban" stop "$run" 2>&1) || fail "luban stop $run (exit $?): $out"
echo "$out"
for ((i = 0; ; i++)); do
    out=$(as_person "$luban" ps 2>&1) || fail "luban ps after stop (exit $?): $out"
    grep -q "sleep 300" <<<"$out" || break
    ((i < 30)) || fail "luban stop $run left it running: $out"
    sleep 1
done

# A link from somewhere on a person's path to the package's program (Windows gives an ordinary user none):
# a link to a link, since bin/luban is one, and the record is beside the second.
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
# A system may keep ordinary programs from showing others names of their own (Ubuntu does), until it is prepared once.
if [[ "$(uname -s)" == Linux ]]; then
    if ! as_person "$luban" setup --check >/dev/null 2>&1; then
        log "what this system does not let luban do yet says how it would"
        out=$(as_person "$luban" run --in confined -- true 2>&1) && fail "a confined run was started where luban says there is none: $out"
        echo "$out"
        grep -qF "luban setup" <<<"$out" || fail "what was refused does not name the command that changes it: $out"
        if [[ -n "${PREPARE:-}" ]]; then
            log "luban setup"
            out=$(as_person "$luban" setup 2>&1) || fail "luban setup (exit $?): $out"
            echo "$out"
        fi
    fi
    if as_person "$luban" setup --check >/dev/null 2>&1; then
        log "luban run --in confined"
        echo "of the person" > "$root/home/letter"
        out=$(as_person "$luban" run --in confined -- sh -c 'pwd; ls ~' 2>&1) || fail "luban run --in confined (exit $?): $out"
        grep -qxF "$root/work" <<<"$out" && ! grep -qF letter <<<"$out" || fail "a confined run finds more or less than its project: $out"
    elif [[ -n "${PREPARE:-}" ]]; then
        fail "luban setup prepared this system, and it still cannot: $(as_person "$luban" setup --check 2>&1)"
    fi
fi
# A Linux of its own for a run. All that makes a machine is the package's; a kernel is what the person installs.
mkdir -p "$root/home/.luban/environments"
printf '[has]\nkernel = "linux"\n' > "$root/home/.luban/environments/box.toml"
log "with no kernel, a machine says that alone is missing"
out=$(unset LUBAN_KERNEL; as_person "$luban" run --in box -- "$top/lib/luban.okb" --version 2>&1) && fail "a machine was made with no kernel: $out"
echo "$out"
grep -q "has no Linux kernel" <<<"$out" || fail "luban does not say that a kernel is missing: $out"
! grep -qE "needs mvm|needs a processors|needs a loader|cannot be given the loader" <<<"$out" || fail "what the package holds is not found: $out"
if [[ "$(uname -s)" == Linux ]]; then
    kvm=; [[ -r /dev/kvm && -w /dev/kvm ]] && kvm=1
    if [[ -n "${REQUIRE_MACHINE:-}" ]]; then
        [[ -n "${KERNEL_HOME:-}" && -n "$kvm" ]] || fail "no machine can be run here: KERNEL_HOME=${KERNEL_HOME:-unset}, /dev/kvm $(ls -l /dev/kvm 2>&1)"
    fi
    if [[ -n "${KERNEL_HOME:-}" ]]; then
        status=0
        out=$(as_person env XLINGS_HOME="$KERNEL_HOME" "$luban" run --in box -- uname -r 2>&1) || status=$?
        echo "$out"
        if [[ -n "$kvm" ]]; then
            log "a program in a machine"
            ((status == 0)) || fail "luban run --in box (exit $status): $out"
            # The kernel that answers is the installed one, not this system's.
            release=$(find "$KERNEL_HOME/data/xpkgs/xim-x-linux-kernel-virt" -type f -name vmlinuz -printf '%h\n' | sed 's,.*/,,')
            grep -qxF "$release" <<<"$out" || fail "the program did not run on the installed kernel ($release): $out"
        else
            log "with no /dev/kvm, a machine says what is missing"
            ((status != 0)) || fail "a machine was made with no /dev/kvm: $out"
            grep -qiE "kvm" <<<"$out" || fail "luban does not say that KVM is missing: $out"
        fi
    fi
fi
log "PASS: $name, installed from an empty directory"
