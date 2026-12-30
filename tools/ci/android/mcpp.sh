# mcpp built by mcpp in a system in an application of Android: what the user asks of the phone.
set -u
export PATH=${SYSTEM:-/system/bin} LANG=en_US.UTF-8 KAL_ETC=$HOME/etc XLINGS_NON_INTERACTIVE=1
luban() { "$PROGRAMS/libokrun.so" "$HOME/programs/luban.oke" "$@"; }
sh=/system/bin/sh; x=$HOME/programs/machine/xlings
mkdir -p "$HOME/etc" "$HOME/w"; printf 'nameserver 10.0.2.3\nnameserver 8.8.8.8\n' > "$HOME/etc/resolv.conf"; chmod +x "$x/bin/xlings"; cd "$HOME/w"
at() { echo "== $1 $(date +%T) $(df -h /data | tail -1)"; }
# What there is of memory and of the application's programs while it builds.
( n=0; most=0; while [ ! -f "$HOME/over" ]; do c=$(ls -d /proc/[0-9]* 2>/dev/null | wc -l); [ $c -gt $most ] && most=$c; n=$((n + 1)); [ $((n % 15)) = 0 ] && echo "   programs $c, at most $most; $(grep MemAvailable /proc/meminfo)"; sleep 4; done ) &
at xlings; luban run -- $sh -c "$x/bin/xlings self install"; echo "ended $?"
at "a system"; luban new dev --edition core --yes; echo "ended $?"
at "mcpp"; luban run --in dev -- /bin/sh -c 'xlings install mcpp@2026.12.26.1 -y'; echo "ended $?"
at "its source"; luban run --in dev -- /bin/sh -c 'cd /root && git clone --quiet --depth 1 https://github.com/mcpp-community/mcpp.git && mv mcpp/xlings.toml /tmp/ && cd mcpp && mcpp --version'; echo "ended $?"
at "the build"; luban run --in dev -- /bin/sh -c 'cd /root/mcpp && MCPP_BMI_SCHEDULE=off mcpp build -j 3 2>&1 | tail -30'; echo "ended $?"
at "what was built"; luban run --in dev -- /bin/sh -c 'cd /root/mcpp; f=$PWD/$(ls -t target/*/*/bin/mcpp | head -1); echo "built: $($f --version)"; cd /tmp && $f new hello && cd hello && $f run'; echo "ended $?"
at over; touch "$HOME/over"
