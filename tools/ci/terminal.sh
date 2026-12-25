#!/usr/bin/env bash
# The maker of terminals, for a run that goes on by itself: `openhal-terminal`, a program that needs no other, from ohal
# (tools/ci/ohal.sh), cloned to <directory>. It is found on the path of what comes next.
#
#   tools/ci/terminal.sh <directory>
set -euo pipefail
ohal=${1:?usage: terminal.sh <directory>}
bash "$(dirname "$0")/ohal.sh" "$ohal"
# Its packages are named by base alone, and mcpp fetches an index only for a package that names one itself.
mcpp index update
(cd "$ohal" && mcpp build -p terminal --target x86_64-linux-musl --profile dist)
made=$(find "$ohal/target" -type f -name openhal-terminal -path '*musl*/bin/*' -print -quit)
[ -n "$made" ] || { echo "::error::no openhal-terminal beneath $ohal/target"; exit 1; }
dirname "$made" >> "$GITHUB_PATH"
