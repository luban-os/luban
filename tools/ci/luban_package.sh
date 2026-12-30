#!/usr/bin/env bash
# The package `luban` of one platform, built on it: one archive that a person unpacks anywhere.
#
#   bin/okrun             the openkal loader, under its own name: an image that starts another has its loader
#                         started by this name, as has a system asked to start images as programs
#   bin/luban             a link to it, relative (Windows: bin/luban.exe, a copy, for which the okrun beside it is the
#                         loader of what it starts, as under a link)
#   lib/libopenkal-names.dylib  on macOS, of okrun's package: a program loads it and finds a directory at the name it was given under
#   bin/luban.okrun       the launch record of that name: the image is ../lib/<arch>/luban.oke
#   lib/<arch>/luban.oke  the program `luban` (apps/luban), the same bytes on every system; beside it, and started by it,
#                         luban-init.oke, the first program in an environment and in a machine and what sees to the
#                         services, luban-service.oke and luban-agent.oke, the services, okplug.oke, which has a plugin in a
#                         program of its own, and plugins/<interface>/<name>.okso, those luban comes with (tools/ci/plugins.sh)
#   bin/openhal-terminal  the terminal a program is left on and joined again (luban-os/ohal)
#   bin/openhal-gpu       the graphics cards' provider (luban-os/ohal), for the system's C library and drivers; what it has
#                         besides (Vulkan's loader) in lib/ or beside it, with the licenses in share/. Not on Linux on arm64.
#   bin/openhal-display   windows of this desktop, its keyboard, pointer and clipboard, in the same way
#   bin/openhal-audio     its sound; on Linux one file that needs no library
#   bin/osal.oke          the windows of a run, by those (tools/ci/programs.sh), taken from beside <luban.oke>
#
# A run whose environment is another kernel's needs, beside the loader (modules/machine/src/kit.cppm):
#   bin/mvm.oke           the machine's program (tools/ci/programs.sh), taken from beside <luban.oke>
#   bin/openhal-cpu       the processors' provider (luban-os/ohal), over this system's hypervisor: on Linux static and by
#                         whichever C library the build of its processor takes, on macOS signed for the hypervisor
#   lib/<arch>/machine/   a busybox and the certificates of the web, which a system is made with (luban.environment.beginning); where
#                         this system is no Linux, the machine's own loader and maker of terminals as well, and what the Linux that
#                         systems are in begins with (tools/ci/machine.sh); taken from beside <luban.oke>
# The Linux itself is a package of its own, linux-kernel-virt. LICENSE is luban's; share/licenses/ has those of all that is
# linked into the programs (tools/ci/licenses.py).
#
#   tools/ci/luban_package.sh <out-dir> <luban.oke> <loader>
#
# <loader> is the okrun program of this platform, or a directory holding its package. OHAL_DIR is a checkout of
# luban-os/ohal to build its programs from; without it, one is cloned (tools/ci/ohal.sh). The archive is
# luban-<version>-<platform>.tar.gz (.zip on Windows); nothing is published.
set -euo pipefail

outdir=${1:?usage: luban_package.sh <out-dir> <luban.oke> <loader>}
image=${2:?usage: luban_package.sh <out-dir> <luban.oke> <loader>}
loader=${3:?usage: luban_package.sh <out-dir> <luban.oke> <loader>}

fail() { echo "[luban-package] $*" >&2; exit 1; }
[[ -f "$image" ]] || fail "no image at $image"
for other in luban-init luban-service luban-agent okplug mvm osal; do [[ -f "$(dirname "$image")/$other.oke" ]] || fail "no $other.oke beside $image"; done
# A packed okrun holds the program as bin/okrun (bin/okrun.exe, or okrun.exe alone on Windows), with a
# launcher script beside bin/ that is not the loader.
if [[ -d "$loader" ]]; then
    found=$(find "$loader" -type f -path '*/bin/okrun*' | head -n 1)
    [[ -n "$found" ]] || found=$(find "$loader" -type f -name okrun.exe | head -n 1)
    [[ -n "$found" ]] || fail "no okrun program under $loader"
    loader=$found
fi
[[ -f "$loader" ]] || fail "no loader at $loader"
[[ -d "$(dirname "$image")/plugins" ]] || fail "no plugins/ beside $image"
[[ "$(head -c 2 "$loader")" != "#!" ]] || fail "$loader is a script, not the loader"
absolute() { echo "$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"; }
image=$(absolute "$image"); loader=$(absolute "$loader")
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
    [[ -f "$(dirname "$image")/machine/$program" ]] || fail "no machine/$program beside $image"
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
    local package=$1 to="$work/openhal-$1.tar.gz"; shift
    [[ -z "$exe" ]] || to=$(cygpath -m "$to")
    (cd "$ohal" && MCPP_SYSROOT=$c_library mcpp pack -p "$package" "openhal-$package" --mode vendored --pkg-format tar --profile dist -o "$to" "$@") || fail "mcpp pack -p $package failed"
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
if [[ "$plat" == linux-aarch64 ]]; then MCPP_TOOLCHAIN=llvm@23.1.3 ohal_packed display; else ohal_packed display; fi

