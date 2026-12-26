#!/usr/bin/env bash
# Builds every package's test programs as ok images for both processors, and the programs as they are released:
# tools/ci/images.sh <out> gives <out>/<processor>/<package>-<test>.oke and in <out>/<processor>/programs/ luban.oke,
# luban-init.oke, luban-service.oke, luban-agent.oke, the mvm.oke and osal.oke a package of luban has with them (tools/ci/programs.sh),
# what a machine starts with (tools/ci/machine.sh), and draws.oke and letter.oke, what a run's graphics card (tools/ci/draws.sh) and
# windows are tried with.
set -euo pipefail
out="${1:?usage: images.sh <out>}"
newest() { find "target/$1-openkal" -path '*/bin/*' -name "$2" -exec ls -t {} + | head -1; }
for arch in x86_64 aarch64; do
  mcpp test --no-run --workspace --target "$arch-openkal"
  mkdir -p "$out/$arch/programs"
  while IFS= read -r image; do
    package=$(basename "$(dirname "$image")")
    cp "$image" "$out/$arch/$package-${image##*/}"
  done < <(find "target/$arch-openkal" -path '*/bin/*.oke' ! -name 'luban*.oke')
  for package in cli init service agent; do mcpp build -p "$package" --profile dist --target "$arch-openkal"; done
  for program in luban luban-init luban-service luban-agent; do cp "$(newest "$arch" "$program.oke")" "$out/$arch/programs/"; done
  ls -l "$out/$arch" "$out/$arch/programs"
done
# The licences of what is linked into them, which a package holds; programs.sh adds those of its own.
for arch in x86_64 aarch64; do python3 -I "$(dirname "$0")/licenses.py" "$out/$arch/programs/licenses" mcpp.lock; done
bash "$(dirname "$0")/programs.sh" "$out" mvm,osal,letter x86_64 aarch64
bash "$(dirname "$0")/machine.sh" "$out" x86_64 aarch64
bash "$(dirname "$0")/draws.sh" "$out" x86_64
