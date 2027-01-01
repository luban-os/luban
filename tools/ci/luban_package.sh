#!/usr/bin/env bash
# The package `luban` of one platform, built on it: one archive that a person unpacks anywhere.
#
#   bin/okrun             the openkal loader, under its own name: an image that starts another has its loader
#                         started by this name, as has a system asked to start images as programs
#   bin/luban             a link to it, relative (Windows: bin/luban.exe, a copy, for which the okrun beside it is the
#                         loader of what it starts, as under a link)
#   lib/libopenkal-names.dylib  on macOS, of okrun's package: a program loads it and finds a directory at the name it was given under
#   bin/luban.okrun       the launch record of that name: the file is ../lib/luban.okb
#   bin/osal              the windows of a program that is started by okrun alone, in the same way: a link, and its record
#   lib/luban.okb         the programs luban consists of, for every processor and the same bytes on every system (tools/ci/bundle.sh):
#                         luban; luban-init, the first program in an environment and in a machine and what sees to the services;
#                         luban-service and luban-agent, the services; luban-aflow, which runs the code of an action flow; okplug,
#                         which has a plugin in a program of its own; mvm, the
#                         machine's program; osal, the windows of a run. Each is started by its name
#   lib/plugins/<interface>/<name>.okb  the plugins luban comes with
#   bin/openhal-terminal  the terminal a program is left on and joined again (luban-os/ohal)
#   bin/openhal-gpu       the graphics cards' provider (luban-os/ohal), for the system's C library and drivers; what it has
#                         besides (Vulkan's loader) in lib/ or beside it, with the licenses in share/. Not on Linux on arm64.
#   bin/openhal-display   windows of this desktop, its keyboard, pointer and clipboard, in the same way
#   bin/openhal-audio     its sound; on Linux one file that needs no library
#   bin/openhal-codec     video, by the hardware of a graphics card or a Mac, and by a program where there is none; packed as openhal-gpu is
#
# A run whose environment is another kernel's needs, beside the loader (modules/machine/src/kit.cppm):
#   bin/openhal-cpu       the processors' provider (luban-os/ohal), over this system's hypervisor: on Linux static and by
#                         whichever C library the build of its processor takes, on macOS signed for the hypervisor
#   lib/machine/          a busybox and the certificates of the web, which a system is made with (luban.environment.beginning); where
#                         this system is no Linux, the machine's own loader and maker of terminals as well, and what the Linux that
#                         systems are in begins with (tools/ci/machine.sh)
# The Linux itself is a package of its own, linux-kernel-virt. LICENSE is luban's; share/licenses/ has those of all that is
# linked into the programs (tools/ci/licenses.py).
#
#   tools/ci/luban_package.sh <out-dir> <bundle> <machine> <loader>
#
# <bundle> is what bundle.sh made, <machine> what machine.sh made for this processor. <loader> is the okrun program of this platform, or a
# directory holding its package. OHAL_DIR is a checkout of luban-os/ohal to build its programs from; without it, one is cloned
# (tools/ci/ohal.sh). Nothing is published. Gives, .zip on Windows:
#   luban-<version>-<platform>.tar.gz     all of the above
# and in <out-dir>/parts/ the same in parts, for an index of packages, which has the loader and the Linux as packages of their own:
#   luban-<version>.tar.gz                luban.okb and plugins/, one for every system
#   openhal-<version>-<platform>.tar.gz   the providers of this system's devices
#   luban-machine-<version>-<system>-<processor>.tar.gz  what a machine begins with
set -euo pipefail

usage="usage: luban_package.sh <out-dir> <bundle> <machine> <loader>"
outdir=${1:?$usage}
bundle=${2:?$usage}
machine=${3:?$usage}
loader=${4:?$usage}

fail() { echo "[luban-package] $*" >&2; exit 1; }
[[ -f "$bundle/luban.okb" && -d "$bundle/plugins" ]] || fail "no luban.okb and plugins/ in $bundle"
# A packed okrun holds the program as bin/okrun (bin/okrun.exe, or okrun.exe alone on Windows), with a
# launcher script beside bin/ that is not the loader.
if [[ -d "$loader" ]]; then
    found=$(find "$loader" -type f -path '*/bin/okrun*' | head -n 1)
    [[ -n "$found" ]] || found=$(find "$loader" -type f -name okrun.exe | head -n 1)
    [[ -n "$found" ]] || fail "no okrun program under $loader"
    loader=$found
