#!/usr/bin/env bash
# Systems of which each has a network, an address, programs and a home of its own: what luban does between them, in scenes.
#
#   tests/nets/nets.sh [--by namespaces | links] [scene...]        LUBAN: the command that is luban; `luban` where nothing is said
#
# A scene (scenes/) says which nodes there are, in which networks, what is done and what is to be seen. What makes the networks is
# another file (by/), which a scene knows nothing of. All of them run at once, each in nets of its own, and nothing of it is left.
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
by=namespaces
[ "${1:-}" = --by ] && by=$2 && shift 2
if [ "${NETS_SCENE:-}" ]; then    # one of them, in its nets
    . "$here/words.sh"; . "$here/by/$by.sh"
    nets_begin || exit 77
    . "$here/scenes/$NETS_SCENE.sh"
    exit $((failed > 0))
fi
[ $# -gt 0 ] || set -- $(cd "$here/scenes" && if [ "$by" = links ]; then ls *.sh; else grep -LE '^ *(later|clock) ' *.sh; fi | sed 's/\.sh$//')    # nobody has a clock of their own in a namespace
root=$(mktemp -d "${TMPDIR:-/tmp}/nets-XXXXXX"); if command -v cygpath > /dev/null; then root=$(cygpath -m "$root"); fi
trap 'chmod -R u+rwx "$root" 2>/dev/null; rm -rf "$root"' EXIT
export LUBAN=${LUBAN:-luban}
for scene in "$@"; do
    mkdir -p "$root/$scene"
    ( began=$SECONDS; NETS_SCENE=$scene NETS_ROOT=$root/$scene bash "$here/by/$by.sh" "$here/nets.sh" --by "$by" > "$root/$scene.out" 2>&1; echo "$? $((SECONDS - began))" > "$root/$scene.end" ) &
done
wait
bad=0
for scene in "$@"; do
    read -r status took < "$root/$scene.end"
    case $status in 0) word=ok ;; 77) word=skip ;; *) word=FAIL; bad=1 ;; esac
    echo "$word  $scene  (${took} s)"
    if [ "$word" != ok ] || [ "${NETS_ALL:-}" ]; then sed 's/^/    /' "$root/$scene.out"; else grep '^  [a-z]' "$root/$scene.out"; fi
done
exit $bad
