# 94 —— 给程序用的 Luban

[English](../94-for-programs.md) | **简体中文**

给开发者：使用 luban 的程序可以依赖什么，不论它是带窗口的应用、脚本还是 agent。给人看的是一行行文字，会变；程序加 `--json`，得到内容相同
的一个 JSON 答复。

```bash
luban --json ps                  # 写在命令前面，就不会被当成命令自己的一个词
luban help --json                # 所有命令：参数、选项、对外界的后果
luban --version --json           # {"client":"luban","interface":1,"version":"2027.1.1.1"}
```

## 一个答复

标准输出上只有一个 JSON 值：答复，或者没有答复的原因。同时要告诉人的话写到标准错误，不要去解析，不显示就丢掉。文字是英文，与回答这个人
用什么语言无关。

`run`、`enter`、`attach` 和 `at` 的输出属于它们启动的程序或终端，其中只有拒绝的答复来自 luban；`run --detach` 例外，它答复那次运行。要在
另一个节点上执行的命令自己带 `--json`：`luban at study --json ps`。`port` 在端口可用时就答复，然后一直运行到有人结束它。

拒绝是一个带 `code` 的对象：

```json
{"code": "not-found",
 "why":  [{"where": "run 12", "what": "is not there for whoever asks", "help": "luban ps"}],
 "next": [{"why": "run 12", "request": ["luban", "ps"]}]}
```

| `code` | 含义 | 状态码 |
|---|---|---|
| `invalid-argument` | 命令写得不对，或缺一个词 | 1 |
| `needs-answer` | 要 owner 同意；`question` 是问题的编号 | 2 |
| `not-found` | 对提问者来说没有这个东西 | 1 |
| `refused` | 不许做：规则不许，或终端前的人没有同意 | 1 |
| `failed` | 试过或查过，不成立 | 1 |

一条命令处理几个运行时（`luban stop 3 5 9`），答复里有每个运行的结果。有一个没做成，答复就同时带有 `code` 和 `why`；要所有者同意时，是上面那种拒绝，
对全部运行有效：

```json
{"done":   [{"run": 3}, {"run": 9}],
 "failed": [{"run": 5, "code": "not-found", "why": [{"where": "run 5", "what": "is not there for whoever asks"}]}],
 "code":   "failed",
 "why":    [{"where": "run 5", "what": "is not there for whoever asks"}]}
```

