#!/usr/bin/env bash
# One package after another in the same home, and back: what runs goes on, what a run changed is still there to be taken, and
# what an agent knows is known, by the newer luban as by the older.
#
#   tests/e2e/luban_package_upgrade.sh <older archive> <newer archive>      (luban-<version>-<platform>.tar.gz, Linux and macOS)
set -euo pipefail

fail() { echo "[luban-package-upgrade] FAIL: $*" >&2; exit 1; }
log() { echo "[luban-package-upgrade] $*"; }
older=${1:?usage: luban_package_upgrade.sh <older archive> <newer archive>}
newer=${2:?usage: luban_package_upgrade.sh <older archive> <newer archive>}

root=$(mktemp -d /tmp/lpu.XXXXXX)
trap 'pkill -f "$root" 2>/dev/null || true; rm -rf "$root" 2>/dev/null || true' EXIT
mkdir -p "$root/older" "$root/newer" "$root/home" "$root/runtime" "$root/work"
chmod 700 "$root/runtime"
tar -xzf "$older" -C "$root/older" --strip-components=1
tar -xzf "$newer" -C "$root/newer" --strip-components=1

# As a package manager leaves it: one name on the person's path, which leads to another package from one moment to the next.
use() { ln -sfn "$root/$1" "$root/current"; }
luban() { (cd "$root/work" && env -i PATH="$root/current/bin:/usr/bin:/bin" HOME="$root/home" XDG_RUNTIME_DIR="$root/runtime" LANG=C.UTF-8 "$root/current/bin/luban" "$@" 2>&1); }
# Whether what luban says holds this. It is read to its end first: a reader that leaves early makes the writer fail, and
# with it the line, now and then.
says() { local want=$1 said; shift; said=$(luban "$@") || return 1; grep -q -- "$want" <<<"$said"; }
in_work() { (cd "$root/work" && env HOME="$root/home" git -c user.name=a -c user.email=a@example.org "$@"); }

in_work init -q; printf 'one\n' > "$root/work/one"; in_work add -A; in_work commit -qm one

use older
log "by the older: $(luban --version)"
goes_on=$(luban run --detach -- sleep 600 | tail -1)
luban run --branch -- /bin/sh -c 'echo two > two; echo changed >> one' > "$root/said" || { cat "$root/said"; fail "a run on a branch"; }
changed=$(sed -n 's/.*run \([0-9][0-9]*\) changed.*/\1/p' "$root/said" | tail -1)
[[ "$goes_on" =~ ^[0-9]+$ && "$changed" =~ ^[0-9]+$ ]] || { cat "$root/said"; fail "the numbers of the runs are not said"; }
luban agent new dev --purpose "the upgrade" -- /bin/true > /dev/null || fail "luban agent new"
luban remember --shared "what the older one was told" > /dev/null || fail "luban remember"

use newer
log "by the newer: $(luban --version)"
out=$(luban ps) || fail "luban ps: $out"
grep -q "sleep 600" <<<"$out" || fail "the run that went on is not there: $out"
# From its first command on the services are its own, which know all it can ask.
for ((i = 0; ; i++)); do
    pgrep -f "$root/older/.*luban-service" > /dev/null || break
    ((i < 20)) || fail "services of the older are still there: $(pgrep -af "$root/older/.*luban-service")"
    sleep 0.5
done
out=$(luban recall) || fail "luban recall: $out"
grep -q "what the older one was told" <<<"$out" || fail "what was remembered is not known: $out"
says "the upgrade" show agent/dev || fail "the agent is not known"
out=$(luban diff "$changed") || fail "luban diff: $out"
grep -q two <<<"$out" || fail "what a run changed is not there: $out"
out=$(luban take "$changed" --yes) || fail "luban take: $out"
[[ "$(cat "$root/work/two")" == two && "$(cat "$root/work/one")" == $'one\nchanged' ]] || fail "what was taken is not what the run wrote"
out=$(luban run --branch -- /bin/sh -c 'echo three > three') || fail "a run on a branch: $out"
later=$(sed -n 's/.*run \([0-9][0-9]*\) changed.*/\1/p' <<<"$out" | tail -1)
luban remember --shared "what the newer one was told" > /dev/null || fail "luban remember"

use older
log "back: $(luban --version)"
says "sleep 600" ps || fail "the run that went on is not there any more"
says "what the newer one was told" recall || fail "what the newer one remembered is not known"
out=$(luban take "$later" --yes) || fail "luban take: $out"
[[ "$(cat "$root/work/three")" == three ]] || fail "what a run of the newer changed was not taken"
out=$(luban stop "$goes_on") || fail "luban stop: $out"
for ((i = 0; ; i++)); do
    says "sleep 600" ps || break
    ((i < 30)) || fail "luban stop $goes_on left it running"
    sleep 1
done

# With the last run the services of the older one end, and those of the newer take what they wrote.
use newer
log "and forth, where nothing of the older runs"
for ((i = 0; i < 60; i++)); do pgrep -f "$root/older" > /dev/null || break; sleep 1; done
pgrep -f "$root/older" > /dev/null && fail "something of the older still runs: $(pgrep -af "$root/older")"
says "sleep 600" ps --all || fail "the runs of before are not known"
says "what the older one was told" recall || fail "what was remembered is not known by the newer one's own service"
out=$(luban run --branch -- /bin/sh -c 'echo four > four') || fail "a run on a branch: $out"
log "PASS: $(basename "$older") and $(basename "$newer") in one home"
