#!/usr/bin/env bash
# A system made by the installed package, as a person with an xlings makes one: `luban new`, the luban a run in it is
# given, a package installed from inside, the system carried elsewhere and made again, back a generation, an upgrade that
# has nothing to do, and its removal.
#
#   tests/e2e/luban_package_system.sh <luban-<version>-linux-<arch>.tar.gz>
#
# Linux's alone, on a host where a user namespace can be made. The xlings that makes the system is that of a release, not one
# that is installed: its archive (XLINGS_TARBALL), or its program where that was unpacked (XLINGS_BIN). The index is the published
# one, or XLINGS_TEST_INDEX, by the mirror XLINGS_TEST_MIRROR (GLOBAL).
set -euo pipefail
log()  { echo "[luban-package-system] $*"; }
fail() { echo "[luban-package-system] FAIL: $*" >&2; exit 1; }

archive=${1:?usage: luban_package_system.sh <archive>}
[[ -f "$archive" ]] || fail "no archive at $archive"
[[ "$(uname -s)" == Linux ]] || fail "a Luban system is made on Linux"
name=$(basename "$archive" .tar.gz)
version=$(cut -d- -f2 <<<"$name")

# A short path: sockets are beneath the home, and a socket's name has a small limit.
root=$(mktemp -d /tmp/lps.XXXXXX)
cleanup() {
    # The services would end by themselves a little later: luban-init ends with all of them.
    kill "$(cat "$root/home/.luban/bus/init" 2>/dev/null)" 2>/dev/null || true
    sleep 1
    chmod -R u+w "$root" 2>/dev/null || true
    rm -rf "$root" 2>/dev/null || true
}
trap cleanup EXIT
mkdir -p "$root/install" "$root/home" "$root/runtime" "$root/work"
chmod 700 "$root/runtime"
tar -xzf "$archive" -C "$root/install"
top="$root/install/$name"
xh="$root/home/.xlings"

mkdir -p "$xh"
if [[ -n "${XLINGS_TARBALL:-}" ]]; then
    mkdir "$root/xlings"
    tar -xzf "$XLINGS_TARBALL" -C "$root/xlings" --strip-components=1
    from="$root/xlings"
else
    from="$(dirname "$(dirname "${XLINGS_BIN:?the xlings of a release: XLINGS_TARBALL or XLINGS_BIN}")")"
fi
for part in bin lib libexec; do [[ ! -d "$from/$part" ]] || cp -R "$from/$part" "$xh/"; done
index="${XLINGS_TEST_INDEX:-}"
if [[ -n "$index" ]]; then
    printf '{"mirror":"%s","index_repos":[{"name":"xim","url":"%s"}]}\n' "${XLINGS_TEST_MIRROR:-GLOBAL}" "$index" > "$xh/.xlings.json"
else
    printf '{"mirror":"%s"}\n' "${XLINGS_TEST_MIRROR:-GLOBAL}" > "$xh/.xlings.json"
fi

# The person: a home of their own, the package on the path, and nothing inherited.
as_person() {
    (cd "$root/work" && env -i PATH="$top/bin:/usr/bin:/bin" HOME="$root/home" XLINGS_HOME="$xh" \
        XDG_RUNTIME_DIR="$root/runtime" TERM=xterm LANG=C.UTF-8 ${https_proxy:+https_proxy="$https_proxy"} "$@")
}
# step <what> <command...>: it must succeed; its output, shown, is in $out.
step() {
    local what="$1" status=0; shift
    log "$what"
    out=$(as_person "$@" 2>&1) || status=$?
    out=$(tr -d '\r' <<<"$out")
    printf '%s\n' "$out" | sed 's/^/      /'
    ((status == 0)) || fail "$what (exit $status)"
}
# line <what> <regex>: a line of $out is that, whatever sign stands before it.
line() { grep -qxE -- "( *(✓|⚠|✗) +| *)$2" <<<"$out" || fail "$1: no line '$2' in the output above"; }

step "xlings self init" "$xh/bin/xlings" self init
# The index, fetched here so that a fetch that fails says so: a network's bad minute is not the code's.
for attempt in 1 2 3; do
    if as_person "$xh/bin/xlings" update; then break; fi
    [[ "$attempt" != 3 ]] || fail "the package index could not be fetched"
    sleep 30
done
step "luban new box --edition tiny" timeout 1500 luban new box --edition tiny -y

step "in the system: luban --version" timeout 300 luban run box -- /bin/sh -c "luban --version"
line "luban in the system" "luban $version"
step "in the system: a run started by luban" timeout 300 luban run box -- /bin/sh -c "luban run -- /bin/sh -c 'echo in'"
line "the run in the system" "in"
[[ "$out" != *"luban:"* && "$out" != *"✗"* && "$out" != *"⚠"* ]] || fail "a run in a run of the system says something is not there"
step "what stands" luban status box --check
line "it was tried" "a run in it works"
step "a package is installed from inside" timeout 600 luban run box -- xlings install -y make
step "and is there" luban run box -- make --version
# What lies at a name in the system, by its owner's eyes: the same elsewhere.
as_person luban run box -- /bin/sh -c "echo kept > /etc/kept; chmod 640 /etc/kept"
step "it is one file" timeout 300 luban export box box.luban
step "and one tree" timeout 300 luban export box box.tar
tar -tf "$root/work/box.tar" | grep -x "xlings/data/xpkgs/xim-x-make/[^/]*/bin/make" > /dev/null || fail "the tree lacks the package make"
step "it is made again from its file" timeout 600 luban import box.luban --name twin --yes
step "as it was" luban run twin -- /bin/sh -c "make --version | head -1; cat /etc/kept; stat -c %a /etc/kept"
line "its file" "kept"
line "its permissions" "640"
step "the twin is removed" timeout 300 luban rm twin --yes
step "back a generation" timeout 300 luban rollback box
if as_person luban run box -- make --version > /dev/null 2>&1; then fail "make is there, a generation before it was installed"; fi
step "nothing to upgrade" timeout 600 luban upgrade box --dry-run
if as_person luban rm box > /dev/null 2>&1 < /dev/null; then fail "a system went without a word"; fi
step "it is removed" timeout 300 luban rm box --yes
step "nothing is left" luban ls
line "no system" "no systems: luban new <name> makes one"
log "PASS: a system made by $name is worked in, changed and removed"
