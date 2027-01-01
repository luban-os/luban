# 94 — Luban for a Program

**English** | [简体中文](zh/94-for-programs.md)

For developers: what a program that uses luban may count on, whether it is an app with windows, a script or an agent. A person reads
lines, which change; a program says `--json` and reads the same as one JSON answer.

```bash
luban --json ps                  # before the command it is never taken for a word of it
luban help --json                # every command: its words, its options, its effect on the world
luban --version --json           # {"client":"luban","interface":1,"version":"2027.1.1.1"}
```

## One answer

Standard output has one JSON value: the answer, or why there is none. What a person would be told beside it goes to standard error, is not
to be parsed, and is left out by whoever does not show it. The words are English, whatever language a person is answered in.

`run`, `enter`, `attach` and `at` give their output to the program or the terminal they start. Of these only the refusal is luban's, and
`run --detach`, which answers with the run. What luban is to do at another node has its own word: `luban at study --json ps`. `port` answers
once it is there and goes on until it is ended.

A refusal is an object with `code`:

```json
{"code": "not-found",
 "why":  [{"where": "run 12", "what": "is not there for whoever asks", "help": "luban ps"}],
 "next": [{"why": "run 12", "request": ["luban", "ps"]}]}
```

| `code` | Means | Status |
|---|---|---|
| `invalid-argument` | the words do not read, or one is missing | 1 |
| `needs-answer` | the owner has to say yes; `question` is the number | 2 |
| `not-found` | there is no such thing for whoever asks | 1 |
| `refused` | it may not be done, by the rules or by the person at the terminal | 1 |
| `failed` | it was tried or looked at, and is not so | 1 |

A command about several runs (`luban stop 3 5 9`) answers with what became of each. Where one was not done the answer has `code` and `why` as well,
and where the owner has to say yes it is the refusal above, for all of them:

```json
{"done":   [{"run": 3}, {"run": 9}],
 "failed": [{"run": 5, "code": "not-found", "why": [{"where": "run 5", "what": "is not there for whoever asks"}]}],
 "code":   "failed",
 "why":    [{"where": "run 5", "what": "is not there for whoever asks"}]}
```

`run` ends with 125 where nothing was started, and with 127 where there is no such program. An object without `code` is an answer,
whatever the status: `setup --check` ends with 1 where `confined` is not there, `work redo` where the work does not hold.
`where`, `what` and `help` are for a person to read; what is done next by a program is decided by `code`, and by `next`, whose `request`
can be given as it stands. The codes are those of [openas](https://github.com/openlifa/openas), 6.3.

## Several steps at once

An agent or an app that has several steps puts them in a script of luban's own commands:

```bash
set -e                                          # a command that does not end with 0 ends the script, with its status
luban run -C app --branch -- make check         # on a branch: the project stays as it is
luban run -C lib --branch -- make check         # only where the one before ended with 0
waiting=$(luban ps --undecided --ids)           # the runs whose changes wait for a word
[ -z "$waiting" ] || luban drop --yes $waiting  # all that waits is dropped, by one command about all of it
```

- Where one command names several runs and the owner's word is needed, the owner is asked once, with all of them. What `take` puts into the
  asker's own files is asked run by run ([11](11-agents.md#what-one-may-do)).
- A command ends with 0 where it is done, 1 where it is not, and 2 where a word is needed: `luban may <question> --wait` waits for the answer.
  `run` ends as its program does, and with 2, 125 or 127 where it started nothing.
- `--json` before a command gives its answer as one JSON value.
- In a run `ps` lists that run and those asked for in it, so `luban stop $(luban ps --ids)` there ends the script's own run as well.

## Each step

`--steps` in the place of `--json` is for what takes its time: standard output has a line for each step as it begins and ends, and the answer
in the last.

```json
{"kind":"phase","phase":"1","state":"begin","text":"making box (Luban Core 2026.10.24.1)"}
{"kind":"progress","phase":"1","percent":0.42,"text":"configured glibc"}
{"kind":"phase","phase":"1","state":"done"}
{"kind":"phase","phase":"2","state":"begin","text":"trying box"}
{"kind":"phase","phase":"2","state":"done"}
{"kind":"result","exitCode":0,"answer":{"name":"box","edition":"luban:core@2026.10.24.1","generation":1}}
```

| `kind` | Is |
|---|---|
| `phase` | a step, by a number: `state` is `begin`, `done` or `failed`. One ends before the next begins |
| `progress` | what is waited for within it; `percent`, 0 to 1, where that is known |
| `notice` | something the person should know |
| `data` | an answer that is there before the command ends: that of `port` |
| `result` | the last line: the status, and in `answer` what `--json` would have answered, a refusal as well |

The form is openas's, 6.1. A command that has no steps gives the last line alone. A stream without a `result` was cut off, or belongs to a
program that was started.

## What may be counted on

`interface` is a number. It rises only when something a program reads goes away or changes its meaning. A field, a kind of event or a code
that is added does not raise it, so a program passes over what it does not know. An app that needs what a later luban added looks for the
command or the option in `luban help --json`, where `options` are those of every command.

## What can be done here

`luban --json setup --check` changes nothing and answers with each ability:

```json
{"abilities": [
  {"name": "names", "what": "a branch is found at the project's own path", "there": false,
   "missing": "the system lets no program of luban's show a directory at another name",
   "otherwise": "a run works on it at another path", "brings": ["luban", "setup"]},
  {"name": "pauses", "what": "a run can be paused", "there": true}]}
```

The names are `names`, `confined`, `images`, `kept`, `pauses`, `memory` and `systems`. `otherwise` is what becomes of it without; `brings` is
there where a command brings it. `luban --json setup` needs an administrator where something is to be installed, and says with which command:
a program asks its person in its own way.

## Questions and grants

`luban --json may` has `questions`, those that wait and those that were let, and `lasting`: every grant that holds for longer than one
answer ([11](11-agents.md#what-one-may-do)).

```json
{"word": "g3fa9c1", "by": "may.toml", "who": "agent:dev", "effect": "external", "verbs": ["connect"], "places": ["github.com"],
 "grant": "agent:dev=external@connect#github.com", "used": 1798565079532, "back": ["luban", "deny", "g3fa9c1"]}
```

| Field | Is |
|---|---|
| `word` | what it is called by: a question's number, or `g` and six digits |
| `by` | `answer`, `may.toml`, `whoever started it` (then `run` is its number) or `luban` |
| `who`, `effect`, `verbs`, `places` | whose it is, up to which effect, for which commands and where; without `verbs` or `places`, all |
| `answers` | it lets `who` answer for the owner what this one asks; `*`: anybody |
| `question`, `what`, `since` | of an answer: the question, what was let, and when |
| `until`, `left` | when it ends; how many uses are left. Without either it holds always |
| `used` | when it was used last; without it, not yet |
| `asks_first`, `never` | what it leaves to the owner, and what it never lets |
| `back` | the command that takes it back. For what is luban's own there is `instead`: what to write into `may.toml` |

Times are milliseconds since 1970.

## What happens

```bash
luban --json events --wait --since 41     # {"events":[…],"last":43}, as soon as there is one after that number
```

An app holds one such command, reads what it answers, asks for what it shows anew, and gives the command again with `last`. The kinds of
events are in [11](11-agents.md#events). The same about the same place is one event until somebody was told of it: an event says that
something is to be looked at, and not what it is now.