fi
[[ -f "$loader" ]] || fail "no loader at $loader"
[[ "$(head -c 2 "$loader")" != "#!" ]] || fail "$loader is a script, not the loader"
absolute() { echo "$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"; }
bundle=$(cd "$bundle" && pwd); machine=$(cd "$machine" && pwd); loader=$(absolute "$loader")
mkdir -p "$outdir"; outdir=$(cd "$outdir" && pwd)
root=$(cd "$(dirname "$0")/../.." && pwd)

arch=$(uname -m); [[ "$arch" == arm64 ]] && arch=aarch64
exe=; target=
case "$(uname -s)" in
    Linux)  plat="linux-$arch"; target="$arch-linux-musl" ;;
    Darwin) plat=macosx-arm64 ;;
    MINGW*|MSYS*|CYGWIN*) plat=windows-x86_64; exe=.exe ;;
    *) fail "unknown host $(uname -s)" ;;
esac
python=python3; [[ -z "$exe" ]] || python=python
begins=(busybox ca-certificates.crt licenses/busybox)
[[ -n "$target" ]] || begins+=(okrun openhal-terminal linux.qcow2 xlings/bin/xlings)
for program in "${begins[@]}"; do
    [[ -f "$machine/$program" ]] || fail "no $program in $machine"
done

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

version=$(sed -n 's/.*kVersion = "\([^"]*\)".*/\1/p' "$root/modules/home/src/version.cppm")
[[ "$version" =~ ^[0-9]+(\.[0-9]+){3}$ ]] || fail "modules/home/src/version.cppm says no version"

ohal=${OHAL_DIR:-}
if [[ -z "$ohal" ]]; then
    ohal="$work/ohal"
    bash "$root/tools/ci/ohal.sh" "$ohal"
fi
built=()
ohal_program() {    # package, the target's directory under target/, mcpp's options for it
    local package=$1 program=openhal-$1 under=$2 file
    shift 2
    (cd "$ohal" && mcpp build -p "$package" --profile dist "$@") || fail "mcpp build -p $package failed"
    # This target's build, the newest.
    file=$(find "$ohal/target/$under" -path '*/bin/*' -name "$program$exe" -type f -exec ls -t {} + | head -n 1)
    [[ -f "$file" ]] || fail "$program$exe not found under $ohal/target/$under"
    # On Linux they are to run on a system that has nothing of what built them.
    if [[ "$plat" == linux-* ]] && command -v file >/dev/null; then
        command file "$file" | grep -qE "statically linked|static-pie linked" || fail "$file is not statically linked"
    fi
    built+=("$file")
}
# What asks for libraries of the system is no static program, and is packed with what is not the system's. On Linux it is built upon a C
# library that is as old as the compiler's own runtime can have: it runs where there is glibc 2.38. For arm64 the index has no such
# one, and it is the system's that builds it, Ubuntu 24.04's in CI.
packed=()
c_library=${target:+xim:glibc@2.39}
[[ "$plat" != linux-aarch64 ]] || c_library=glibc@system
ohal_packed() {    # package, mcpp's options for it
    local package=$1 program=openhal-${1%-hardware} to="$work/openhal-$1.tar.gz"; shift
    [[ -z "$exe" ]] || to=$(cygpath -m "$to")
    (cd "$ohal" && MCPP_SYSROOT=$c_library mcpp pack -p "$package" "$program" --mode vendored --pkg-format tar --profile dist -o "$to" "$@") || fail "mcpp pack -p $package failed"
    packed+=("$to")
}
if [[ -n "$target" ]]; then
    ohal_program terminal "$target" --target "$target"
    ohal_program cpu "" --static    # by whichever C library the build of this processor takes
    ohal_program audio "$target" --target "$target"
else
    ohal_program terminal ""
    ohal_program cpu ""
    ohal_packed audio --features sdl
fi
[[ "$plat" != macosx-* ]] || bash "$ohal/tools/sign-macos.sh" "${built[1]}"
[[ "$plat" == linux-aarch64 ]] || ohal_packed gpu    # the index has no Vulkan loader for it yet
# On arm64 the index's gcc makes static programs of musl, which load no library.
for package in display codec-hardware; do
    if [[ "$plat" == linux-aarch64 ]]; then MCPP_TOOLCHAIN=llvm@23.1.3 ohal_packed $package; else ohal_packed $package; fi
done

licenses="$work/licenses"
[[ -z "$exe" ]] || licenses=$(cygpath -m "$licenses")
"$python" -I "$root/tools/ci/licenses.py" "$licenses" "$ohal/mcpp.lock"
cp -R "$bundle/licenses/." "$work/licenses/"

"$python" -I "$root/tools/ci/luban_package.py" "$outdir" "$version" "$plat" "$exe" "$loader" "$bundle" "$machine" "$licenses" "$root/LICENSE" "${built[@]}" "${packed[@]}"
