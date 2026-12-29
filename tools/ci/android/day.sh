set -u
export PATH=/system/bin LANG=en_US.UTF-8
luban() { "$PROGRAMS/libokrun.so" "$HOME/programs/luban.oke" "$@"; }
sh=/system/bin/sh; t="$PROGRAMS/libopenhal-terminal.so"
echo "== the maker by itself"; "$t" --help; echo "ended $?"; "$t" --version; echo "ended $?"; ls -la $PROGRAMS
echo "== with a bus of nobody"; "$t" --bus "$HOME/none" --as device/terminal/9 --size 80x24 -- $sh -c 'tty; echo in it'; echo "ended $?"
echo "== a file of the project, by the system's shell"; mkdir -p "$HOME/app"; cd "$HOME/app"; printf '#!/system/bin/sh\necho from the script; exit 4\n' > s; chmod +x s
luban run -- $sh -c './s; echo "= $?"'; luban run -- ./s; echo "ended $?"; luban run --branch -- $sh -c './s; echo "= $?"'
echo "== at a terminal"; luban run --detach -- $sh -c 'tty; stty size; echo typed; sleep 60'; sleep 2; luban show 4 --json; ls -la "$HOME/.luban" "$HOME/.luban/bus"
s=$(luban show 4 --json | tr ',' '\n' | grep -i bus | head -3); echo "$s"; "$t" --bus "$HOME/.luban/bus" --as device/terminal/9 --size 80x24 -- $sh -c 'tty; echo in it' & sleep 2; echo "still $?"; kill %1
for f in $HOME/.luban/log/*; do echo "-- $f"; tail -n 20 $f; done
echo "== over"
