#!/usr/bin/env bash
# The program `mvm` as an ok image for each processor named, from luban-os/mvm at the commit run/mcpp.toml names
# for luban.mvm, so that it is the one whose files this workspace lays out:
#   tools/ci/mvm.sh <out> <processor>...     gives <out>/<processor>/programs/mvm.oke
set -euo pipefail
out="${1:?usage: mvm.sh <out> <processor>...}"; shift
[ "$#" -gt 0 ] || { echo "usage: mvm.sh <out> <processor>..." >&2; exit 2; }
run=$(cd "$(dirname "$0")/../.." && pwd)
rev=$(sed -n 's/^luban\.mvm *=.*rev *= *"\([0-9a-f]*\)".*/\1/p' "$run/mcpp.toml")
[ -n "$rev" ] || { echo "::error::$run/mcpp.toml names no rev of luban.mvm"; exit 1; }
mkdir -p "$out"; out=$(cd "$out" && pwd)

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git clone -q https://github.com/luban-os/mvm.git "$work/mvm"
git -C "$work/mvm" checkout -q "$rev"
for arch in "$@"; do
  (cd "$work/mvm/apps/mvm" && mcpp build --target "$arch-openkal" --profile dist)
  image=$(find "$work/mvm" -type f -name mvm.oke -path "*/$arch-openkal/*/bin/*" -print -quit)
  [ -n "$image" ] || { echo "::error::the build of mvm for $arch left no image"; exit 1; }
  mkdir -p "$out/$arch/programs"
  cp "$image" "$out/$arch/programs/mvm.oke"
done
