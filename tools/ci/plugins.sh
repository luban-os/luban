#!/usr/bin/env bash
# The plugins luban comes with, each one file for a processor, the same on every system, at the commit mcpp.toml names for what this
# workspace links of the same repository:
#   xfs-data      makes one of two versions of a JSON or TOML file, or of a list of packages, by what they say (luban-os/xfs)
#   oanet-files   a criterion: whether files are there and are what is said (luban-os/oanet)
#   tools/ci/plugins.sh <directory> <processor>    gives <directory>/plugins/<interface>/<name>.okso, where luban-service.oke of
#   that directory finds them, and in <directory>/licenses/ those of what is linked into them
set -euo pipefail
usage="usage: plugins.sh <directory> <processor>"
out="${1:?$usage}"; arch="${2:?$usage}"
root=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$out"; out=$(cd "$out" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

plugin() {    # the repository, the key of mcpp.toml that names its commit, the directory there, the plugin, its interface
  local rev
  rev=$(sed -n "s/^$2 *=.*rev *= *\"\\([0-9a-f]*\\)\".*/\\1/p" "$root/mcpp.toml")
  [ -n "$rev" ] || { echo "::error::$root/mcpp.toml names no rev of $1"; exit 1; }
  git clone -q "https://github.com/luban-os/$1.git" "$work/$1"
  git -C "$work/$1" checkout -q "$rev"
  (cd "$work/$1/$3" && mcpp build --target "$arch-openkal" --profile dist)
  mkdir -p "$out/plugins/$5"
  cp "$(find "$work/$1/$3/target/$arch-openkal" -name "lib$4.okso" | head -1)" "$out/plugins/$5/$4.okso"
  python3 -I "$root/tools/ci/licenses.py" "$out/licenses" "$work/$1/$3/mcpp.lock"
}
plugin xfs   'luban\.xfs'   plugins/data  xfs-data    luban.xfs.merging.Merging
plugin oanet 'luban\.oanet' plugins/files oanet-files openanet.Criterion
