# A system in an application of Android: xlings installed by itself, `luban new', work in the system, and its removal.
set -u
export PATH=${SYSTEM:-/system/bin} LANG=en_US.UTF-8 KAL_ETC=$HOME/etc XLINGS_NON_INTERACTIVE=1
luban() { ${HELD:-} "$PROGRAMS/libokrun.so" "$HOME/programs/luban.oke" "$@"; }
sh=${SH:-/system/bin/sh}; x=$HOME/programs/machine/xlings
mkdir -p "$HOME/etc"; [ -f "$HOME/etc/resolv.conf" ] || printf 'nameserver 10.0.2.3\nnameserver 8.8.8.8\n' > "$HOME/etc/resolv.conf"
chmod +x "$x/bin/xlings"
echo "== xlings"; luban run -- $sh -c "$x/bin/xlings self install"; echo "ended $?"
luban status
echo "== a system"; luban new box --edition tiny --yes; echo "ended $?"
luban run --in box -- /bin/sh -c 'head -2 /etc/os-release; ls /usr/bin | wc -l; exit 5'; echo "ended $?"
echo "== a package"; luban run --in box -- /bin/sh -c 'xlings install jq -y; jq --version'; echo "ended $?"
luban history box; luban rollback box; echo "ended $?"
echo "== what is there"; luban ps --all; L=$HOME/.luban; ls -la "$L/runs/2" "$L/log"; cat "$L/runs/2/run.json"; echo; cat "$L/runs/2/ending.json"; echo
grep '"run":"*2"*[,}]' "$L/journal.ndjson" | cut -c1-400; tail -n 60 "$L"/log/* | cut -c1-400
/system/bin/ps -A -o PID,PPID,PGID,SID,S,NAME,ARGS | grep -v "\[" | grep -E "PID|okrun|luban|probe|busybox" | cut -c1-200
echo "== the same by hand"; for n in 1 2 3; do luban run --in box -- /bin/sh -c 'test -r /etc/passwd && test -d /usr/bin'; echo "status $?"; done
printf 'like = "system"\n[has]\nbase = "box"\n' > "$HOME/t.toml"; for n in 1 2 3; do luban run --in "$HOME/t.toml" -- /bin/sh -c 'test -r /etc/passwd && test -d /usr/bin' < /dev/null > "$HOME/o" 2>&1; echo "status $?"; cat "$HOME/o"; done; sleep 6; luban ps --all
echo "== gone"; luban rm box --yes; echo "ended $?"; luban ls
echo "== over"
