#!/usr/bin/env bash
# steps.sh <images> <directory>: what the application of openkal-linux's tests/android runs with luban on Android: day.sh and system.sh, by
# the system's shell, with the images of <images>/programs. check.sh reads what they say.
set -euo pipefail
images="${1:?usage: steps.sh <images> <directory>}"; to="${2:?usage: steps.sh <images> <directory>}"
mkdir -p "$to"; cp -R "$images/programs" "$to/programs"; cp "$(dirname "$0")"/{day,system}.sh "$to"
printf '%s\t%s\n' /system/bin/sh @/day.sh /system/bin/sh @/system.sh > "$to/steps"
