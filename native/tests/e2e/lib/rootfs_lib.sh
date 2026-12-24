# Shared by the root-projection scenarios (SubOS design part 2): a home whose
# entry is the static xlings under test, a Luban root made from the published
# editions, and the checks every scenario makes on what a root contains.
#
# Sourced, not run. Expects project_test_lib.sh first. (From xlings' tests/e2e/rootfs_lib.sh, with
# this repository's luban beside the xlings under test.)

# A home of its own whose entry is $BIN (the release build: static, so an
# exported image's xlings runs with no host under it).
rootfs_home() {
    local dir="$1"
    # The caller creates a new private test home; never empty an existing home.
    [[ ! -e "$dir" ]] || fail "test home already exists: $dir"
    mkdir -p "$dir"
    place_xlings "$dir" "$BIN"
    # luban beside it, as a release of Luban lays it out: luban-native, luban-init (a root's
    # /usr/bin/luban-init is what a Luban edition's init restarts into) and `luban`.
    local luban; luban="$(find_luban_bin)"
    cp "$luban" "$dir/bin/luban-native"; cp "$luban" "$dir/bin/luban-init"
    ln -s luban-native "$dir/bin/luban"
    # XLINGS_TEST_INDEX: an index to use instead of the published one (a
    # local checkout while its PR is open); in CI, the index under test that
    # tools/ci/xlings_tools.sh checked out, when there is one.
    # XLINGS_TEST_MIRROR: GLOBAL, or CN where GLOBAL's endpoints only time out.
    local index="${XLINGS_TEST_INDEX:-}"
    [[ -z "$index" && -d "${XLINGS_TOOLS_HOME:-}/index-under-test" ]] && index="$XLINGS_TOOLS_HOME/index-under-test"
    if [[ -n "$index" ]]; then
        printf '{"mirror":"%s","index_repos":[{"name":"xim","url":"%s"}]}\n' \
            "${XLINGS_TEST_MIRROR:-GLOBAL}" "$index" > "$dir/.xlings.json"
    else
        printf '{"mirror":"%s"}\n' "${XLINGS_TEST_MIRROR:-GLOBAL}" > "$dir/.xlings.json"
    fi
    RH="$dir"
    X self init >/dev/null 2>&1 || fail "self init of $dir failed"
}

# xlings against $RH, from a neutral directory, with nothing inherited that
# names another home or SubOS.
X() {
    ( cd /tmp && env -u XLINGS_ACTIVE_SUBOS -u XLINGS_PROJECT_DIR -u XLINGS_SUBOS_MODE \
        -u XLINGS_BROKER_SOCKET -u XLINGS_SESSION_FD XLINGS_HOME="$RH" \
        "$RH/bin/xlings" "$@" )
}

# What a root's /usr holds, as one line per link -- with the SubOS's own name
# taken out (an exported instance is its image's `default`). Every
# presentation of the same declaration must print the same lines.
#   $1: a command prefix that runs `sh -c` inside the root
# A directory of /usr/lib is one whatever presents it: a mount point in an
# instance and a machine, a link in an exported tar (LUBAN-FHS-PATHS).
tree_lines_script='cd /usr && for f in bin/* lib/*; do if [ -d "$f" ]; then printf "%s dir\n" "$f"; else printf "%s %s\n" "$f" "$(readlink "$f")"; fi; done | sed -E "s|/subos/[^/]+/|/subos/*/|g"'

# Retry what talks to the network: a mirror's bad minute is not the code's.
retry() {
    local n=0
    until "$@"; do
        n=$((n + 1))
        [[ $n -ge 3 ]] && return 1
        sleep 5
    done
}

# luban-native against $RH, as X is xlings.
L() {
    ( cd /tmp && env -u XLINGS_ACTIVE_SUBOS -u XLINGS_PROJECT_DIR -u XLINGS_SUBOS_MODE \
        -u XLINGS_BROKER_SOCKET -u XLINGS_SESSION_FD XLINGS_HOME="$RH" DISPLAY= WAYLAND_DISPLAY= \
        "$RH/bin/luban-native" "$@" )
}

# Where a Luban system's own files are: in the system domain's private home
# when this host built it there (part 3 §3.4), else in the home itself.
sysdir() { local d="$RH/domains/xlings/private/subos/$1"; [[ -d "$d" ]] && echo "$d" || echo "$RH/subos/$1"; }
# The home a system's files are in, and that home as the system sees it (what
# its links and records name): /xlings in a domain, else the home's own path.
syshome() { (cd "$(sysdir "$1")/../.." && pwd -P); }
sysseen() { [[ "$(sysdir "$1")" == "$RH/domains/"* ]] && echo /xlings || echo "$RH"; }
# A path a system names, where it is on this host.
onhost() { local seen="$1" name="$2" s; s="$(sysseen "$name")"
           [[ "$seen" == "$s/"* ]] && echo "$(syshome "$name")/${seen#"$s"/}" || echo "$seen"; }

# `luban new <name> --xpkg <edition>`, retried from scratch: a mirror's bad
# minute leaves a half-made root, which the next try removes.
rootfs_new() {
    local name="$1" from="$2" log="$3" n=0
    until L new "$name" --xpkg "$from" -y >"$log" 2>&1; do
        n=$((n + 1))
        [[ $n -ge 3 ]] && { tail -30 "$log"; return 1; }
        L rm "$name" -y >/dev/null 2>&1 || true
        sleep 5
    done
}

