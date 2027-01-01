#!/usr/bin/env bash
# Every case of the workspace, in two halves side by side: most of what a case does is wait for programs it started. Both are runs of one
# group, which `mtest gate` judges together. What failed is said at the end, by each half.
set -uo pipefail
mcpp test --no-run --workspace --target x86_64-openkal || exit 1    # once, before either asks for it
mkdir -p target/mtest; halves=()
for half in 1 2; do
  mtest run --set full --shard "$half/2" --timeout 20m --group "$GITHUB_RUN_ID" --report-json "target/mtest/part-$half.json" --md "target/mtest/part-$half.md" > "target/mtest/part-$half.txt" 2>&1 &
  halves+=("$!")
done
status=0
for half in 1 2; do
  wait "${halves[half - 1]}" || status=1
  cat "target/mtest/part-$half.txt"
done
exit $status
