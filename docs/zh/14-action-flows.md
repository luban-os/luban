# 14 —— 动作流

[English](../14-action-flows.md) | **简体中文**

动作流是一个请求，内容是代码。代码依次向 luban 提出请求，最后给出一个结果。开始之前写明最多做到哪里，结束之后说明做了什么。agent
要看二十样东西、做三件事时，只提一次；替所有者回答的人也只被问一次。

这是实验功能，默认关着：`luban setup --try aflow` 在这台电脑上打开，`--try none` 关闭。对 agent 确有用处才保留，在那之前可能改变。对几个运行做同一件事
用不着它：`luban stop 3 5 9`（[10](10-runs.md#一次处理几个)）。

## 第一个

```ts
// tidy.ts：结束运行超过 `args.over` 秒的程序。
const now = Math.max(...(await run.list({ all: true })).map(r => r.asked))
const old = (await run.list()).filter((r: Run) => r.state === "running" && now - r.started! > args.over * 1000)
for (const r of old) await run.stop(r.run)
print(`${old.length} ended`)
return old.map(r => r.run)
```

```bash
luban aflow tidy.ts --args '{"over": 3600}' --try                          # 看它会做什么
luban aflow tidy.ts --args '{"over": 3600}' --may irreversible@run.stop    # 真的做
luban help --types > luban.d.ts                                            # 代码里有哪些可用，给编辑器
```

结束时列出它做了什么，每一项都写成可以直接输入的命令；能撤回的，同时给出撤回的命令。

## 代码里有什么

语言是 TypeScript，类型可以省略，运行时不检查类型。可用的有：

| | |
|---|---|
| `args` | `--args` 给它的内容 |
| `print(…)` | 立即给提出者显示一行 |
| `await wait(秒数)` | 等待 |
| `await run.stop(12, { now: true })` | 每条命令，名字与 `luban help --json` 里的相同：先按顺序写参数，再写选项。`--hide-secrets-in` 写作 `hideSecretsIn` |

此外什么也没有：没有文件、网络、环境变量，没有 `import` 和 `eval`。需要这些的是程序，用 `await run.start(["make", "test"])` 运行它，得到
`{ run, exitCode, out, err }`；加上 `{ branch: true }`，改动留在分支上，等 `run.take(run)` 取回。用 `Promise.all` 可以同时提出多个请求，
一次最多八个。

没有做成的请求是一个错误，带 `code`、`message` 和 `hint`，与[第 94 篇](94-for-programs.md)相同。代码没有接住的错误会结束动作流。

## 最多做到哪里

动作流默认只读取。其余要写明：`--may <影响>[@<动作>,…][#<位置>,…]`，可以写多次，写法与许可相同（[第 11 篇](11-agents.md)）。

| 写明 | 除了读取还能做 |
|---|---|
| 不写 | 没有 |
| `--may irreversible@run.stop` | 结束运行 |
| `--may external@run.start --may irreversible@run.take` | 启动程序，取回它们的改动 |

- 提出者自己不能做的，动作流也不能做。范围不增加权利，只起限制作用。
- `<位置>` 写作 `runs/12` 或 `systems/box`；其他命令的范围不写位置。没有指明对象的请求（例如结束全部运行）不在任何写了位置的范围之内。
- 只属于所有者的动作、另一个动作流，以及需要终端的命令（`attach`、`enter`）不能在里面提出。
- 没有写明时，上限是 `--requests 100`、`--time 1m`、`--memory 64M`。到了上限，手上的请求照常结束，不再开始新的。
- 失败时，已经做了的不会撤回。

## 问谁

每个请求都按单独提出时的规则判断。范围之内有需要所有者同意的，就在开始之前问一次，问的是整个动作流：`luban may 4` 显示范围、上限、参数、目录和
完整的代码。回答对这些合在一起有效，只有这一次：改动其中一个字节就要重新问，允许 agent 提出动作流（`aflow.run`）也不例外。代码里的每个请求
按代码所写放行一次；agent 在动作流之外提出的请求照常询问。这适用于启动程序，以及对运行和系统的操作：luban 会逐项对照代码。其他需要同意的
请求（例如给别人写信、共享技能）仍然单独询问。`--ask` 表示无论如何都先问，`--say "清理"` 告诉被问的人用途。

## 留下什么

执行代码的 `luban-aflow` 自己是一次运行，环境里只有一个空目录，除了提出请求没有别的途径。`luban show <运行>` 说明是哪段代码（用 SHA-256
标识）、最多能做什么。代码和运行的记录放在一起（`~/.luban/runs/<运行>/flow.ts`），日志里有每个请求。实际做事的是 `luban aflow`，在提出它的目录
里进行，文件从那里找。

加上 `--json`，回答里有 `result`、`printed`、`did`（每项有 `verb`、`request`、`effect`、`exitCode`，能撤回的有 `undo`）、`flow` 和 `run`；失败时另有
`code` 和 `why`，同样列出已经做了的。状态是 0；出错是 1；需要有人同意是 2。格式见 [openas](https://github.com/openlifa/openas) 第 10 节。
