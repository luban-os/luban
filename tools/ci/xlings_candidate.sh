#!/usr/bin/env bash
# The xlings Luban is integrated with: the release candidate (artifact xlings-linux-x86_64) of a run of
# xlings' Linux CI -- the run given, else the newest one on the branch
# that left the candidate. Unpacked under <dir>; XLINGS_BIN, XLINGS_TARBALL and XLINGS_BRANCH go to
# $GITHUB_ENV (GH_TOKEN reads the run).
#
#   tools/ci/xlings_candidate.sh <dir> [branch] [run]
set -euo pipefail
# The branch where none is given, stated here alone: xlings' main, or while Luban needs what that does not
# hold yet, the branch that does.
default_branch=main
dir=${1:?usage: xlings_candidate.sh <dir> [branch] [run]}
branch=${2:-$default_branch}
run=${3:-}
# The runs of that branch, the newest first; of xlings' own, and not of one with the same name in somebody's copy.
runs() { gh api "repos/openxlings/xlings/actions/workflows/xlings-ci-linux.yml/runs?branch=$branch&per_page=10" -q '.workflow_runs[]|select(.head_repository.full_name=="openxlings/xlings")|.id'; }
if [[ -z "$run" ]]; then
    # What is integrated is the build, whether or not a lane after it has passed: a release may come of a run with one that has not.
    # The newest that passed as a whole may be of a version before the release.
    for r in $(runs); do
        if gh api "repos/openxlings/xlings/actions/runs/$r/artifacts" -q '.artifacts[]|select(.expired|not).name' | grep -qx xlings-linux-x86_64; then run="$r"; break; fi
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
