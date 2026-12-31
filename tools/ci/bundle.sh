#!/usr/bin/env bash
# What of luban is the same on every system, for all the processors named: one file with its programs, and one of each plugin it comes
# with (openkal-image, docs/okb.md).
#
#   tools/ci/bundle.sh <out-dir> <images> <processor>...
#
# <images>/<processor>/programs/ is what tools/ci/images.sh made. Gives <out-dir>/luban.okb, which is started as any of its programs by
# that one's name (luban, luban-init, luban-service, luban-agent, luban-aflow, okplug, mvm, osal), <out-dir>/plugins/<interface>/<name>.okb, and
# <out-dir>/licenses/. <images>/okld/ has what does it, which came with them.
set -euo pipefail
usage="usage: bundle.sh <out-dir> <images> <processor>..."
out=${1:?$usage}; images=${2:?$usage}; shift 2
[[ $# -gt 0 ]] || { echo "$usage" >&2; exit 2; }
root=$(cd "$(dirname "$0")/../.." && pwd)
version=$(sed -n 's/.*kVersion = "\([^"]*\)".*/\1/p' "$root/modules/home/src/version.cppm")
rm -rf "$out"; mkdir -p "$out/licenses"
chmod +x "$images"/okld/*    # what carried it here keeps no permissions
okld() { "$images"/okld/ld-linux-*.so.* --library-path "$images/okld" "$images/okld/okld" "$@"; }

programs=()
for arch in "$@"; do
  for program in luban luban-init luban-service luban-agent luban-aflow okplug mvm osal; do programs+=("$images/$arch/programs/$program.oke"); done
  cp -R "$images/$arch/programs/licenses/." "$out/licenses/"
done
okld bundle "$out/luban.okb" --name luban --version "$version" --entry luban.oke "${programs[@]}"
okld bundle check "$out/luban.okb"

while IFS= read -r plugin; do
  each=(); for arch in "$@"; do each+=("$images/$arch/programs/$plugin"); done
  file=$(basename "$plugin" .okso)
  mkdir -p "$out/$(dirname "$plugin")"
  okld bundle "$out/${plugin%.okso}.okb" --name "$file" --entry "$file.okso" "${each[@]}"
done < <(cd "$images/$1/programs" && find plugins -name '*.okso' | sort)
find "$out" -type f ! -path '*/licenses/*' -exec ls -l {} +
