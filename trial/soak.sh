#!/usr/bin/env bash
# trial/soak.sh <seconds> <at once> <processor>: the cases of CASE again and again; those that failed, with all they said
set +e; set -f
MCPP_BIN_LUBAN="$PWD/out/$3/programs/luban.oke"; [ "$RUNNER_OS" != Windows ] || MCPP_BIN_LUBAN=$(cygpath -m "$MCPP_BIN_LUBAN"); export MCPP_BIN_LUBAN LUBAN_E2E_PLUGINS=1
find out -name '*.oke' -exec chmod +x {} +
end=$((SECONDS + $1)); mkdir -p said
one() { local i=$1 r=0; while [ $SECONDS -lt $end ]; do r=$((r + 1)); okrun out/$3/cli-e2e.oke "$CASE" > said/$i.$r 2>&1; s=$?; echo "$i.$r: $s $(grep -a 'passed,' said/$i.$r | tail -1)" >> count; [ $s = 0 ] && rm said/$i.$r; done; }
for i in $(seq $2); do one $i x $3 & done; wait
wc -l < count; grep -v ': 0 ' count | head -20; [ "$CASE" != '*' ] || cat count
for f in $(ls said | head -8); do echo "== $f"; grep -aE '^  FAIL' -A40 said/$f | grep -avE '^  ok' | head -90; done
[ -z "$(ls said)" ]
