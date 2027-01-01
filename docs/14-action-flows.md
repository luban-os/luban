# 14 — Action Flows

**English** | [简体中文](zh/14-action-flows.md)

An action flow is one request whose content is code. The code asks luban for one thing after another and gives one result. It says before
it begins how far it goes at most, and afterwards what it did. An agent that has twenty things to look at and three to do asks once, and
whoever answers for the owner is asked once.

This is an experiment, and is off: `luban setup --try aflow` turns it on for this computer, and `--try none` off. It stays if it proves of use to
agents, and may change until then. One thing done to several runs needs no flow: `luban stop 3 5 9` ([10](10-runs.md#several-at-once)).

## A first one

```ts
// tidy.ts: ends what has run for longer than `args.over` seconds.
const now = Math.max(...(await run.list({ all: true })).map(r => r.asked))
const old = (await run.list()).filter((r: Run) => r.state === "running" && now - r.started! > args.over * 1000)
for (const r of old) await run.stop(r.run)
print(`${old.length} ended`)
return old.map(r => r.run)
```

```bash
luban aflow tidy.ts --args '{"over": 3600}' --try                          # what it would do
luban aflow tidy.ts --args '{"over": 3600}' --may irreversible@run.stop    # and does it
luban help --types > luban.d.ts                                            # what the code finds, for an editor
```

It ends with what it did, each as the command that would have been typed, and with the command that takes it back where there is one.

## What the code finds

The language is TypeScript whose types can be left out; they are not checked when it runs. There are:

| | |
|---|---|
| `args` | what `--args` gave it |
| `print(…)` | a line for whoever asked, at once |
| `await wait(seconds)` | |
| `await run.stop(12, { now: true })` | each command, by its name in `luban help --json`: its words in their order, then its options. `--hide-secrets-in` is `hideSecretsIn` |

There is nothing else: no file, no network, no variable, no `import`, no `eval`. What needs one of these is a program, and
`await run.start(["make", "test"])` runs it: it gives `{ run, exitCode, out, err }`, and with `{ branch: true }` its changes wait for
`run.take(run)`. Several things are asked for at once with `Promise.all`, eight at a time.

A request that is not done is an error with `code`, `message` and `hint`, as in [94](94-for-programs.md). One the code does not catch ends
the flow.

## How far it goes

A flow reads. What else it does is stated: `--may <effect>[@<verb>,…][#<place>,…]`, more than once, written as grants are
([11](11-agents.md)).

| Stated | It may beside reading |
|---|---|
| nothing | nothing |
| `--may irreversible@run.stop` | end runs |
| `--may external@run.start --may irreversible@run.take` | start programs, and take what they changed |

- It never does more than whoever asked for it may do. A bound gives nothing: it only holds.
- A `<place>` is `runs/12` or `systems/box`. For other commands a bound names none, and a request that names none, as to stop everything, is
  within no bound with a place.
- What is the owner's own, another flow, and what is for somebody at a terminal (`attach`, `enter`) is not asked for in one.
- `--requests 100`, `--time 1m` and `--memory 64M` are its limits where nothing else is said. At its end the request in hand ends as it
  would alone, and no other begins.
- What it did is not taken back when it fails.

## Who is asked

Each request is judged as if it were made alone. Where one within the bounds would wait for the owner's word, the owner is asked before the
flow begins, once, about all of it: `luban may 4` shows the bounds, the limits, the arguments, the directory and the code whole. The answer
is for all of that together, this once: with a byte of it changed it is asked again, also where an agent was let to ask for flows
(`aflow.run`). Each request of the code is let once, as the code made it; what the agent asks for beside it is asked about as ever.
This is so for programs that are started, and for what is done with runs and with systems, which luban holds against the code word by word. What
else would be asked about, as a letter to somebody or a skill that is shared, is asked about by itself.
`--ask` has it asked about in any case, and `--say "tidy up"` tells whoever is asked what it is for.

## What is left of it

The engine is a run of its own, `luban-aflow`, in an environment with nothing in it but an empty directory: it cannot reach what it asks for
in any other way. `luban show <run>` says which code it was, by its SHA-256, and what it might do. The code is kept with the record of the run
(`~/.luban/runs/<run>/flow.ts`), and the journal has each request. What is done, is done by `luban aflow`, where it was asked for: files are
found from there.

With `--json` the answer has `result`, `printed`, `did` (each with `verb`, `request`, `effect`, `exitCode` and, where there is one, `undo`), `flow` and
`run`; one that failed has `code` and `why` as well, and all it did. The status is 0, 1 for an error, and 2 where a word is needed. The form is
[openas](https://github.com/openlifa/openas)'s, 10.
