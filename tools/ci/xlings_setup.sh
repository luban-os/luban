#!/usr/bin/env bash
# The xlings a Linux job builds with: the latest release (its quick installer), on PATH for this and the
# later steps, and the tools .xlings.json names, installed with retries (a mirror may rate-limit).
#
#   tools/ci/xlings_setup.sh
set -euo pipefail
curl -fsSL https://raw.githubusercontent.com/openxlings/xlings/main/tools/other/quick_install.sh | bash
export PATH="$HOME/.xlings/subos/current/bin:$PATH"
[[ -z "${GITHUB_PATH:-}" ]] || echo "$HOME/.xlings/subos/current/bin" >> "$GITHUB_PATH"
for attempt in 1 2 3 4 5; do
    if xlings install -y; then break; fi
    [[ "$attempt" = 5 ]] && { echo "::error::the tools of .xlings.json could not be installed"; exit 1; }
    sleep 60
done
