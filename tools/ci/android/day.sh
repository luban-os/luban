set -u
export PATH=/system/bin LANG=en_US.UTF-8
luban() { "$PROGRAMS/libokrun.so" "$HOME/programs/luban.oke" "$@"; }
sh=/system/bin/sh; t="$PROGRAMS/libopenhal-terminal.so"; b="$HOME/.luban/bus"
echo "== check"; "$t" --check; echo "ended $?"
echo "== detached"; time luban run --detach -- $sh -c 'tty; stty size; echo typed; sleep 60'; luban show 1 | tail -5
for one in luban luban.sock; do echo "== the maker at $one"; { "$t" --bus "$b/$one" --as device/terminal/9 --size 80x24 -- $sh -c 'tty; echo in it; sleep 3' < /dev/null; echo "ended $?"; } & sleep 9; done
echo "== started by an image, its streams pipes"; "$t" --bus "$b/luban.sock" --as device/terminal/8 --size 80x24 -- $sh -c 'sleep 2' < /dev/null 2>&1 | cat; echo "== as a group of its own"; setsid "$t" --bus "$b/luban.sock" --as device/terminal/7 --size 80x24 -- $sh -c 'sleep 2' < /dev/null 2>&1 | cat
echo "== a pipe is waited for"; ls /proc/self/fd | wc -l; cat /proc/self/limits | grep files; ls -la "$HOME/.luban/log"
echo "== over"
