#!/usr/bin/env bash
# The loader of the package for Windows: okrun at the version .xlings.json names, packed as its releases are, over an
# openkal-windows by commit that keeps a console to the programs at it (openkal-org/openkal-windows #10). Without that,
# luban's services put windows on the person's desktop, and Ctrl-C ends a run with the command it is typed for. When a
# release of okrun has it, .xlings.json names that one, and this goes. It is packed on Linux, for Windows:
#   tools/ci/loader.sh <out>     gives <out>/x86_64/programs/okrun.exe
set -euo pipefail
out="${1:?usage: loader.sh <out>}"
windows=aa2ac6fc03f1c560f0bde5ba72cb668f7779af46    # openkal-windows
platform=0.33.11                                    # what the release of that okrun was packed over
version=$(sed -n 's/^ *"okrun": *"\([^"]*\)".*/\1/p' "$(dirname "$0")/../../.xlings.json")
[ -n "$version" ] || { echo "::error::.xlings.json names no okrun"; exit 1; }
mkdir -p "$out/x86_64/programs"; out=$(cd "$out" && pwd)

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git clone -q --depth 1 --branch "$version" https://github.com/openkal-org/openkal-image.git "$work/image"
cd "$work/image/tools"
rm ../mcpp.toml    # outside of its workspace, as a release is: the platform names an earlier okld
sed -i "s|^openkal-windows = .*|openkal-windows = { git = \"https://github.com/openkal-org/openkal-windows.git\", rev = \"$windows\", override = true }|" mcpp.toml
grep -q "$windows" mcpp.toml || { echo "::error::okrun $version names no openkal-windows"; exit 1; }
mcpp pack okrun --target x86_64-windows-gnu --platform "openkal-platform@$platform" --no-strip --pkg-format zip -o okrun.zip
loader=$(find target/dist -type f -name okrun.exe -print -quit)
[ -n "$loader" ] || { echo "::error::no okrun.exe was packed"; exit 1; }
cp "$loader" "$out/x86_64/programs/"
