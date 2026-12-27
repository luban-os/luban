#!/usr/bin/env bash
# The scenes of tests/nets by the installed package alone: systems that find one another, letters and files between them, routers, and
# cuts of the power, in networks that `namespaces` of a Linux make, or luban's own `links`, where each system is a Linux with a disk.
#
#   tests/e2e/luban_package_nets.sh <luban-<version>-<platform>.tar.gz | .zip> <namespaces | links> [scene...]
set -euo pipefail

fail() { echo "[luban-package-nets] FAIL: $*" >&2; exit 1; }
archive=${1:?usage: luban_package_nets.sh <archive> <namespaces | links> [scene...]}; by=${2:?namespaces or links}; shift 2
[[ -f "$archive" ]] || fail "no archive at $archive"
here=$(cd "$(dirname "$0")/.." && pwd)
windows=; case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) windows=1 ;; esac
root=$(mktemp -d "${TMPDIR:-/tmp}/lpn.XXXXXX"); [[ -z "$windows" ]] || root=$(cygpath -m "$root")
trap 'chmod -R u+w "$root" 2>/dev/null || true; rm -rf "$root" 2>/dev/null || true' EXIT
name=$(basename "$archive"); name=${name%.tar.gz}; name=${name%.zip}
if [[ -n "$windows" ]]; then python -I -m zipfile -e "$(cygpath -m "$archive")" "$root"; else tar -xzf "$archive" -C "$root"; fi
export LUBAN="$root/$name/bin/luban"; [[ -z "$windows" ]] || LUBAN+=.exe
[[ -f "$LUBAN" ]] || fail "the package holds no luban at $LUBAN"
TMPDIR=$root bash "$here/nets/nets.sh" --by "$by" "$@" | tee "$root/said"
if grep -qE '^skip' "$root/said"; then fail "a scene was skipped"; fi
echo "[luban-package-nets] PASS: $name, by $by"
