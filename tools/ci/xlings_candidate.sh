#!/usr/bin/env bash
# The xlings Luban is integrated with: the release candidate (artifact xlings-linux-x86_64) of a run of
# xlings' Linux CI -- the run given, else the latest successful one on the branch, else the newest
# that left the candidate. Unpacked under <dir>; XLINGS_BIN, XLINGS_TARBALL and XLINGS_BRANCH go to
# $GITHUB_ENV (GH_TOKEN reads the run).
#
#   tools/ci/xlings_candidate.sh <dir> [branch] [run]
set -euo pipefail
# The branch where none is given, stated here alone: xlings' main, or while Luban needs what that does not
# hold yet, the branch that does.
default_branch=content-engine    # a system changes as one generation (openxlings/xlings#827)
dir=${1:?usage: xlings_candidate.sh <dir> [branch] [run]}
branch=${2:-$default_branch}
run=${3:-}
if [[ -z "$run" ]]; then
    run="$(gh run list -R openxlings/xlings -w xlings-ci-linux.yml -b "$branch" -s success -L 1 --json databaseId -q '.[0].databaseId')"
fi
if [[ -z "$run" ]]; then
    # No successful run yet: the newest run whose release job left the candidate (a later lane
    # may have failed; what is integrated is the build, and the summary says which run it was).
    for r in $(gh run list -R openxlings/xlings -w xlings-ci-linux.yml -b "$branch" -L 10 --json databaseId -q '.[].databaseId'); do
        if gh api "repos/openxlings/xlings/actions/runs/$r/artifacts" -q '.artifacts[].name' | grep -qx xlings-linux-x86_64; then
            run="$r"; echo "::warning::no successful xlings Linux CI run on $branch: run $r's candidate"; break
        fi
    done
fi
[[ -n "$run" ]] || { echo "::error::no xlings Linux CI run on $branch left a candidate"; exit 1; }
gh run download "$run" -R openxlings/xlings -n xlings-linux-x86_64 -D "$dir"
mkdir -p "$dir/x" && tar -xzf "$dir/release.tar.gz" -C "$dir/x"
dir="$(cd "$dir" && pwd)"
bin="$(find "$dir/x" -path '*/bin/xlings' -type f | head -1)"
[[ -x "$bin" ]] || { echo "::error::the candidate has no bin/xlings"; exit 1; }
echo "XLINGS_BIN=$bin" >> "$GITHUB_ENV"
echo "XLINGS_TARBALL=$dir/release.tar.gz" >> "$GITHUB_ENV"
echo "XLINGS_BRANCH=$branch" >> "$GITHUB_ENV"
echo "xlings candidate: run $run of $branch ($("$bin" --version))" >> "$GITHUB_STEP_SUMMARY"
