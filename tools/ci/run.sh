#!/usr/bin/env bash
# Runs every test image of a directory with okrun: tools/ci/run.sh <directory> <file>. What they say of their cases is in the file as well.
# One that fails does not keep the others from running. The programs beside them (programs/) are the ones the tests start.
set -uo pipefail
MCPP_BIN_LUBAN="$(cd "${1:?usage: run.sh <directory> <file>}" && pwd)/programs/luban.oke"; export MCPP_BIN_LUBAN
export LUBAN_E2E_PLUGINS=1    # they are beside it, and no case of theirs is left out
# What carried them here keeps no permissions, and a program may start an image by its name.
find "$1" -name '*.oke' -exec chmod +x {} +
status=0; ran=0
for image in "$1"/*.oke; do
  [ -f "$image" ] || continue
  echo "== $(basename "$image")"; ran=$((ran + 1))
  okrun "$image" 2>&1 | tee -a "${2:?usage: run.sh <directory> <file>}" || { echo "::error::$(basename "$image") failed on $(uname -sm)"; status=1; }
done
[ "$ran" -gt 0 ] || { echo "::error::no image in $1"; exit 1; }
exit $status
