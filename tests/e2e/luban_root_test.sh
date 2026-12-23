#!/usr/bin/env bash
# A Luban root (xlings design part 2 §3, §6; convergence design §5.4): made by
# luban from the published editions, presented by luban, entered in bwrap,
# changed from inside, rolled back.
#
#   1. tiny: the presentation's shape (merged-usr, /usr at the current
#      generation, links straight into payloads), its /etc, its owner file;
#   2. entered: uid 0, the root's own userland and nothing of the host's;
#   3. an install from inside is in /usr at once; rollback moves the pointer
#      back and forward without laying anything out again;
#   4. the role table: a boot entry is not removed; a view is no root;
#   5. core, `from` tiny: the chain merged (upper wins), GNU tools over
#      busybox, a C program compiled and run inside, mapping nothing of the host;
#   6. every form-X executable of core resolves its closure in an empty root,
#      and the gcc shim (an alias) runs with no /bin/sh at all;
#   7. what is searched (interpreters, run paths, shebangs) names only the
#      system's home -- no build machine;
#   8. desktop 0.1.0, `from` core: a GL program compiled inside renders a frame
#      offscreen (llvmpipe), every GL object from the payloads.
#
set -euo pipefail
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/lib/project_test_lib.sh"
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/lib/rootfs_lib.sh"

BIN="$(find_xlings_bin)"
RUNTIME_DIR="$(runtime_home_dir luban_root)"
rm -rf "$RUNTIME_DIR"; mkdir -p "$RUNTIME_DIR"
rootfs_home "$RUNTIME_DIR/home"
H="$RH"

