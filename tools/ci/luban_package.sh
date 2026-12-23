#!/usr/bin/env bash
# The package `luban` of one platform, built on it: one archive that a person unpacks anywhere.
#
#   bin/okrun             the openkal loader, under its own name: an image that starts another has its loader
#                         started by this name, as has a system asked to start images as programs
#   bin/luban             a link to it, relative (Windows: bin/luban.exe, a copy of it)
#   bin/luban.okrun       the launch record of that name: the image is ../lib/<arch>/luban.oke
#   lib/<arch>/luban.oke  the program `luban` (run/), the same bytes on every system
#   bin/luban-native      Luban OS's own program (tools/luban_release.sh)
#   bin/openhal-terminal  the terminal a program is left on and joined again (luban-os/ohal)
#
# A run whose environment is another kernel's needs, beside the loader (run/src/kit.cppm), on Linux:
#   bin/mvm.oke           the machine's program (run/tools/ci/mvm.sh), taken from beside <luban.oke>
#   bin/openhal-cpu-kvm   the processors' provider (luban-os/ohal), static. Linked with glibc: it includes
#                         linux/landlock.h, which the musl toolchain's kernel headers (4.19) do not have.
# Another system has no provider in ohal, and its package neither of the two.
#
#   tools/ci/luban_package.sh <out-dir> <luban.oke> <loader>
#
# <loader> is the okrun program of this platform, or a directory holding its package. OHAL_DIR is a checkout of luban-os/ohal to build
# openhal-terminal from; without it, one is cloned at the branch named here. The archive is
# luban-<version>-<platform>.tar.gz (.zip on Windows); nothing is published.
set -euo pipefail

# The branch of luban-os/ohal that provides openhal/openhal-terminal, stated here alone.
ohal_branch=eco/split

outdir=${1:?usage: luban_package.sh <out-dir> <luban.oke> <loader>}
image=${2:?usage: luban_package.sh <out-dir> <luban.oke> <loader>}
loader=${3:?usage: luban_package.sh <out-dir> <luban.oke> <loader>}

fail() { echo "[luban-package] $*" >&2; exit 1; }
[[ -f "$image" ]] || fail "no image at $image"
mvm=
if [[ "$(uname -s)" == Linux ]]; then
    mvm="$(dirname "$image")/mvm.oke"
    [[ -f "$mvm" ]] || fail "no mvm.oke beside $image"
fi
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
[[ -z "$mvm" ]] || mvm=$(absolute "$mvm")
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

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# luban-native, from the release payload's build (static on Linux).
bash "$root/tools/luban_release.sh" "$work/release"
"$python" -I - "$work" <<'PY'
import pathlib, sys, tarfile, zipfile

work = pathlib.Path(sys.argv[1])
archive, = (work / "release").iterdir()
opened = zipfile.ZipFile(archive) if archive.suffix == ".zip" else tarfile.open(archive)
names = opened.namelist() if archive.suffix == ".zip" else opened.getnames()
name, = [n for n in names if n.rsplit("/", 1)[-1] in ("luban-native", "luban-native.exe")]
data = opened.read(name) if archive.suffix == ".zip" else opened.extractfile(name).read()
(work / name.rsplit("/", 1)[-1]).write_bytes(data)
(work / "version").write_text(archive.name.split("-")[1])
PY
version=$(cat "$work/version")

ohal=${OHAL_DIR:-}
if [[ -z "$ohal" ]]; then
    ohal="$work/ohal"
    git clone --quiet --depth 1 --branch "$ohal_branch" https://github.com/luban-os/ohal.git "$ohal"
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
ohal_program() {    # name, the target's directory under target/, mcpp's options for it
    local program=$1 under=$2 file
    shift 2
    (cd "$ohal" && mcpp build -p "$program" --profile dist "$@") || fail "mcpp build -p $program failed"
    # This target's build, the newest.
    file=$(find "$ohal/target/$under" -path '*/bin/*' -name "$program$exe" -type f -exec ls -t {} + | head -n 1)
    [[ -f "$file" ]] || fail "$program$exe not found under $ohal/target/$under"
    # On Linux they are to run on a system that has nothing of what built them.
    if [[ "$plat" == linux-* ]] && command -v file >/dev/null; then
        command file "$file" | grep -qE "statically linked|static-pie linked" || fail "$file is not statically linked"
    fi
    built+=("$file")
}
if [[ -n "$target" ]]; then ohal_program openhal-terminal "$target" --target "$target"
else ohal_program openhal-terminal ""; fi
[[ -z "$mvm" ]] || ohal_program openhal-cpu-kvm "$arch-linux-gnu" --static

"$python" -I - "$outdir" "luban-$version-$plat" "$arch" "$exe" "$loader" "$image" "$work/luban-native$exe" "$mvm" "${built[@]}" <<'PY'
import gzip, io, pathlib, sys, tarfile, zipfile

outdir, top, arch, exe, loader, image, native, mvm, terminal, *provider = sys.argv[1:]
record = f"# luban: the loader beside this record starts the program's image.\nimage ../lib/{arch}/luban.oke\n"
loader = pathlib.Path(loader).read_bytes()
# Windows gives an ordinary user no link: there the name is a copy of the loader.
links = [] if exe else [("bin/luban", "okrun")]
files = [
    ("bin/luban.exe" if exe else "bin/okrun", 0o755, loader),
    ("bin/luban.okrun", 0o644, record.encode()),
    (f"lib/{arch}/luban.oke", 0o755, pathlib.Path(image).read_bytes()),
    (f"bin/luban-native{exe}", 0o755, pathlib.Path(native).read_bytes()),
    (f"bin/openhal-terminal{exe}", 0o755, pathlib.Path(terminal).read_bytes()),
]
if mvm:
    files.append(("bin/mvm.oke", 0o755, pathlib.Path(mvm).read_bytes()))
    files.append(("bin/openhal-cpu-kvm", 0o755, pathlib.Path(provider[0]).read_bytes()))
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
