#!/usr/bin/env bash
# The checkout of luban-os/ohal whose programs a package of luban holds (openhal-terminal, and the providers of processors, graphics cards, displays and sound), at the
# commit named here and nowhere else:
#   tools/ci/ohal.sh <directory>
set -euo pipefail
bash "$(dirname "$0")/clone.sh" ohal 1cbec77ed4ed829a94c4dfee1b8945341ffb7e0f "${1:?usage: ohal.sh <directory>}"
