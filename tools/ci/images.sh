#!/usr/bin/env bash
# Builds every package's test programs as ok images for each processor named, and the programs as they are released:
# tools/ci/images.sh <out> <processor>... gives <out>/<processor>/<package>-<test>.oke and in <out>/<processor>/programs/ luban.oke,
# luban-init.oke, luban-service.oke, luban-agent.oke, luban-aflow.oke, okplug.oke, which has a plugin in a program of its own, and the plugins luban
# comes with (tools/ci/plugins.sh), the mvm.oke and osal.oke a package of luban has with them (tools/ci/programs.sh),
# what a machine starts with (tools/ci/machine.sh), and draws.oke and letter.oke, what a run's graphics card (tools/ci/draws.sh) and
# windows are tried with. <out>/okld/ has the tool mcpp built for them, of the version of the platform, which puts them into one file
# (tools/ci/bundle.sh).
set -euo pipefail
usage="usage: images.sh <out> <processor>..."
out="${1:?$usage}"; shift
[ "$#" -gt 0 ] || { echo "$usage" >&2; exit 2; }
newest() { find "target/$1-openkal" -path '*/bin/*' -name "$2" -exec ls -t {} + | head -1; }
for arch in "$@"; do
  mcpp test --no-run --workspace --target "$arch-openkal"
  mkdir -p "$out/$arch/programs"
  while IFS= read -r image; do
    package=$(basename "$(dirname "$image")")
    cp "$image" "$out/$arch/$package-${image##*/}"
  done < <(find "target/$arch-openkal" -path '*/bin/*.oke' ! -name 'luban*.oke' ! -name okplug.oke)
  for package in cli init service agent aflow; do mcpp build -p "$package" --profile dist --target "$arch-openkal"; done
  for program in luban luban-init luban-service luban-agent luban-aflow okplug; do cp "$(newest "$arch" "$program.oke")" "$out/$arch/programs/"; done
  bash "$(dirname "$0")/plugins.sh" "$out/$arch/programs" "$arch"
  ls -l "$out/$arch" "$out/$arch/programs"
done
# It is started elsewhere, where the C library it was linked with is not: that goes with it, and its loader.
okld=$(ls -t "${MCPP_HOME:-$HOME/.mcpp}"/build-cache/v1/tool/mcpplibs/openkal-tools@*/*/bin/okld | head -1)
mkdir -p "$out/okld"; cp "$okld" "$out/okld/okld"
LD_TRACE_LOADED_OBJECTS=1 "$okld" | grep -oE '/[^ )]+' | sort -u | while IFS= read -r file; do cp -L "$file" "$out/okld/"; done
# The licences of what is linked into them, which a package holds; programs.sh adds those of its own.
for arch in "$@"; do python3 -I "$(dirname "$0")/licenses.py" "$out/$arch/programs/licenses" mcpp.lock; done
bash "$(dirname "$0")/programs.sh" "$out" mvm,osal,letter "$@"
bash "$(dirname "$0")/machine.sh" "$out" "$@"
# A card is tried where there is one in software (x86_64).
for arch in "$@"; do if [ "$arch" = x86_64 ]; then bash "$(dirname "$0")/draws.sh" "$out" "$arch"; fi; done
