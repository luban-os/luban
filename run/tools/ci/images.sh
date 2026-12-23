#!/usr/bin/env bash
# Builds the program and every package's test programs as ok images for both processors: tools/ci/images.sh <out>
# gives <out>/<processor>/<test>.oke and <out>/<processor>/programs/luban.oke.
set -euo pipefail
out="${1:?usage: images.sh <out>}"
for arch in x86_64 aarch64; do
  mcpp test --no-run --workspace --target "$arch-openkal"
  mkdir -p "$out/$arch/programs"
  while IFS= read -r image; do
    case "${image##*/}" in
      luban.oke) cp "$image" "$out/$arch/programs/" ;;
      *) cp "$image" "$out/$arch/" ;;
    esac
  done < <(find "target/$arch-openkal" -path '*/bin/*.oke')
  ls -l "$out/$arch" "$out/$arch/programs"
done
