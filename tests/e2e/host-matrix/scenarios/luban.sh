#!/usr/bin/env bash
# The build under test is this user's: luban beside the xlings it runs.
source "$(dirname "$0")/../lib.sh"
source "$(dirname "$0")/luban-layout.sh"
step "luban runs" ok -- L --version
step "luban says where it is" ok -- L
done_
