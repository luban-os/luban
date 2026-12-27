"""Computers that are really apart, each in a job of its own (.github/workflows/apart.yml): nobody can come to any of them, but to one
that is had by a tunnel. Each has an agent, which asks the next one for something, does what it is asked for itself, and gives a file
with it that goes over the one everybody reaches.

  apart.py hub                 makes the node all of them reach, and writes its card
  apart.py comes               waits for the others, two at least, knows them, joins them to one another, and writes who they are
  apart.py stays               is there until they are done
  apart.py begins <name>       makes the node and the agent of this computer, and writes who it is
  apart.py works <name> <minutes>    asks, does and gives for so long, once at least, and writes how it went

What is written in `apart/<name>/` is for the others: an artifact of that name, which the workflow keeps after the step; or, where
$APART names a directory of this computer, what is there. LUBAN: the command that is luban; TUNNEL: a server of bore's, bore.pub.
"""

import hashlib
import io
import json
import os
import pathlib
import re
import shlex
import shutil
import subprocess
import sys
import time
import urllib.error
import urllib.request
import zipfile

LUBAN = shlex.split(os.environ.get("LUBAN", "luban"), posix=os.name != "nt")
TUNNEL = os.environ.get("TUNNEL", "bore.pub")
OUT = pathlib.Path("apart")
NAMES = ["linux", "windows", "macos"]    # of those there may be
PATIENCE = 40 * 60    # another job may be long in coming, a macOS one above all
BEGAN = time.monotonic()


def say(text):
    print(f"[{time.monotonic() - BEGAN:7.1f} s] {text}", flush=True)


def luban(*words, check=True, most=120):
    done = subprocess.run([*LUBAN, *words], capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=most)
    if check and done.returncode != 0:
        sys.exit(f"luban {' '.join(words)[:200]}: {done.returncode}\n{done.stdout}{done.stderr}")
    return done.stdout if done.returncode == 0 else None


def said(*words, **how):
    text = luban(*words, "--json", **how)
    return json.loads(text) if text else None


# ── what the jobs leave for one another ─────────────────────────────────

class ByAddress(urllib.request.HTTPRedirectHandler):
    """GitHub answers with the address of an artifact, which takes no authorization of GitHub's."""

    def redirect_request(self, request, fp, code, message, headers, to):
        return urllib.request.Request(to)


def artifacts():
    """Those of this run that are there by now: {name: address}."""
    api = f"https://api.github.com/repos/{os.environ['GITHUB_REPOSITORY']}/actions/runs/{os.environ['GITHUB_RUN_ID']}/artifacts?per_page=100"
    with urllib.request.urlopen(asked(api), timeout=60) as answer:
        return {one["name"]: one["archive_download_url"] for one in json.load(answer)["artifacts"]}


def asked(address):
    return urllib.request.Request(address, headers={"Authorization": f"Bearer {os.environ['GITHUB_TOKEN']}", "Accept": "application/vnd.github+json"})


def there(names, least=0):
    """What was left by those names, once all of it is there: {name: directory}; or `least` of it, where the rest is long in coming."""
    here = os.environ.get("APART")
    until, out = time.monotonic() + PATIENCE, {}
    while True:
        try:
            if here:
                out = {one: pathlib.Path(here, one) for one in names if pathlib.Path(here, one).is_dir()}
            else:
                known = artifacts()
                for one in [one for one in names if one in known and one not in out]:
                    into = pathlib.Path("came", one)
                    shutil.rmtree(into, ignore_errors=True)
                    with urllib.request.build_opener(ByAddress).open(asked(known[one]), timeout=120) as answer:
                        zipfile.ZipFile(io.BytesIO(answer.read())).extractall(into)
                    out[one] = into
        except (OSError, urllib.error.URLError, zipfile.BadZipFile) as e:
            say(f"asked again: {e}")
        if len(out) == len(names):
            return out
        if time.monotonic() > until and least and len(out) >= least:
            return out
        if time.monotonic() > until:
            sys.exit(f"not there: {' '.join(one for one in names if one not in out)}")
        time.sleep(1 if here else 5)


def leaves(name, **files):
    """For the others: written whole before it has its name."""
    beside = OUT / f".{name}"
    beside.mkdir(parents=True, exist_ok=True)
    for file, text in files.items():
        (beside / file).write_text(text, encoding="utf-8", newline="\n")
    shutil.rmtree(OUT / name, ignore_errors=True)
    beside.rename(OUT / name)
    if here := os.environ.get("APART"):
        shutil.copytree(OUT / name, pathlib.Path(here, f".{name}"))
        pathlib.Path(here, f".{name}").rename(pathlib.Path(here, name))


# ── the one everybody reaches ───────────────────────────────────────────

def tunnel(port):
    """The address by which the port is had from everywhere. It is opened again, at the same port, for as long as this computer is there."""
    log = pathlib.Path("tunnel.log")
    again = ("import re, subprocess, sys, time\n"
             "at, to = [], sys.argv[2]\n"
             "while True:\n"
             "    p = subprocess.Popen(['bore', 'local', sys.argv[1], '--to', to, *at], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)\n"
             "    for line in p.stdout:\n"
             "        print(line, end='', flush=True)\n"
             "        found = re.search(r'listening at ' + re.escape(to) + r':(\\d+)', line)\n"
             "        if found: at = ['--port', found.group(1)]\n"
             "    print('again', flush=True); time.sleep(1)\n")
    with log.open("w") as out:
        subprocess.Popen([sys.executable, "-I", "-c", again, str(port), TUNNEL], stdout=out, stderr=out, stdin=subprocess.DEVNULL, start_new_session=True)
    for _ in range(600):
        if found := re.search(rf"listening at {re.escape(TUNNEL)}:(\d+)", log.read_text(errors="replace")):
            return f"{TUNNEL}:{found.group(1)}"
        time.sleep(0.1)
    sys.exit(f"no tunnel:\n{log.read_text(errors='replace')}")


