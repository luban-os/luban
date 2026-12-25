# shellcheck shell=bash
# Sourced after ../lib.sh by every scenario here; not a scenario. run.sh --luban installs the program
# it is given as bin/luban and bin/luban-init. A release lays it out as bin/luban-native, `luban`
# being the same program by a link (tools/luban_release.sh); these scenarios drive it by that name.
[[ -e "$XLINGS_HOME/bin/luban-native" ]] || ln -s luban "$XLINGS_HOME/bin/luban-native"
L() { "$XLINGS_HOME/bin/luban-native" "$@"; }
