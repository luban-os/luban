# What a person does with luban in an application of Android, by the shell the system has: the commands and what they answer are those of a
# computer (check.sh). Its directory is the application's: `programs' holds luban's images; $PROGRAMS holds okrun and the maker of terminals.
set -u
export PATH=${SYSTEM:-/system/bin} LANG=en_US.UTF-8
luban() { ${HELD:-} "$PROGRAMS/libokrun.so" "$HOME/programs/luban.oke" "$@"; }
sh=${SH:-/system/bin/sh}
echo "== what is there"; luban --version; luban setup --check --json
echo "== a run"; luban run -- $sh -c 'echo of the run; exit 3'; echo "ended $?"
echo "== a branch"; mkdir -p "$HOME/app"; cd "$HOME/app"; echo one > file; echo old > gone
luban run --branch -- $sh -c 'echo two >> file; echo new > made; rm gone'; echo "ended $?"; cat file; ls
luban diff 2 --names; luban take --yes 2; echo "ended $?"; cat file made; ls
echo "== beside"; luban run --detach -- $sh -c 'echo said there; sleep 60'; sleep 1; luban ps --json; luban stop 3; echo "ended $?"; luban ps --all
echo "== at a terminal"; luban run --detach -- $sh -c 'tty; stty size; echo typed; sleep 60'; sleep 2; luban show 4; luban stop 4; echo "ended $?"
echo "== over"
