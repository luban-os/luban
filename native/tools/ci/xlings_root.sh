#!/usr/bin/env bash
# The xlings under test as a program that runs in a home of its own. An installed xlings is not one:
# its bin/xlings is the door, and the image it runs is in that home's store, which a copy of the door
# does not find. For such an install this lays out <dir> as a release does -- bin/xlings with
# lib/<arch>/xlings.oke (and libexec/) beside it -- and names <dir>/bin/xlings. An xlings a copy of
# which runs where nothing is installed (a static build), or that lies in an unpacked release, is
# named as it is.
#
#   XLINGS_BIN="$(tools/ci/xlings_root.sh <dir> [xlings])"    # default ~/.xlings/bin/xlings
set -euo pipefail
dir=${1:?usage: xlings_root.sh <dir> [xlings]}
suffix=""
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) suffix=.exe ;; esac
x=${2:-$HOME/.xlings/bin/xlings$suffix}
fail() { echo "xlings_root: $*" >&2; exit 1; }
[[ -f "$x" ]] || fail "no xlings at $x"
x="$(cd "$(dirname "$x")" && pwd)/$(basename "$x")"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
# Does $1 run where nothing is installed? A copy says it for a program that is one file: the door of an
# install, where it lies, finds the image of its own home.
copied() {
    mkdir -p "$tmp/copy" && cp -f "$1" "$tmp/copy/xlings$suffix" && alone "$tmp/copy/xlings$suffix"
}
alone() {
    local empty="$tmp"
    ! command -v cygpath >/dev/null 2>&1 || empty="$(cygpath -m "$tmp")"
    (cd "$tmp" && env HOME="$empty" USERPROFILE="$empty" XLINGS_HOME="$empty/.xlings" "$1" --version) >/dev/null 2>&1
}
if copied "$x" || { [[ -f "$(dirname "$(dirname "$x")")/mcpp-package.json" ]] && alone "$x"; }; then echo "$x"; exit 0; fi

home="$(dirname "$(dirname "$x")")"
[[ -d "$home/data/xpkgs/xim-x-xlings" ]] || home="${XLINGS_HOME:-$HOME/.xlings}"
version="$(XLINGS_HOME="$home" "$x" --version | tr -d '\r' | awk 'NR == 1 { print $2 }')"
store="$home/data/xpkgs/xim-x-xlings/$version"
[[ -n "$version" && -d "$store" ]] || fail "$x does not run alone, and $home holds no xlings '$version'"
arch="$(uname -m)"
[[ "$arch" != arm64 ]] || arch=aarch64

mkdir -p "$dir/bin" "$dir/lib/$arch"
dir="$(cd "$dir" && pwd)"
cp -f "$x" "$dir/bin/xlings$suffix"
# The store holds the image as the release archive does, or (after a self update) packed in an okb.
if [[ -f "$store/lib/$arch/xlings.oke" ]]; then
    from="$store"
    cp -f "$from/lib/$arch/xlings.oke" "$dir/lib/$arch/"
else
    from="$tmp/okb"
    unzip -q "$store/xlings.okb" "$arch/xlings.oke" 'libexec/*' -d "$from" || fail "no $arch image in $store"
    cp -f "$from/$arch/xlings.oke" "$dir/lib/$arch/"
fi
[[ ! -d "$from/libexec" ]] || cp -Rf "$from/libexec" "$dir/"
alone "$dir/bin/xlings$suffix" || fail "$dir/bin/xlings$suffix does not run alone"
echo "$dir/bin/xlings$suffix"
