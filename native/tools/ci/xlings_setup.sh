#!/usr/bin/env bash
# The xlings a Linux job builds with: the latest release (tools/ci/xlings_install.sh of the repository), on PATH for this and the
# later steps, and the tools .xlings.json names, installed with retries (a mirror may rate-limit).
#
#   tools/ci/xlings_setup.sh
set -euo pipefail
bash "$(dirname "$0")/../../../tools/ci/xlings_install.sh"
export PATH="$HOME/.xlings/subos/current/bin:$PATH"
[[ -z "${GITHUB_PATH:-}" ]] || echo "$HOME/.xlings/subos/current/bin" >> "$GITHUB_PATH"
cd "$(dirname "$0")/../../.."
for attempt in 1 2 3 4 5; do
    if xlings install -y; then break; fi
    [[ "$attempt" = 5 ]] && { echo "::error::the tools of .xlings.json could not be installed"; exit 1; }
    sleep 60
done
# The first packages asked for are named by base alone, and mcpp fetches an index only for a package that names one itself.
mcpp index update
