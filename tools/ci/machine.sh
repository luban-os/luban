#!/usr/bin/env bash
# What a machine's Linux starts with where the system outside it is none (modules/machine/src/kit.cppm): the loader of images
# (tools/ci/okrun.sh), and the maker of terminals, from ohal (tools/ci/ohal.sh), each one file for a Linux of its
# processor; and what the Linux that systems are in begins with (tools/ci/linux.sh):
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
bash "$root/tools/ci/okrun.sh" "$work/loaders" "$@"
for arch in "$@"; do
  to="$out/$arch/programs/machine"; mkdir -p "$to"
  cp "$work/loaders/$arch/okrun" "$to/"
  (cd "$work/ohal" && mcpp build -p terminal --target "$arch-linux-musl" --profile dist)
  made=$(find "$work/ohal/target/$arch-linux-musl" -type f -name openhal-terminal -path '*/bin/*' -print -quit)
  [ -n "$made" ] || { echo "::error::the build of openhal-terminal for $arch left no program"; exit 1; }
  cp "$made" "$to/"
  bash "$root/tools/ci/linux.sh" "$to" "$arch"
done
