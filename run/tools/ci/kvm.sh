#!/usr/bin/env bash
# What the cases of a run in a machine need, on a Linux runner with /dev/kvm: a Linux, from xlings; `mvm` at the
# commit the run's manifest names, as an image; the processors' provider and the maker of terminals, the latter a
# program that needs no other, from ohal at the commit luban's manifests name; and the loader tools.sh installed,
# which is the machine's first program. Says where each is in GITHUB_ENV.
set -euo pipefail
work="$(mktemp -d)"
kernel=6.12.112-r3

bash tools/ci/mvm.sh "$work/images" x86_64

git clone -q https://github.com/luban-os/ohal.git "$work/ohal"
git -C "$work/ohal" checkout -q "$(sed -n 's/^openhal\.host *=.*rev *= *"\([0-9a-f]*\)".*/\1/p' ../os/service/mcpp.toml)"
(cd "$work/ohal" && mcpp build -p cpu-kvm --profile dist)
(cd "$work/ohal" && mcpp build -p terminal --target x86_64-linux-musl --profile dist)

xlings install -y "linux-kernel-virt@$kernel"

# The program itself, not the entry on PATH that starts it.
if [ -n "${UNRELEASED:-}" ]; then
  okrun="$PWD/.cache/okrun"
else
  okrun="$HOME/.xlings/data/xpkgs/xim-x-okrun/$(sed -n 's/^ *"okrun": *"\([^"]*\)".*/\1/p' .xlings.json)"
fi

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
  echo "LUBAN_PROVIDER=$(found provider "$work/ohal/target" -type f -name openhal-cpu-kvm -path '*/bin/*')"
  echo "LUBAN_TERMINAL=$terminal"
  echo "RUN_TEST_LOADER=$(found okrun "$okrun" -type f -path '*/bin/okrun')"
  echo "LUBAN_E2E_MACHINE=1"
  echo "MTEST_HOST=linux-kvm"
} >> "$GITHUB_ENV"
# A terminal for a run that goes on by itself is made on this system by the same program.
dirname "$terminal" >> "$GITHUB_PATH"