log "1. tiny"
rootfs_new tiny subos:luban-tiny "$RUNTIME_DIR/new-tiny.log" || fail "luban new tiny --xpkg subos:luban-tiny"
S="$(sysdir tiny)"; SH="$(syshome tiny)"; SEEN="$(sysseen tiny)"
# The owner file luban handed xlings: a root, made by luban (it names no presenter: the root is presented in process).
grep -q '"kind": *"rootfs"' "$SH/config/subos/tiny/instance.json" || fail "the instance is not declared a root"
! grep -q '"presenter"' "$SH/config/subos/tiny/instance.json" || fail "the root names a presenter"
# /usr is the mount point a presentation mounts the generation on (design
# 2026-10-16 L §6.2); the generation it presents is recorded beside /etc.
[[ -d "$S/rootfs/usr" && ! -L "$S/rootfs/usr" ]] || fail "rootfs/usr is not a directory"
[[ "$(cat "$S/rootfs/etc/xlings/usr")" == "$SEEN/subos/tiny/root/usr" ]] || fail "rootfs/usr presents $(cat "$S/rootfs/etc/xlings/usr")"
[[ "$(readlink "$S/root")" == root.gen/* ]] || fail "the pointer is $(readlink "$S/root")"
for l in bin:usr/bin sbin:usr/bin lib:usr/lib lib64:usr/lib64; do
  [[ "$(readlink "$S/rootfs/${l%%:*}")" == "${l#*:}" ]] || fail "/${l%%:*} is not -> ${l#*:}"
done
sh_target="$(readlink "$S/root/usr/bin/sh")"
[[ "$sh_target" == "$SEEN/data/xpkgs/xim-x-busybox/"*"/bin/sh" ]] \
  || fail "/usr/bin/sh is not a direct link into busybox: $sh_target"
[[ -L "$S/root/usr/bin/luban-native" ]] || fail "the presenter is not in the root's /usr/bin"
# An edition does not carry a kernel (Luban design §A6): an image's comes with
# its boot profile, installed when the image is made.
[[ -z "$(root_kernel "$S")" ]] || fail "the edition put a kernel into the root"
grep -q '"profile": *"xim:luban-boot-generic@' "$SH/config/subos/tiny/instance.json" \
  || fail "the edition's boot profile is not recorded"
# The factory files are links to what the system calls /xlings/...: in a domain they are named from
# inside (step 2 reads them there); on the host they are links, not files.
[[ -L "$S/rootfs/etc/inittab" && -L "$S/rootfs/etc/init.d/rcS" ]] || fail "factory /etc missing"
grep -q '^root:x:0:0:' "$S/rootfs/etc/passwd" || fail "no root user"
grep -q '^nobody:' "$S/rootfs/etc/passwd" || fail "sysusers did not add nobody"
# Factory /etc fills only what is missing; sysusers only appends.
echo "mine" > "$S/rootfs/etc/hostname.local"
echo "kept:x:4242:4242::/:/bin/false" >> "$S/rootfs/etc/passwd"

log "2. entered as its own root"
out="$(L run tiny -- /bin/sh -c 'id -u; . /etc/os-release; echo "$ID/$VARIANT_ID"; test -x /etc/init.d/rcS || echo NO-RCS; test -e /usr/bin/apt-get && echo HOST-USERLAND; echo done' 2>&1)" \
  || fail "run failed: $out"
! grep -q NO-RCS <<<"$out" || fail "the factory /etc names no init script inside the root: $out"
grep -qx 0 <<<"$out" || fail "not uid 0 inside: $out"
grep -qx 'luban/tiny' <<<"$out" || fail "not the root's os-release: $out"
! grep -q HOST-USERLAND <<<"$out" || fail "the host's /usr is visible"

log "3. install from inside, then roll back"
before="$(readlink "$S/root")"
out="$(L run tiny -- /bin/sh -c 'xlings install -y make >/dev/null 2>&1; make --version | head -1' 2>&1)" \
  || fail "install inside failed: $out"
grep -q 'GNU Make' <<<"$out" || fail "make not in /usr/bin after installing it inside: $out"
after="$(readlink "$S/root")"
[[ "$after" != "$before" ]] || fail "no new generation"
[[ "$(cat "$S/rootfs/etc/hostname.local")" == mine ]] || fail "a presentation replaced the machine's own /etc file"
grep -q '^kept:x:4242:' "$S/rootfs/etc/passwd" || fail "a presentation dropped a user the machine added"
L rollback tiny -y >/dev/null 2>&1 || fail "rollback failed"
[[ "$(readlink "$S/root")" == "$before" ]] || fail "rollback did not move the pointer back"
[[ ! -L "$S/root/usr/bin/make" ]] || fail "make still in the rolled-back generation"
L rollback tiny --to "${after##*/}" -y >/dev/null 2>&1 || fail "rollback --to failed"
[[ -L "$S/root/usr/bin/make" ]] || fail "rollback --to did not bring make back"

log "4. the role table"
L boot tiny >/dev/null 2>&1 || fail "luban boot tiny"
out="$(L rm tiny -y 2>&1)" && fail "a boot entry was removed"
grep -q "boot entry" <<<"$out" || fail "the refusal does not say why: $out"
X subos new aview >/dev/null 2>&1 || fail "subos new aview"
for verb in "rollback aview -y" "boot aview" "export aview $RUNTIME_DIR/x.tar"; do
  out="$(L $verb 2>&1)" && fail "luban $verb on a view succeeded"
  grep -qi "root\|not a Luban system\|no such" <<<"$out" || fail "luban $verb: no reason given: $out"
done

log "5. core from tiny"
rootfs_new core subos:luban-core "$RUNTIME_DIR/new-core.log" || fail "luban new core --xpkg subos:luban-core"
C="$(sysdir core)"; CH="$(syshome core)"; CSEEN="$(sysseen core)"
[[ -L "$C/rootfs/etc/inittab" ]] || fail "tiny's inittab did not come down the chain"
cat > "$C/rootfs/root/hello.c" <<'EOF'
#include <stdio.h>
int main(void) {
    FILE *m = fopen("/proc/self/maps", "r");
    char line[4096];
    while (m && fgets(line, sizeof line, m)) {
        char *p = line; while (*p && *p != '/') ++p;
        if (*p) fputs(p, stdout);
    }
    puts("hello from luban-core");
    return 0;
}
EOF
out="$(L run core -- /bin/sh -c 'grep "^VARIANT_ID=" /etc/os-release; ls --version | head -1; bash -c "echo bash-ok"; cd /root && gcc hello.c -o hello && ./hello' 2>&1)" \
  || fail "core: $out"
grep -q '^VARIANT_ID=core' <<<"$out" || fail "core's os-release did not win: $out"
grep -q 'GNU coreutils' <<<"$out" || fail "ls is not GNU coreutils: $out"
grep -q 'bash-ok' <<<"$out" || fail "no bash: $out"
grep -q 'hello from luban-core' <<<"$out" || fail "the program did not run: $out"
# What it mapped: the root's own files and the system home's payloads, nothing else.
foreign="$(grep '^/' <<<"$out" | grep -v "^$CSEEN/\|^/root/\|^/usr/" || true)"
[[ -z "$foreign" ]] || fail "mapped from outside the root: $foreign"

# The form-X executables of /usr/bin, as files on this host.
executables() { for l in "$C"/root/usr/bin/*; do onhost "$(readlink "$l")" core; done | sort -u; }

log "6. closures in an empty root; the gcc shim without a shell"
loader="$(onhost "$(readlink "$C/root/usr/lib64/ld-linux-x86-64.so.2")" core)"
loader_seen="$(readlink "$C/root/usr/lib64/ld-linux-x86-64.so.2")"
checked=0
while IFS= read -r f; do
  [[ -f "$f" ]] || continue
  interp="$(readelf -lW "$f" 2>/dev/null | sed -n 's/.*interpreter: \(.*\)]/\1/p' || true)"
  [[ "$interp" == "$CSEEN/"* ]] || continue
  seen="$CSEEN/${f#"$CH"/}"
  res="$(bwrap --tmpfs /tmp --ro-bind "$CH" "$CSEEN" --proc /proc --dev /dev "$loader_seen" --list "$seen" 2>&1)" \
    || fail "$f: $res"
  grep -q "not found" <<<"$res" && fail "$f: $res"
  outside="$(grep '=>' <<<"$res" | grep -v "=> $CSEEN/" || true)"
  [[ -z "$outside" ]] || fail "$f resolves outside the system home: $outside"
  checked=$((checked + 1))
done < <(executables)
(( checked > 50 )) || fail "only $checked form-X executables checked"
log "  $checked executables, every closure inside the system home"
[[ -f "$loader" ]] || fail "no loader at $loader"
printf 'int main(void){return 0;}\n' > "$RUNTIME_DIR/a.c"
# core's own shims, in a root with nothing but the system home: no /bin, no /usr.
out="$(bwrap --tmpfs /tmp --bind "$CH" "$CSEEN" --ro-bind "$RUNTIME_DIR/a.c" /tmp/a.c --proc /proc --dev /dev \
        --clearenv --setenv PATH "$CSEEN/subos/core/bin" --setenv XLINGS_HOME "$CSEEN" --setenv XLINGS_ACTIVE_SUBOS core \
        --setenv HOME /tmp "$CSEEN/subos/core/root/usr/bin/busybox" sh -c \
        'gcc -c /tmp/a.c -o /tmp/a.o && echo shim-ok; ls /bin >/dev/null 2>&1 || echo no-bin' 2>&1)" || true
grep -q shim-ok <<<"$out" || fail "the gcc shim did not compile without /bin/sh: $out"
grep -q no-bin <<<"$out" || fail "the root had a /bin after all: $out"

log "7. only the system home is named where things are looked up"
bad=""
while IFS= read -r f; do
  [[ -f "$f" ]] || continue
  if [[ "$(head -c 4 "$f" 2>/dev/null)" == $'\x7fELF' ]]; then
    for p in $(readelf -lW "$f" 2>/dev/null | sed -n 's/.*interpreter: \(.*\)]/\1/p') \
             $(readelf -dW "$f" 2>/dev/null | sed -n 's/.*R[UN]*PATH.*\[\(.*\)\]/\1/p' | tr ':' ' '); do
      [[ "$p" == "$CSEEN/"* || "$p" == '$ORIGIN'* ]] || bad+="$f: $p"$'\n'
    done
  elif [[ "$(head -c 2 "$f" 2>/dev/null)" == '#!' ]]; then
    interp="$(head -1 "$f" | sed -E 's/^#! *([^ ]+).*/\1/')"
    case "$interp" in
      "$CSEEN/"*|/bin/sh|/bin/bash|/usr/bin/env|/usr/bin/perl|/usr/bin/python3) ;;
      *) bad+="$f: shebang $interp"$'\n' ;;
    esac
  fi
