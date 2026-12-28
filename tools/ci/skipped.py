"""tools/ci/skipped.py <directory>: what each job of a run said of its cases is in the files of that directory. A case that none of them
ran is told with why, and fails the run: nobody would notice otherwise that nothing is tested by it. Those of waits.txt, beside this
file, are known to wait for something; one that ran is to be taken out of there."""
import json
import pathlib
import re
import sys

SAID = re.compile(r"^\s+(ok|FAIL|skip)\s+([A-Z]\w*\.\w+)(?:\s+--\s+(.*))?")


def cases(file):
    """(case, whether it ran, why not) by what an image of tests prints, or by mtest's record of a run."""
    for line in file.read_text(encoding="utf-8", errors="replace").splitlines():
        if file.suffix == ".ndjson":
            one = json.loads(line)
            yield one["id"], one["status"] != "skip", one.get("reason", "")
        elif said := SAID.match(line):
            yield said[2], said[1] != "skip", said[3] or ""


ran, why, files = set(), {}, sorted(p for p in pathlib.Path(sys.argv[1]).rglob("*") if p.suffix in (".txt", ".ndjson"))
for file in files:
    for case, did, reason in cases(file):
        if did:
            ran.add(case)
        else:
            why.setdefault(case, {})[file.stem] = reason
waits = dict(line.split(maxsplit=1) for line in pathlib.Path(__file__).with_name("waits.txt").read_text(encoding="utf-8").splitlines() if line and line[0] != "#")
left = sorted(set(why) - ran)
print(f"{len(ran)} cases ran in one of {len(files)} jobs at least, {len(left)} in none")
for case in left:
    if case in waits:
        print(f"::warning::{case} waits: {waits[case]}")
    else:
        print(f"::error::{case} runs nowhere: " + "; ".join(f"{at}: {reason}" for at, reason in why[case].items()))
over = sorted(set(waits) - set(left))
for case in over:
    print(f"::error::{case} waits for nothing any more: it is to be taken out of tools/ci/waits.txt")
sys.exit(bool(set(left) - set(waits) or over) or not ran)
