#!/usr/bin/env bash
# check.sh <said>: whether what day.sh and system.sh said on Android is right.
set -euo pipefail
said=$(tr -d '\r' < "$1")
fail() { echo "::error::on Android: $1"; exit 1; }
part() { sed -n "/^== $1\$/,/^== /p" <<<"$said" | sed '1d;$d'; }
has() { grep -Eq -- "$2" <<<"$(part "$1")" || fail "$1: no \"$2\""; }
lines() { [ "$(part "$1" | grep -Ecx -- "$2")" = "$3" ] || fail "$1: \"$2\" is not there $3 times"; }
grep -qx '== over' <<<"$said" || fail "the day did not come to its end"
version=$(sed -n 's/.*kVersion = "\(.*\)".*/\1/p' "$(dirname "${BASH_SOURCE[0]}")/../../../modules/home/src/version.cppm")
has "what is there" "^luban $version\$"
# A branch is found at the project's own path; nothing holds a program to what it is given, and that is said.
has "what is there" '"name":"names","there":true'; has "what is there" '"name":"confined",.*"there":false'
# Nobody is an administrator there, so no command is said to bring it.
! grep -q '"brings":' <<<"$(part "what is there")" || fail "what is there: a command is said to bring what nobody can bring there"
lines "a run" 'of the run' 1; lines "a run" 'ended 3' 1
# The system starts no file of an application's, and its shell none either.
lines "a run" 'from a file of the project' 1; lines "a run" 'ended 4' 1
# The project is untouched until what the branch has is taken.
[ "$(part 'a branch' | grep -Ex 'one|two|new|file|gone|made' | tr '\n' ' ')" = 'one file gone one two new file made ' ] || fail "a branch: the project is not what it is to be"
has "a branch" '3 files changed \(\+2 -1\)'; lines "a branch" 'ended 0' 2
has beside '"state":"running"'; has beside '^4 +ended'; lines beside 'ended 0' 1
has "at a terminal" 'state +running'; has "at a terminal" 'luban attach 5'; lines "at a terminal" 'ended 0' 1
grep -qx '== the system is over' <<<"$said" || fail "the system did not come to its end"
lines "xlings installs itself" 'ended 0' 1; lines "a system" 'ended 0' 1; lines "a system" 'works in luban' 1; lines "a system" 'ended 5' 1
lines "a package" 'jq-[0-9.]+' 1; lines "a package" 'ended 0' 1
lines back 'ended 0' 1; ! grep -qx 'without it 0' <<<"$(part back)" || fail "back: the package is still there"
lines removed 'ended 0' 1; lines removed '0' 1
echo "a day on Android is as it is to be"
