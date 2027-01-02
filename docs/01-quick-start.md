# 01 — Quick Start

**English** | [简体中文](zh/01-quick-start.md)

One path through luban, in a project of yours: a command, a branch, what a run may reach, an agent, a question, the admin.
The project here is a git repository with `hello.txt` and a `Makefile` whose `test` looks into it.

## 1. Set up

```bash
xlings install luban      # or a release's archive, unpacked anywhere, with its `bin/luban` linked to on the path
luban setup               # what this system lets luban do; where that takes an administrator, it says so and asks
```

```
✓  a branch is found at the project's own path
✓  a run has nothing but what it is given
✓  a run can be paused
...
```

A `⚠` is no error: it names what is not held here. Nothing has to be started; luban's services come when they are needed.

## 2. A command, as a run

```bash
luban run -- make test
luban ps --all
```

```
RUN  STATE       IN      WHO         FOR  MEMORY  PROGRAMS  COMMAND
1    returned 0  direct  person ada  0s                     make test
```

The output and the status are the command's own. `luban run --detach -- <command>` goes on without the terminal,
`luban attach <run>` comes to it, and `luban stop <run>` ends it with everything it started.

## 3. On a branch

```bash
luban run --branch -- sh -c 'echo again >> hello.txt; echo new > notes.txt'
git status --short        # nothing: the project is as it was
luban diff 2
luban take 2              # into the project; `luban drop 2` forgets it instead
luban take --undo 2       # and out of it again
```

```
   2 files changed (+2 -0) in ~/hello
   M  +1  hello.txt
   A  +1  notes.txt
```

The run found the project at its own path, uncommitted changes included. What it changed waits until somebody takes it.

## 4. With nothing but what is named

```bash
luban run --in confined -- sh -c 'ls ~; curl -sS https://example.org'
```

```
hello
curl: (6) Could not resolve host: example.org
```

Of your home there is the project, and no host is reached.

An environment of your own is a file, `~/.luban/environments/tests.toml`:

```toml
like = "confined"

[has]
connect = ["example.org"]          # and no other host
files   = [{ at = "~/notes" }]     # read, not written

[bounds]
memory = "2G"
time   = "10m"
```

```bash
luban run --in tests --explain -- make test     # what it would find, and what decided each part; nothing runs
luban run --in tests -- make test
```

## 5. An agent

```bash
luban run omp                                   # or codex, gemini, opencode, claude
luban agent new dev --purpose "to write the tests" -- omp
luban run --as dev                              # an agent with a name: it goes on where it stopped
```

An agent works on a branch. Those above, which luban knows, are confined as well where the system holds that, with their own
login and the hosts of their models; `--in confined` holds any other. It asks for runs of its own with the same commands, and
none of them has more than it has. `luban diff` and `luban take` are the same as for a command.

## 6. A question

What an agent may not do by itself waits for your word, and the agent does not wait with it:

```bash
luban may                 # what waits: who asks, and the whole of what would be done
luban allow 2             # once; `--for 2h`, `--always`
luban deny 2
```

## 7. The admin

```bash
luban admin               # the first time it asks which agent program is to look after the system; Ctrl-\ leaves it
luban me                  # who you are here, what you may do, what waits for you
```

From then on it is there whenever luban is: it is told what happens, looks around when nothing does, and tells you what you
should know. It asks before it starts something outside of its environment, removes an agent or drops a run's changes.

## 8. Clean up

```bash
luban stop --all          # everything that runs: it is shown, and you are asked once
luban drop 3              # the changes of a run that nobody took
```

Everything luban writes is beneath `~/.luban`, but for what `luban setup` had an administrator install.

```bash
luban setup --undo        # both are gone, once you agreed to what is lost with them; luban itself is `xlings remove luban`
```

## Further

[Runs](10-runs.md) | [Agents, and who may do what](11-agents.md) | [Systems of their own](12-systems.md) |
`luban help` has the commands by category, `luban help changes` one category whole, and `luban <command> --help` one command, with examples
first; `luban help --json` has all of it for a program. The help and the answers are in the language of the system: `luban setup --language zh`, or `en`, says otherwise.

`luban setup --completion <shell>` prints what `bash`, `zsh`, `fish` or `powershell` reads to complete commands, runs, questions, agents
and environments with the Tab key. The first lines of it say where it goes; for bash, in `~/.bashrc`:

```bash
source <(luban setup --completion bash)
```
