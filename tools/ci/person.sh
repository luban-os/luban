#!/usr/bin/env bash
# What a person does who has luban from the index (.github/workflows/person.yml); a runner's home is written to, no person's.
#   person.sh put <package>    the package's files in the place of the ones the index gave; the names stay xlings'
#   person.sh work             the day: a project, runs, branches, a system with a tool in it, a system carried away and back
set -uo pipefail

case "${1:-}" in
put)
  at=$(ls -d "$HOME"/.xlings/data/xpkgs/xim-x-luban/*/ | tail -1); new=$(mktemp -d)
  [ -f "$at/bin/luban.okrun" ] || { echo "::error::the index put no luban at $at"; exit 1; }
  case "$2" in
    *.zip) python -I -m zipfile -e "$2" "$(cygpath -w "$new")" ;;
    *) tar -xzf "$2" -C "$new" ;;
  esac || exit 1
  rm -rf "${at:?}"/* && cp -R "$new"/luban-*/. "$at" && rm -rf "$new" && luban --version
  exit ;;
work) ;;
*) sed -n 2,4p "$0"; exit 2 ;;
esac

bad=0; system=$(uname -s)
export LANG=C.UTF-8 MSYS_NO_PATHCONV=1    # the shell git brings to Windows makes paths of its own of words like /etc
command -v timeout > /dev/null || timeout() { shift; "$@"; }    # macOS has none; the job has a limit of its own

# step <its status> <what its words hold> <command...>
step() {
  local want=$1 holds=$2 from=$SECONDS said status; shift 2
  echo; echo "\$ $*"
  said=$(timeout "${LIMIT:-300}" "$@" < /dev/null 2>&1); status=$?
  tail -n 25 <<< "$said"; echo "-> $status, $((SECONDS - from)) s"
  [ "$status" = "$want" ] && grep -qE -- "$holds" <<< "$said" && return
  echo "::error::$system: \`$*\` ended with $status (wanted $want) or does not say '$holds'"; bad=1
}
there() { [ -f "$1" ] || { echo "::error::$system: no $1 after \`$2\`"; bad=1; }; }

step 0 "✓  a run has nothing but what it is given" luban setup --check    # on every system, also before an administrator did anything
[ "$system" != Linux ] || step 0 . luban setup -y

mkdir -p ~/hello && cd ~/hello && git init -q . && git config user.name ada && git config user.email ada@example.org || exit 1
echo hello > hello.txt && git add . && git commit -qm first || exit 1
step 0 "^hello" luban run -- git show HEAD:hello.txt
step 7 "^a b\|\"q\"\|" luban run -- sh -c 'printf "%s|" "$@"; exit 7' sh 'a b' '"q"'
step 0 . luban run --branch -- git mv hello.txt greeting.txt
step 0 greeting luban diff 3
step 0 . luban take 3 --yes; there greeting.txt "luban take"
step 0 . luban take 3 --undo --yes; there hello.txt "luban take --undo"
step 0 . luban ps --all
case "$system" in
  Linux | Darwin) step 0 inside luban run --in confined -- sh -c 'echo inside' ;;
  *) step 0 inside luban run --in confined -- cmd /c 'echo inside' ;;    # what git brings does not work in one there
esac

# A runner's Mac has no hypervisor for what it runs.
[ "$system" != Darwin ] || exit $bad
[ "$system" = Linux ] || LIMIT=900 step 0 . xlings install -y linux-kernel-virt
LIMIT=1200 step 0 "luban enter sbox" luban new sbox --edition tiny --yes
step 0 sbox luban ls
step 0 "ID=" luban run sbox -- cat /etc/os-release
step 0 works luban status sbox --check
step 0 hello luban run sbox -- cat hello.txt
LIMIT=900 step 0 . luban run sbox -- xlings install -y jq
step 0 "^jq" luban run sbox -- jq --version
step 0 . luban history sbox
step 0 . luban export sbox sbox.luban
step 0 . luban import sbox.luban --name again --yes
step 0 again luban ls
step 0 . luban rm again --yes
step 0 . luban rm sbox --yes
step 0 . luban ps --all
exit $bad
