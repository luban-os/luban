# The words of a scene.
#
#   net <name> [slow]              home, cafe, office, abroad: each behind a router that lets nobody in; pub: everybody comes there
#   net <name> forgets <seconds>   its router forgets a connection that nothing passed on for so long, and tells nobody
#   net <name> apart               whoever is there sees nobody else there, as guests of a network do
#   node <name> <net>              a computer is switched on there; `node <name>`: again, where it was
#   off <name>                     its power is gone
#   later <days>                   the power of all is gone, and comes back after so many days; by links alone, whose computers have clocks
#   clock <name> <+1h>             it is switched off, and on again with a clock that is so far from the others'; likewise
#   goes <name> <net>              it is carried to another network; `goes <name> nowhere`: it has none
#   sleeps <name>, wakes <name>    its lid is shut and opened
#   at <name> <command...>         a command there; `l <name> <words...>`: luban's
#   address <name>                 what it is found at within its network; `renumbered <name>`: that is another when it is next on one
#   there <name>                   its directory `work`, as it has it: with a file `name`, by which it is known
#   named <host> <name>            the DNS has that name for a computer that is about to be switched on
#
#   is "<what>" <command...>       it holds now
#   isnt "<what>" <command...>
#   within <seconds> "<what>" <command...>     it holds before that; how long it took is told
set -f
failed=0
nodes=()

now() { date +%s%3N; }
l() { local n=$1; shift; at "$n" $LUBAN "$@"; }
said() { l "$@" 2>&1; }
fails() {
    failed=$((failed + 1))
    echo "FAIL $NETS_SCENE.sh:${BASH_LINENO[1]}: $1"
    local n; for n in "${nodes[@]}"; do echo "== $n"; l "$n" node 2>&1 | sed 's/^/   /'; at "$n" tail -n 6 "$NETS_ROOT/$n/home/journal.ndjson" 2>/dev/null | cut -c1-240 | sed 's/^/   /'; done
}
is() { local what=$1; shift; if "$@" > "$NETS_ROOT/last" 2>&1; then echo "  yes: $what"; else fails "$what"; sed 's/^/   > /' "$NETS_ROOT/last" | head -20; fi; }
isnt() { local what=$1; shift; if "$@" > "$NETS_ROOT/last" 2>&1; then fails "not: $what"; sed 's/^/   > /' "$NETS_ROOT/last" | head -20; else echo "  yes: not $what"; fi; }
within() {
    local most=$1 what=$2 began; began=$(now); shift 2
    while ! "$@" > "$NETS_ROOT/last" 2>&1; do
        if [ $(($(now) - began)) -gt $((most * 1000)) ]; then fails "$what, within $most s"; sed 's/^/   > /' "$NETS_ROOT/last" | head -20; return 1; fi
        sleep 0.1
    done
    echo "  $(($(now) - began)) ms: $what"
}
has() { local text=$1 out; shift; out=$("$@" 2>&1); grep -q -- "$text" <<< "$out" || { echo "$out"; return 1; }; }    # what a command says has that in it
field() { grep -o "\"$1\":\"[^\"]*\"" | head -n 1 | cut -d'"' -f4; }    # of one line of JSON
rises() { local was=0 n; for n in "$@"; do [ "${n:-0}" -gt "$was" ] || { echo "not one after the other: $*"; return 1; }; was=$n; done; }    # each later than the one before it

# An agent of a system, and its name.
agent() { l "$1" agent new "$2" > /dev/null || fails "an agent $2 at $1"; }
name_of() { l "$1" agent keys "$2" | head -n 1; }
# What an agent `dev` does, whose program is `sh -c "$beats"`: five times a second it writes down when that was. The second is the clock's, and
# what follows is how many it wrote in that one before: not every system's `date` knows a part of a second.
beats='mkdir -p ~/told; while :; do s=$(date +%s); [ "$s" = "$in" ] && n=$((n + 1)) || n=0; in=$s; printf "%s%03d\n" "$s" "$n" >> ~/told/session.jsonl; sleep 0.2; done'
beats_at() { at "$1" sh -c "cat '$(home_at "$1")/agents/dev/home/told/session.jsonl'"; }
last_at() { beats_at "$1" | tail -n 1; }
more_at() { local was; was=$(last_at "$1"); sleep 1; rises "$was" "$(last_at "$1")"; }
still_at() { ! more_at "$1"; }
# The card of one is given to another: `gives <from> <agent or -> <to...>`.
gives() {
    local from=$1 whose=$2 to; shift 2; [ "$whose" = - ] && whose=
    l "$from" node card $whose > "$NETS_ROOT/card" || fails "a card of $from $whose"
    for to in "$@"; do cp "$NETS_ROOT/card" "$NETS_ROOT/$to/work/card"; l "$to" node meet card > /dev/null || fails "$to is given the card of $from"; done
}
# Two computers of one owner: the second is said to be theirs at the first, and says so itself.
owns() {
    l "$2" node card > "$NETS_ROOT/$1/work/there.card"; l "$1" node add there.card > /dev/null || fails "$2 is added at $1"
    l "$1" node card --owner > "$NETS_ROOT/$2/work/me.card"; l "$2" node join me.card --yes > /dev/null || fails "$2 joins $1"
}
