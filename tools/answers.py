#!/usr/bin/env python3
"""What the commands say to a person, held against the Chinese of it (apps/luban/src/chinese_answers.cppm).

    tools/answers.py    what is said, by the commands or as a service's reason, and has no Chinese; and what is in Chinese and nobody says. By tools/lint.py

A text is found where it is given to one of the functions that speak to a person (output.cppm), or stands in what is given to them."""
import pathlib, re, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
CLI = ROOT / "apps/luban/src"
TABLE = CLI / "chinese_answers.cppm"
# Those that speak, and what builds up what they say.
SPEAKS = r"(?:tell|did|warned|heading|aside|aside_text|refuse|misunderstood|answered|step|waits|ask|asked_here|agreed_here|noted|tell_why|heading_text|tell_text|did_text|warned_text|tells|asks|facts|go_on|no)"
STRING = r'"((?:[^"\\]|\\.)*)"'
# What is part of a text that is found whole, as it comes out.
PARTS = {"of what is not its own, asked first: ", "its check failed", "its check passed", "do {} without a word of yours", "goes on", "is at {} again", "not finished; ", "of one owner, whose key is there", "run {0} {1}: luban attach {0}",
         "the language of this system", "what {} {} changed", "{} and this computer are {}.", "{} is in {}: {}{}", "{} known, {} on their way, {} kept for others", "as every system's: luban config ",
         "{} with what they need, {} of them {} not here yet: later systems use {}", "{} {}. With your yes {}{}."}
# Built of parts that no line of the source has together: what is counted, and a state of a run.
BUILT = re.compile(r"^(?:(?:start|pause|resume|sleep|wake|renew|move|stop|attach|windows|diff|take|drop|show) (?:run|\{\} runs)?|(?:file|package|commit|thing|other|letter|question)s?\b| ?(?:1 )?of them (?:are|is) not here yet|later systems use (?:it|them)|who is in it may be incomplete|and ending it may leave such|whose key is there|a program that makes itself a background service leaves the unit|is (?:asleep|preparing|stopping)$|there is none for that$|the help is in the language|changed \(\+| and this computer are )")
# Parts of a reason that is found whole as it comes out, with the state of a run or a name in it; and what another program says of itself.
REASON_PARTS = {"has {}", "is {}", "'s next key", " --check", " and ", ", defined by ", "{}{} (line {})", "stat: {}", "chmod: {}", 'host_may = { ports = "yes" }'}
# Not said to a person, or the same in both: commands, forms of nothing but places, and what is typed.
NOT_WORDS = re.compile(r"^(?:luban|xlings|agent|git|node/|~|/|--?[a-z]|https?:)|^[^a-z]*$|^\W*$")


def plain(text):
    return re.sub(r"\\(.)", lambda m: {"n": "\n"}.get(m[1], m[1]), text)


def table():
    source = TABLE.read_text(encoding="utf-8")
    return [(plain(a), plain(b)) for a, b in re.findall(r"\{" + STRING + r",\s*" + STRING + r"\}", source)]


def pattern(key):
    out = "".join({"{}": "(.+?)", "{~}": "(.+?)", "{n}": r"(\d+)", "{w}": r"(\S+?)"}.get(p, re.escape(p)) for p in re.split(r"(\{[~nw]?\})", key))
    return re.compile(out, re.S)


def said_in(path):
    source = path.read_text(encoding="utf-8")
    for found in re.finditer(r"(?<![\w.:>])" + SPEAKS + r"\(|rows\.push_back\(|next\.push_back\(|rows \{|\bk[A-Z]\w* (?:=|\{)", source):
        at, depth = found.end(), 1
        begin = at
        inside = False
        while at < len(source) and depth and at - begin < 4000:
            c = source[at]
            if inside:
                if c == "\\": at += 1
                elif c == '"': inside = False
            elif c == '"': inside = True
            elif c in "({": depth += 1
            elif c in ")}": depth -= 1
            elif c == ";" and depth == 1 and source[begin - 1] == "=": break
            at += 1
        # Neighbours are one text.
        call = re.sub(r'"\s*\n\s*"', "", source[begin:at])
        for text in re.findall(STRING, call):
            yield plain(text)


def variants(text):
    """A text with places, as it may come out: each filled with a word, a number, or nothing."""
    places = re.findall(r"\{[^{}]*\}", text)
    fills = [["7", "x"]] if len(places) > 3 else [["7", "x", ""]] * len(places)
    if len(places) > 3:
        return [re.sub(r"\{[^{}]*\}", f, text) for f in ("7", "x")]
    out = [text]
    for place, some in zip(places, fills):
        out = [one.replace(place, f, 1) for one in out for f in some]
    return out


