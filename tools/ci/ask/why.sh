# What a confined run finds on this system, and how the shell in it starts an image.
set -u
sudo apt-get install -y strace > /dev/null 2>&1; uname -r; sysctl vm.memfd_noexec kernel.apparmor_restrict_unprivileged_userns kernel.unprivileged_userns_clone; ls -la /usr/local/libexec/openkal-start /etc/apparmor.d/ | grep -i openkal
O=$(command -v okrun); L=$PWD/out/x86_64/programs/luban.oke; mkdir -p "$HOME/p"; cd "$HOME/p"
cp "$OLDPWD/tools/ci/ask/ask" . ; cp "$L" tool.oke; cp "$L" tool; chmod +x ask tool tool.oke
echo "== by itself"; ./ask --ask 2>&1 | grep -v clone
for in in confined branch; do
  echo "== $in"; "$O" "$L" run --in $in -- ./ask --ask 2>&1 | grep -v clone
  "$O" "$L" run --in $in -- /bin/sh -c 'cat /proc/self/attr/apparmor/current; id; cat /proc/sys/fs/binfmt_misc/* 2>&1 | head -30; ls -la /proc/self/exe; tr "\0" " " < /proc/$$/cmdline; echo; ./tool --version; echo $?; ./tool.oke --version; echo $?' 2>&1
done
echo "== traced"; "$O" "$L" stop --all > /dev/null 2>&1; kill $(cat "$HOME/.luban/bus/init") 2>/dev/null; sleep 3
strace -f -o "$HOME/s" -s 200 -e trace=execve,execveat,memfd_create,mount,fsopen,unshare,fsconfig,seccomp "$O" "$L" run --in confined -- /bin/sh -c './tool --version; echo $?' 2>&1 | tail -5
grep -n "tool\|no program\|binfmt\|openkal-start\|bin/sh\|execve" "$HOME/s" | cut -c1-330 | tail -80
