#!/usr/bin/env bash
# A package tried on a real Mac, over SSH: what a hosted runner cannot do, machines among it, and what a person's own computer is like.
#
#   tools/real/mac.sh <ssh destination> <directory> [<archive of the last release>]
#
# <directory> holds what CI made of one commit, as `gh run download <run> -D <directory>` leaves it: luban-package-macos-aarch64/ and
# run-images-aarch64/. Everything on the Mac lies in ~/luban-real, its home and its xlings among it, and is gone afterwards (KEEP=1
# leaves it). What was written elsewhere in the person's home meanwhile is listed. One line for each step, and what failed whole.
# SSH: other words for `ssh`, `-F <file>` say. MACHINE=0 leaves out the machines, which need a download of 60 MB. PROXY: what fetches the
# tools for it there, `http://127.0.0.1:7897` say.
set -euo pipefail
to=${1:?usage: tools/real/mac.sh <ssh destination> <directory> [<archive of the last release>]}
from=$(cd "${2:?usage: tools/real/mac.sh <ssh destination> <directory> [<archive of the last release>]}" && pwd)
older=${3:-}
root=$(cd "$(dirname "$0")/../.." && pwd)
fail() { echo "[real-mac] FAIL: $*" >&2; exit 1; }
archive=$(ls "$from"/luban-package-macos-aarch64/luban-*-macosx-arm64.tar.gz) || fail "no package for macOS in $from"
[[ -d "$from/run-images-aarch64/aarch64" ]] || fail "no images for arm64 in $from"
read -ra ssh <<< "ssh ${SSH:-}"

"${ssh[@]}" "$to" 'test "$(uname -sm)" = "Darwin arm64" && { [ ! -e ~/luban-real ] || [ -f ~/luban-real/.of-luban ]; } && rm -rf ~/luban-real && mkdir -p ~/luban-real/{home,t,log,packages} && touch ~/luban-real/.of-luban' \
  || fail "$to is no Mac with Apple silicon, or has a ~/luban-real of its own"
tar -C "$root" -czf - tools tests/e2e xlings.toml | "${ssh[@]}" "$to" 'tar -xzf - -C ~/luban-real'
tar -C "$from/run-images-aarch64" -czf - aarch64 | "${ssh[@]}" "$to" 'tar -xzf - -C ~/luban-real'
[[ -z "$older" || "$(basename "$older")" != "$(basename "$archive")" ]] || fail "$older has the version of the new one"
for one in "$archive" ${older:+"$older"}; do "${ssh[@]}" "$to" "cat > ~/luban-real/packages/$(basename "$one")" < "$one"; done

"${ssh[@]}" "$to" "bash -s -- $(basename "$archive") $(basename "${older:-none}") ${MACHINE:-1} ${KEEP:-0} ${PROXY:-}" << 'E'
top=$HOME/luban-real; cd "$top" || exit 1
new=packages/$1 old=packages/$2 machine=$3 keep=$4 bad=0
fetch=(env ${5:+"https_proxy=$5" "http_proxy=$5"})
# The person's name, and nothing else of theirs: a home, a place for temporary files and an xlings that end with this.
as() { env -i USER="$USER" LOGNAME="$USER" HOME="$top/home" TMPDIR="$top/t" TERM=xterm LANG=en_US.UTF-8 PATH="$top/t/loader:$top/home/.xlings/subos/current/bin:/usr/bin:/bin:/usr/sbin:/sbin" "$@" < /dev/null; }
step() {
  local name=$1 from=$SECONDS status; shift
  "$@" > "log/$name.log" 2>&1; status=$?
  printf '%-10s %-4s %4d s\n' "$name" "$([ $status = 0 ] && echo ok || echo FAIL)" $((SECONDS - from))
  [ $status = 0 ] || { bad=1; grep -aE 'FAIL|error|✗' -A8 "log/$name.log" | tail -60; }
}
touch t/began; sleep 1
# What starts the test images is the loader the package has.
mkdir t/loader && tar -xzf "$new" -C t/loader --strip-components=2 '*/bin/okrun'
step package as bash tests/e2e/luban_package_test.sh "$new"
if [ "$machine" = 1 ]; then
  step xlings as "${fetch[@]}" GITHUB_PATH="$top/t/path" bash tools/ci/tools.sh
  step kernel as "${fetch[@]}" xlings install -y -g linux-kernel-virt
  kernel=$(ls -d "$top"/home/.xlings/data/xpkgs/xim-x-linux-kernel-virt/*/lib/modules/*/vmlinuz | tail -1)
  step cases as env LUBAN_E2E_MACHINE=1 LUBAN_KERNEL="$kernel" bash tests/e2e/luban_package_cases.sh "$new" aarch64/cli-e2e.oke
else
  step cases as bash tests/e2e/luban_package_cases.sh "$new" aarch64/cli-e2e.oke
fi
step desktop as bash tests/e2e/luban_package_desktop.sh "$new" aarch64/programs/letter.oke
[ -f "$old" ] && step upgrade as bash tests/e2e/luban_package_upgrade.sh "$old" "$new"
step images as bash tools/ci/run.sh aarch64 log/images.txt
left=$(ps -axo command= | grep -c "[l]uban-real/")
[ "$left" = 0 ] || { echo "left running: $left"; ps -axo command= | grep "[l]uban-real/" | head -5; }
# Nobody's files but those here are written; what the system writes for itself names nothing of luban's. Which ports are given to whom is in
# 512 small files of the person's at most, by which all starts there agree (openkal-macos), and stays.
find "$HOME" /private/tmp "$(getconf DARWIN_USER_TEMP_DIR)" "$(getconf DARWIN_USER_CACHE_DIR)" -newer t/began \( -type f -o -type s -o -type l \) 2> /dev/null \
  | grep -v -e "^$top/" -e '^/private/tmp/openkal-[0-9]*/\(ports\|whose\)-[0-9]*$' | grep -iE 'luban|okrun|openhal|xlings|openkal' > log/elsewhere.txt
[ -s log/elsewhere.txt ] && { echo "written elsewhere:"; head -12 log/elsewhere.txt; bad=1; }
grep -ahE '^[0-9]+ passed' log/cases.log log/images.txt | awk '{p+=$1; f+=$3; s+=$5} END {print p " passed, " f " failed, " s " skipped"}'
cd "$HOME"; [ "$keep" = 1 ] || rm -rf "$HOME/luban-real"
exit $bad
E
