#!/usr/bin/env bash
# The checkout of luban-os/ohal whose programs a package of luban holds (openhal-terminal, and the providers of processors, graphics cards, displays and sound), at the
# commit named here and nowhere else:
#   tools/ci/ohal.sh <directory>
set -euo pipefail
rev=748c1f0b8059da4514cc81cf2d3b25d980de57a9
git clone -q https://github.com/luban-os/ohal.git "${1:?usage: ohal.sh <directory>}"
git -C "$1" checkout -q "$rev"
