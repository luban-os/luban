#!/usr/bin/env bash
# A Luban root exported as an image and run as a machine's whole userland
# (xlings design part 2 §5, §6, §11): deployment R in a container, where xlings
# is the only package manager there is and luban presents the root.
#
#   1. `luban export <name> <file>.tar.gz`, `docker import`: the image's /usr
#      is the presentation, its xlings the static build, its glibc ours;
#   2. inside, xlings installs with the root's own tools (busybox, patchelf):
#      nothing of a host under it;
#   3. a host-built program (PT_INTERP /lib64/ld-linux-x86-64.so.2) finds its
#      libraries through /lib64 and the logical-root loader;
#   4. a half-written /usr (libc gone from the current generation): programs
#      fail, luban rolls the root back, they run again;
#   5. no patchelf: ELF relocation is in process (luban.okelf), so an
#      install needs no tool and the payload is linked into /usr/lib;
#   6. the layout the system was made in (multi: /xlings, built in the system
#      domain; single: the builder's home path), recorded in the image;
#   7. self update in deployment R is a new generation: /usr/bin/xlings
#      moves from a published payload to the candidate release, and luban's
#      rollback restores the old version without replacing the static stage0 entry.
#
set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/lib/project_test_lib.sh"
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/lib/rootfs_lib.sh"

BIN="$(find_xlings_bin)"
RUNTIME_DIR="$(runtime_home_dir luban_docker)"
rm -rf "$RUNTIME_DIR"; mkdir -p "$RUNTIME_DIR"
IMG=xlings-e2e-luban
cleanup() {
    if [[ -n "${ROOTFS_HTTP_PID:-}" ]]; then
        kill "$ROOTFS_HTTP_PID" 2>/dev/null || true
        wait "$ROOTFS_HTTP_PID" 2>/dev/null || true
    fi
    docker rm -f warm >/dev/null 2>&1 || true
    docker rmi -f "$IMG" "$IMG-warm" >/dev/null 2>&1 || true
}
trap cleanup EXIT

rootfs_home "$RUNTIME_DIR/home"
H="$RH"
rootfs_new tiny subos:luban-tiny "$RUNTIME_DIR/new.log" || fail "luban new tiny --xpkg subos:luban-tiny"
# The home the image carries, at the path the system sees it at.
SEEN="$(sysseen tiny)"

log "1. luban export, docker import"
L export tiny "$RUNTIME_DIR/tiny.tar.gz" >"$RUNTIME_DIR/export.log" 2>&1 \
  || { PRIV="$H/domains/xlings/private"
       { echo "--- rootfs of tiny"; ls -la "$PRIV/subos/tiny" "$PRIV/subos/tiny/rootfs" 2>&1 | head -30
         echo "--- owner rootfs"; ls -la "$H/subos/tiny" 2>&1 | head -10
         echo "--- new.log"; tail -12 "$RUNTIME_DIR/new.log"
         echo "--- present"; grep -rhi "present\|machine /etc\|etc" "$PRIV"/logs/ops 2>/dev/null | tail -8
         echo "--- export.log"; cat "$RUNTIME_DIR/export.log"; } >&2
       fail "luban export tiny tiny.tar.gz"; }
docker import "$RUNTIME_DIR/tiny.tar.gz" "$IMG" >/dev/null
D() { docker run --rm "$@"; }
out="$(D --network none "$IMG" /bin/sh -c '. /etc/os-release; echo "os=$ID/$VARIANT_ID"; readlink /usr; xlings --version; getconf GNU_LIBC_VERSION; cat /etc/xlings/root.json' 2>&1)" \
  || { PRIV="$H/domains/xlings/private"
       { set +e; echo "--- system dir"; ls -la "$PRIV/subos/tiny" 2>&1 | head -20
         echo "--- root pointer"; readlink -f "$PRIV/subos/tiny/root" 2>&1; ls -la "$PRIV/subos/tiny/root/usr/share/factory/etc/" 2>&1 | head -12
         echo "--- generation"; ls -la "$PRIV/subos/tiny/root.gen/5" 2>&1 | head -12; head -12 "$PRIV/subos/tiny/root.gen/5/mounts.tsv" 2>&1
         echo "--- tarball etc"; tar -tvzf "$RUNTIME_DIR/tiny.tar.gz" 2>&1 | grep -E " (\./)?etc/(os-release|passwd|profile|shells)" | head -10; } >&2
       fail "the image does not run: $out"; }
