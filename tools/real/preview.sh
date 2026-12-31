#!/usr/bin/env bash
# A preview released from a pull request's own run, where the hosted Macs are waited for in vain: a draft, which a person publishes.
#
#   tools/real/preview.sh <run of ci.yml> <ssh destination of a Mac> [<archive of the last release>]
#
# Every job of the run that is not macOS' has to be green, and macOS is tried on the Mac (mac.sh). A release that is no preview goes by its
# tag (release.yml). The tag is made of the commit the run tested, once the draft is published.
set -euo pipefail
run=${1:?usage: tools/real/preview.sh <run> <ssh destination> [<archive of the last release>]}
to=${2:?usage: tools/real/preview.sh <run> <ssh destination> [<archive of the last release>]}
here=$(cd "$(dirname "$0")" && pwd); repo=luban-os/luban
version=$(sed -n 's/.*kVersion = "\([^"]*\)".*/\1/p' "$here/../../modules/home/src/version.cppm")
of=$(gh run view "$run" -R $repo --json headSha,jobs)
commit=$(jq -r .headSha <<< "$of")
[[ "$(git -C "$here" rev-parse HEAD)" == "$commit" ]] || { echo "the run tested $commit, and this tree is another" >&2; exit 1; }
red=$(jq -r '.jobs[] | select((.name | test("macos") | not) and (.conclusion | IN("success", "skipped") | not)) | "\(.name): \(.conclusion // .status)"' <<< "$of")
[[ -z "$red" ]] || { printf 'not green:\n%s\n' "$red" >&2; exit 1; }
jq -e '.jobs[] | select(.name == "package (macos-aarch64)" and .conclusion == "success")' <<< "$of" > /dev/null || { echo "the run made no package for macOS" >&2; exit 1; }

at=$(mktemp -d); trap 'rm -rf "$at"' EXIT
gh run download "$run" -R $repo -D "$at" -p 'luban-package-*' -p 'luban-parts-*' -p run-images-aarch64
bash "$here/mac.sh" "$to" "$at" "${3:-}"
mkdir "$at/release"; find "$at"/luban-package-* "$at"/luban-parts-* -type f -exec cp {} "$at/release/" \;
bash "$here/../ci/release.sh" "$at/release" "v$version"
cd "$at/release"
gh release create "v$version" -R $repo --target "$commit" --draft --prerelease --title "Luban OS $version" --notes-file notes.md luban-* openhal-* SHA256SUMS