`run` 在什么都没启动时返回 125，找不到程序时返回 127。没有 `code` 的对象就是答复，不论状态码是多少：没有 `confined` 时 `setup --check` 返回 1，
结果不成立时 `work redo` 返回 1。`where`、`what`、`help` 给人读；程序下一步做什么，由 `code` 和 `next` 决定，
`next` 里的 `request` 可以原样执行。这些代码取自 [openas](https://github.com/openlifa/openas) 6.3。

## 一次做几步

有几步要做的 agent 或应用，把它们写成一个脚本，用的是 luban 自己的命令：

```bash
set -e                                          # 有命令返回的不是 0，脚本就以它的状态码结束
luban run -C app --branch -- make check         # 在分支上运行：项目保持原样
luban run -C lib --branch -- make check         # 前一步返回 0 才执行
waiting=$(luban ps --undecided --ids)           # 改动还在等决定的运行
[ -z "$waiting" ] || luban drop --yes $waiting  # 用一条命令把等决定的改动全部丢弃
```

- 一条命令写了几个运行、又要 owner 同意时，只问 owner 一次，问题里列出全部。`take` 要把改动放进提问者自己的文件时，逐个运行各问一次
  （[11](11-agents.md#能做什么)）。
- 命令做成返回 0，没做成返回 1，要先同意返回 2：`luban may <问题> --wait` 等到答复。`run` 返回它的程序的状态码；什么都没启动时返回
  2、125 或 127。
- 在命令前加 `--json`，答复是一个 JSON 值。
- 在一次运行里，`ps` 列出这次运行和它里面发起的运行，所以在那里执行 `luban stop $(luban ps --ids)` 会把脚本自己所在的运行也结束。

## 每一步

耗时的命令用 `--steps` 代替 `--json`：每一步开始和结束时，标准输出上各有一行，最后一行是答复。

```json
{"kind":"phase","phase":"1","state":"begin","text":"making box (Luban Core 2026.10.24.1)"}
{"kind":"progress","phase":"1","percent":0.42,"text":"configured glibc"}
{"kind":"phase","phase":"1","state":"done"}
{"kind":"phase","phase":"2","state":"begin","text":"trying box"}
{"kind":"phase","phase":"2","state":"done"}
{"kind":"result","exitCode":0,"answer":{"name":"box","edition":"luban:core@2026.10.24.1","generation":1}}
```

| `kind` | 内容 |
|---|---|
| `phase` | 一步，用编号表示；`state` 是 `begin`、`done` 或 `failed`。前一步结束，后一步才开始 |
| `progress` | 这一步里正在等的东西；知道进度时有 `percent`，从 0 到 1 |
| `notice` | 人应该知道的事 |
| `data` | 命令结束之前就有的答复，即 `port` 的 |
| `result` | 最后一行：状态码，以及 `answer`，内容与 `--json` 的答复相同，拒绝也在这里 |

格式取自 openas 6.1。没有步骤的命令只有最后一行。没有 `result` 就是中途断了，或者输出属于被启动的程序。

## 可以依赖什么

`interface` 是一个数，只有程序读的东西被取消或改了含义时才增加。增加字段、事件种类或代码不改变它，所以程序遇到不认识的就跳过。需要较新
功能的应用，到 `luban help --json` 里查有没有那条命令或那个选项；其中 `options` 是所有命令共有的选项。

## 这里能做什么

`luban --json setup --check` 不改动任何东西，逐项答复：

```json
{"abilities": [
  {"name": "names", "what": "a branch is found at the project's own path", "there": false,
   "missing": "the system lets no program of luban's show a directory at another name",
   "otherwise": "a run works on it at another path", "brings": ["luban", "setup"]},
  {"name": "pauses", "what": "a run can be paused", "there": true}]}
```

名字有 `names`、`confined`、`images`、`kept`、`pauses`、`memory` 和 `systems`。`otherwise` 说明没有它时会怎样；有命令能带来它时才有
`brings`。`luban --json setup` 要安装东西时需要管理员，它会说明用哪条命令，由程序用自己的方式请人确认。

## 问题和准许

`luban --json may` 里，`questions` 是在等的和已经准许的问题，`lasting` 是所有不止一次有效的准许（[11](11-agents.md#能做什么)）。

```json
{"word": "g3fa9c1", "by": "may.toml", "who": "agent:dev", "effect": "external", "verbs": ["connect"], "places": ["github.com"],
 "grant": "agent:dev=external@connect#github.com", "used": 1798565079532, "back": ["luban", "deny", "g3fa9c1"]}
```

| 字段 | 内容 |
|---|---|
| `word` | 代号：问题的编号，或 `g` 加六位十六进制数 |
| `by` | `answer`、`may.toml`、`whoever started it`（此时 `run` 是运行的编号）或 `luban` |
| `who`、`effect`、`verbs`、`places` | 给了谁、最高到哪一级后果、哪些命令、在哪里；没有 `verbs` 或 `places` 就是全部 |
| `answers` | 准许 `who` 替 owner 答复这一位的问题；`*` 是任何人的 |
| `question`、`what`、`since` | 来自答复的：问题编号、准许了什么、何时准许 |
| `until`、`left` | 何时到期；还能用几次。两个都没有就一直有效 |
| `used` | 上次使用的时间；没有就是还没用过 |
| `asks_first`、`never` | 哪些要先问 owner，哪些不许 |
| `back` | 收回它的命令。luban 自带的没有这一项，而有 `instead`：在 `may.toml` 里写什么 |

时间是 1970 年以来的毫秒数。

## 发生了什么

```bash
luban --json events --wait --since 41     # {"events":[…],"last":43}，在这个编号之后有了事件就答复
```

应用保持一条这样的命令在等，读它的答复，重新查询自己显示的内容，再用 `last` 发出下一条。事件的种类见 [11](11-agents.md#事件)。同一地点的
同一种事，在有人得知之前只算一件：事件说明有东西要看，不说明它现在是什么样。
