#!/usr/bin/env bash
# The checkout of luban-os/ohal whose programs a package of luban holds (openhal-terminal, a processors' provider), at the
# commit named here and nowhere else:
#   tools/ci/ohal.sh <directory>
set -euo pipefail
rev=5c6843a16c66de1d9ab3c5ffd8e9d32dd28f529c
git clone -q https://github.com/luban-os/ohal.git "${1:?usage: ohal.sh <directory>}"
git -C "$1" checkout -q "$rev"
