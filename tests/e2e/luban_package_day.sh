#!/usr/bin/env bash
# A day of a person who develops software, by the installed package alone: projects of several languages, each changed, built,
# tested and committed on a branch and in a confined environment, by the tools this system has; then a debugger, a server that
# goes on, two at once on one project. What was made is taken, and is what the person then builds.
#
#   tests/e2e/luban_package_day.sh <luban-<version>-<platform>.tar.gz>
#
# A language whose tools are not here is said to be left out; with REQUIRE_TOOLS set that is a failure.
set -euo pipefail

fail() { echo "[luban-package-day] FAIL: $*" >&2; exit 1; }
log() { echo "[luban-package-day] $*"; }
archive=${1:?usage: luban_package_day.sh <archive>}

root=$(mktemp -d /tmp/lpd.XXXXXX)
trap 'pkill -f "$root" 2>/dev/null || true; chmod -R u+w "$root" 2>/dev/null || true; rm -rf "$root" 2>/dev/null || true' EXIT
mkdir -p "$root/p" "$root/home" "$root/runtime"; chmod 700 "$root/runtime"
tar -xzf "$archive" -C "$root/p" --strip-components=1
# The tools a person has in their home are where they were put; the home itself is one of its own.
for one in .cargo .rustup; do [[ ! -d "$HOME/$one" ]] || ln -s "$(readlink -f "$HOME/$one")" "$root/home/$one"; done
printf '[user]\nname = a\nemail = a@example.org\n[init]\ndefaultBranch = main\n' > "$root/home/.gitconfig"
# Each on the path by the name it has beneath the home; and where the tools are those of xlings, whose.
path=$(tr ':' '\n' <<<"$PATH" | sed "s|^$HOME/\(\.cargo\)|$root/home/\1|" | paste -sd:)
person() { env -i PATH="$path" HOME="$root/home" XDG_RUNTIME_DIR="$root/runtime" LANG=C.UTF-8 ${XLINGS_HOME:+XLINGS_HOME="$XLINGS_HOME"} "$@"; }
luban() { person "$root/p/bin/luban" "$@"; }

left=() done_=()
# <language> <tools> <what is built and tested, twice: in the run, and by the person after it was taken>
#   its files are written by a function of the same name; `fix` in the project is what a run does to it
language() {
    local name=$1 tools=$2 build=$3 tool in out
    for tool in $tools; do person "$tool" --version > /dev/null 2>&1 || { left+=("$name (no $tool)"); return 0; }; done
    for in in branch confined; do
        local at="$root/work/$name-$in"
        mkdir -p "$at"; cd "$at"
        "$name"
        person git init -q; person git add -A; person git commit -qm "begun"
        ! person sh -ec "$build" > "$root/out" 2>&1 || fail "$name: what is to be mended is whole"
        person git clean -qfdx
        out=$(luban run --in "$in" -- sh -ec "sh ./fix; $build; git add -A; git commit -qm mended; echo is-mended" 2>&1) || { echo "$out"; fail "$name, $in: the run failed"; }
        grep -q "is-mended" <<<"$out" || { echo "$out"; fail "$name, $in: the run did not come to its end"; }
        [[ "$(person git log --oneline | wc -l)" == 1 && -z "$(person git status --porcelain)" ]] || fail "$name, $in: the project was changed before anything was taken"
        local run; run=$(sed -n 's/.*run \([0-9][0-9]*\) changed.*/\1/p' <<<"$out" | tail -1)
        [[ -n "$run" ]] || { echo "$out"; fail "$name, $in: what it changed is not said"; }
        out=$(luban take "$run" --yes 2>&1) || { echo "$out"; fail "$name, $in: luban take"; }
        [[ "$(person git log --format=%s | head -1)" == mended ]] || { person git log --oneline; echo "$out"; fail "$name, $in: its commit did not come"; }
        [[ -z "$(person git status --porcelain)" ]] || { person git status --short; echo "$out"; fail "$name, $in: something else came with it"; }
        person sh -ec "$build" > "$root/out" 2>&1 || { cat "$root/out"; fail "$name, $in: what was taken does not build here"; }
        done_+=("$name-$in")
    done
}

