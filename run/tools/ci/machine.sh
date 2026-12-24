#!/usr/bin/env bash
# What a machine's Linux starts with where the system outside it is none (run/guard/src/kit.cppm): the loader of images,
# as openkal-image releases it, and the maker of terminals, from ohal at the commit luban's manifests name. Each is one
# file for a Linux of its processor:
#   tools/ci/machine.sh <out> <processor>...     gives <out>/<processor>/programs/machine/{okrun,openhal-terminal}
set -euo pipefail
out="${1:?usage: machine.sh <out> <processor>...}"; shift
[ "$#" -gt 0 ] || { echo "usage: machine.sh <out> <processor>..." >&2; exit 2; }
run=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$out"; out=$(cd "$out" && pwd)
okrun=$(sed -n 's/^ *"okrun": *"\([^"]*\)".*/\1/p' "$run/.xlings.json")

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git clone -q https://github.com/luban-os/ohal.git "$work/ohal"
git -C "$work/ohal" checkout -q "$(sed -n 's/^openhal\.host *=.*rev *= *"\([0-9a-f]*\)".*/\1/p' "$run/../os/service/mcpp.toml")"
mcpp index update
releases=openkal-org/openkal-image
gh release view "$okrun" -R "$releases" --json assets --jq '.assets[]|"\(.digest|ltrimstr("sha256:"))  \(.name)"' > "$work/digests"
for arch in "$@"; do
  to="$out/$arch/programs/machine"; mkdir -p "$to"
  file="okrun-$okrun-linux-$arch.zip"
  gh release download "$okrun" -R "$releases" -p "$file" -D "$work"
  (cd "$work" && grep "  $file\$" digests | sha256sum -c --quiet -)
  unzip -qjo "$work/$file" '*/bin/okrun' -d "$to"
  (cd "$work/ohal" && mcpp build -p terminal --target "$arch-linux-musl" --profile dist)
  made=$(find "$work/ohal/target/$arch-linux-musl" -type f -name openhal-terminal -path '*/bin/*' -print -quit)
  [ -n "$made" ] || { echo "::error::the build of openhal-terminal for $arch left no program"; exit 1; }
  cp "$made" "$to/"
done
