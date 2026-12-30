# A system in an application of Android, after day.sh and as it is written: xlings of a release installs itself, a system is made with it,
# worked in, given a package from inside, taken back and removed. `programs/machine' has what a Linux begins with, that xlings among it.
set -u
export PATH=${SYSTEM:-/system/bin} LANG=en_US.UTF-8 KAL_ETC=$HOME/etc XLINGS_NON_INTERACTIVE=1
luban() { ${HELD:-} "$PROGRAMS/libokrun.so" "$HOME/programs/luban.oke" "$@"; }
sh=${SH:-/system/bin/sh}; x=$HOME/programs/machine/xlings/bin/xlings
# The emulator asks for names at 10.0.2.3; an application writes here what Android tells it.
mkdir -p "$HOME/etc"; [ -f "$HOME/etc/resolv.conf" ] || printf 'nameserver 10.0.2.3\nnameserver 8.8.8.8\n' > "$HOME/etc/resolv.conf"; chmod +x "$x"
echo "== xlings installs itself"; luban run -- $sh -c "$x self install"; echo "ended $?"
# A network's bad minute is not the code's.
echo "== a system"; for n in 1 2 3; do luban new box --edition tiny --yes && break; sleep 15; done; luban status box --check; echo "ended $?"
luban run --in box -- /bin/sh -c '. /etc/os-release; echo "works in $ID"; exit 5'; echo "ended $?"
echo "== a package"; for n in 1 2 3; do luban run --in box -- /bin/sh -c 'xlings install -y jq' && break; sleep 15; done
luban run --in box -- /bin/sh -c 'jq --version'; echo "ended $?"
echo "== back"; luban rollback box; echo "ended $?"; luban run --in box -- /bin/sh -c 'jq --version' > /dev/null 2>&1; echo "without it $?"
echo "== removed"; luban rm box --yes; echo "ended $?"; ls "$HOME/.xlings/domains/xlings/private/subos" 2>/dev/null | grep -c box
echo "== the system is over"
