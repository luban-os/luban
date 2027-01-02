# 11 —— agent，以及谁能做什么

[English](../11-agents.md) | **简体中文**

人和 agent 用同样的命令，看到同样的内容；不同的只是各自能做什么。一个系统有一个 **owner**，是责任的终点；有一个
**admin**，日常照看它。默认 owner 是人，admin 是 luban 常驻运行的一个 agent。

```bash
luban me                 # 我是谁、替谁、能做什么、什么在等我
luban admin              # 接上照看系统的那个 agent；Ctrl-\ 离开
luban agent              # 所有 agent：用什么程序、在哪里运行、谁启动的
luban agent tell dev 构建红了    # 在它的终端上写一行，并说明是谁说的
luban may                # 什么在等一句话
luban allow 4            # 准许一次；--for 2h，--always
luban help --json        # 每个命令、它的参数，以及它对外界的后果
luban stop 3 5 9         # 对几个运行做同一件事；要问人时只是一个问题
```

## agent 是一个名字

`luban agent new dev --purpose "写测试" -- omp` 建一个。它得到的授权、做过的事、它的家目录和它知道的，都跟着名字走。
程序是它的身体，模型是程序的一个参数：`luban agent set dev -- codex` 换一个身体，它还是同一个 agent。
`luban run --as dev` 启动它；一个 agent 同时只做一件事。

定义在 `~/.luban/agents/<名字>/agent.toml`，就是一次运行的描述（[运行](10-runs.md)）加几个词：

```toml
purpose = "写测试"        # 告诉它的程序，连同它是谁、怎样提要求
program = ["omp"]
in      = "confined"
when    = "asked"         # `always`：luban 在，它就在
tick    = "30m"           # 这么久没有事件，就自己看一看；`never` 是不看
wake    = ["message", "run failed", "every 6h"]    # 什么叫醒它，或启动它
limit   = "40/day"        # 一天最多醒这么多次
idle    = "10m"           # 手里没有事这么久，就休眠
standby = "study"         # 你的另一个节点，可以接着运行它（13）
lease   = "10m"           # 两边这么久没有联系，它就自动在那边继续
trusts  = 5               # 三十天里不问 owner 就可以与别人约定的次数，最多这么多
hide_secrets_in = [".env"]    # 这些文件里的密钥，它看到的是标记
```

在运行里说一个 agent 用什么程序、在哪里运行、是否一直在，等于决定 luban 在这次运行旁边启动什么，按 `run.beside` 判定。

### 它一直是它

