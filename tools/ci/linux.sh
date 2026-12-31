#!/usr/bin/env bash
# What a Linux with a disk of its own begins with (modules/machine/src/kit.cppm), for a Linux of one processor:
#   tools/ci/linux.sh <directory> <processor>
#     linux.qcow2           a disk of 1 TiB with an ext4 and nothing in it, which takes the room of what is written on it
#     busybox               one program with the tools of a Linux (GPL-2.0: its text and where its source is are in licenses/)
#     ca-certificates.crt   the certificates of the web, as Mozilla has them
#     xlings/               the release of xlings, without what is for other systems and what is about its index
# Needs mke2fs (e2fsprogs) and qemu-img (qemu-utils).
set -euo pipefail
to=${1:?usage: linux.sh <directory> <processor>}
arch=${2:?usage: linux.sh <directory> <processor>}
xlings=2026.12.31.1 busybox=1.35.0
# Of xlings' archive; empty while that version is not released: then it is the one its pull request packed, which takes a token.
xlings_sum=

export PATH="$PATH:/usr/sbin:/sbin"
mkdir -p "$to"; to=$(cd "$to" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
fetch() {    # file, its sha256, where it is
  curl -fsSL --retry 5 --retry-delay 10 -o "$work/$1" "$3"
  echo "$2  $work/$1" | sha256sum -c --quiet -
}

# The same bytes whenever it is made. Its tables lie together and are written as they are used.
truncate -s 1T "$work/disk"
E2FSPROGS_FAKE_TIME=1 mke2fs -q -t ext4 -m 0 -L luban -U 6c756261-6e00-4000-8000-6c696e757800 -O ^resize_inode,sparse_super2 \
  -E lazy_itable_init=1,lazy_journal_init=1,packed_meta_blocks=1,hash_seed=6c756261-6e00-4000-8000-6c696e757801 "$work/disk"
qemu-img convert -O qcow2 "$work/disk" "$to/linux.qcow2"

case "$arch" in
  x86_64)  fetch busybox 6e123e7f3202a8c1e9b1f94d8941580a25135382b99e8d3e34fb858bba311348 "https://busybox.net/downloads/binaries/$busybox-x86_64-linux-musl/busybox" ;;
  aarch64) fetch busybox 5e219079f7326bf8baa2e912b623f692223b52c85d9367383c76a438d74c007e "https://github.com/xlings-res/busybox/releases/download/$busybox/busybox-$busybox-linux-aarch64" ;;
  *) echo "::error::nothing is known for the processor $arch" >&2; exit 2 ;;
esac
install -m755 "$work/busybox" "$to/busybox"
fetch certificates b6e66569cc3d438dd5abe514d0df50005d570bfc96c14dca8f768d020cb96171 https://curl.se/ca/cacert-2026-03-19.pem
install -m644 "$work/certificates" "$to/ca-certificates.crt"

if [ -n "$xlings_sum" ]; then
  fetch xlings.tar.gz "$xlings_sum" "https://github.com/openxlings/xlings/releases/download/v$xlings/xlings-$xlings-openkal-bundle.tar.gz"
else
  branch=$(sed -n 's/^default_branch=\([^ ]*\).*/\1/p' "$(dirname "$0")/xlings_candidate.sh")
  # Of a branch of that repository, and not of one with the same name that somebody asks to have merged from elsewhere.
  id=$(gh api "repos/openxlings/xlings/actions/artifacts?name=xlings-bundle-linux&per_page=50" \
    --jq "[.artifacts[]|select(.workflow_run.head_branch==\"$branch\" and .workflow_run.head_repository_id==.workflow_run.repository_id and (.expired|not))][0].id // empty")
  [ -n "$id" ] || { echo "::error::no build of xlings' branch $branch" >&2; exit 1; }
  gh api "repos/openxlings/xlings/actions/artifacts/$id/zip" > "$work/candidate.zip"
  unzip -q -d "$work/candidate" "$work/candidate.zip"
  (cd "$work/candidate" && sha256sum -c --quiet "xlings-$xlings-openkal-bundle.tar.gz.sha256")
  mv "$work/candidate/xlings-$xlings-openkal-bundle.tar.gz" "$work/xlings.tar.gz"
fi
rm -rf "$to/xlings"; mkdir "$to/xlings"
tar -xzf "$work/xlings.tar.gz" -C "$to/xlings" --strip-components=1
find "$to/xlings/libexec/xlings" -mindepth 1 -maxdepth 1 ! -name "linux-$arch" -exec rm -r {} +
find "$to/xlings/lib" -mindepth 1 -maxdepth 1 ! -name "$arch" -exec rm -r {} +
install -m755 "$to/xlings/libexec/xlings/linux-$arch/xlings-door" "$to/xlings/bin/xlings"
rm -f "$to/xlings/bin/xlings.exe"
# Of its index what a package is installed by, and not what the index is worked on with.
for part in .agents .github docs tests; do rm -rf "$to/xlings/data/xim-pkgindex/$part"; done

fetch source.tar.bz2 faeeb244c35a348a334f4a59e44626ee870fb07b6884d68c10ae8bc19f83a694 "https://busybox.net/downloads/busybox-$busybox.tar.bz2"
mkdir -p "$to/licenses"
{
  echo "BusyBox $busybox, which is not changed. Its source: https://busybox.net/downloads/busybox-$busybox.tar.bz2"
  echo
  tar -xjOf "$work/source.tar.bz2" "busybox-$busybox/LICENSE"
} > "$to/licenses/busybox"
