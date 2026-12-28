#!/usr/bin/env bash
# What the cases of a run in a machine need, on a Linux runner with /dev/kvm: a Linux, from xlings; `mvm` at the
# commit mcpp.toml names, as an image; the processors' provider and the maker of terminals, from ohal
# (terminal.sh); the loader, which is the machine's first program (okrun.sh); and what a Linux with a disk of its own begins with
# (linux.sh). Says where each is in GITHUB_ENV.
set -euo pipefail
work="$(mktemp -d)"
kernel=6.12.112-r3

bash tools/ci/programs.sh "$work/images" mvm x86_64

bash tools/ci/terminal.sh "$work/ohal"
(cd "$work/ohal" && mcpp build -p cpu --profile dist)

xlings install -y "linux-kernel-virt@$kernel"

command -v qemu-img > /dev/null || { sudo apt-get update; sudo apt-get install -y --no-install-recommends qemu-utils; }
bash tools/ci/linux.sh "$work/begins" x86_64

bash tools/ci/okrun.sh "$work/loaders" x86_64

found() {   # what, directory, find's expression
  local file
  file=$(find "$2" "${@:3}" -print -quit)
  [ -n "$file" ] || { echo "::error::no $1 beneath $2"; exit 1; }
  echo "$file"
}
terminal=$(found "maker of terminals" "$work/ohal/target" -type f -name openhal-terminal -path '*musl*/bin/*')
{
  echo "LUBAN_KERNEL=$(found kernel "$HOME/.xlings/data/xpkgs/xim-x-linux-kernel-virt/$kernel" -type f -name vmlinuz)"
  echo "LUBAN_MVM=$work/images/x86_64/programs/mvm.oke"
  echo "LUBAN_PROVIDER=$(found provider "$work/ohal/target" -type f -name openhal-cpu -path '*/bin/*')"
  echo "LUBAN_TERMINAL=$terminal"
  echo "LUBAN_MACHINE=$work/begins"
  echo "RUN_TEST_LOADER=$work/loaders/x86_64/okrun"
  echo "LUBAN_LOADER=$work/loaders/x86_64/okrun"
  echo "LUBAN_E2E_MACHINE=1"
  echo "MTEST_HOST=linux-kvm"
} >> "$GITHUB_ENV"