grep -q 'os=luban/tiny' <<<"$out" || fail "not luban tiny: $out"
grep -q "$SEEN/subos/default/root/usr" <<<"$out" || fail "/usr is not the default SubOS's presentation: $out"
grep -q "^xlings " <<<"$out" || fail "no xlings in the image: $out"
grep -q 'glibc 2.44' <<<"$out" || fail "not the xlings glibc: $out"

log "2. xlings installs inside, with the root's own tools"
out="$(D "$IMG" /bin/sh -c 'xlings install -y xz 2>&1 | tail -3; xz --version | head -1; readlink -f /usr/bin/xz' 2>&1)" \
  || fail "install inside the image: $out"
grep -q 'XZ Utils' <<<"$out" || fail "xz did not install or run: $out"
grep -q "$SEEN/data/xpkgs/xim-x-xz/" <<<"$out" || fail "xz is not linked from its payload: $out"

log "3. a host-built program in the root"
cp /usr/bin/true "$RUNTIME_DIR/host-true"
out="$(D -v "$RUNTIME_DIR/host-true:/root/host-true:ro" "$IMG" /bin/sh -c \
        '/root/host-true && echo host-binary-ran' 2>&1)" || true
grep -q host-binary-ran <<<"$out" || fail "a host-built binary did not run against /lib64: $out"

log "4. a half-written /usr, rolled back by luban"
# A newer generation first, so there is a good one to go back to.
out="$(D -e H="$SEEN" -v "$RUNTIME_DIR/host-true:/root/host-true:ro" "$IMG" /bin/sh -c '
    xlings install -y zlib >/dev/null 2>&1 || exit 1
    rm -f "$H/subos/default/root/usr/lib/libc.so.6" /etc/ld.so.cache
    /root/host-true >/dev/null 2>&1 && echo still-works || echo broken
    luban rollback default -y && /root/host-true >/dev/null 2>&1 && echo restored' 2>&1)" || true
grep -q broken <<<"$out" || fail "removing libc from /usr broke nothing: $out"
grep -q restored <<<"$out" || fail "rollback did not restore the root: $out"

log "5. no patchelf: ELF relocation is in process"
docker run --name warm "$IMG" /bin/sh -c 'xlings install -y zlib >/dev/null 2>&1 && xlings remove -y zlib >/dev/null 2>&1' \
  || fail "warming the download cache"
docker commit warm "$IMG-warm" >/dev/null
out="$(D --network none "$IMG-warm" /bin/sh -c 'xlings remove -y patchelf >/dev/null 2>&1; command -v patchelf >/dev/null 2>&1 && echo patchelf-still-here; xlings install -y zlib; echo rc=$?; test -e /usr/lib/libz.so.1 && echo zlib-in-usr' 2>&1)" || true
grep -q 'rc=0' <<<"$out" || fail "zlib did not install without patchelf: $out"
! grep -q 'patchelf-still-here' <<<"$out" || fail "patchelf is still in the image: $out"
grep -q 'zlib-in-usr' <<<"$out" || fail "zlib is not in /usr/lib after the install: $out"

log "6. the layout it was made in, recorded in the image"
out="$(D --network none "$IMG" /bin/sh -c 'cat /etc/xlings/root.json "$0/.xlings-home"; readlink /usr' "$SEEN" 2>&1)" \
  || fail "the image's records: $out"
grep -q "\"home\": \"$SEEN\"" <<<"$out" || fail "root.json: $out"
if [[ "$SEEN" == /xlings ]]; then
  grep -q '"root_layout": "multi"' <<<"$out" || fail "multi: marker: $out"
