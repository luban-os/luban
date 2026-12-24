#!/usr/bin/env python3
"""docs/generated/luban-command-reference.md is what `luban --command-reference-json` says.

    tests/scripts/test_generated_command_reference.py --luban <path> [--write]
"""
from pathlib import Path
import argparse
import json
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("--luban", required=True)
parser.add_argument("--write", action="store_true", help="rewrite docs/generated/luban-command-reference.md in place")
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
# luban's tree, the same way (docs/generated/luban-command-reference.md).
luban = Path(args.luban)
ltree = json.loads(subprocess.check_output([str(luban), "--command-reference-json"], text=True))
llines = ["# Generated Command Reference: luban", "",
          "<!-- Generated from `luban --command-reference-json`; do not edit by hand.",
          "     Regenerate with:",
          "       python3 tests/scripts/test_generated_command_reference.py \\",
          "         --luban <path-to-luban> --write",
          "-->", "",
          "Levels: `common` is what `luban --help` shows, `more` what `luban help --all` adds,",
          "`expert` what `luban help --expert` adds.", ""]

def lwalk(node, path):
    current = path + ([] if node["name"] == "luban" else [node["name"]])
    name = "luban" + ((" " + " ".join(current)) if current else "")
    arguments = " ".join(
        (("<" if item["required"] else "[") + item["name"]
         + (">" if item["required"] else "]")
         + ("..." if item.get("variadic") else ""))
        for item in node["arguments"])
    usage = name + ((" " + arguments) if arguments else "")
    level = node.get("level")
    llines.extend([f"## `{usage}`" + (f" ({level})" if level and current else ""), "", node["description"], ""])
    if node["options"]:
        llines.extend(["Options: " + "; ".join(
            f"`{item['syntax']}` — {item['description']}" for item in node["options"]), ""])
    for child in node["subcommands"]:
        lwalk(child, current)

lwalk(ltree, [])
lgenerated = "\n".join(llines).rstrip() + "\n"
lreference = root / "docs/generated/luban-command-reference.md"
if args.write:
    lreference.write_text(lgenerated)
    print(f"wrote {lreference.relative_to(root)}")
elif not lreference.exists() or lgenerated != lreference.read_text():
    raise SystemExit(
        "generated luban command reference is stale. Regenerate with:\n"
        f"  python3 tests/scripts/test_generated_command_reference.py "
        f"--luban {args.luban} --write")

print("generated luban command reference: ok")
