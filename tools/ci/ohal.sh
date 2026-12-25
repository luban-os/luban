#!/usr/bin/env bash
# The checkout of luban-os/ohal whose programs a package of luban holds (openhal-terminal, the providers of processors and of graphics cards), at the
# commit named here and nowhere else:
#   tools/ci/ohal.sh <directory>
set -euo pipefail
rev=979fcdae34a42dbb13dac337e64d9d2d33e13600
git clone -q https://github.com/luban-os/ohal.git "${1:?usage: ohal.sh <directory>}"
git -C "$1" checkout -q "$rev"