# Keep the published recipe's install/config hooks. Only the candidate resource
# and its latest ref differ; the binary still goes through download + extraction.
rootfs_update_fixture() {
    local dir="$1" home="$2" archive="${ROOTFS_UPDATE_ARCHIVE:-${XLINGS_TARBALL:-$BUILD_DIR/release.tar.gz}}"
    local recipe="$home/data/xim-pkgindex/pkgs/x/xlings.lua" package_name digest
    [[ -f "$recipe" ]] || fail "the root's official xlings recipe is missing: $recipe"
    [[ -f "$archive" ]] || fail "self-update needs the candidate release archive: $archive"
    command -v python3 >/dev/null || fail "self-update fixture requires python3 on the host"
    ROOTFS_CANDIDATE_VERSION="$("$BIN" --version | awk 'NR == 1 { print $2 }')"
    [[ "$ROOTFS_CANDIDATE_VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+\.[0-9]+$ ]] \
        || fail "cannot identify the candidate release version"
    package_name="xlings-$ROOTFS_CANDIDATE_VERSION-linux-$(uname -m)"
    digest="$(tar -xzOf "$archive" "$package_name/bin/xlings" | sha256sum | awk '{ print $1 }')" \
        || fail "candidate archive does not contain $package_name/bin/xlings"
    [[ "$digest" == "$(sha256sum "$BIN" | awk '{ print $1 }')" ]] \
        || fail "candidate archive and XLINGS_BIN differ"
    mkdir -p "$dir/index/pkgs/x"
    cp "$recipe" "$dir/index/pkgs/x/xlings.lua"
    cp "$archive" "$dir/$package_name.tar.gz"
    python3 - "$dir" >"$dir/http.log" 2>&1 <<'PY' &
import functools
import http.server
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(root))
with http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler) as server:
    (root / "port").write_text(str(server.server_port))
    server.serve_forever()
PY
    ROOTFS_HTTP_PID=$!
    local attempt
    for attempt in $(seq 1 100); do
        [[ -s "$dir/port" ]] && break
        kill -0 "$ROOTFS_HTTP_PID" 2>/dev/null || fail "candidate HTTP server exited"
        sleep 0.05
    done
    [[ -s "$dir/port" ]] || fail "candidate HTTP server did not become ready"
    digest="$(sha256sum "$dir/$package_name.tar.gz" | awk '{ print $1 }')"
    # The published versions as the client reads them (interface package_info,
    # feature package_versions), not a regex over the recipe's text: how the
    # index lays a recipe out is its own (design 2026-10-23 part 3, U5).
    local RH="$home" info
    info="$(X interface package_info --args '{"target":"xim:xlings","platform":"linux"}')" \
        || fail "cannot read the published xlings versions: $info"
    ROOTFS_OLD_VERSION="$(python3 - "$dir/index/pkgs/x/xlings.lua" \
        "$ROOTFS_CANDIDATE_VERSION" "$(cat "$dir/port")" "$package_name" "$digest" "$info" <<'PY'
import json
import pathlib
import sys

recipe = pathlib.Path(sys.argv[1])
candidate, port, package_name, digest, info = sys.argv[2:]
events = [json.loads(line) for line in info.splitlines() if line.startswith("{")]
package = next((e["payload"]["package"] for e in events if e.get("dataKind") == "info_panel"), None)
if not package or not package.get("versions"):
    raise SystemExit("package_info carries no versions of xim:xlings: " + info[-500:])
number = lambda version: tuple(map(int, version.split('.')))
released = [v for v in package["versions"] if all(part.isdigit() for part in v.split('.'))]
older = [version for version in released if number(version) < number(candidate)]
if not older:
    raise SystemExit("fixture needs a distinct published predecessor")
latest = package.get("version", "")
predecessor = latest if latest in older else max(older, key=number)
recipe.write_text(recipe.read_text() + '\npackage.xpm.linux["' + candidate + '"] = {\n'
                  + '    url = "http://127.0.0.1:' + port + '/' + package_name + '.tar.gz",\n'
                  + '    sha256 = "' + digest + '",\n'
                  + '}\npackage.xpm.linux["latest"] = { ref = "' + candidate + '" }\n')
print(predecessor)
PY
    )" || fail "cannot prepare the official self-update recipe"
}

# The kernel a root holds, as this host reaches it (design 2026-10-16 L
# §6.2): usr/lib/modules/<release> is a directory entry of the generation
# (mounts.tsv), its target named as the root sees it -- a domain's home at
# /xlings. Its vmlinuz, or nothing.
root_kernel() {
  local inst="$1" gen home entry target
  gen="$(cd "$inst/root" && pwd -P)" || return 1
  home="$(cd "$inst/../.." && pwd -P)"
  if [[ -f "$gen/mounts.tsv" ]]; then
    while IFS=$'\t' read -r entry target; do
      case "$entry" in usr/lib/modules/*) ;; *) continue ;; esac
      [[ -e "$target" ]] || target="$home/${target#/xlings/}"
      if [[ -f "$target/vmlinuz" ]]; then echo "$target/vmlinuz"; return 0; fi
    done < "$gen/mounts.tsv"
  fi
  ls "$gen"/usr/lib/modules/*/vmlinuz 2>/dev/null | head -1
}