c() {
    printf 'int twice(int n);\n' > twice.h
    printf '#include "twice.h"\nint twice(int n) { return n + n + 1; }\n' > twice.c
    printf '#include <stdio.h>\n#include "twice.h"\nint main(void) { printf("%%d\\n", twice(21)); return twice(21) != 42; }\n' > main.c
    printf 'app: main.o twice.o\n\t$(CC) -o $@ $^\n%%.o: %%.c twice.h\n\t$(CC) -g -c -o $@ $<\ntest: app\n\t./app\n' > Makefile
    printf 'app\n*.o\n' > .gitignore
    printf 'sed -i "s/ + 1;/;/" twice.c\n' > fix
}
cmake() {
    printf 'cmake_minimum_required(VERSION 3.16)\nproject(twice CXX)\nadd_executable(app main.cpp)\nenable_testing()\nadd_test(NAME app COMMAND app)\n' > CMakeLists.txt
    printf '#include <vector>\nint main() { std::vector<int> v{1, 2}; return v.size() == 3 ? 0 : 1; }\n' > main.cpp
    printf 'build/\n' > .gitignore
    printf 'sed -i "s/{1, 2}/{1, 2, 3}/" main.cpp\n' > fix
}
python() {
    printf 'def twice(n):\n    return n + n + 1\n' > twice.py
    printf 'import unittest\nfrom twice import twice\n\nclass T(unittest.TestCase):\n    def test(self):\n        self.assertEqual(twice(21), 42)\n' > test_twice.py
    printf '.venv/\n__pycache__/\n' > .gitignore
    printf 'sed -i "s/ + 1$//" twice.py\n' > fix
}
node() {
    printf '{ "name": "twice", "version": "1.0.0", "type": "module" }\n' > package.json
    printf 'export const twice = (n) => n + n + 1;\n' > twice.js
    printf 'import test from "node:test";\nimport assert from "node:assert";\nimport { twice } from "./twice.js";\ntest("twice", () => assert.equal(twice(21), 42));\n' > twice.test.js
    printf 'sed -i "s/ + 1;/;/" twice.js\n' > fix
}
rust() {
    mkdir -p src
    printf '[package]\nname = "twice"\nversion = "0.1.0"\nedition = "2021"\n' > Cargo.toml
    printf 'pub fn twice(n: i32) -> i32 { n + n + 1 }\n\n#[test]\nfn is_twice() { assert_eq!(twice(21), 42); }\n' > src/lib.rs
    printf 'target/\nCargo.lock\n' > .gitignore
    printf 'sed -i "s/ + 1 }/ }/" src/lib.rs\n' > fix
}
language c      "gcc make"        "make -s CC=gcc test"
language cmake  "cmake ctest g++" "cmake -B build . > /dev/null && cmake --build build > /dev/null && ctest --test-dir build --output-on-failure"
language python "python3"         "python3 -m venv .venv && .venv/bin/python -m unittest -q"
language node   "node"            "node --test"
language rust   "cargo rustc"     "cargo test --offline --quiet"

if person gdb --version > /dev/null 2>&1 && [[ " ${done_[*]} " == *" c-confined "* ]]; then
    log "a debugger, in a confined environment"
    cd "$root/work/c-confined"
    out=$(luban run --in confined -- gdb -nx -batch -ex 'break twice' -ex run -ex bt -ex continue ./app 2>&1) || { echo "$out"; fail "gdb"; }
    grep -q '#1 .* main' <<<"$out" || { echo "$out"; fail "gdb shows no stack"; }
else
    left+=("a debugger")
fi

if [[ " ${done_[*]} " == *" python-branch "* ]]; then
    log "a server that goes on, beside which another program works"
    cd "$root/work/python-branch"
    run=$(luban run --detach --in confined -- python3 -m http.server --bind 127.0.0.1 8123 2>&1 | tail -1)
    [[ "$run" =~ ^[0-9]+$ ]] || fail "the server was not started: $run"
    for ((i = 0; ; i++)); do
        out=$(luban run --in "$run" -- python3 -c 'import urllib.request; print(urllib.request.urlopen("http://127.0.0.1:8123/twice.py").read().decode())' 2>&1) && break
        ((i < 20)) || { echo "$out"; fail "the server is not reached beside it"; }
        sleep 0.5
    done
    grep -q "def twice" <<<"$out" || { echo "$out"; fail "the server gives something else"; }
    ! python3 -c 'import urllib.request; urllib.request.urlopen("http://127.0.0.1:8123/", timeout=2)' 2>/dev/null || fail "what listens in a confined run is reached from outside of it"
    luban stop "$run" || fail "luban stop $run"

    log "two at once on one project, and what both changed"
    { luban run --branch -- sh -ec 'echo "# by the first" >> twice.py; sleep 1; git commit -qam first' > "$root/one" 2>&1; } & { luban run --branch -- sh -ec 'echo new > second; git add second; git commit -qm second' > "$root/two" 2>&1; } & wait
    for one in one two; do
        run=$(sed -n 's/.*run \([0-9][0-9]*\) changed.*/\1/p' "$root/$one" | tail -1)
        out=$(luban take "$run" --yes 2>&1) || { cat "$root/$one"; echo "$out"; fail "taking the $one of two"; }
    done
    grep -q "by the first" twice.py && [[ -f second && -z "$(person git status --porcelain)" ]] || { person git status --short; person git log --oneline | head; fail "what two runs changed is not all there"; }
fi

log "worked: ${done_[*]}"
if ((${#left[@]})); then
    log "left out: ${left[*]}"
    [[ -z "${REQUIRE_TOOLS:-}" ]] || fail "tools are missing"
fi
[[ -z "$(luban ps --all | grep "waiting for a word" || true)" ]] || luban ps --all
log "PASS: $(basename "$archive")"
