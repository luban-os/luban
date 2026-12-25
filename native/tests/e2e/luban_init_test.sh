#!/usr/bin/env bash
# luban-native and luban-init (SubOS design part 3 §8; Luban design §A1.1): one static binary,
# shipped in luban's Linux release (tools/luban_release.sh) under both names, and `luban` a link to
# luban-native. As luban-init it refuses to run as anything but a machine's first process; as luban
# it is the Luban tool, versioned as its archive.
set -euo pipefail
tarball="${1:?usage: luban_init_test.sh <luban release tarball>}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
tar -xzf "$tarball" -C "$work"
init="$(find "$work" -path '*/bin/luban-init' -type f | head -1)"
[[ -x "$init" ]] || { echo "FAIL: the release ships no bin/luban-init"; exit 1; }
if command -v file >/dev/null 2>&1; then
  file "$init" | grep -qi 'statically linked' || { echo "FAIL: luban-init is not static: $(file "$init")"; exit 1; }
fi
set +e
out="$("$init" 2>&1)"; rc=$?
set -e
[[ $rc -ne 0 ]] || { echo "FAIL: luban-init ran as a non-PID-1 process"; exit 1; }
[[ "$out" == *"luban-init:"*"not PID 1"* ]] || { echo "FAIL: unexpected refusal: $out"; exit 1; }
native="$(dirname "$init")/luban-native"
[[ -x "$native" ]] || { echo "FAIL: the release ships no bin/luban-native"; exit 1; }
cmp -s "$native" "$init" || { echo "FAIL: bin/luban-native and bin/luban-init are not the same binary"; exit 1; }
luban="$(dirname "$init")/luban"
[[ -L "$luban" && "$(readlink "$luban")" == luban-native ]] || { echo "FAIL: bin/luban is not a link to luban-native"; exit 1; }
top="$(basename "$(dirname "$(dirname "$init")")")"   # luban-<version>-<platform>
want="${top#luban-}"; want="${want%-linux-*}"
got="$("$luban" --version)"
[[ "$got" == "luban $want" ]] || { echo "FAIL: luban reports '$got', its archive is $top"; exit 1; }
help="$("$luban" --help)"
[[ "$help" == *"new <name>"* && "$help" == *"luban help --all"* ]] || { echo "FAIL: luban --help: $help"; exit 1; }
echo "PASS: luban-native / luban-init / luban shipped, static, $(wc -c < "$init") bytes; refuses outside PID 1; luban $want"
