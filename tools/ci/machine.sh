#!/usr/bin/env bash
# What a machine's Linux starts with where the system outside it is none (modules/machine/src/kit.cppm): the loader of images,
# okrun as xlings.toml names it, from its release; the maker of terminals, from ohal (tools/ci/ohal.sh), each one file for a Linux
# of its processor; and what the Linux that systems are in begins with (tools/ci/linux.sh):
#   tools/ci/machine.sh <out> <processor>...     gives <out>/<processor>/programs/machine
set -euo pipefail
out="${1:?usage: machine.sh <out> <processor>...}"; shift
[ "$#" -gt 0 ] || { echo "usage: machine.sh <out> <processor>..." >&2; exit 2; }
root=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$out"; out=$(cd "$out" && pwd)
command -v qemu-img > /dev/null || { sudo apt-get update; sudo apt-get install -y --no-install-recommends qemu-utils; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
bash "$root/tools/ci/ohal.sh" "$work/ohal"
version=$(sed -n 's/^okrun *= *"\([^"]*\)".*/\1/p' "$root/xlings.toml")
for arch in "$@"; do
  to="$out/$arch/programs/machine"; mkdir -p "$to"
  if [ -n "${UNRELEASED:-}" ]; then    # the family's branch of this name, whose okrun is the one the other programs here are run by (tools.sh)
    python3 "$UNRELEASED" "$GITHUB_HEAD_REF" --okrun "$work/okrun-$arch" "linux-$arch"
    cp "$(find "$work/okrun-$arch" -type f -name okrun -path '*/bin/*' -print -quit)" "$to/okrun"
  else
    curl -fsSL --retry 5 -o "$work/okrun.zip" "https://github.com/openkal-org/openkal-image/releases/download/$version/okrun-$version-linux-$arch.zip"
    unzip -qjo "$work/okrun.zip" '*/bin/okrun' -d "$to"
  fi
  chmod +x "$to/okrun"
  (cd "$work/ohal" && mcpp build -p terminal --target "$arch-linux-musl" --profile dist)
  made=$(find "$work/ohal/target/$arch-linux-musl" -type f -name openhal-terminal -path '*/bin/*' -print -quit)
  [ -n "$made" ] || { echo "::error::the build of openhal-terminal for $arch left no program"; exit 1; }
  cp "$made" "$to/"
  bash "$root/tools/ci/linux.sh" "$to" "$arch"
done
