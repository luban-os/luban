"""licenses.py <out> <mcpp.lock>...: the licence files of what a build resolved, as <out>/<package>/<file>.

A package is distributed with what is linked into its programs. mcpp.lock says what that is, and mcpp keeps the sources:
~/.mcpp/git/<hash> for a repository, xpkgs/<namespace>-x-<name>/<version> for what an index gave. The C library and the run-times of an image come built already, in
a base package that the platform names and no lock lists. What is of this project is beneath LICENSE. Fails where a package has no
such file and is not said here to have none of its own.
"""
import os, pathlib, re, shutil, sys, tomllib

NAMES = re.compile(r"(?i)^(LICEN[CS]E|COPYING|COPYRIGHT|NOTICE)([-._].*)?$")
# Names a group of versions and holds no source.
NONE = {"openkal-platform": "names a group of versions", "mcpp.plugins": "builds, and is in no program", "mcpplibs.mtest": "tests, and is in no program",
        "compat.vulkan-runtime": "names the libraries of the system",
        **dict.fromkeys(("compat.opengl", "compat.glx-headers", "compat.khrplatform"), "is headers, each with its notice, and is in no program")}
# Whose text is that of luban's own LICENSE, which the package has, where what an index gave holds a program and no text.
STATED = {"compat.vulkan": "The Vulkan loader of The Khronos Group, which is not changed: https://github.com/KhronosGroup/Vulkan-Loader\n"
                           "Apache License, Version 2.0: its text is that of LICENSE in this package.\n"}
# Whose notice is the first comment of each of these files, and nowhere else.
IN_FILES = {"compat.nv-codec-headers": "**/ffnvcodec/*.h"}


def notices(directory, files):
    said = [re.match(r"/\*.*?\*/", file.read_text(encoding="utf-8"), re.S) for file in sorted(directory.glob(files))]
    return "\n\n".join(dict.fromkeys(one[0] for one in said if one and "ermission" in one[0]))


def found(directory):
    """At the top, or that of what lies beneath: the notices of a source that is carried in another."""
    out = {}
    for depth in ("*", "*/*", "*/*/*"):
        for file in sorted(directory.glob(depth)):
            if file.is_file() and NAMES.match(file.name):
                out.setdefault(file.relative_to(directory), file)
    return out


def stated(directory):
    """Those the manifest of a package names itself (`license_files`)."""
    manifest = next(iter(sorted(directory.glob("mcpp.toml")) + sorted(directory.glob("*/mcpp.toml"))), None)
    names = tomllib.loads(manifest.read_text(encoding="utf-8")).get("package", {}).get("license_files", []) if manifest else []
    return {file.relative_to(directory): file for name in names for file in sorted(manifest.parent.glob(name))}


def base_of(platform):
    """The base package of a platform (`[platform] sysroot = "xim:<name>@<version>"`), as an entry of a lock."""
    for manifest in sorted(platform.glob("mcpp.toml")) + sorted(platform.glob("*/mcpp.toml")):
        said = re.fullmatch(r"(\w+):([\w.-]+)@([\w.-]+)", tomllib.loads(manifest.read_text(encoding="utf-8")).get("platform", {}).get("sysroot", ""))
        if said:
            return {said[2]: {"namespace": said[1], "version": said[3], "source": "base"}}
    return {}


def main(into, locks):
    home, missing, count = pathlib.Path(os.environ.get("MCPP_HOME") or pathlib.Path.home() / ".mcpp"), [], 0
    machine = pathlib.Path(os.environ.get("XLINGS_HOME") or pathlib.Path.home() / ".xlings")
    stores = (home, home / "registry/data", machine / "data")
    for lock in locks:
        packages = tomllib.loads(pathlib.Path(lock).read_text(encoding="utf-8")).get("package", {})
        if "openkal-platform" in packages and "openkal-musl" not in packages:    # not built from their source
            platform = f"xpkgs/mcpplibs-x-openkal-platform/{packages['openkal-platform']['version']}"
            base = next((b for b in (base_of(store / platform) for store in stores) if b), None)
            if not base:
                sys.exit(f"{lock}: neither the lock nor {platform} says whose C library the images hold")
            packages = packages | base
        for key, package in packages.items():
            key = key.split("+")[0]    # one of several versions beside each other
            name, version = key.split(".")[-1], package["version"]
            if package["source"].startswith("git+"):
                places = [home / "git" / package["hash"].split(":")[1]]
            else:
                places = [store / "xpkgs" / f"{package['namespace']}-x-{name}" / version for store in stores]
            files = next((f for place in places if (f := found(place) or stated(place))), {})
            text = STATED.get(key) or next((t for place in places if key in IN_FILES and (t := notices(place, IN_FILES[key]))), "")
            if not files and text:
                (into / key).mkdir(parents=True, exist_ok=True)
                (into / key / "NOTICE").write_text(text, encoding="utf-8")
                count += 1
            elif not files and key not in NONE:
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
