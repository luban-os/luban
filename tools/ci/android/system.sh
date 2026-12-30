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
echo "== what is there"; luban ps --all; luban show 2; luban show 2 --json; cat "$HOME/.luban/runs/2.json" 2>/dev/null || ls "$HOME/.luban/runs"
/system/bin/ps -A -o PID,PPID,PGID,SID,STAT,NAME,ARGS | grep -v "\[" | grep -E "PID|okrun|luban|probe|sh|busybox" | cut -c1-200
echo "== gone"; luban rm box --yes; echo "ended $?"; luban ls
echo "== over"
