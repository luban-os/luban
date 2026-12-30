#!/usr/bin/env bash
# The maker of terminals, for a run that goes on by itself: `openhal-terminal`, a program that needs no other, from ohal
# (tools/ci/ohal.sh), cloned to <directory>. It is found on the path of what comes next.
#
#   tools/ci/terminal.sh <directory>
set -euo pipefail
ohal=${1:?usage: terminal.sh <directory>}
bash "$(dirname "$0")/ohal.sh" "$ohal"
# Its packages are named by base alone, and mcpp fetches an index only for a package that names one itself.
[ -n "${INDEX_IS_KEPT:-}" ] || mcpp index update
# On a Linux it is of no C library of the system's.
target=; [ "$(uname -s)" != Linux ] || target=$(uname -m)-linux-musl
(cd "$ohal" && mcpp build -p terminal ${target:+--target "$target"} --profile dist)
made=$(find "$ohal/target/$target" -type f \( -name openhal-terminal -o -name openhal-terminal.exe \) -path '*/bin/*' | head -n 1)
[ -n "$made" ] || { echo "::error::no openhal-terminal beneath $ohal/target"; exit 1; }
at=$(dirname "$made"); if command -v cygpath > /dev/null; then at=$(cygpath -w "$at"); fi
echo "$at" >> "$GITHUB_PATH"
