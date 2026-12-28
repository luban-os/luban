#!/usr/bin/env bash
# What a person does who has just installed luban from the index: trial/person.sh   (xlings is on the path)
set +e
bad=0; system=$(uname -s)
s() {    # what it has to end with, and what what it says has to hold; then the command
  local want=$1 holds=$2; shift 2; local from=$(date +%s) said; echo; echo "\$ $*"
  said=$(timeout "${LIMIT:-300}" "$@" < /dev/null 2>&1); local r=$?; tail -n "${L:-25}" <<< "$said"; echo "-> $r, $(( $(date +%s) - from )) s"
  [ "$r" = "$want" ] && grep -qE -- "$holds" <<< "$said" || { echo "::error::$system: \`$*\` ended with $r (wanted $want) or does not say '$holds'"; bad=1; }
}
export LANG=C.UTF-8 MSYS_NO_PATHCONV=1    # the shell git brings to Windows makes paths of its own of words like /etc
s 0 "$VERSION" luban --version
s 1 "^no  " luban setup --check    # 1: something is not there yet
[ "$system" != Linux ] || s 0 . luban setup -y
rm -rf ~/hello; mkdir -p ~/hello && cd ~/hello && git init -q . && git config user.name ada && git config user.email ada@example.org && echo hello > hello.txt && git add . && git commit -qm first
s 0 "^hello" luban run -- git show HEAD:hello.txt
s 0 . luban run --branch -- git mv hello.txt greeting.txt
s 0 greeting luban diff 2
s 0 . luban take 2 --yes; [ -f greeting.txt ] || { echo "::error::what was taken is not there"; bad=1; }
s 0 . luban take 2 --undo --yes; [ -f hello.txt ] || { echo "::error::what was given back is not there"; bad=1; }
s 0 . luban ps --all
if [ "$system" = Linux ]; then
  s 0 inside luban run --in confined -- sh -c 'ls ~ | head; echo inside'
else
  s 125 "kernel = .linux" luban run --in confined -- git --version
fi
if [ "$system" = Darwin ]; then luban new sbox --edition tiny --yes < /dev/null; echo "-> $?"; exit $bad; fi
[ "$system" = Linux ] || LIMIT=900 s 0 . xlings install -y linux-kernel-virt
LIMIT=1200 s 0 "luban enter sbox" luban new sbox --edition tiny --yes
s 0 sbox luban ls
s 0 "ID=" luban run sbox -- cat /etc/os-release
s 0 "works" luban status sbox --check
s 0 hello luban run sbox -- cat hello.txt
LIMIT=900 s 0 . luban run sbox -- xlings install -y jq
s 0 "^jq" luban run sbox -- jq --version
s 0 . luban history sbox
s 0 . luban export sbox sbox.luban
s 0 . luban import sbox.luban --name again --yes
s 0 "again" luban ls
s 0 . luban rm again --yes
s 0 . luban rm sbox --yes
s 0 . luban ps --all
exit $bad
