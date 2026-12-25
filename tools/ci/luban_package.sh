#!/usr/bin/env bash
# The package `luban` of one platform, built on it: one archive that a person unpacks anywhere.
#
#   bin/okrun             the openkal loader, under its own name: an image that starts another has its loader
#                         started by this name, as has a system asked to start images as programs
#   bin/luban             a link to it, relative (Windows: bin/luban.exe, a copy, for which the okrun beside it is the
#                         loader of what it starts, as under a link)
#   bin/luban.okrun       the launch record of that name: the image is ../lib/<arch>/luban.oke
#   lib/<arch>/luban.oke  the program `luban` (apps/luban), the same bytes on every system; beside it, and started by it,
#                         luban-init.oke, the first program in an environment and in a machine and what sees to the
#                         services, and luban-service.oke and luban-agent.oke, the services
#   bin/luban-native      on macOS and Windows: systems (`luban new`), which are not made there without it yet
#                         (native/tools/luban_release.sh)
#   bin/openhal-terminal  the terminal a program is left on and joined again (luban-os/ohal)
#   bin/openhal-gpu       the graphics cards' provider (luban-os/ohal), for the system's C library and drivers; what it has
#                         besides (Vulkan's loader) in lib/ or beside it, with the licenses in share/. Not on Linux on arm64.
#
# A run whose environment is another kernel's needs, beside the loader (modules/machine/src/kit.cppm):
#   bin/mvm.oke           the machine's program (tools/ci/mvm.sh), taken from beside <luban.oke>
#   bin/openhal-cpu       the processors' provider (luban-os/ohal), over this system's hypervisor: on Linux static and by
#                         whichever C library the build of its processor takes, on macOS signed for the hypervisor
#   lib/<arch>/machine/   where this system is no Linux, the machine's own loader and maker of terminals
#                         (tools/ci/machine.sh), taken from beside <luban.oke>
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
for other in luban-init luban-service luban-agent; do [[ -f "$(dirname "$image")/$other.oke" ]] || fail "no $other.oke beside $image"; done
mvm="$(dirname "$image")/mvm.oke"
[[ -f "$mvm" ]] || fail "no mvm.oke beside $image"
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
image=$(absolute "$image"); loader=$(absolute "$loader")
mvm=$(absolute "$mvm")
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
if [[ -z "$target" ]]; then
    for program in okrun openhal-terminal; do
        [[ -f "$(dirname "$image")/machine/$program" ]] || fail "no machine/$program beside $image"
    done
fi

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

version=$(sed -n 's/.*kVersion = "\([^"]*\)".*/\1/p' "$root/modules/home/src/version.cppm")
[[ "$version" =~ ^[0-9]+(\.[0-9]+){3}$ ]] || fail "modules/home/src/version.cppm says no version"
native=; locks=()
if [[ "$plat" != linux-* ]]; then
    native="$work/luban-native$exe"; locks=("$root/native/mcpp.lock")
    grep -q "kVersion = \"$version\"" "$root/native/os/service/src/service.cppm" || fail "luban-native says another version than $version"
    bash "$root/native/tools/luban_release.sh" "$work/release"
    "$python" -I - "$work" <<'PY'
import pathlib, sys, tarfile, zipfile

work = pathlib.Path(sys.argv[1])
archive, = (work / "release").iterdir()
opened = zipfile.ZipFile(archive) if archive.suffix == ".zip" else tarfile.open(archive)
names = opened.namelist() if archive.suffix == ".zip" else opened.getnames()
name, = [n for n in names if n.rsplit("/", 1)[-1] in ("luban-native", "luban-native.exe")]
data = opened.read(name) if archive.suffix == ".zip" else opened.extractfile(name).read()
(work / name.rsplit("/", 1)[-1]).write_bytes(data)
PY
fi

