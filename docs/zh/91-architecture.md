# 架构

[English](../91-architecture.md) | **简体中文**

给开发者：Luban 是怎样组成的。它是四个程序加十一个模块，把互不认识的子系统接在一起。

## 代码在哪里

| 目录 | 内容 |
|---|---|
| `apps/` | 程序，目录名就是程序名：`luban`、`luban-init`、`luban-service`、`luban-agent` |
| `modules/` | 它们共用的模块，每个是一个包，带自己的单元测试 |
| `tests/` | 对安装包的检查（`e2e/`），以及每个用例要回答的条款（`ledgers/`） |
| `docs/`、`tools/` | 这些文档；lint，以及 CI 和发布用的脚本 |
| `native/` | 有"运行"以前的程序，自成一个工作空间，到删除为止（[native/README.md](../../native/README.md)） |

模块名是 `luban.<目录>.<文件>`；与目录同名的那个是 `luban.<目录>`。真正启动 luban 的用例放在它们启动的程序旁边：`apps/luban/tests/e2e`。

每个模块只依赖排在它上面的：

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
| `changes` | 一次运行改了什么：查看、取回、丢弃 |

前五个是数据和规则：不启动任何东西，也不连接任何地方。别的子系统各自只在一处接入，写在 `tools/allowed.txt` 里，由 lint 检查：

| 子系统 | 是什么 | 在哪里接入 |
|---|---|---|
| [subos](https://github.com/luban-os/subos) | 环境是什么，由什么把程序限制在里面 | 各模块共同的用语 |
| [xfs](https://github.com/luban-os/xfs) | 一个目录的各个版本 | `provision`，以及服务 `versions` |
| [mvm](https://github.com/luban-os/mvm)，设备来自 [ohal](https://github.com/luban-os/ohal) | 给内核用的机器 | `machine` |
| [agentsys](https://github.com/luban-os/agentsys) | 一个系统里的 agent | `luban-agent` |
| [openkal](https://github.com/openkal-org/openkal) | 程序向内核要求什么 | 在这一切之下 |

## 一次运行

运行这一部分是四个程序，都是 ok 镜像，在每个系统上是相同的字节：

| 程序 | 是什么 | 不知道什么 |
|---|---|---|
| `luban` | 人或 agent 输入的命令，也是它所等待的那次运行的守护者 | 服务怎样做事 |
| `luban-init` | 系统的一侧：受限环境和机器里的第一个程序；对使用者，它启动各个服务，重启失败的，并结束它们 | 服务做什么 |
| `luban-service <名字>` | 系统的其中一个服务，每个服务是单独的进程 | 谁启动了它；对 agent 只知道名字 |
| `luban-agent agents` | agent 的服务：`luban-os/agentsys` 加上这个系统 | 运行怎样保持，谁可以做什么 |

服务是一张表（`luban.home.services`）：名字、在总线上应答的路径、何时启动。一条命令只等前两个，其余的在有人要时才启动。

| 服务 | 应答于 | 持有 | 存在多久 |
|---|---|---|---|
| `bus` | `doors/` | 总线（openbus）：按什么名字找到谁，以及每次运行的一扇门 | 最先启动，只要还有别的服务就在 |
| `runs` | `runs/`、`run/<n>/outside/` | 运行的表、谁可以要求什么、每个单元的一份引用；从别处要求的运行，由它启动守护者 | 有运行时 |
| `versions` | `versions/` | 目录的历史（xfs）：分支、改动、合入 | 最后一个问题之后 5 秒 |
| `network` | `network/` | 到环境所写主机的连接 | 用到时 |
| `agents` | `agents/` | agent 是谁、它们的自我、告诉它们什么、它们的 owner 应该知道什么 | 有常驻的 agent 时；否则最后一个问题之后 5 秒 |

其中任何一个都可以在任何时刻结束：每个问题都可以重问，事后需要知道的都在磁盘上，守护者会把自己持有的告诉下一个管理者。服务的输入由
`luban-init` 持有，输入关闭时服务就结束，所以没有服务比它活得久。服务写出的内容在 `log/<名字>.log`；它在做什么，由它在总线上回答
（`openbus.telemetry@0.1`）。程序的文件和连接不经过总线。

**任何系统的程序。** 格式说明一个文件是写给谁的（`linux-x86_64`、`windows-x86_64`、`ok`）。运行器启动某些格式，它自己也属于一种格式；
所以从一个文件到内核的路，就是最短的一串运行器，终点是系统自己能启动的格式（`luban.runner`）；机器里的内核也是其中一种。
运行仍然是那个程序的：这条路是描述的一部分，`luban run --explain` 和 `luban show` 会写出它。

**谁能做什么**在一处决定。来到运行管理的每个问题，都是一个动作（`luban.authority.verbs`，帮助和总线用的也是这张表）加一个地方；
`rule()`（`luban.authority.may`）是人的文件、授权、提问者的链和时间的函数，结果是做、要问、拒绝，或者不存在。
`luban.service.runs.authority` 保管问题和答复，答复就是 openas 写法的授权。

**agent** 归 `luban-os/agentsys`。它只经一个接口认识自己所在的系统，`luban.agent.system` 实现这个接口，和别的程序一样去问
运行管理；对 luban 的其余部分，agent 只是一个名字和一个目录。关于 agent 的问题也到运行管理那里，它知道是谁在问，再转过去；
有名字的 agent 获准做过什么，由它在总线上说。常驻的 agent 没有 luban 自己的循环：它的程序在一个终端上启动，发生的事打进去。
没有 `luban-agent`，运行照样启动、停止和取回。

运行得到一个目录，里面有一个名字（`LUBAN_OUTSIDE`）：从这个名字来的就是这次运行，不论它自称是谁。luban 自己的程序在一切运行之外工作，
而运行能写它们所用的目录：那里的名字从目录到目录逐段打开，从不经过链接（`luban.xfs.names`）；运行写下的东西，也不能决定给运行什么。git 会启动仓库指定的程序，luban
启动它时写明不这样做（`kGit`，`luban.environment.project`）。环境是什么、由什么隔离，属于 subos
（`luban.subos-core`）；受限的环境给出什么写在 `luban.environment.contents`，对系统、程序和运行器已知的事写在 `luban.environment.catalog`，以 TOML
表示。`kernel = "linux"` 时，守护者在持有共享目录的受限环境里启动 `mvm`，并以加载器带着 `luban-init` 作为机器的第一个程序
（`luban.machine`、`luban.init.machine`）。系统不是 Linux 时，这个加载器由安装包为机器另带一份，
而启动 Linux 程序的运行器就是这个内核（`luban.machine.kit`）。
