#!/usr/bin/env bash
# The checkout of luban-os/ohal whose programs a package of luban holds (openhal-terminal, and the providers of processors, graphics cards, displays and sound), at the
# commit named here and nowhere else:
#   tools/ci/ohal.sh <directory>
set -euo pipefail
bash "$(dirname "$0")/clone.sh" ohal 91d3229d27fe481ff2f48560d07525ae96985944 "${1:?usage: ohal.sh <directory>}"
