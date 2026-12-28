# Networks by luban's own links: each computer of a scene is a Linux with a disk of its own that luban starts, on any system it does that
# on, and the luban in it is the one it is given. The one outside is `$LUBAN`. What a computer had not on its disk yet is gone when its
# power is.
if [ "${BASH_SOURCE[0]}" = "$0" ]; then exec bash "$@"; fi

declare -A where=() alias=()
export MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL='*'    # a path in a machine is none of this system's
outer=($LUBAN) LUBAN=luban
outside() { LUBAN_HOME="$NETS_ROOT/luban" "${outer[@]}" "$@"; }
there() { echo /given/work; }
home_at() { at "$1" sh -c "echo \$HOME/.luban"; }

# The environment of a computer: `<name> <link or nothing> <more of it>`.
computer() { printf '[has]\nkernel = "linux"\ndisk = true\n%s\n[bounds]\nmemory = "768M"\nprocessors = 2\n' "$2" > "$NETS_ROOT/luban/environments/$1.toml"; }
nets_begin() {
    local first="$NETS_ROOT/../prepared.qcow2"
    mkdir -p "$NETS_ROOT/luban/environments" "$NETS_ROOT/luban/disks"
    cat > "$NETS_ROOT/luban/links.toml" <<< '
[pub]
range = "203.0.113"
[home]
behind = "pub"
range  = "192.168.1"
[cafe]
behind = "pub"
range  = "192.168.1"
[office]
behind = "pub"
range  = "10.9.0"
[abroad]
behind = "pub"
range  = "172.20.0"
delay  = 60'
    outside link > /dev/null || { echo "no luban answers here"; return 1; }
    trap 'outside stop --all --now > /dev/null 2>&1' EXIT
    # A disk is prepared once, from the web, for all the scenes there are.
    if mkdir "$first.is-made" 2> /dev/null; then
        computer prepared 'connect = "all"'
        outside run --in prepared -- true > "$NETS_ROOT/said" 2>&1 && outside stop prepared > /dev/null && mv "$NETS_ROOT/luban/disks/prepared.qcow2" "$first" || { cat "$NETS_ROOT/said"; touch "$first.failed"; }
    fi
    for _ in $(seq 900); do [ -f "$first" ] || [ -f "$first.failed" ] && break; sleep 0.1; done
    [ -f "$first" ] || { echo "no disk was prepared"; return 1; }
}
net() {    # each is there once somebody is on it
    case ${2:-} in forgets) sed -i "/^\[$1\]/a forgets = \"$3s\"" "$NETS_ROOT/luban/links.toml" ;; apart) sed -i "/^\[$1\]/a apart = true" "$NETS_ROOT/luban/links.toml" ;; esac
}
node() {
    local n=$1 to=${2:-${where[$1]}} again=${where[$1]:-}
    if [ ! "$again" ]; then
        nodes+=("$n"); mkdir -p "$NETS_ROOT/$n/work"; echo "$n is here" > "$NETS_ROOT/$n/work/name"
        cp "$NETS_ROOT/../prepared.qcow2" "$NETS_ROOT/luban/disks/$n.qcow2"; computer "$n" ''
    fi
    where[$n]=$to
    (cd "$NETS_ROOT/$n/work" && outside run --detach --in "$n" --link "$([ "$to" = nowhere ] && echo home || echo "$to"):${alias[$n]:-$n}" -- sleep 100000) > "$NETS_ROOT/said" 2>&1 || { echo "$n is not switched on:"; cat "$NETS_ROOT/said"; exit 1; }
    [ "$to" != nowhere ] || goes "$n" nowhere
    if [ "$again" ]; then l "$n" services start; fi    # as a person has it done at each start (docs/13-others.md)
}
# The number of the run that is that computer now, and its address.
its() { outside link --json | grep -o "{[^{}]*\"environment\":\"$1\"[^{}]*}"; }
run_of() { its "$1" | grep -o '"run":[0-9]*' | cut -d: -f2; }
address() { its "$1" | field address; }
off() { outside stop --now "$(run_of "$1")" > /dev/null; }
later() {
    local n; days=$((${days:-0} + $1))
    for n in "${nodes[@]}"; do [ ! "$(run_of "$n")" ] || off "$n"; computer "$n" "clock = \"+${days}d\""; done
    for n in "${nodes[@]}"; do node "$n"; done
}
clock() { off "$1"; computer "$1" "clock = \"$2\""; node "$1"; }
goes() { [ "$2" = nowhere ] || where[$1]=$2; outside link move "$(run_of "$1")" "$([ "$2" = nowhere ] && echo none || echo "$2")" || fails "$1 goes to $2"; }
at() { local n=$1; shift; (cd "$NETS_ROOT/$n/work" && outside run --in "$n" -- timeout "${WAIT:-20}" "$@"); }
renumbered() { :; }    # whoever comes back has another there
named() { alias[$2]=$1; }
sleeps() { local run; run=$(run_of "$1"); outside link move "$run" none; outside pause "$run"; }
wakes() { local run; run=$(run_of "$1"); [ "${2:-}" ] && where[$1]=$2; outside link move "$run" "${where[$1]}"; outside resume "$run"; }
