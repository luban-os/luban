#!/usr/bin/env bash
# The programs luban's package has beside its own that are the same on every system, as ok images for each processor named, each at
# the commit mcpp.toml names for a module of the same repository, so that what this workspace links is what it starts:
#   mvm    a machine's program (luban-os/mvm)
#   osal   a program's windows upon a person's desktop (luban-os/osal)
#   letter a program with windows, which a run's are tried with (of the same)
#   tools/ci/programs.sh <out> <program>[,<program>] <processor>...    gives <out>/<processor>/programs/<program>.oke, and in
#   licenses/ beside them those of what is linked into them
set -euo pipefail
usage="usage: programs.sh <out> <program>[,<program>] <processor>..."
out="${1:?$usage}"; programs="${2:?$usage}"; shift 2
[ "$#" -gt 0 ] || { echo "$usage" >&2; exit 2; }
root=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$out"; out=$(cd "$out" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

for program in ${programs//,/ }; do
  case "$program" in
    mvm)         of=mvm pinned='luban\.mvm' ;;
    osal|letter) of=osal pinned='osal\.server' ;;
    *) echo "programs.sh: no program $program" >&2; exit 2 ;;
  esac
  rev=$(sed -n "s/^$pinned *=.*rev *= *\"\\([0-9a-f]*\\)\".*/\\1/p" "$root/mcpp.toml")
  [ -n "$rev" ] || { echo "::error::$root/mcpp.toml names no rev of $program"; exit 1; }
  if [ ! -d "$work/$of" ]; then
    git clone -q "https://github.com/luban-os/$of.git" "$work/$of"
    git -C "$work/$of" checkout -q "$rev"
  fi
  for arch in "$@"; do
    (cd "$work/$of/apps/$program" && mcpp build --target "$arch-openkal" --profile dist)
    image=$(find "$work/$of" -type f -name "$program.oke" -path "*/$arch-openkal/*/bin/*" -print -quit)
    [ -n "$image" ] || { echo "::error::the build of $program for $arch left no image"; exit 1; }
    mkdir -p "$out/$arch/programs"
    cp "$image" "$out/$arch/programs/$program.oke"
    python3 -I "$root/tools/ci/licenses.py" "$out/$arch/programs/licenses" "$work/$of/mcpp.lock"
  done
done