else
  grep -q '"root_layout": "single"' <<<"$out" || fail "single: marker: $out"
fi
grep -q '"root_layout"' "$H/.xlings-home" 2>/dev/null && fail "the builder's home was marked"

log "7. self update is a generation"
rootfs_update_fixture "$RUNTIME_DIR/self-update" "$H"
# The candidate stage0 owns the new root update semantics. The published old
# payload is a real /usr consumer; it is not asked to implement this PR's layout.
out="$(D --network host -e H="$SEEN" -e OLD_VERSION="$ROOTFS_OLD_VERSION" \
    -e CANDIDATE_VERSION="$ROOTFS_CANDIDATE_VERSION" \
    -v "$RUNTIME_DIR/self-update:/root/update-fixture:ro" "$IMG" /bin/sh -ec '
    export XLINGS_HOME="$H" PATH="$H/bin:/usr/bin:/bin"
    entry="$H/bin/xlings"
    stage0_hash=$(sha256sum "$entry")
    stage0_inode=$(stat -Lc "%d:%i" "$entry")
    "$entry" config --index-repo xim:/root/update-fixture/index >/tmp/index.log 2>&1 \
        || { cat /tmp/index.log; exit 1; }
    "$entry" update >/tmp/index.log 2>&1 || { cat /tmp/index.log; exit 1; }
    "$entry" install "xim:xlings@$OLD_VERSION" -y --use >/tmp/old.log 2>&1 \
        || { cat /tmp/old.log; exit 1; }
    before=$(readlink -f /usr/bin/xlings)
    before_gen=$(readlink "$H/subos/default/root")
    before_version=$(/usr/bin/xlings --version)
    echo "before=$before"; echo "before_gen=$before_gen"; echo "before_version=$before_version"
    test "$before_version" = "xlings $OLD_VERSION"
    test "$before" = "$H/data/xpkgs/xim-x-xlings/$OLD_VERSION/bin/xlings"
    "$entry" self update >/tmp/u.log 2>&1 || { cat /tmp/u.log; exit 1; }
    after=$(readlink -f /usr/bin/xlings)
    after_gen=$(readlink "$H/subos/default/root")
    after_version=$(/usr/bin/xlings --version)
    echo "after=$after"; echo "after_gen=$after_gen"; echo "after_version=$after_version"
    test "$after_version" = "xlings $CANDIDATE_VERSION"
    test "$after" = "$H/data/xpkgs/xim-x-xlings/$CANDIDATE_VERSION/bin/xlings"
    test "$after_gen" != "$before_gen"
    test "$(sha256sum "$entry")" = "$stage0_hash"
    test "$(stat -Lc "%d:%i" "$entry")" = "$stage0_inode"
    luban rollback default --to "${before_gen##*/}" -y >/tmp/rollback.log 2>&1 \
        || { cat /tmp/rollback.log; exit 1; }
    rolled=$(readlink -f /usr/bin/xlings)
    rolled_gen=$(readlink "$H/subos/default/root")
    rolled_version=$(/usr/bin/xlings --version)
    echo "rolled=$rolled"; echo "rolled_gen=$rolled_gen"; echo "rolled_version=$rolled_version"
    test "$rolled" = "$before"
    test "$rolled_gen" = "$before_gen"
    test "$rolled_version" = "$before_version"
    test "$(sha256sum "$entry")" = "$stage0_hash"
    test "$(stat -Lc "%d:%i" "$entry")" = "$stage0_inode"
    ' 2>&1)" || fail "self update or rollback failed: $out"
cat <<<"$out"
grep -q 'GET /xlings-.*\.tar\.gz HTTP/1\.[01]" 200' "$RUNTIME_DIR/self-update/http.log" \
    || fail "the candidate was not transferred through the actual HTTP downloader"

log "PASS: an exported Luban root is a machine whose only package manager is xlings"
