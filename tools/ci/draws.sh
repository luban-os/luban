#!/usr/bin/env bash
# The cases of luban-os/mvulkan's driver as an ok image, a program that draws, for each processor named:
#   tools/ci/draws.sh <out> <processor>...     gives <out>/<processor>/programs/draws.oke
set -euo pipefail
rev=8329f2803402e1febc9bb212cbe8f0a99e596f77
out="${1:?usage: draws.sh <out> <processor>...}"; shift
mkdir -p "$out"; out=$(cd "$out" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git clone -q https://github.com/luban-os/mvulkan.git "$work/mvulkan"
git -C "$work/mvulkan" checkout -q "$rev"
for arch in "$@"; do
  (cd "$work/mvulkan" && mcpp test --no-run --target "$arch-openkal")
  image=$(find "$work/mvulkan/target/$arch-openkal" -type f -name driver.oke -path '*/bin/*' -print -quit)
  [ -n "$image" ] || { echo "::error::the build of mvulkan for $arch left no image"; exit 1; }
  mkdir -p "$out/$arch/programs"
  cp "$image" "$out/$arch/programs/draws.oke"
done