def hub():
    port = 7411
    at = tunnel(port)
    luban("node", "set", "--called", "hub", "--listen", f"127.0.0.1:{port}", "--at", at, "--relays", "related")
    leaves("hub", card=luban("node", "card"))
    say(f"it is at {at}")


def comes():
    whom = {}
    for name, at in there([f"is-{one}" for one in NAMES], least=2).items():
        one = json.loads((at / "is").read_text(encoding="utf-8"))
        luban("node", "meet", str(at / "node.card"))
        luban("relation", "set", one["node"], "--called", one["name"])
        whom[one["name"]] = one | {"agent.card": (at / "agent.card").read_text(encoding="utf-8")}
        say(f"{name} is known")
    leaves("all", all=json.dumps(whom))


def stays():
    # They are at work for so long, and each has its time to end.
    global PATIENCE
    PATIENCE += 60 * int(os.environ.get("MINUTES", "10"))
    done = there([f"done-{one}" for one in json.loads((OUT / "all" / "all").read_text(encoding="utf-8"))])
    print(pathlib.Path("tunnel.log").read_text(errors="replace")[-2000:])
    print(luban("node"))
    for name, at in done.items():
        say(f"{name}: {(at / 'done').read_text(encoding='utf-8')}")


# ── one of the others ───────────────────────────────────────────────────

def begins(name):
    at = there(["hub"])["hub"]
    luban("node", "set", "--called", name)
    luban("node", "meet", str(at / "card"))
    luban("agent", "new", name)
    began = time.monotonic()
    while not said("node").get("inboxes"):
        if time.monotonic() - began > 120:
            sys.exit(f"the one everybody reaches is not reached:\n{luban('node')}")
        time.sleep(0.5)
    say(f"its letters go to the hub after {time.monotonic() - began:.1f} s")
    subject = luban("agent", "keys", name).splitlines()[0]
    leaves(f"is-{name}", **{"is": json.dumps({"name": name, "node": said("node")["node"], "agent": subject}),
                            "node.card": luban("node", "card"), "agent.card": luban("node", "card", name)})


def content(seed):
    return b"".join(hashlib.sha256(f"{seed} {i}".encode()).digest() for i in range(32 * 1024))    # 1 MiB, and another for each


def works(name, minutes):
    whom = json.loads((there(["all"])["all"] / "all").read_text(encoding="utf-8"))
    if name not in whom:
        return leaves(f"done-{name}", done="nothing: it came too late, and the others began without it")
    names = [one for one in NAMES if one in whom]
    to = names[(names.index(name) + 1) % len(names)]
    for other in names:
        if other != name:
            pathlib.Path("card").write_text(whom[other]["agent.card"], encoding="utf-8", newline="\n")
            luban("node", "meet", "card")
    until, took, answered, waits, began = time.monotonic() + minutes * 60, [], set(), None, 0.0
    pathlib.Path("given").mkdir(exist_ok=True)
    # Whoever asks it may do so to the end: it stays a while after its own last one was done.
    while not took or waits or time.monotonic() < until or time.monotonic() - began < 90:
        if not waits and (not took or time.monotonic() < until):
            began = time.monotonic()
            waits = said("matter", "propose", "--agent", name, "--to", whom[to]["agent"], "--about", "code.fix", f"{name} {len(took)}")["in"]
        for one in said("matter", "--agent", name) or []:
            if one["gives"] or one["state"] != "proposed" or one["matter"] in answered:
                continue
            answered.add(one["matter"])
            file = pathlib.Path("given", one["matter"])
            file.write_bytes(content(one["matter"]))
            luban("matter", "accept", one["matter"], "--agent", name)
            luban("matter", "deliver", one["matter"], "--agent", name, "--file", str(file), "done")
            say(f"did what it was asked: {one['what']}")
        if waits and any(one["matter"] == waits and one["state"] == "delivered" for one in said("matter", "--agent", name)):
            shutil.rmtree("had", ignore_errors=True)
            if luban("matter", waits, "--agent", name, "--save", "had", check=False) is not None:
                got = [one.read_bytes() for one in pathlib.Path("had").iterdir()]
                if got != [content(waits)]:
                    sys.exit("the file is another than was given")
                luban("matter", "close", waits, "--agent", name, check=False)
                took.append(time.monotonic() - began)
                say(f"had from {to} what it asked for after {took[-1]:.1f} s")
                waits = None
        if waits and time.monotonic() - began > 900:
            sys.exit(f"nothing came of what {to} was asked for:\n{luban('matter', waits, '--agent', name)}\n{luban('node')}")
        time.sleep(1 if waits else 5)
    took.sort()
    leaves(f"done-{name}", done=f"{len(took)} times, {took[0]:.1f} s at best, {took[len(took) // 2]:.1f} s mostly, {took[-1]:.1f} s at worst; did {len(answered)}")


if __name__ == "__main__":
    what, *words = sys.argv[1:]
    {"hub": hub, "comes": comes, "stays": stays, "begins": begins, "works": works}[what](*[int(one) if one.isdigit() else one for one in words])