done < <(executables)
[[ -z "$bad" ]] || fail "names outside the system home:"$'\n'"$bad"

log "8. desktop renders offscreen"
# 0.1.0: the edition that is a GL stack (Mesa); later ones are a session (labwc-desktop).
rootfs_new desk subos:luban-desktop@0.1.0 "$RUNTIME_DIR/new-desk.log" || fail "luban new desk --xpkg subos:luban-desktop@0.1.0"
D="$(sysdir desk)"; DSEEN="$(sysseen desk)"
cp "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/fixtures/glprobe.c" "$D/rootfs/root/glprobe.c"
out="$(L run desk -- /bin/sh -c 'cd /root && gcc glprobe.c -o glprobe -lEGL -lGL && ./glprobe' 2>&1)" \
  || fail "desktop: $out"
grep -q '^RESULT=ok' <<<"$out" || fail "desktop: no frame rendered: $out"
grep -q '^PIXEL=336699' <<<"$out" || fail "desktop: the pixel is not the one asked for: $out"
foreign="$(grep '^LOADED=' <<<"$out" | grep -v "^LOADED=$DSEEN/" || true)"
[[ -z "$foreign" ]] || fail "desktop: GL objects from outside the system home: $foreign"

log "PASS: roots are made, presented, entered, changed from inside and rolled back"