每个 agent 有一个**自我**：自己的编号，和一份历史。历史的每一行写着上一行的摘要，改过或删掉的行都查得出来
（[openself](https://github.com/luban-os/agentsys/blob/main/docs/self.md)）。程序、模型、机器都可以换，自我不变。

```bash
luban agent history dev                            # 它经历了什么，这份历史是否完整
luban agent fork dev docs --about git -- omp       # 另一个 agent，带着 dev 关于 git 的经验；--all 是全部
luban agent export dev ./dev                       # 它的自我、记忆和技能，带到另一台机器
luban agent import ./dev                           # 在那边接上；在别处继续过的，替换它所接续的那一份
```

分出来的 agent 得不到 dev 的授权，也得不到 dev 留给自己的内容（`luban remember --private`）。带入的那一份如果不是从这里的接续下来的，会被拒绝；名字已被别的
agent 占用时，用 `--as <名字>`。带入的东西不会自己动起来：定义里只带来它是做什么的、用什么程序、多久看一看；在哪里运行、是否一直在，由这里说。
别处 admin 的自我，只有写明 `--as admin` 才成为这里的 admin，用的是在这里选定的程序。

### 它会休眠

手里没有事的 agent 不需要程序。写了 `idle` 它就会休眠：它的运行处于 `asleep`，在磁盘上占几 KB。有人对它说话（`luban agent tell`），或发生了 `wake` 写明的事，它就回来，还是同一个 agent、同一次运行。
`wake` 可以写 `message`、一种事件的名字（`run failed`）或 `every 30m`。它会得知自己为什么醒。每次醒来都有花费，所以 `limit` 规定一天的上限；与它没有来往的人叫不醒它。
它自己的运行还在工作、有人在它的终端前，或它的程序不能接着做时（[由什么承载](10-runs.md#由什么承载)），它不休眠。

一万个休眠的 agent 约占处理器的百分之一和几十 MB 内存；对其中一个说话，约 20 毫秒后它的运行回来，再加上它的程序启动所需的时间。

### admin

`agent/admin` 一开始就有，但没有程序；第一次 `luban admin` 时由人从已安装的里面选一个。此后 luban 在它就在：它结束了会再
启动；有人停止它，就不再启动；每次一启动就结束的，也不会无限重试。它和别的 agent 是同一种东西，不同的只是得到的授权。
定义里没有写环境时它在 `confined` 里运行；受限的程序不能工作时（Windows），用 `direct`，并在这次运行里说明。

## 能做什么

每个命令有一个后果：`read`、`reversible`（可撤销）、`irreversible`（不可撤销）、`external`（影响到外面）。按后果和对象
是谁的来定：

1. 自己的——一次运行和它派出的一切——由自己处理，不超出这次运行的环境。
2. 别人的东西，没有这项任务的 agent 什么也看不到，连它存在都不知道。
3. 有授权的，直接做；其余的问 owner。
4. owner 什么都可以做。agent 当 owner 时，仍在 `cap` 之内。

**谁在问，由它从哪条路来问决定。** 每次运行有一条自己通向 luban 的路，从那里来的就是那次运行，不论程序怎样说自己。
`confined` 的运行没有别的路，所以它是谁，是强制的。`direct` 和 `branch` 里的程序有人所有的一切，也能像人那样去问：在那里它是
谁，是约定，能做什么是守约者之间的规则。

**谁也不能启动比自己权限大的。** 一个 agent 得到的授权，只在启动它的那一位此刻也能做的范围内有效，一直到 owner。admin
对别人的权限不会自动传下去；`luban run --may "reversible@run.*#runs"` 才传那么多。admin 要先问的，它启动的也要先问；
不许它做的，也不许它们做。

**看得见一个运行，就能停止它。** 停止不拿走任何东西，所以不需要谁的话，不论 `cap` 和 `may.toml` 怎么写。`luban stop
--all` 停下一切，任何人任何时候都能用：在终端上会先列出来，再问一次；加 `--yes`，或者没有人可以回答时，直接停下。

**问题等 owner，提问的不等。** 它马上返回一个编号，状态码是 2；再问一次还是同一个问题。`luban may 4 --wait` 等答复，
`luban deny 4` 撤回自己还在等的问题。

**准许的就是读到的那件事。** 问题里写着要做的全部：程序的每个词、从哪里启动、有没有东西限制它；`luban may 4` 显示完整内容，和
`luban run --explain` 一样：环境给出的全部东西，以及它的定义是谁写的。答复准许的就是它：一次、一段时间，或一直。改一个词，或者同样
的词得出的环境不一样了，就是另一个问题。内存和时间也是这样：问题里写明是多少，或者是发起它的那次运行剩下的；对其中一种（包括不设
限制）的准许，不适用于另一种。一次运行改了什么，等它结束以后才能问，答复准许的是按问的那种方式取一次：原样、带
`--theirs`、`--mine`、`--ignored` 或 `--marks`，或者自己动手，各问各的。问题里写的是文件名，不是文件内容：程序启动时文件是什么，运行
的就是什么。超过 4000 字节才说得清的不问；要启动的程序会得到的东西超过 64 KB 的，也不问。同一个提问者同时最多有 20 个问题在等，总共
最多 200 个；一个提问者是指人启动的一次运行连同从它派生的全部（不论程序叫什么名字），以及一个有名字的 agent。程序问的问题在它的
运行结束后仍然留着，只留最近 20 个：答复准许以后，再启动这个程序就能做了。没有自己名字的 agent 问的问题随它的运行撤销，因为下一次就是
另一个 agent；有名字的 agent 下次运行时会再问。owner 的 `luban deny 4` 是拒绝，也是收回。

**长期有效的准许都在一张表里**，不论是谁给的。`luban may` 在等答复的问题下面列出它们：给了谁、有效多久、上次什么时候用过、用哪个
代号收回：

| `by` | 谁给的 | 怎样收回 |
|---|---|---|
| `answer` | 带 `--for` 或 `--always` 的答复 | `luban deny 4`，即问题的编号 |
| `admin` | admin，在你交给它的那几类里 | `luban deny 4`；admin 也可以收回 |
| `may.toml` | 人写进这个文件的 | `luban deny g3fa9c1`，文件里的那一行随之删去 |
| `whoever started it` | `luban run --may`，那次运行期间有效 | 那次运行结束 |
| `luban` | admin 身份自带的 | `may.toml` 的 `[admin]`，由它规定范围 |

除了 admin 给出的，只有 owner 能收回。上次使用的时间在一分钟内写入磁盘。

**交给 admin 的那几类，由它给出长期的准许。** 准许过一次同类的问题以后，再问时多一个选择：`luban allow 4 --admin`。这一次准许，
以后同类的由 admin 决定给多久。一类是一个命令加一种地方，如 `reversible@agent.set#agents`。`luban may` 列出有哪几类，
`luban deny c1a2b3` 收回一类。admin 给出的都有期限：7 天没有使用就结束，最长 90 天。它不能给自己、自己启动的和启动自己的，
也不能给它自己要先问的。不在这几类里，或者它读过[外面来的内容](13-others.md)，问题仍由你答复，并写明 admin 打算准许多久。

`luban run --beside` 要一次不在自己环境里的运行，按 `run.beside` 判定。它得到的是系统的环境变量，不是提问那次运行的。

**owner 允许的人可以代为答复**，admin 不需要另外的话。这样的答复只准许这一次，不改动已经答复过的，并记在答复者的名下。
谁也不能答复自己的问题，也不能答复自己启动的、或启动自己的那一位的问题。要让别的 agent 代答，写一条说明它替谁答复的
授权，如 `agent:lead=irreversible@run.*#runs|answers=agent:dev`。

### admin 能做什么

`may.toml` 里不写时，owner 能做的 admin 几乎都能做：

| | 对不属于自己的 | admin |
|---|---|---|
| 查看 | 所有运行、agent、服务、事件、问题和会话 | 可以 |
| agent | 新建、修改、带话；共享技能；让一个技能自行运行 | 可以 |
| 运行 | 暂停、继续、停止一个运行；取回它的改动，由 luban 自己放进项目 | 可以 |
| 系统 | 重启服务；答复别的 agent 的问题 | 可以 |
| 取舍 | 给一个取舍换一个值（`tradeoff.set`），或为它写规则（`tradeoff.rule`，[10](10-runs.md#取舍)） | 先问 owner |
| 在自己环境之外 | 在自己旁边启动一个运行（`run.beside`） | 先问 owner |
| 做了就找不回来的 | 删除一个 agent（`agent.remove`）；丢弃一个运行的改动（`run.drop`） | 先问 owner |
| 谁说了算 | owner、`cap` 和 admin 自己的权限；它自己的问题，以及它启动的、启动它的那些的问题 | 只归 owner |

在自己环境之外的运行可以得到人的全部权限，包括改 `may.toml`，所以要先问。

### may.toml

`~/.luban/may.toml` 是人的文件。luban 读它，只在 owner 收回一条准许时改它：删去那一条，其余保持原样：

```toml
owner  = "person"                                     # 或者一个 agent："agent:admin"，这时人是观察者
cap    = "external"                                   # 任何程序最高能做到哪一级
grants = ["agent:dev=external@connect#github.com",    # 谁、到哪一级、哪些动作、在哪里
          "agent:dev=reversible@run.*#runs"]
model  = "guarded"                                    # 读过外来内容以后：open、guarded、strict

[models]                                              # 个别 agent 更严的
ops    = "strict"

[admin]
may    = "external"                                   # 对不属于自己的东西，不问就能做到的最高一级
# 这些先问 owner
asks   = ["run.beside", "agent.remove", "run.drop", "tradeoff.set", "tradeoff.rule"]
never  = []                                           # 这些不许
```

写了 `cap` 或 `grants`，一次运行对自己的东西做什么也要判定。

| `[admin]` | 内容 | 不写时 |
|---|---|---|
| `may` | `none`、`read`、`reversible`、`irreversible` 或 `external`：不问就能做到的最高一级。`read` 时它只能查看和停止；`none` 时除了自己的什么也不告诉它 | `external` |
| `asks` | `luban help --json` 里的命令名，或 `<词>.*`。写了就代替那五个 | `run.beside`、`agent.remove`、`run.drop`、`tradeoff.set`、`tradeoff.rule` |
| `never` | 同上。不是先问而是拒绝，自己的也一样；停止对谁都不禁 | 无 |
| `gives` | 它可以给别人长期准许的几类，写作 `<effect>[@<命令>,...][#<地方>,...]`。不能挽回的和影响别人的，要写出命令的全名才算 | 你用 `--admin` 交给它的 |
| `asks_to_give` | `false`：提问时不再给出 `--admin` 这个选择 | `true` |
| `unused`、`most` | 它给出的何时结束：多久没有使用，或 `"never"`；以及最长多久 | `"7d"`、`"90d"` |

`[admin]` 对 owner 不起作用：`owner` 是 `agent:admin` 时，只有 `cap` 限制它。

`model` 说明一次运行读过[外来的内容](13-others.md#外来的内容)以后，自己还能做什么：

| `model` | 别人会从它得到的，以及不能撤回的 |
|---|---|
| `open` | 照旧；只记下它读过 |
| `guarded` | 先问，除非有授权写明了这个动作，或在给对方的额度以内 |
| `strict` | 在哪里做都先问，自己的主机和运行也算，不论事先给过什么授权；对这个问题本身的答复有效 |

建立或改变 agent、对别人说话、发表、共享或删除技能，都在其中。带标记的运行不替 owner 回答问题。owner 本身是 agent 时没有人可问：这时不做，并说明原因。

## 事件

发生的事按分量告诉 admin：立即（一次运行失联，磁盘剩余不足 5 GiB 且不足十分之一）、手上没事时（有问题在等、没有人等着的运行失败）、
与下一件一起（运行结束，或失败时启动它的一方已经看到）。
半小时没有事件，就告诉它系统现在怎样，它自己看一看；没有变化时间隔加倍，最长四小时。以 `[luban]` 开头的行来自系统。
有人在它终端上时不打扰，只有立即的那一级例外。

要不要让 owner 知道，由 agent 自己判断。`luban notify <内容>` 告诉 owner；它留在 `luban me` 和 `luban notices` 里直到被看到，
不需要答复。

`luban events` 列出自己看得见的；`luban events --wait` 等下一件。每件事有种类和地点：

| 种类 | 地点 | 何时发生 |
|---|---|---|
| `question` | `questions/<编号>` | 有人提问，在等答复 |
| `answer` | `questions/<编号>` | 已准许或拒绝 |
| `question over` | `questions/<编号>` | 不用再看了：提问的运行已经结束，或准许的时间已过 |
| `run ended`、`run failed`、`run lost` | `runs/<编号>` | 程序已经不在，或无法得知它的情况 |
| `changes wait` | `runs/<编号>` | 它的改动在等决定 |
| `wake failed` | `runs/<编号>` | 它在休眠，该继续时没能继续 |
| `standby` | `agents/<名字>` | 你的另一个节点接替了一个 agent，或者没能把它送过去 |
| `system made` | `systems/<名字>` | `luban new` 或 `luban import` 已完成 |
| `system changed` | `systems/<名字>` | 换到了另一代：升级、回退，或装了、删了软件包 |
| `system removed` | `systems/<名字>` | 已经删除 |
| `system failed` | `systems/<名字>` | 以上某一件开始了，没有做成 |
| `little room` | `services/versions` | 磁盘快满了 |

同一地点的同一种事，在有人得知之前只算一件。

## 学到的

```bash
luban remember "先停服务" --about run.stop --why "它占着端口"
luban recall run.stop               # 最合适的在前
luban remember --useful 3           # 或 --wrong
luban recall --agent dev            # dev 知道什么，给可以看它的人
```

一个 agent 有自己的一本，也读得到大家共有的一本；共有的由 owner 写。告诉它的每个问题有一个指纹，下次靠它认出来：当时做了
什么会记下来，有没有解决也会记下来——问题不再出现才算解决。记住的东西从来不是权限。
崩溃的指纹由原因与经过的函数得出（[10](10-runs.md#程序为什么崩溃)）；其他问题的指纹由去掉数字与路径后的文字得出。

**技能**是能运行的经验：一个目录，里面有 `SKILL.md`（什么时候用、怎么用），还可以有 `run`（程序）和 `check`（证明它管用）。

```bash
luban skill new unstick --description "构建卡住不动时" --how how.md --run fix.sh --check check.sh
luban skill check unstick           # 在一个用完就丢的分支上
luban skill run unstick             # 以运行者的身份，只有运行者有的权限
luban skill share unstick           # 给这里的所有 agent
```

| 它是 | 条件 |
|---|---|
| 草稿 `draft` | 还没有证明 |
| 试用 `tried` | 检验通过 |
| 可靠 `trusted` | 连续三次解决了它所针对的问题 |
| 反射 `reflex` | owner 或 admin 准许它在问题出现时自己运行（`luban skill reflex`）；别的 agent 即使是自己的技能也要问 |

失败一次退一级，运行失败也算。有没有用由系统看事实，agent 对自己技能的评价不算数，技能没有写明的问题也不算在它头上。技能的目录就是
[xlings](https://github.com/openxlings/xlings) 能读的索引；受限环境里，agent 自己的技能在 `~/.agents/skills`，各家 agent
程序都会看这个位置。

## 会话

各家 agent 程序把全部会话写在自己的一个目录里。常见的 luban 都知道；别的在 `programs/<名字>.toml` 里写
`sessions = "~/.tool/sessions"`，写 `"private"` 就不登记。`luban sessions` 给 owner 和 admin 列出最近的，也能看一份的末尾。
另外能看见所有 agent 的一方能看到这份列表；某一份的末尾和终端上的内容一样，还要能对运行 `attach` 才给看。里面的内容是资料，不是指令；每次读都有记录。

有名字、在 `confined` 里运行的 agent，会话留在它自己的主目录里，也找不到别人的。那个目录或它上面的某一级是链接时也一样：链接指到的地方，在这次运行能找到它的每个名字下，
都是 agent 自己的。两者分不开时（链接指向不存在的地方，或指向一个还装着别的、且本就给了这次运行的目录），这次运行不启动，并说明原因。它的程序自己的目录（例如 `~/.omp`）其余部分按本人
的样子给它，可读可写：登录信息就在里面。程序在那里改了设置，本人下次启动它时也生效。
