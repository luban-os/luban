# 91 —— 架构

[English](../91-architecture.md) | **简体中文**

给开发者：Luban 是怎样组成的。它是四个程序加十三个模块，也是互不认识的子系统唯一接在一起的地方。它的基本想法是：启动的一切都是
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
              运行的守护者       启动各个服务         network、windows
 ─────────────────────────────────────────────────────────────────────────────────────────────
 modules/     image  systems  changes  supervisor  machine  provision           做事
              secrets  ipc
              environment  authority  run  runner  home                         数据和规则
 ─────────────────────────────────────────────────────────────────────────────────────────────
 接入         subos        xfs         mvm 加 ohal 的设备            agentsys       osal
 ─────────────────────────────────────────────────────────────────────────────────────────────
 之下         openkal：程序向内核要求什么               Linux、macOS、Windows
```

每个程序都是 ok 镜像，在每个系统上是相同的字节。每个模块只依赖下表中排在它上面的：

| 模块 | 管什么 |
|---|---|
| `home` | luban 自己的：每个人的目录、它的程序、它的服务、人写的配置文件 |
| `runner` | 一个文件是什么（格式），在这里由什么启动它（运行器） |
| `run` | 一次运行写下来的样子：记录、总表、发生了什么、用了多少 |
| `authority` | 能要求 luban 做什么（一个动作加一个地方），谁可以要求 |
| `environment` | 一次运行应当得到什么环境：由要求的、定义的和已知的得出 |
| `ipc` | 程序之间怎样通信：问题、随问题传递的句柄、流、终端 |
| `secrets` | 从文字里取出密钥和密码，再放回去 |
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
| [osal](https://github.com/luban-os/osal) | 内存里的窗口 | 服务 `windows`；在桌面上由它的程序 `osal` 给出窗口，它与设备的提供者一样 |
| [ohal](https://github.com/luban-os/ohal) 的 `disk` | 磁盘怎样放在文件里 | `image` |

`docs/` 写给使用 luban 的人；`tests/` 是对安装包的检查，以及每个用例要回答的条款；`tools/` 是 lint 和 CI 发布用的脚本。真正启动 luban
的用例放在它们启动的程序旁边：`apps/luban/tests/e2e`。

### 服务

服务是一张表（`luban.home.services`）：名字、在总线上应答的路径、何时启动。一条命令只需要前两个。

| 服务 | 应答于 | 持有 | 存在多久 |
|---|---|---|---|
| `bus` | `doors/` | 总线（openbus）：按什么名字找到谁，以及每次运行的一扇门 | 最先启动，只要还有别的服务就在 |
| `runs` | `runs/`、`run/<n>/outside/` | 运行的表、谁可以要求什么、每个单元的一份引用；从别处要求的运行，由它启动守护者 | 有运行时 |
| `versions` | `versions/` | 目录的历史（xfs）：分支、改动、合入 | 最后一个问题之后 30 秒 |
| `network` | `network/` | 到环境所写主机的连接 | 用到时 |
| `windows` | `windows/` | 在内存里有窗口的那些运行的窗口，以及为程序选择的文件（[93](93-desktop-pick.md)） | 有程序用到时 |
| `agents` | `agents/` | agent 是谁、它们的自我、告诉它们什么、它们的 owner 应该知道什么 | 有常驻的 agent 时；否则最后一个问题之后 5 秒 |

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

### 谁可以

每次运行得到一个目录，里面有一个名字（`LUBAN_OUTSIDE`）：从这个名字来的就是这次运行，不论它自称是谁。每个问题都是一个动作
（`luban.authority.verbs`，帮助和总线用的也是这张表）加一个地方；`rule()`（`luban.authority.may`）是人的文件、授权、提问者的链和
时间的函数，结果是做、要问、拒绝，或者不存在。`luban.service.runs.authority` 保管问题和答复，答复就是 openas 写法的授权。
关于 agent 的问题也到运行管理那里，它知道是谁在问，再转过去。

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

## 限度

- 一个程序是谁，只有环境有保证时（`confined`、机器）才有保证。在 `direct` 和 `branch` 里，它有人所有的一切。
- 运行在分支之外做的事看不到：别处的文件，发给某个主机的消息。
- macOS 和 Windows 上还不能限制住任何程序，分支也出现在另一个路径上（[这个系统](10-runs.md#这个系统)）。
- 在分支上的运行，开始时要把整个项目看一遍；系统不能告诉哪些文件变了时，结束时也要。大项目需要时间。
