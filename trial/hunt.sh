#!/usr/bin/env bash
# trial/hunt.sh <seconds>: one case again and again, as many at once as there are processors; what stands still is looked at
set +e
MCPP_BIN_LUBAN="$PWD/out/aarch64/programs/luban.oke"; export MCPP_BIN_LUBAN
find out -name '*.oke' -exec chmod +x {} +
end=$((SECONDS + $1)); mkdir -p said; okrun=$(command -v okrun)
export RUN_TEST_LOADER=$okrun
okrun out/aarch64/cli-e2e.oke "$CASE" || exit 1
one() { local i=$1 r=0; while [ $SECONDS -lt $end ] && [ "$(ls said | wc -l)" -lt 20 ]; do r=$((r + 1)); okrun out/aarch64/cli-e2e.oke "$CASE" > said/$i.$r 2>&1 && rm said/$i.$r; echo . >> count; done; }
for i in $(seq $2); do one $i & done
looked=0
while [ $SECONDS -lt $end ]; do
  sleep 5
  for p in $(pgrep -f 'luban.oke.*run .*--as' ; pgrep -f '__supervise'); do
    age=$(ps -o etimes= -p $p 2>/dev/null | tr -d ' '); [ "${age:-0}" -ge 14 ] && [ "$age" -lt 20 ] || continue
    [ $looked -lt 3 ] || continue; looked=$((looked + 1))
    echo "################ $p stands still for $age s: $(tr '\0' ' ' < /proc/$p/cmdline | cut -c1-300)"
    home=$(tr '\0' '\n' < /proc/$p/environ | sed -n 's/^LUBAN_HOME=//p'); echo "home $home"
    for q in $(grep -lz "LUBAN_HOME=$home" /proc/[0-9]*/environ 2>/dev/null | cut -d/ -f3); do
      echo "== $q (parent $(awk '{print $4}' /proc/$q/stat 2>/dev/null), $(ps -o etimes= -p $q) s): $(tr '\0' ' ' < /proc/$q/cmdline | cut -c1-200)"
      for t in /proc/$q/task/*; do echo "   $(basename $t) $(cat $t/comm) $(sudo cat $t/wchan) syscall $(sudo cat $t/syscall)"; done
      ls -l /proc/$q/fd 2>/dev/null | awk '{print $9, $10, $11}' | grep -v '^ ' | tr '\n' ';' | cut -c1-900; echo
    done
    ls -laR $home/bus | head -30; find $home/runs -name 'run.json' -exec sh -c 'echo "$1"; tr -d "\n" < "$1" | cut -c1-1500; echo' _ {} \;
    cat $home/journal.ndjson | tail -20; tail -n 20 $home/log/*.log
    sudo ss -xp 2>/dev/null | grep -F "$(basename $(dirname $home))" | head -40
    sudo timeout 3 strace -f -tt -s 200 -p $p 2>&1 | head -150
    sudo gdb -p $p -batch -ex 'thread apply all bt 30' 2>/dev/null | grep -E '^#|^Thread' | cut -c1-200 | head -120
  done
done
wait; echo "$(wc -l < count) times, $(ls said | wc -l) failed"; for f in $(ls said | head -5); do echo "== $f"; tail -60 said/$f; done
[ -z "$(ls said)" ]
