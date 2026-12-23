#!/usr/bin/env bash
# The latest xlings release, installed by its own quick installer into XLINGS_HOME or <home>
# (default ~/.xlings), where <home>/bin/xlings is the program. What a release's archives are named
# and hold is the installer's to know: nothing here downloads or unpacks one.
#
#   tools/ci/xlings_install.sh [home]
set -euo pipefail
[[ -z "${1:-}" ]] || export XLINGS_HOME="$1"
export XLINGS_NON_INTERACTIVE="${XLINGS_NON_INTERACTIVE:-1}"
curl -fsSL --retry 3 https://raw.githubusercontent.com/openxlings/xlings/main/tools/other/quick_install.sh | bash
