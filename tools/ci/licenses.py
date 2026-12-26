"""licenses.py <out> <mcpp.lock>...: the licence files of what a build resolved, as <out>/<package>/<file>.

A package is distributed with what is linked into its programs. mcpp.lock says what that is, and mcpp keeps the sources:
~/.mcpp/git/<hash> for a repository, xpkgs/<namespace>-x-<name>/<version> for what an index gave. What is of this project is
beneath LICENSE. Fails where a package has no such file and is not said here to have none of its own.
"""
import os, pathlib, re, shutil, sys, tomllib

NAMES = re.compile(r"(?i)^(LICEN[CS]E|COPYING|COPYRIGHT|NOTICE)([-._].*)?$")
# Names a group of versions and holds no source.
NONE = {"openkal-platform": "names a group of versions", "mcpp.plugins": "builds, and is in no program", "mcpplibs.mtest": "tests, and is in no program",
        "compat.vulkan-runtime": "names the libraries of the system",
        **dict.fromkeys(("compat.opengl", "compat.glx-headers", "compat.khrplatform"), "is headers, each with its notice, and is in no program")}


def found(directory):
    """At the top, or that of what lies beneath: the notices of a source that is carried in another."""
    out = {}
    for depth in ("*", "*/*", "*/*/*"):
        for file in sorted(directory.glob(depth)):
            if file.is_file() and NAMES.match(file.name):
                out.setdefault(file.relative_to(directory), file)
    return out


def main(into, locks):
    home, missing, count = pathlib.Path(os.environ.get("MCPP_HOME") or pathlib.Path.home() / ".mcpp"), [], 0
    for lock in locks:
        for key, package in tomllib.loads(pathlib.Path(lock).read_text(encoding="utf-8")).get("package", {}).items():
            key = key.split("+")[0]    # one of several versions beside each other
            name, version = key.split(".")[-1], package["version"]
            if package["source"].startswith("git+"):
                places = [home / "git" / package["hash"].split(":")[1]]
            else:
                places = [base / "xpkgs" / f"{package['namespace']}-x-{name}" / version for base in (home, home / "registry/data")]
            files = next((f for f in map(found, places) if f), {})
            if not files and key not in NONE:
                missing.append(f"{key} {version}: {', '.join(map(str, places))}")
            for relative, file in files.items():
                to = into / key / relative
                to.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(file, to)
                count += 1
    if missing:
        sys.exit("no licence file:\n  " + "\n  ".join(missing))
    print(f"[licenses] {count} files in {into}")


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(pathlib.Path(sys.argv[1]), sys.argv[2:])
