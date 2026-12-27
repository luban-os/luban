#!/usr/bin/env bash
# Another repository of luban-os at one commit, to be built with the mcpp of this one: its own xlings.toml names tools for those who
# work in it, and xlings would ask for them to be installed there.
#   tools/ci/clone.sh <repository> <commit> <directory>
set -euo pipefail
usage="usage: clone.sh <repository> <commit> <directory>"
repository=${1:?$usage} commit=${2:?$usage} directory=${3:?$usage}
git clone -q "https://github.com/luban-os/$repository.git" "$directory"
git -C "$directory" checkout -q "$commit"
rm -f "$directory/xlings.toml"
