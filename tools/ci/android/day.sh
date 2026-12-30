# What a person does with luban in an application of Android, by the shell the system has: the commands and what they answer are those of a
# computer (check.sh). Its directory is the application's: `programs' holds luban's images; $PROGRAMS holds okrun and the maker of terminals.
set -u
export PATH=${SYSTEM:-/system/bin} LANG=en_US.UTF-8
luban() { ${HELD:-} "$PROGRAMS/libokrun.so" "$HOME/programs/luban.oke" "$@"; }
sh=${SH:-/system/bin/sh}
echo "== what is there"; luban --version; luban setup --check --json
echo "== a run"; luban run -- $sh -c 'echo of the run; exit 3'; echo "ended $?"
mkdir -p "$HOME/app"; cd "$HOME/app"; printf '#!%s\necho from a file of the project; exit 4\n' "$sh" > start; chmod +x start
luban run -- $sh -c './start'; echo "ended $?"; rm start
echo "== a branch"; echo one > file; echo old > gone
luban run --branch -- $sh -c 'echo two >> file; echo new > made; rm gone'; echo "ended $?"; cat file; ls
luban diff 3 --names; luban take --yes 3; echo "ended $?"; cat file made; ls
echo "== beside"; luban run --detach -- $sh -c 'echo said there; sleep 60'; sleep 1; luban ps --json; luban stop 4; echo "ended $?"; luban ps --all
echo "== at a terminal"; luban run --detach -- $sh -c 'tty; stty size; echo typed; sleep 60'; sleep 2; luban show 5; luban stop 5; echo "ended $?"
echo "== the probe"; echo "HOME $HOME PROGRAMS $PROGRAMS"; ls -laZ "$HOME/.luban/bus"; chmod +x "$HOME/programs/p"; d=/data/data/org.openkal.probe/files/.luban/bus/luban.sock
luban run -- $sh -c "$HOME/programs/p $HOME/.luban/bus/luban.sock $d; echo ended \$?"
echo "-- directly by the loader"; "$PROGRAMS/libokrun.so" "$HOME/programs/p" "$HOME/.luban/bus/luban.sock"; echo "ended $?"
echo "-- the maker"; luban run -- $sh -c "$PROGRAMS/libopenhal-terminal.so --bus local:$HOME/.luban/bus/luban.sock --as /probe/term --size 80x24 -- $sh -c 'echo x'; echo ended \$?"
echo "== over"
