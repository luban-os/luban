#!/usr/bin/env bash
# Builds every package's test programs as ok images for both processors, and the program as it is released:
# tools/ci/images.sh <out> gives <out>/<processor>/<package>-<test>.oke and <out>/<processor>/programs/luban.oke,
# and beside it the mvm.oke a package of luban has with it (tools/ci/mvm.sh).
set -euo pipefail
out="${1:?usage: images.sh <out>}"
for arch in x86_64 aarch64; do
  mcpp test --no-run --workspace --target "$arch-openkal"
  mkdir -p "$out/$arch/programs"
  while IFS= read -r image; do
    case "$image" in
      */luban.oke) ;;
      */bin/luban/*) cp "$image" "$out/$arch/luban-${image##*/}" ;;
      *) cp "$image" "$out/$arch/run-${image##*/}" ;;
    esac
  done < <(find "target/$arch-openkal" -path '*/bin/*.oke')
  mcpp build -p luban --profile dist --target "$arch-openkal"
  cp "$(find "target/$arch-openkal" -path '*/bin/*' -name luban.oke -exec ls -t {} + | head -1)" "$out/$arch/programs/"
  ls -l "$out/$arch" "$out/$arch/programs"
done
bash "$(dirname "$0")/mvm.sh" "$out" x86_64 aarch64
