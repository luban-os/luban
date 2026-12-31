"""The archives of tools/ci/luban_package.sh, of files that are all there.

luban_package.py <out> <version> <platform> <.exe or nothing> <loader> <bundle> <machine> <licenses> <LICENSE> <provider or its archive>..."""

import gzip
import io
import pathlib
import sys
import tarfile
import zipfile

outdir, version, plat, exe, loader, bundle, machine, licenses, license, *providers = sys.argv[1:]
outdir, loader, bundle, machine, licenses = map(pathlib.Path, (outdir, loader, bundle, machine, licenses))
linux = plat.startswith("linux-")
RECORD = b"# luban: the loader beside this record starts the program of this name in the file.\nimage ../lib/luban.okb\n"


def tree(top, at, mode=lambda file: 0o644):
    """The files beneath a directory, as they lie in an archive beneath `at`."""
    return [(f"{at}{file.relative_to(top).as_posix()}", mode(file), file.read_bytes()) for file in sorted(top.rglob("*")) if file.is_file() and not file.is_symlink()]


def runs(file):
    """What is a program for a Linux, which Windows does not say of a file."""
    with file.open("rb") as f:
        return 0o755 if f.read(4) == b"\x7fELF" or file.suffix == ".sh" else 0o644


def of_providers():
    """The programs of ohal, and what those that load libraries are packed with."""
    files, have = [], {}
    for program in map(pathlib.Path, providers):
        if not program.name.endswith(".tar.gz"):
            files.append((f"bin/{program.name}", 0o755, program.read_bytes()))
            continue
        with tarfile.open(program) as t:
            for member in t.getmembers():
                name = member.name.split("/", 1)[-1]
                # A program of Windows lies at the top of its archive, and what it loads beside it.
                if "/" not in name and name.lower().endswith((".exe", ".dll")):
                    name = "bin/" + name
                if not member.isfile() or not name.startswith(("bin/", "lib/", "share/licenses/")):
                    continue
                data = t.extractfile(member).read()
                if have.setdefault(name, data) is data:
                    files.append((name, 0o755 if name.startswith("bin/") else 0o644, data))
                elif have[name] != data:    # one library that two of them have is one file
                    sys.exit(f"[luban-package] {program.name} has another {name} than what came before it")
    return files


def write(name, files, links=(), zipped=False):
    # Windows' own tar passes over a name it cannot say in the letters of its system.
    if foreign := [name for name, _, _ in files if not name.isascii()]:
        sys.exit(f"[luban-package] {foreign[0]!r} cannot be unpacked everywhere")
    once = {}
    for at, mode, data in files:
        once.setdefault(at, (mode, data))
    out = outdir / (name + (".zip" if zipped else ".tar.gz"))
    if zipped:
        with zipfile.ZipFile(out, "w") as z:
            for at, (_, data) in once.items():
                z.writestr(zipfile.ZipInfo(f"{name}/{at}", (2026, 1, 1, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)
    else:
        # Times of 0: the same files give the same archive.
        with open(out, "wb") as raw, gzip.GzipFile(fileobj=raw, mode="wb", mtime=0) as gz, tarfile.open(fileobj=gz, mode="w") as t:
            for at, (mode, data) in once.items():
                info = tarfile.TarInfo(f"{name}/{at}")
                info.mode, info.size = mode, len(data)
                t.addfile(info, io.BytesIO(data))
            for at, to in links:
                info = tarfile.TarInfo(f"{name}/{at}")
                info.type, info.linkname, info.mode = tarfile.SYMTYPE, to, 0o777
                t.addfile(info)
    print(f"[luban-package] {out}")


same = [("luban.okb", 0o755, (bundle / "luban.okb").read_bytes()), *tree(bundle / "plugins", "plugins/", lambda _: 0o755)]
theirs = of_providers()
rights = [("LICENSE", 0o644, pathlib.Path(license).read_bytes()), *tree(licenses, "share/licenses/")]
# On a Linux a machine is started from what is there already.
least = ("busybox", "ca-certificates.crt", "licenses/busybox")
begins = [(at, mode, data) for at, mode, data in tree(machine, "", runs) if not linux or at in least]
begins = [(f"share/{at}" if at.startswith("licenses/") else f"machine/{at}", mode, data) for at, mode, data in begins]
start = loader.read_bytes()
names = loader.parent.parent / "lib/libopenkal-names.dylib"
whole = [
    (f"bin/okrun{exe}", 0o755, start),
    # Windows gives an ordinary user no link: there the name is a copy of the loader.
    *([("bin/luban.exe", 0o755, start)] if exe else []),
    *([("bin/osal.exe", 0o755, start)] if exe else []),
    ("bin/luban.okrun", 0o644, RECORD),
    ("bin/osal.okrun", 0o644, RECORD),
    *([("lib/libopenkal-names.dylib", 0o755, names.read_bytes())] if plat.startswith("macosx-") else []),
    *((f"lib/{at}", mode, data) for at, mode, data in same),
    *theirs,
    *((at if at.startswith("share/") else f"lib/{at}", mode, data) for at, mode, data in begins),
    *rights,
]
write(f"luban-{version}-{plat}", whole, [] if exe else [("bin/luban", "okrun"), ("bin/osal", "okrun")], bool(exe))
outdir = outdir / "parts"
outdir.mkdir(exist_ok=True)
write(f"luban-{version}", same + rights)
write(f"openhal-{version}-{plat}", theirs + rights, zipped=bool(exe))
write(f"luban-machine-{version}-{'linux' if linux else 'other'}-{'aarch64' if plat.endswith(('aarch64', 'arm64')) else 'x86_64'}", begins + rights)
