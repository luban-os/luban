#!/usr/bin/env bash
# luban's release payload: luban-<version>-<platform>.tar.gz (.zip on Windows), built here -- the
# Luban OS tool and stage-0 in one binary (static on Linux), shipped as bin/luban-native and, on
# Linux, bin/luban-init (a machine's init=, which an export copies from beside the entry), with
# bin/luban the same program. xim:luban installs it beside the xlings it runs (design 2026-12-11
# supplement three: xlings' release carries none of it).
#
#   tools/luban_release.sh <out-dir>
#
# The version is luban's (`luban --version`: luban::service::kVersion, os/service/src/service.cppm).
# MCPP_TARGET picks the target (Linux default: <arch>-linux-musl, the static build); the platform
# name is <os>-<arch> (linux-x86_64, linux-aarch64, macosx-arm64, windows-x86_64).
set -euo pipefail

outdir=${1:?usage: luban_release.sh <out-dir>}
cd "$(dirname "$0")/.."
version="$(sed -n 's/.*kVersion = "\([^"]*\)".*/\1/p' os/service/src/service.cppm | head -1)"
mkdir -p "$outdir"
outdir="$(cd "$outdir" && pwd)"

fail() { echo "[luban] $*" >&2; exit 1; }
[[ -n "$version" ]] || fail "no kVersion in os/service/src/service.cppm"
arch="$(uname -m)"; [[ "$arch" == arm64 ]] && arch=aarch64
case "$(uname -s)" in
    Linux)  target="${MCPP_TARGET:-$arch-linux-musl}"; arch="${target%%-*}"; plat="linux-$arch" ;;
    Darwin) plat="macosx-arm64"; target="${MCPP_TARGET:-}" ;;
    MINGW*|MSYS*|CYGWIN*) plat="windows-x86_64"; target="${MCPP_TARGET:-}" ;;
    *) fail "unknown host $(uname -s)" ;;
esac

args=(build -p luban-tool --profile dist)
[[ -n "$target" ]] && args+=(--target "$target")
mcpp "${args[@]}" || fail "mcpp build -p luban-tool failed"
exe=luban-native; [[ "$plat" == windows-* ]] && exe=luban-native.exe
bin="$(find "target/${target:-}" -path "*/bin/luban-tool/$exe" -type f -exec ls -t {} + | head -1)"   # this target's build
[[ -f "$bin" ]] || fail "$exe not found under target/*/bin/luban-tool"
if [[ "$plat" == linux-* ]] && command -v file >/dev/null; then
    file "$bin" | grep -qi "statically linked" || fail "$bin is not statically linked"
fi

python3 -I - "$bin" "$outdir" "$version" "$plat" <<'PY'
import gzip, io, pathlib, sys, tarfile, zipfile

src, outdir, version, plat = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3], sys.argv[4]
windows = plat.startswith("windows")
top = f"luban-{version}-{plat}"
data = src.read_bytes()
provenance = f"luban {version} ({plat}): built from luban-os/luban by tools/luban_release.sh\n".encode()
# The program is bin/luban-native (luban-init, on Linux, is a copy of it). bin/luban, what a person
# types, is the same program: a link to it, a copy on Windows. It is laid out here and nowhere else;
# the luban image takes its place.
suffix = ".exe" if windows else ""
native, front = f"luban-native{suffix}", f"luban{suffix}"
names = [native] + (["luban-init"] if plat.startswith("linux") else [])

if windows:
    out = outdir / f"{top}.zip"
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for n in names + [front]:
            z.writestr(zipfile.ZipInfo(f"{top}/bin/{n}", (2026, 1, 1, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)
        z.writestr(zipfile.ZipInfo(f"{top}/README.provenance", (2026, 1, 1, 0, 0, 0)), provenance, zipfile.ZIP_DEFLATED)
else:
    out = outdir / f"{top}.tar.gz"
    # gzip's header carries a time; 0, so the same binary gives the same archive.
    entries = [(f"{top}/bin", 0o755, None)] + [(f"{top}/bin/{n}", 0o755, data) for n in names] \
            + [(f"{top}/bin/{front}", 0o777, native), (f"{top}/README.provenance", 0o644, provenance)]
    with open(out, "wb") as raw, gzip.GzipFile(fileobj=raw, mode="wb", mtime=0) as gz, \
            tarfile.open(fileobj=gz, mode="w") as t:
        for name, mode, payload in entries:
            info = tarfile.TarInfo(name)
            info.mode, info.uid, info.gid, info.mtime = mode, 0, 0, 0
            if payload is None:
                info.type = tarfile.DIRTYPE
                t.addfile(info)
            elif isinstance(payload, str):
                info.type, info.linkname = tarfile.SYMTYPE, payload
                t.addfile(info)
            else:
                info.size = len(payload)
                t.addfile(info, io.BytesIO(payload))
print(f"[luban] {out}")
PY
