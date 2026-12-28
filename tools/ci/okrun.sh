#!/usr/bin/env bash
# The loader of images for a Linux that is a machine's first program, over openkal and openkal-linux as this round's branch has them:
# what tells all on a network that somebody is there, and what commits the names a directory holds, are not released yet. Once they
# are, xlings.toml names the loader and this file goes.
#   tools/ci/okrun.sh <out> <processor>...     gives <out>/<processor>/okrun
set -euo pipefail
out="${1:?usage: okrun.sh <out> <processor>...}"; shift
[ "$#" -gt 0 ] || { echo "usage: okrun.sh <out> <processor>..." >&2; exit 2; }
branch=agent-native
mkdir -p "$out"; out=$(cd "$out" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mcpp index update
for part in openkal openkal-linux openkal-image; do git clone -q --depth 1 --branch "$branch" "https://github.com/openkal-org/$part.git" "$work/$part"; done
mv "$work/openkal-image" "$work/image"
# Its own workspace pins the tools it is built with, which the platform names in the version before.
rm "$work/image/mcpp.toml"
sed -i "s|^openkal     = .*|openkal     = { path = \"$work/openkal\", override = true }|; s|^openkal-linux = .*|openkal-linux = { path = \"$work/openkal-linux\", override = true }|" "$work/image/tools/mcpp.toml"
sed -i "s|^openkal = .*|openkal = { path = \"$work/openkal\" }|" "$work/image/run/mcpp.toml" "$work/openkal-linux/mcpp.toml"
for arch in "$@"; do
  (cd "$work/image/tools" && mcpp pack okrun --target "$arch-linux-musl" --mode static --platform openkal-platform@0.34.1 --no-strip --pkg-format zip -o okrun.zip)
  mkdir -p "$out/$arch"
  unzip -qjo "$work/image/tools/target/dist/okrun.zip" '*/bin/okrun' -d "$out/$arch"
  rm "$work/image/tools/target/dist/okrun.zip"
  chmod +x "$out/$arch/okrun"
done