ohal=${OHAL_DIR:-}
if [[ -z "$ohal" ]]; then
    ohal="$work/ohal"
    bash "$root/tools/ci/ohal.sh" "$ohal"
    # ohal states its own build tools (.xlings.json), which need not be at this repository's versions.
    if command -v xlings >/dev/null; then
        for attempt in 1 2 3; do
            if (cd "$ohal" && xlings install -y); then break; fi
            [[ "$attempt" != 3 ]] || fail "the tools of ohal's .xlings.json could not be installed"
            sleep 30
        done
    fi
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
if [[ -n "$target" ]]; then
    ohal_program terminal "$target" --target "$target"
    ohal_program cpu "" --static    # by whichever C library the build of this processor takes
else
    ohal_program terminal ""
    ohal_program cpu ""
fi
[[ "$plat" != macosx-* ]] || bash "$ohal/tools/sign-macos.sh" "${built[1]}"
# A card's driver is a library of the system: its provider is no static program, and is packed with what is not the system's.
card=
if [[ "$plat" != linux-aarch64 ]]; then
    card="$work/openhal-gpu.tar.gz"
    [[ -z "$exe" ]] || card=$(cygpath -m "$card")
    (cd "$ohal" && mcpp pack -p gpu openhal-gpu --mode vendored --pkg-format tar --profile dist -o "$card") || fail "mcpp pack -p gpu failed"
fi

licenses="$work/licenses"
[[ -z "$exe" ]] || licenses=$(cygpath -m "$licenses")
"$python" -I "$root/tools/ci/licenses.py" "$licenses" ${locks[@]+"${locks[@]}"} "$ohal/mcpp.lock"
cp -R "$(dirname "$image")/licenses/." "$work/licenses/"

"$python" -I - "$outdir" "luban-$version-$plat" "$arch" "$exe" "$loader" "$image" "$native" "$mvm" "${built[@]}" "$card" \
    "$licenses" "$root/LICENSE" <<'PY'
import gzip, io, pathlib, sys, tarfile, zipfile

outdir, top, arch, exe, loader, image, native, mvm, terminal, provider, card, licenses, license = sys.argv[1:]
record = f"# luban: the loader beside this record starts the program's image.\nimage ../lib/{arch}/luban.oke\n"
loader = pathlib.Path(loader).read_bytes()
# Windows gives an ordinary user no link: there the name is a copy of the loader.
links = [] if exe else [("bin/luban", "okrun")]
files = [
    (f"bin/okrun{exe}", 0o755, loader),
    *([("bin/luban.exe", 0o755, loader)] if exe else []),
    ("bin/luban.okrun", 0o644, record.encode()),
    *((f"lib/{arch}/{name}.oke", 0o755, pathlib.Path(image).with_name(f"{name}.oke").read_bytes()) for name in ("luban", "luban-init", "luban-service", "luban-agent")),
    *([(f"bin/luban-native{exe}", 0o755, pathlib.Path(native).read_bytes())] if native else []),
    (f"bin/openhal-terminal{exe}", 0o755, pathlib.Path(terminal).read_bytes()),
]
files.append(("bin/mvm.oke", 0o755, pathlib.Path(mvm).read_bytes()))
files.append((f"bin/{pathlib.Path(provider).name}", 0o755, pathlib.Path(provider).read_bytes()))
if card:
    with tarfile.open(card) as t:
        for member in t.getmembers():
            name = member.name.split("/", 1)[-1]
            # A program of Windows lies at the top of its archive, and what it loads beside it.
            if "/" not in name and name.lower().endswith((".exe", ".dll")):
                name = "bin/" + name
            if member.isfile() and name.startswith(("bin/", "lib/", "share/licenses/")):
                files.append((name, 0o755 if name.startswith("bin/") else 0o644, t.extractfile(member).read()))
have = {name for name, _, _ in files}
files.append(("LICENSE", 0o644, pathlib.Path(license).read_bytes()))
for file in sorted(pathlib.Path(licenses).rglob("*")):
    name = "share/licenses/" + file.relative_to(licenses).as_posix()
    if file.is_file() and name not in have:
        files.append((name, 0o644, file.read_bytes()))
if "-linux-" not in top:
    files += [(f"lib/{arch}/machine/{name}", 0o755, pathlib.Path(image).parent.joinpath("machine", name).read_bytes()) for name in ("okrun", "openhal-terminal")]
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
