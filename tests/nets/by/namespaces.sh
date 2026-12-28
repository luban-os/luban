# Networks by Linux's namespaces: a router of its own for each net, which translates addresses as one at home does. No right of the
# host is needed but that a person may make user namespaces.
if [ "${BASH_SOURCE[0]}" = "$0" ]; then    # what follows is run in nets
    exec unshare --user --map-root-user --net --mount --pid --fork --mount-proc --kill-child bash "$@"
fi

declare -A net_is=([pub]=203.0.113 [home]=192.168.1 [cafe]=192.168.1 [office]=10.9.0 [abroad]=172.20.0) router=() where=() host=() pids=()
apart=()
last=10

inner() { local p=$1 c; while c=$(tr -d ' ' < "/proc/$p/task/$p/children" 2>/dev/null); [ -n "$c" ]; do p=$c; done; echo "$p"; }
nets_begin() {
    command -v ip > /dev/null && command -v nft > /dev/null || { echo "this system has no ip, or no nft"; return 1; }
    ip link set lo up && echo 1 > /proc/sys/net/ipv4/ip_forward && ip link add pub type bridge && ip link set pub up && ip addr add 203.0.113.1/24 dev pub || { echo "no network can be made here"; return 1; }
}
net() {
    local n=$1 r; [ "$n" = pub ] || [ "${router[$n]:-}" ] && return
    unshare --net sleep infinity & sleep 0.1; r=$!; router[$n]=$r
    ip link add "$n-up" type veth peer name wan && ip link set "$n-up" master pub up && ip link set wan netns "$r"
    nsenter -t "$r" -n bash -c "
        ip link set lo up; ip addr add 203.0.113.$((200 + ${#router[@]}))/24 dev wan; ip link set wan up; ip route add default via 203.0.113.1
        ip link add lan type bridge; ip link set lan up; ip addr add ${net_is[$n]}.1/24 dev lan; echo 1 > /proc/sys/net/ipv4/ip_forward
        nft 'table ip nat { chain out { type nat hook postrouting priority 100; oifname wan masquerade; }; }; table ip keep { chain in { type filter hook forward priority 0; iifname wan ct state new drop; }; }'" || fails "the router of $n"
    case ${2:-} in
        forgets) nsenter -t "$r" -n sh -c "echo $3 > /proc/sys/net/netfilter/nf_conntrack_tcp_timeout_established; echo 0 > /proc/sys/net/netfilter/nf_conntrack_tcp_loose" || fails "the router of $n forgets" ;;
        apart) apart+=("$n") ;;
    esac
    if [ "${2:-}" = slow ]; then nsenter -t "$r" -n tc qdisc add dev wan root netem delay 60ms 20ms loss 2% 2> /dev/null || echo "  (without loss: no tc here)"; fi
}
cable() {    # <node> <net>
    local n=$1 to=$2 r=1 bridge=pub; ip link del "$n-r" 2> /dev/null; [ "$to" = pub ] || { net "$to"; r=${router[$to]}; bridge=lan; }
    ip link add "$n-r" type veth peer name "$n-n" && ip link set "$n-n" netns "${pids[$n]}" || return
    if [ "$to" != pub ]; then ip link set "$n-r" netns "$r" && nsenter -t "$r" -n ip link set "$n-r" master lan up; case " ${apart[*]} " in *" $to "*) nsenter -t "$r" -n ip link set "$n-r" type bridge_slave isolated on ;; esac; else ip link set "$n-r" master pub up; fi
    nsenter -t "${pids[$n]}" -n bash -c "ip link set lo up; ip link set $n-n address 02:00:00:00:00:${host[$n]} name eth0 && ip addr add ${net_is[$to]}.${host[$n]}/24 brd + dev eth0 && ip link set eth0 up && ip route add default via ${net_is[$to]}.1"
}
node() {
    local n=$1 to=${2:-${where[$1]}} u again=${host[$1]:-}; mkdir -p "$NETS_ROOT/$n/home" "$NETS_ROOT/$n/work"
    [ "${host[$n]:-}" ] || { last=$((last + 1)); host[$n]=$last; nodes+=("$n"); }
    echo "$n is here" > "$NETS_ROOT/$n/work/name"
    unshare --net --mount --pid --fork --mount-proc --kill-child unshare --user --map-user=1000 --map-group=1000 sleep infinity & u=$!
    for _ in $(seq 100); do pids[$n]=$(inner $u); [ "${pids[$n]}" != "$u" ] && [ "$(cat "/proc/${pids[$n]}/comm" 2> /dev/null)" = sleep ] && break; sleep 0.02; done
    if [ -f "$NETS_ROOT/hosts" ]; then nsenter -t "${pids[$n]}" -m mount --bind "$NETS_ROOT/hosts" /etc/hosts; fi
    where[$n]=$to; [ "$to" = nowhere ] || cable "$n" "$to"
    # As a person has it done at each start (docs/13-others.md). By the number of its start luban knows that nothing of before is there; here
    # that number is the same one, and it is told.
    if [ "$again" ]; then for _ in $(seq 40); do l "$n" stop --all --now > /dev/null 2>&1 && break; sleep 0.2; done; l "$n" services start; fi
}
off() { kill -9 "${pids[$1]}"; unplug "$1"; true; }
unplug() { local n=$1 r=${router[${where[$1]}]:-}; if [ "$r" ]; then nsenter -t "$r" -n ip link del "$n-r"; else ip link del "$n-r"; fi 2> /dev/null; }
goes() { unplug "$1"; where[$1]=$2; [ "$2" = nowhere ] || cable "$1" "$2"; }
at() { local n=$1; shift; nsenter -t "${pids[$n]}" -n -m -p nsenter -t 1 -U --preserve-credentials --wd="$NETS_ROOT/$n/work" env HOME="$NETS_ROOT/$n" LUBAN_HOME="$NETS_ROOT/$n/home" timeout "${WAIT:-20}" "$@"; }
address() { echo "${net_is[${where[$1]}]}.${host[$1]}"; }
# Every program of it stands still, and its clock goes on without them.
its() { local p; for p in $(at "$1" sh -c 'ls /proc' | grep -E '^[0-9]+$'); do [ "$p" = 1 ] || echo "$p"; done; }
sleeps() { at "$1" bash -c 'for p in /proc/[0-9]*; do p=${p#/proc/}; [ $p = 1 ] || [ $p = $$ ] || [ $p = $PPID ] || kill -STOP $p; done' 2> /dev/null; unplug "$1"; }
wakes() { [ "${2:-}" ] && where[$1]=$2; cable "$1" "${where[$1]}"; at "$1" bash -c 'for p in /proc/[0-9]*; do kill -CONT ${p#/proc/}; done' 2> /dev/null; true; }
named() { echo "203.0.113.$((last + 1)) $1" >> "$NETS_ROOT/hosts"; }    # for every node that is switched on from then on
renumbered() { host[$1]=77; }
there() { echo "$NETS_ROOT/$1/work"; }
home_at() { echo "$NETS_ROOT/$1/home"; }
