#!/usr/bin/env bash
# The checkout of luban-os/ohal whose programs a package of luban holds (openhal-terminal, and the providers of processors, graphics cards, displays and sound), at the
# commit luban itself is built with (mcpp.toml):
#   tools/ci/ohal.sh <directory>
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
commit=$(sed -n 's|^openhal\.client .*ohal\.git", rev = "\([0-9a-f]*\)".*|\1|p' "$root/mcpp.toml")
bash "$root/tools/ci/clone.sh" ohal "${commit:?mcpp.toml names no commit of ohal}" "${1:?usage: ohal.sh <directory>}"
