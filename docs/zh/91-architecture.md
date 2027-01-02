# 91 —— 架构

[English](../91-architecture.md) | **简体中文**

给开发者：Luban 是怎样组成的。它是四个程序加它们共用的模块，也是互不认识的子系统唯一接在一起的地方。它的基本想法是：启动的一切都是
一次**运行**，即某个程序在某个环境里为某人工作；有一处知道所有的运行，并决定谁可以做什么。

## 问题

- 内核认识的是进程。它不知道其中四十个是同一件工作，不知道这件工作本该碰到什么，也不知道它的改动要等人看过才算数。
- agent 是自己决定下一步启动什么的程序。它可以做什么，必须由它控制不了的东西来保证；它对自己的说法不能作为证明。
- Linux、macOS 和 Windows 能保证的东西不同。同一个模型要在每个系统上说清楚：什么保证得了，什么保证不了。

## 模型

| 词 | 是什么 |
|---|---|
| 运行（run） | 一个程序、它所在的环境、要求它的人；有编号、状态和结局。在一次运行里要求的运行，在它之下 |
| 环境（environment） | 数据：里面有什么、边界多强、改动怎么处理（[opensubos](https://github.com/openlifa/opensubos)） |
| 分支（branch） | 运行所看到的项目文件；改动一直等着，直到被取走或丢弃 |
| 行动者（actor） | 谁在要求：人、agent 或程序，以及替谁（[openas](https://github.com/openlifa/openas)） |
| owner、admin | 有最终决定权的；日常照看系统的 |
| 服务（service） | luban 自己的程序，在总线上应答，有人要时才启动 |

## 组成

```
 apps/        luban             luban-init          luban-service <名字>       luban-agent
              命令，也是         第一个程序；         bus、runs、versions、      服务 agents
              运行的守护者       启动各个服务         network、windows、
                                                      nodes、plugins
 ─────────────────────────────────────────────────────────────────────────────────────────────
 modules/     image  systems  changes  supervisor  machine  provision           做事
              secrets  ipc  standby  windows  lending
              environment  authority  run  runner  tradeoff  home               数据和规则
 ─────────────────────────────────────────────────────────────────────────────────────────────
 接入         subos    xfs    mvm 加 ohal 的设备    agentsys    osal    oself、oanet、oferry
 ─────────────────────────────────────────────────────────────────────────────────────────────
 之下         openkal：程序向内核要求什么               Linux、macOS、Windows
```

每个程序都是 ok 镜像，在每个系统上是相同的字节。每个模块只依赖下表中排在它上面的：

| 模块 | 管什么 |
|---|---|
| `home` | luban 自己的：每个人的目录、它的程序、它的服务、人写的配置文件 |
| `tradeoff` | 这里有哪些取舍：每个得到什么、付出什么，选了什么。每一项由拥有它的部分声明（[10](10-runs.md#取舍)） |
| `runner` | 一个文件是什么（格式），在这里由什么启动它（运行器） |
| `run` | 一次运行写下来的样子：记录、总表、发生了什么、用了多少 |
| `authority` | 能要求 luban 做什么（一个动作加一个地方），谁可以要求 |
| `environment` | 一次运行应当得到什么环境：由要求的、定义的和已知的得出 |
| `ipc` | 程序之间怎样通信：问题、随问题传递的句柄、流、终端 |
| `windows` | 一次运行的窗口显示在人的桌面上，在这台或另一台设备 |
| `lending` | 一台计算机的声音、屏幕和键盘输入，给另一台上的运行用 |
| `secrets` | 从文字里取出密钥和密码，再放回去 |
| `standby` | 主人的另一个节点可以接着运行的 agent |
| `provision` | 把环境变成运行真正得到的：目录、网络、变量 |
| `machine` | 在自己的机器里的运行 |
| `supervisor` | 从开始到结束守护一次运行 |
| `changes` | 一次运行改了什么：查看、取回、撤回、丢弃 |
| `systems` | 使用者的各个系统：可以由什么建立，以及建立、升级、回退、删除 |
| `image` | 一个系统成为一个文件，或成为机器和容器从中启动的内容 |

模块名是 `luban.<目录>.<文件>`；与目录同名的那个是 `luban.<目录>`。每个子系统只在一处接入，写在 `tools/allowed.txt` 里，由 lint 检查：

| 子系统 | 是什么 | 在哪里接入 |
|---|---|---|
| [subos](https://github.com/luban-os/subos) | 环境是什么，由什么把程序限制在里面 | 各模块共同的用语 |
| [xfs](https://github.com/luban-os/xfs) | 一个目录的各个版本 | `provision`，以及服务 `versions` |
| [mvm](https://github.com/luban-os/mvm)，设备来自 [ohal](https://github.com/luban-os/ohal) | 给内核用的机器 | `machine` |
| [agentsys](https://github.com/luban-os/agentsys) | 一个系统里的 agent | `luban-agent` |
| [oself](https://github.com/luban-os/oself) | 谁在说话：名字、密钥、签过名的陈述 | 与 openas 一样，是共同的用语 |
| [oanet](https://github.com/luban-os/oanet)、[oferry](https://github.com/luban-os/oferry) | 约定过什么、做过什么；信怎样送到一个名字 | 服务 `nodes` |
| [osal](https://github.com/luban-os/osal) | 内存里的窗口 | 服务 `windows`；在桌面上由它的程序 `osal` 给出窗口，它与设备的提供者一样 |
| [ohal](https://github.com/luban-os/ohal) 的 `disk` | 磁盘怎样放在文件里 | `image` |

`docs/` 写给使用 luban 的人；`tests/` 是对安装包的检查，以及每个用例要回答的条款；`tools/` 是 lint 和 CI 发布用的脚本，其中 `tools/real/` 经 SSH 在真的 Mac 上检验安装包，并据此起草预览版。真正启动 luban
的用例放在它们启动的程序旁边：`apps/luban/tests/e2e`。

### 服务

服务是一张表（`luban.home.services`）：名字、在总线上应答的路径、何时启动。一条命令只需要前两个。

| 服务 | 应答于 | 持有 | 存在多久 |
|---|---|---|---|
| `bus` | `doors/` | 总线（openbus）：按什么名字找到谁，以及每次运行的一扇门 | 最先启动，只要还有别的服务就在 |
| `runs` | `runs/`、`run/<n>/outside/` | 运行的表、谁可以要求什么、每个单元的一份引用；从别处要求的运行，由它启动守护者 | 有运行时 |
| `versions` | `versions/` | 目录的历史（xfs）：分支、改动、合入 | 最后一个问题之后 30 秒 |
| `network` | `network/` | 到环境所写主机的连接，以及同一个 link 上机器之间的连接 | 用到时 |
| `windows` | `windows/` | 在内存里有窗口的那些运行的窗口，以及为程序选择的文件（[93](93-desktop-pick.md)） | 有程序用到时 |
| `nodes` | `nodes/` | 这个节点与别的节点：agent 的约定（oanet），去往别的节点的信和通路（oferry） | 与别人来往时一直在；否则最后一个问题之后 5 秒 |
| `plugins` | `plugins/` | 判据的结论 | 最后一个问题之后 30 秒 |
| `agents` | `agents/` | agent 是谁、它们的自我、告诉它们什么、它们的 owner 应该知道什么 | 有常驻的或有备用节点的 agent 时；否则最后一个问题之后 5 秒 |

`luban-init` 启动它们，重启失败的，并持有它们的输入：输入关闭时服务就结束，所以没有服务比它活得久。总线连续 15 秒不回答时会被结束，由新的总线接替。任何一个服务都可以在任何时刻结束：
每个问题都可以重问，事后需要知道的都在磁盘上，守护者会把自己持有的告诉下一个管理者。服务在做什么，由它在总线上回答
（`openbus.telemetry@0.1`）。程序的文件和连接不经过总线。

## 过程

### `luban run --branch -- make test`，然后 `luban take`

1. `luban` 读懂命令行（`luban.cli.command_tree`），请服务 `runs` 开始一次运行。
2. 运行管理把要求合在一起：命令行、文件、人对这个程序写下的话、luban 对它已知的事、默认值；一件事由最先说到它的决定
   （`luban.environment.request`、`.catalog`、`.contents`）。它判断要求者是否可以（`luban.authority.may`），并在启动任何东西之前写下记录。
3. 人输入的那个 `luban` 就是这次运行的守护者。从这一刻起，它在 `supervisor/<n>` 应答。
4. `luban.provision.places` 请服务 `versions` 建好分支，并打开运行得到的每个目录。
5. subos 说明这个环境在这里怎样保证，或者缺什么；程序作为一个单元启动（`luban.supervisor`）。运行管理得到这个单元的一份引用，
   所以守护者不在了，运行仍然在。
6. 程序结束。守护者查明改动，写下结局，返回程序自己的状态码。
7. `luban take` 比较项目、分支和两者共同的起点（`luban.changes.take`），写入之前说明合不到一起的地方，并让 git 合并提交。运行留下的内容、取回前后的项目，
   各保留一个版本，保留七天：`luban take --undo` 用它们把同样的合并倒过来做一次（`luban.changes.undo`）。先写下“已取回”，再删除分支：
   中途结束只会留下待清理的东西，不会留下文件残缺的运行。

### 系统

系统是根不在本机的环境（`luban.environment.systems`）：`luban enter box` 就是在 `system:box` 里的一次运行，自己写的环境里的 `base = "box"` 把别的约定铺在它上面。
它的软件包归 xlings，放在它自己的存放处：`luban.systems` 请 xlings 建立、改动和删除系统，两条命令之间没有任何 luban 的程序留着。里面的运行像要求别的东西一样，
从它的门要求软件包，由外面的 xlings 只为那个系统去做。

这项工作在一处分给 xlings 和 luban（`luban.systems.domain`）。你的 xlings 备好存放所有系统软件包的目录（`domain_prepare`）：它自己的程序、设置和索引。
环境由 luban 建立，再在里面启动 xlings（`luban-init within`）：这个目录位于 `/xlings`，与每个系统看到的一样；底下是 luban 保管的一个小 Linux
（`luban.environment.beginning`）。环境里的名字由 openkal 给出，与普通运行相同，所以两边都不需要本机有某个程序来做这件事。

### 谁可以

每次运行得到一个目录，里面有一个名字（`LUBAN_OUTSIDE`）：从这个名字来的就是这次运行，不论它自称是谁。每个问题都是一个动作
（`luban.authority.verbs`，帮助和总线用的也是这张表）加一个地方；`rule()`（`luban.authority.may`）是人的文件、授权、提问者的链和
时间的函数，结果是做、要问、拒绝，或者不存在。`luban.service.runs.authority` 保管问题和答复，答复就是 openas 写法的授权。
关于 agent 的问题也到运行管理那里，它知道是谁在问，再转过去。

### 人读到的文字

每条命令只声明一次（`luban.cli.command_tree`）：它的类别、参数、选项和选项的标题；说明和后果取自它的动作，例子在 `luban.cli.examples`。帮助（`luban.cli.help`）、
`luban help --json`、一行命令可以写什么、输错时本来想写哪一条，都由此得出。帮助有英文和中文（`luban.cli.chinese`，以英文原文为键）；有一个用例逐句核对两种语言，
另一个让 luban 读一遍每个例子。

回答也有中文（`luban.cli.chinese_answers`）。命令和服务只写英文，`luban.cli.output` 在给人看之前按句子的形状找到中文，所以说话的地方不用改，服务给出的原因也在内；
名字、命令和别人写的话保持原样，没有中文的句子就是英文。`tools/answers.py` 检查两件事：命令说的每一句和服务给出的
每一个原因都有中文，表里没有谁也不说的话。

agent 向 owner 请求什么，按句子写下（`luban.authority.wording`）：句子是 luban 的，agent 选的内容放在空位里。给人看的一边按句子找到中文，把所选的内容原样
放进去。agent 写的内容从不当作文字去理解，所以不会被误认为是 luban 说的话。

要说的是内容，画法归 [`mcpplibs.cliui`](https://github.com/mcpplibs/cliui)（`luban.cli.output`）：人的终端上有图标、颜色，按窗口宽度折行；管道、文件和编码 agent
得到同样文字的纯文本。编号、密钥和文件内容按原样给出。列表在任何宽度下都是一行一项：每一列写明多常用，
窗口放不下时先省去最少看的列；被截短或省去的，查看那一项时是完整的。由答复引出的下一步写成命令，放在答复下面。
有一个用例在 `mcpplibs.cliui.testing` 的终端里，按几种宽度和两种语言看日常命令；`LUBAN_PICTURES` 指定目录时，把看到的画在那里。
带 `--json` 时标准输出上只有一个答复；带 `--steps`
时前面还有每一步，与告诉人的出自同一处（[94](94-for-programs.md)）。

### 由什么承载一次运行

记录就是运行；某一刻承载它的是守护者和它的程序（`luban.service.runs.carriers`）。每个载体有一个任期，比上一个大一；任期更早的说什么都不接受，所以不会有两个同时行动。
休眠时，程序存下自己持有的内容，或已知它能自己接着做；确认它的单元已空，状态才是 `asleep`。更换时，下一个载体在存下内容的一份拷贝上启动，说"好了"，然后第一个结束，再让下一个开始：
在那之前任何一步失败，第一个继续运行。总线上的名字带有任期，句柄和权限重新给，不保存内存。运行休眠时管理者可以离开，叫醒运行的一方会请它回来。

### 谁在说话，谁可以请人签名

owner、节点和 agent 的密钥归运行管理（`luban.service.runs.keys`），不交给任何人。三个程序分开（`luban.service.runs.subjects`）：

| | 有什么 | 可以 |
|---|---|---|
| 陌生人写的内容由它读 | `nodes`：一个目录，和总线上一扇只有所需名字的门 | 请求证明一条通路、制作名片、打开一封信；请求为已经预告过的话签名，与预告逐字相同，只签一次 |
| agent 想说的话由它判断 | `agents`：知道是谁在要求 | 预告某个主体即将说什么、对谁说，十五秒内有效 |
| 由它签名 | `runs` | |

读信的地方出了错，也不会让谁得到密钥或文件，不会让谁多说一句这里没有人要说的话。那个目录归读信的程序：旁边的程序不往里写东西，也不把从那里读到的当真。
只有一个节点时，放在作品旁边的内容也这样读。除此之外它有的是这台计算机的网络，它要用。

`luban at` 用的是同一条通路，而从它来的人能做 owner 能做的事。所以读信的程序只转交字节；它旁边那个不读信的程序，和对方节点上的同一个程序，在通路里再证明一次各自的名字
（openferry 5.6），用的陈述读信的程序请不到签名；然后两边在上面说 openbus（`luban.service.nodes.visits`）。

两个节点配对时也这样分工（openferry 10.5）。读信的程序找到对方，核对它承诺过的数字，转交两个人说的话；它没有密钥，也不接纳谁。两边都答了 yes 以后，由各自的命令通过 runs 的管理者来加入。

### 只算一件事的零件

插件（`openkal.plugin`）是提供一个接口的镜像，除了交给它的东西什么也没有：待合并的两个版本（`luban.xfs.merging`），待判断的成果（`openlifa.openanet.criterion`）。
`luban.service.plugins` 在单独的程序里打开每个插件，限制在它自己的目录、256 MiB 和 20 秒之内；系统做不到这种限制时，随 luban 带来的照样运行，别的不运行。插件失败就当它不在：文件按行合并，结论是 `unclear`。

### 任何系统的程序

格式说明一个文件是写给谁的（`linux-x86_64`、`windows-x86_64`、`ok`）。运行器启动某些格式，它自己也属于一种格式；所以从一个文件到
内核的路，就是最短的一串运行器，终点是系统自己能启动的格式（`luban.runner`）；机器里的内核也是其中一种。`kernel = "linux"` 时，
守护者在持有共享目录的受限环境里启动 `mvm`，`luban-init` 是机器的第一个程序（`luban.machine`、`luban.init.machine`）。运行仍然是
那个程序的，`luban run --explain` 会写出这条路。

环境里有磁盘的机器（`luban.init.disk`）是一个 Linux，有自己的 luban，用的是同样的字节。在这边它是一次运行，它的程序什么也不做，没有别的程序在时就结束；
在里面启动的一切都在它旁边启动。这个系统不是 Linux 时，关于系统的命令由 `luban.cli.shared_linux` 交给里面的 luban 去做，所以建立、进入和升级系统
只有一种做法。

## 决定

| 决定 | 因为 | 而不是 |
|---|---|---|
| 运行和承载它的东西是两回事 | 几千个在等待的 agent 不需要程序；换掉程序不结束任何事 | 进程就是 agent |
| 程序自己存下持有的内容，并写明格式 | 新版本的程序、另一个内核都能接着做，也不会带出内存里的密钥 | 保存进程的内存 |
| 别人写的内容使读它的运行带上标记 | 一段文字会不会引导模型，从文字看不出来；之后做什么可以管住 | 过滤坏词 |
| 网络没有中心 | 一个节点就是网络，每个节点知道自己和谁共事过 | 别人那里的索引或账号 |
| 运行的守护者就是人输入的那个 `luban` | 程序直接使用人的终端和流，状态码直接返回，中间没有别的东西 | 由一个服务启动一切 |
| 服务有人要时才来，随时可以结束 | 空闲的系统上没有 luban 的程序在跑；服务失败不丢东西 | 一个永远在的程序 |
| 改动靠前后比较得出 | 任何程序都能像在普通目录里那样在分支上工作，不需要库，也不需要钩子 | 截获每次写入 |
| 在运行里 agent 只是一个名字，另有一个子系统管理它们 | 没有 agent 时运行照样工作；agent 程序不需要认识 luban | luban 自己的 agent 循环 |
| 谁在问，由它从哪里来问判断 | 程序对自己的说法无法核实 | 问题里写的名字 |
| 在运行里要求的，不会比这次运行更宽 | 否则一次运行就能绕过自己的环境 | 给每种问题各写一条规则 |
| 运行写下的东西，不决定给运行什么 | luban 在一切运行之外、在运行能写的目录里工作：那里的名字逐段打开，从不经过链接（`luban.xfs.names`）；git 不启动仓库指定的任何程序（`kGit`，`luban.environment.project`） | 相信项目里的文件 |

## 由什么保证

- `tools/lint.py`：哪个模块可以用哪个，每个子系统只有一处接入，代码不问自己在哪个系统上。
- `tests/ledgers/requirements.txt`：按名字列出的条款；用例用 `clause{"RUN-…"}` 写明它回答哪一条，没有用例的条款通不过检查。
- `apps/luban/tests/e2e`：在 Linux、macOS 和 Windows 上真正运行 luban；`tests/e2e`：检查安装后的包。
- `tests/nets`：每个系统各有自己的网络、地址、进程和家目录。一个场景用几个词（`words.sh`）写明谁在哪里、做什么、应当看到什么；网络是怎样来的
  是另一个文件（`by/`）：Linux 的命名空间，每座房子一个转换地址的路由器，全部场景约两分钟，等租约到期就要这么久；或者 luban 自己的 link，每个系统是 luban 启动的一个有磁盘的
  Linux，断电就是真的断电：`tests/nets/nets.sh --by links`。

## 限度

- 一个程序是谁，只有环境有保证时（`confined`、机器）才有保证。在 `direct` 和 `branch` 里，它有人所有的一切。
- 运行在分支之外做的事看不到：别处的文件，发给某个主机的消息。
- Windows 上只有人要求时才限制一次运行；它和 macOS 上，分支出现在另一个路径上（[这个系统](10-runs.md#这个系统)）。
- 在分支上的运行，开始时要把整个项目看一遍；系统不能告诉哪些文件变了时，结束时也要。大项目需要时间。
