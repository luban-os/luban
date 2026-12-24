# 架构

[English](../91-architecture.md) | **简体中文**

给开发者：Luban 是怎样组成的。luban 在 xlings 之上增加的东西刻意保持得很少。

## 代码在哪里

一个目录一个角色；Luban、桌面与 xlings 共用的在 [base](https://github.com/luban-os/base)：

| 包 | 内容 |
|---|---|
| `luban-os/base/specs/opensal` | 表面：接收像素、返回事件；`opensal.wire` 跨地址空间传递 |
| `openlifa.openhal`（[openlifa/openhal](https://github.com/openlifa/openhal)） | 设备：一台机器有哪些 GPU、显示器、音频端点和输入设备 |
| `openlifa.openas`（mcpp-index） | 主体与它们做的事：主体与委托、效果类别、一次运行的信封 |
| `luban-os/base/specs/openbus` | 总线：按路径与接口的对象，call、发布、stream、event、region，路由之间的链路 |
| `luban-os/ohal/modules/host` | openhal 在 Linux、macOS、Windows 上的设备源 |
| `luban-os/ohal/modules/emu` | 不存在的设备：虚拟显示器（没有人看的 opensal 提供方，画面可取成 PNG）、以步骤表示的输入 |
| `adapters/opensal-wlr`、`libs/{imkit,tray,cursor}` | 把 wlroots 合成器接成 opensal 表面；控件；状态栏图标；指针 |
| `luban-os/base/libs/telemetry` | 程序说自己：指标、飞行记录器、结构化日志、剖析、转储 |
| `luban-os/base/services/xbus` | XBus，openbus 的实现：路由、节点库、`xbus`（服务：有自己的进程与端点，经它的库访问） |
| `luban-os/xdesk/{base,layout,compositor,app}` | xdesk 桌面：它的库与它的程序 |
| `run` | 运行：四个程序 `luban`、`luban-init`、`luban-service`、`luban-agent`，都是 ok 镜像，建立在四个库之上（见下）；自成一个工作区 |
| `luban-os/agentsys` | 一个系统里的 agent：身份、自我、身体、名册、控制、感知；是一个库，经一个接口使用所在的系统 |
| `os/system` | stage-0（第一个进程）、启动项、机器的 `/etc`、归档 |
| `os/service` | 环境与机器的操作与事件；这台电脑能做什么（`luban status`） |
| `os/vm` | 机器：supervisor、终端中继、guest 会话、hypervisor |
| `os/cli` | `luban` 命令：一棵声明式命令树；每个命令的效果类别；给程序用的 `luban interface` |
| `os/window` | Luban OS 应用的窗口（SDL3）与 Dear ImGui |
| `os/compat` | 只为已发布的旧版本保留的东西，各自写明何时删除 |
| `modules/image` | 进程内写出的镜像：GPT、FAT、带 El Torito 的 ISO 9660、qcow2 |
| `host/luban` | 程序 `luban-native`：luban，或以 `luban-init` 启动时的 stage-0。发布布局在它旁边放人输入的 `bin/luban`：镜像 `lib/<架构>/luban.oke`（旁边是 `luban-init.oke`、`luban-service.oke` 和 `luban-agent.oke`），由旁边的加载器启动（`tools/luban_release.sh`） |
| `host/luban-os` | Luban OS 应用：它的窗口，以及托盘（`luban-os __tray`） |
| `os/service`（`luban.service.root`、`.image`） | 根的呈现者：代、布局、`/etc`、回滚、自检与镜像 |
| xlings（`src/core/view`） | 根的内容：有哪些程序、链接与视图（内容表），一代恢复哪些包 |

规范只引用标准库和它自己；库（`hal/`、`adapters/`、`libs/` 与 base 的）从不引用 xlings、Luban 或服务；OS 服务不引用任何呈现层；`luban/` 里的任何东西都不引用
xlings 前端（stage-0 路径上的东西不能读 Config）。`tools/lint_layer_deps.sh` 逐条检查。

## 一次运行

运行这一部分是四个程序，都是 ok 镜像，在每个系统上是相同的字节：

| 程序 | 是什么 | 不知道什么 |
|---|---|---|
| `luban` | 人或 agent 输入的命令，也是它所等待的那次运行的守护者 | 服务怎样做事 |
| `luban-init` | 系统的一侧：受限环境和机器里的第一个程序；对使用者，它启动各个服务，重启失败的，并结束它们 | 服务做什么 |
| `luban-service <名字>` | 系统的其中一个服务，每个服务是单独的进程 | 谁启动了它；对 agent 只知道名字 |
| `luban-agent agents` | agent 的服务：`luban-os/agentsys` 加上这个系统 | 运行怎样保持，谁可以做什么 |

服务是一张表（`run/model/src/services.cppm`）：名字、在总线上应答的路径、何时启动。一条命令只等前两个，其余的在有人要时才启动。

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

代码分层，每层是一个包，只依赖它上面的：

| 包 | |
|---|---|
| `exec` | 一个文件是什么（格式）、在这里由什么启动它（运行器）；它不知道别的 |
| `model` | 运行、环境、服务和程序的需要，都是数据，以及它们之间的规则 |
| `link` | 程序之间怎样说话：问题、随问题传递的句柄、流、终端、主机 |
| `guard` | 保持一次运行：它的目录、启动和机器 |
| `service`、`agent`、`init`、`cli` | 四个程序，互不依赖 |

**任何系统的程序。** 格式说明一个文件是写给谁的（`linux-x86_64`、`windows-x86_64`、`ok`）。运行器启动某些格式，它自己也属于一种格式；
所以从一个文件到内核的路，就是最短的一串运行器，终点是系统自己能启动的格式（`exec/src/runners.cppm`）；机器里的内核也是其中一种。
运行仍然是那个程序的：这条路是描述的一部分，`luban run --explain` 和 `luban show` 会写出它。

**谁能做什么**在一处决定。来到运行管理的每个问题，都是一个动作（`model/src/verbs.cppm`，帮助和总线用的也是这张表）加一个地方；
`rule()`（`model/src/may.cppm`）是人的文件、授权、提问者的链和时间的函数，结果是做、要问、拒绝，或者不存在。
`service/src/authority.cppm` 保管问题和答复，答复就是 openas 写法的授权。

**agent** 归 `luban-os/agentsys`。它只经一个接口认识自己所在的系统，`agent/src/system.cppm` 实现这个接口，和别的程序一样去问
运行管理；对 luban 的其余部分，agent 只是一个名字和一个目录。关于 agent 的问题也到运行管理那里，它知道是谁在问，再转过去；
有名字的 agent 获准做过什么，由它在总线上说。常驻的 agent 没有 luban 自己的循环：它的程序在一个终端上启动，发生的事打进去。
没有 `luban-agent`，运行照样启动、停止和取回。

运行得到一个目录，里面有一个名字（`LUBAN_OUTSIDE`）：从这个名字来的就是这次运行，不论它自称是谁。luban 自己的程序在一切运行之外工作，
而运行能写它们所用的目录：那里的名字从目录到目录逐段打开，从不经过链接（`luban.xfs.names`）；运行写下的东西，也不能决定给运行什么。git 会启动仓库指定的程序，luban
启动它时写明不这样做（`kGit`，`model/src/project.cppm`）。环境是什么、由什么隔离，属于 subos
（`luban.subos-core`）；受限的环境给出什么写在 `model/src/surroundings.cppm`，对系统、程序和运行器已知的事写在 `facts.cppm`，以 TOML
表示。`kernel = "linux"` 时，守护者在持有共享目录的受限环境里启动 `mvm`，并以加载器带着 `luban-init` 作为机器的第一个程序
（`guard/src/machine.cppm`、`init/src/within.cppm`）。

## 由 edition 创建环境

1. 读取 edition 的模板；在任何下载之前，按这台机器检查它的 ABI 和架构，并检查宿主（询问一次性设置）。
2. 创建根：luban 把所有者文件（一个根，由 luban 呈现）交给 xlings，xlings 把 edition 的 `from` 链和它的包作为一个计划安装（进程内，同一个终端），它的策略被选定并锁定。edition 的第一个包是 luban，它声明自己呈现根。
3. 根的包每变一次就呈现一次：xlings 写出内容表（`content/next.json`：程序、链接、视图、工作区）并运行 `luban-native __present <实例>`，由它提交 /usr 的代、布置目录树、填充 `/etc` 与用户并刷新库缓存；某一步失败时根停在原来的代。回滚切换代，并让 xlings 恢复该代记录的包（`subos __restore`）。
4. `instance.json` 记录 edition：引用、链、每个包的安装版本、策略。`luban upgrade` 根据这份记录做计划：edition 带来且你没动过的会更新，你动过的保持不变。

## 镜像

1. 启动层装进根（它的 `share/luban/boot.json` 写明内核版本和命令行）。
2. 准备根：xlings 写出镜像携带的系统 home（`subos __export-home`），luban 写出它外面的根——实例作为镜像的默认项、所有者文件、启动配置与 `/etc`。
3. 由 `luban.image` 在进程内写出镜像：驱动器是带 EFI 系统分区（FAT，在这里写出）和按 PARTUUID 挂载的 ext4 根的 GPT；
   ISO 是带 El Torito 启动项（机器有 BIOS 时有 BIOS 项，UEFI 项总有）和混合 GPT 的 ISO 9660，其 EFI 系统分区就是 El Torito 镜像。
4. x86_64 上 `limine bios-install` 让它能从驱动器以 BIOS 启动。

## 桌面的显示器

运行中的桌面有一个监督进程 `luban-native __desktop-session <home> <名字>`，和 machine 的监督进程一样在后台。它在总线上提供系统的虚拟
显示器（`host/<宿主>/system/<名字>/device/display/<n>`，openhal 0.3）与桌面自己的服务（`.../service/desktop`：状态、接入、断开、
结束），并在系统里以 `luban-native __desktop <会话> --display <路径>` 启动桌面：这个命令经系统在宿主路由上的 socket（sandbox）或 machine
的 agent（machine）打开显示器的流，像窗口的标准输入输出那样交给会话（opensal.wire）。所有显示器都这样接入——Luban OS 窗口要求做
主屏（桌面采用它的大小），另一块虚拟显示器镜像或扩展它（xdesk 在主屏旁边的独立输出）。两边映射同一块区域时帧按引用传递（opensal
0.7）：sandbox 绑进去的帧文件，machine 的 ivshmem 内存（客户机映射 PCI 设备的 BAR）；流上只走行在哪里。操作桌面的事——输入、
显示器、xdesk 的控制——Agent 需要系统的 `desktop-control` 授权，由宿主的路由判定并记录。

## 应用的进程

每个 Luban OS 窗口是一个独立的进程；另有一个 `luban-os __tray` 为所有窗口持有状态栏图标，除此之外什么都不画。每个 home 一个托盘：
持有 `<home>/run/luban-os/tray.lock` 的就是它。窗口经 `tray.sock`（本地 stream socket，只有属主能连；Windows 上是 AF_UNIX）与它通信，
每行一条 JSON：窗口说明自己是谁、在显示什么（`hello`、`register`），在做什么（`job`），要告诉人什么（`notify`）；托盘请一个窗口带着某个视图到前面
（`raise`）、询问是否退出（`confirm-quit`）、结束（`close`）。存活靠锁判断——每个窗口持有 `windows/<pid>.lock`——从不只靠 pid。
找不到托盘的窗口会启动一个，锁保证只有一个。没有窗口、没有运行中的系统、也没有*常驻状态栏*时托盘退出；装上更新版本后它立刻换成新版本。

## 版本

luban 与它旁边的 xlings 一起发布，版本相同；edition、策略和启动层各自按日期编号，已发布版本的输出永不改变
（索引会检查每个已发布版本写出的文件）。
