#!/usr/bin/env bash
# What a release is made of, from the packages its CI built and tested:
#   tools/ci/release.sh <directory of the archives> <tag>
# leaves in that directory SHA256SUMS and notes.md, the section of the version in CHANGELOG.md. It fails where the tag says
# another version than the source, a platform is missing, the changes say nothing of it, or it has a build of xlings that is not
# released. Nothing is published here.
set -euo pipefail
in=${1:?usage: release.sh <directory of the archives> <tag>}
tag=${2:?usage: release.sh <directory of the archives> <tag>}
root=$(cd "$(dirname "$0")/../.." && pwd)
fail() { echo "::error::$*" >&2; exit 1; }

version=$(sed -n 's/.*kVersion = "\([^"]*\)".*/\1/p' "$root/modules/home/src/version.cppm")
[[ "$tag" == "v$version" ]] || fail "the tag is $tag, and the source says $version (modules/home/src/version.cppm)"
awk -v version="$version" '/^## /{on = $2 == version; next} on' "$root/CHANGELOG.md" | sed '/./,$!d' > "$in/notes.md"
[[ -s "$in/notes.md" ]] || fail "CHANGELOG.md has nothing on $version"
grep -Eq '^xlings_sum=[0-9a-f]{64}$' "$root/tools/ci/linux.sh" || fail "the xlings in luban-machine is no release (xlings_sum in tools/ci/linux.sh)"

cd "$in"
archives=("luban-$version.tar.gz")
for platform in linux-x86_64.tar.gz linux-aarch64.tar.gz macosx-arm64.tar.gz windows-x86_64.zip; do
  [[ -f "luban-$version-$platform" ]] || fail "there is no luban-$version-$platform"
  archives+=("luban-$version-$platform")
done
# The same in parts, for an index of packages.
for platform in linux-x86_64.tar.gz linux-aarch64.tar.gz macosx-arm64.tar.gz windows-x86_64.zip; do archives+=("openhal-$version-$platform"); done
for of in linux-x86_64 linux-aarch64 other-aarch64 other-x86_64; do archives+=("luban-machine-$version-$of.tar.gz"); done
for one in "${archives[@]}"; do [[ -f "$one" ]] || fail "there is no $one"; done
for one in *; do [[ " ${archives[*]} notes.md SHA256SUMS " == *" $one "* ]] || fail "$one is no part of a release"; done
sha256sum "${archives[@]}" | tee SHA256SUMS