licenses="$work/licenses"
[[ -z "$exe" ]] || licenses=$(cygpath -m "$licenses")
"$python" -I "$root/tools/ci/licenses.py" "$licenses" "$ohal/mcpp.lock"
cp -R "$(dirname "$image")/licenses/." "$work/licenses/"

"$python" -I - "$outdir" "luban-$version-$plat" "$arch" "$exe" "$loader" "$image" "$licenses" "$root/LICENSE" "${built[@]}" "${packed[@]}" <<'PY'
import gzip, io, pathlib, sys, tarfile, zipfile

outdir, top, arch, exe, loader, image, licenses, license, *programs = sys.argv[1:]
record = f"# luban: the loader beside this record starts the program's image.\nimage ../lib/{arch}/luban.oke\n"
names  = pathlib.Path(loader).parent.parent / "lib/libopenkal-names.dylib"
loader = pathlib.Path(loader).read_bytes()
plugins = pathlib.Path(image).with_name("plugins")
# A program for a Linux, which Windows does not say of a file.
def runs(file):
    with file.open("rb") as f:
        return f.read(4) == b"\x7fELF" or file.suffix == ".sh"
# Windows gives an ordinary user no link: there the name is a copy of the loader.
links = [] if exe else [("bin/luban", "okrun")]
files = [
    (f"bin/okrun{exe}", 0o755, loader),
    *([("bin/luban.exe", 0o755, loader)] if exe else []),
    ("bin/luban.okrun", 0o644, record.encode()),
    *([("lib/libopenkal-names.dylib", 0o755, names.read_bytes())] if "-macosx-" in top else []),
    *((f"lib/{arch}/{name}.oke", 0o755, pathlib.Path(image).with_name(f"{name}.oke").read_bytes()) for name in ("luban", "luban-init", "luban-service", "luban-agent", "okplug")),
    *((f"lib/{arch}/plugins/{file.relative_to(plugins).as_posix()}", 0o755, file.read_bytes()) for file in sorted(plugins.rglob("*.okso"))),
    *((f"bin/{name}.oke", 0o755, pathlib.Path(image).with_name(f"{name}.oke").read_bytes()) for name in ("mvm", "osal")),
]
have = {}
for program in map(pathlib.Path, programs):
    if not program.name.endswith(".tar.gz"):
        files.append((f"bin/{program.name}", 0o755, program.read_bytes()))
        continue
    with tarfile.open(program) as t:
        for member in t.getmembers():
            name = member.name.split("/", 1)[-1]
            # A program of Windows lies at the top of its archive, and what it loads beside it.
            if "/" not in name and name.lower().endswith((".exe", ".dll")):
                name = "bin/" + name
            if not member.isfile() or not name.startswith(("bin/", "lib/", "share/licenses/")):
                continue
            data = t.extractfile(member).read()
            if have.setdefault(name, data) is data:
                files.append((name, 0o755 if name.startswith("bin/") else 0o644, data))
            elif have[name] != data:    # one library that two of them have is one file
                sys.exit(f"[luban-package] {program.name} has another {name} than what came before it")
files.append(("LICENSE", 0o644, pathlib.Path(license).read_bytes()))
for file in sorted(pathlib.Path(licenses).rglob("*")):
    name = "share/licenses/" + file.relative_to(licenses).as_posix()
    if file.is_file() and name not in have:
        files.append((name, 0o644, file.read_bytes()))
beside = pathlib.Path(image).with_name("machine")
for file in sorted(beside.rglob("*")):
    name = file.relative_to(beside).as_posix()
    # On a Linux a machine is started from what is there already.
    if "-linux-" in top and name not in ("busybox", "ca-certificates.crt", "licenses/busybox"):
        continue
    if file.is_file() and not file.is_symlink():
        files.append((f"share/{name}" if name.startswith("licenses/") else f"lib/{arch}/machine/{name}", 0o755 if runs(file) else 0o644, file.read_bytes()))
# Windows' own tar passes over a name it cannot say in the letters of its system.
if foreign := [name for name, _, _ in files if not name.isascii()]:
    sys.exit(f"[luban-package] {foreign[0]!r} cannot be unpacked everywhere")
if exe:
    out = pathlib.Path(outdir) / f"{top}.zip"
    with zipfile.ZipFile(out, "w") as z:
        for name, _, data in files:
            z.writestr(zipfile.ZipInfo(f"{top}/{name}", (2026, 1, 1, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)
else:
    out = pathlib.Path(outdir) / f"{top}.tar.gz"
    # Times of 0: the same files give the same archive.
    with open(out, "wb") as raw, gzip.GzipFile(fileobj=raw, mode="wb", mtime=0) as gz, \
            tarfile.open(fileobj=gz, mode="w") as t:
        for name, mode, data in files:
            info = tarfile.TarInfo(f"{top}/{name}")
            info.mode, info.uid, info.gid, info.mtime, info.size = mode, 0, 0, 0, len(data)
            t.addfile(info, io.BytesIO(data))
        for name, to in links:
            info = tarfile.TarInfo(f"{top}/{name}")
            info.type, info.linkname, info.mode, info.uid, info.gid, info.mtime = tarfile.SYMTYPE, to, 0o777, 0, 0, 0
            t.addfile(info)
print(f"[luban-package] {out}")
PY
