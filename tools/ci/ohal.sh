#!/usr/bin/env bash
# The checkout of luban-os/ohal whose programs a package of luban holds (openhal-terminal, and the providers of processors, graphics cards, displays and sound), at the
# commit named here and nowhere else:
#   tools/ci/ohal.sh <directory>
set -euo pipefail
bash "$(dirname "$0")/clone.sh" ohal 33988543ad06a9563b7bd9719b73e668bc2a082a "${1:?usage: ohal.sh <directory>}"
