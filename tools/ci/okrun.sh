#!/usr/bin/env bash
# The loader of images for a Linux that is a machine's first program, from openkal-image's branch: what it mounts a disk by, and how
# the names of hosts are found there, are not released yet. Once they are, .xlings.json names it and this file goes.
#   tools/ci/okrun.sh <out> <processor>...     gives <out>/<processor>/okrun
set -euo pipefail
out="${1:?usage: okrun.sh <out> <processor>...}"; shift
[ "$#" -gt 0 ] || { echo "usage: okrun.sh <out> <processor>..." >&2; exit 2; }
branch=layers-complete
mkdir -p "$out"; out=$(cd "$out" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mcpp index update
# What the branches of that name hold and the index does not list yet.
curl -fsSL --retry 5 -o "$work/unreleased.py" "https://raw.githubusercontent.com/openkal-org/openkal/$branch/tools/unreleased.py"
python3 -I "$work/unreleased.py" "$branch"
git clone -q --depth 1 --branch "$branch" https://github.com/openkal-org/openkal-image.git "$work/image"
# Its own workspace pins the tools it is built with, which the platform names in the version before.
rm "$work/image/mcpp.toml"
for arch in "$@"; do
  (cd "$work/image/tools" && mcpp pack okrun --target "$arch-linux-musl" --mode static --platform openkal-platform@0.33.14 --no-strip --pkg-format zip -o okrun.zip)
  mkdir -p "$out/$arch"
  unzip -qjo "$work/image/tools/target/dist/okrun.zip" '*/bin/okrun' -d "$out/$arch"
  rm "$work/image/tools/target/dist/okrun.zip"
  chmod +x "$out/$arch/okrun"
done