def missing():
    keys = table()
    forms = [pattern(k) for k, _ in keys]
    out = {}
    for path in sorted(CLI.glob("*.cppm")):
        if path.name.startswith("chinese") or path.name in ("examples.cppm", "help.cppm", "command_tree.cppm", "completion.cppm"):
            continue
        for text in said_in(path):
            words = re.sub(r"\{[^{}]*\}", " ", text)
            if text in PARTS or text[:1] in " ,;:(" or NOT_WORDS.match(text) or not re.search(r"[a-z]{2,}", words) or not re.search(r"[a-z]{2,} +\S*[a-z]{2,}", words):
                continue
            parts = [text] + [p for sep in (": ", "; ") for p in text.split(sep)]
            if not any(f.fullmatch(v) for v in variants(text) for f in forms) and not all(any(f.fullmatch(v) for v in variants(p) for f in forms) for p in text.split(": ")):
                out.setdefault(text, set()).add(path.name)
    return out


def left_behind():
    """What is in Chinese twice, or stands for English that nothing in the source has any more, by the words between its places."""
    everything = "\n".join(re.sub(r'"\s*\n\s*"', "", p.read_text(encoding="utf-8")) for top in ("apps", "modules", "../subos/modules") for p in (ROOT / top).rglob("*.cppm")
                           if "target" not in p.parts and not p.name.startswith("chinese"))
    everything = plain(everything)
    source = TABLE.read_text(encoding="utf-8")
    out = []
    for part in re.split(r"constexpr i18n::Entry ", source)[1:]:
        once = set()
        for key, _ in re.findall(r"\{" + STRING + r",\s*" + STRING + r"\}", part.split("\n};")[0]):
            if key in once: out.append(f"twice: {key}")
            once.add(key)
            for piece in re.split(r"\{[~nw]?\}", plain(key)):
                # Said together from two places: its longest run of words is looked for.
                words = [w for w in re.split(r"(?:; |: |, |  |\n|\. )", piece) if re.search(r"[A-Za-z]{2,}", w)]
                for w in words:
                    if w.strip() not in everything and not BUILT.match(w) and not BUILT.match(w.strip()): out.append(f"nothing says: {key!r} ({w.strip()!r})"); break
    return out


def reasons():
    """The reasons the services and the modules give that have none."""
    keys = [pattern(k) for k, _ in table()]
    out = {}
    for path in sorted((ROOT / "apps/luban-service/src").rglob("*.cppm")) + sorted((ROOT / "modules").glob("*/src/*.cppm")) + sorted((ROOT / "apps/luban-agent/src").glob("*.cppm")):
        source = re.sub(r'"\s*\n\s*"', "", path.read_text(encoding="utf-8"))
        for found in re.finditer(r"\b(?:refused|not_done|wrong|refuse|no)\(|unexpected\(|Problems?\{\{|push_back\(\{", source):
            for text in map(plain, re.findall(STRING, source[found.end():found.end() + 500].split(";")[0])):
                # One that ends with a space goes on with what is put after it.
                whole = text + "x" if text.endswith(" ") else text
                if " " in text and text not in REASON_PARTS and not NOT_WORDS.match(text) and not any(f.fullmatch(v) for v in variants(whole) for f in keys):
                    out.setdefault(text, set()).add(path.name)
    return out


def sentences():
    """The sentences a question is worded in (luban.authority.wording) that have none: then all of it is said in English. Each is looked up as it is."""
    known = {k for k, _ in table()}
    out = {}
    for path in sorted((ROOT / "apps/luban-service/src").rglob("*.cppm")):
        for call in re.findall(r"\.say\(([^;]*)", path.read_text(encoding="utf-8")):
            for text in map(plain, re.findall(STRING, call)):
                # One with the name of a verb in it is made of a form, and is in the table for each.
                if re.search(r"[a-z] | [a-z]|^, $", text) and "{{" not in text and text not in known: out.setdefault(text, set()).add(path.name)
    return out


if __name__ == "__main__":
    found = [f"{', '.join(sorted(where))}: {text!r} has no Chinese" for text, where in sorted((missing() | reasons() | sentences()).items())] + left_behind()
    print("\n".join(found) if found else f"answers: PASS ({len(table())} texts)")
    sys.exit(1 if found else 0)
