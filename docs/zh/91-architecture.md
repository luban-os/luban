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
| `luban-os/ohal/openhal-host` | openhal 在 Linux、macOS、Windows 上的设备源 |
| `luban-os/ohal/openhal-emu` | 不存在的设备：虚拟显示器（没有人看的 opensal 提供方，画面可取成 PNG）、以步骤表示的输入 |
| `adapters/opensal-wlr`、`libs/{imkit,tray,cursor}` | 把 wlroots 合成器接成 opensal 表面；控件；状态栏图标；指针 |
| `luban-os/base/libs/telemetry` | 程序说自己：指标、飞行记录器、结构化日志、剖析、转储 |
| `luban-os/base/services/xbus` | XBus，openbus 的实现：路由、节点库、`xbus`（服务：有自己的进程与端点，经它的库访问） |
| `luban-os/xdesk/{base,layout,compositor,app}` | xdesk 桌面：它的库与它的程序 |
| `run` | 运行：库 `luban.run` 与程序 `luban`（一个 ok 镜像，见下）；自成一个工作区 |
| `os/system` | stage-0（第一个进程）、启动项、机器的 `/etc`、归档 |
| `os/service` | 环境与机器的操作与事件；这台电脑能做什么（`luban status`） |
| `os/vm` | 机器：supervisor、终端中继、guest 会话、hypervisor |
| `os/cli` | `luban` 命令：一棵声明式命令树；每个命令的效果类别；给程序用的 `luban interface` |
| `os/window` | Luban OS 应用的窗口（SDL3）与 Dear ImGui |
| `os/compat` | 只为已发布的旧版本保留的东西，各自写明何时删除 |
| `modules/image` | 进程内写出的镜像：GPT、FAT、带 El Torito 的 ISO 9660、qcow2 |
| `host/luban` | 程序 `luban-native`：luban，或以 `luban-init` 启动时的 stage-0。发布布局在它旁边放人输入的 `bin/luban`：镜像 `lib/<架构>/luban.oke`，由旁边的加载器启动（`tools/luban_release.sh`） |
| `host/luban-os` | Luban OS 应用：它的窗口，以及托盘（`luban-os __tray`） |
| `os/service`（`luban.service.root`、`.image`） | 根的呈现者：代、布局、`/etc`、回滚、自检与镜像 |
| xlings（`src/core/view`） | 根的内容：有哪些程序、链接与视图（内容表），一代恢复哪些包 |

规范只引用标准库和它自己；库（`hal/`、`adapters/`、`libs/` 与 base 的）从不引用 xlings、Luban 或服务；OS 服务不引用任何呈现层；`luban/` 里的任何东西都不引用
xlings 前端（stage-0 路径上的东西不能读 Config）。`tools/lint_layer_deps.sh` 逐条检查。

## 一次运行

每个部分都是同一个程序 `luban`，以不同的参数启动。命令和运行的守护者只问管理者，只有管理者问两个服务。每个问题都可以重问，所以其中
任何一个都可以在任何时刻结束。

| 程序 | 持有 | 存在多久 |
|---|---|---|
| `luban run`（守护者） | 运行的程序，作为一个单元，它自己不在其中 | 与运行的第一个程序相同 |
| `__manager` | 运行的表、谁可以要求什么、每个单元的一份引用；从别处要求的运行，由它启动守护者 | 有运行时 |
| `__versions` | 目录的历史（xfs）：分支、改动、合入 | 最后一个问题之后 5 秒 |
| `__network` | 到环境所写主机的连接 | 用到时 |
| `__inside` | 在受限的运行里，它的第一个程序：回环地址上的代理，以及第一个程序之外的更多程序 | 与运行相同 |

运行得到一个目录，里面有一个名字（`LUBAN_OUTSIDE`）：从这个名字来的就是这次运行，不论它自称是谁。环境是什么、由什么隔离，属于 subos
（`luban.subos-core`）；受限的环境给出什么写在 `run/src/surroundings.cppm`，对系统和程序已知的事写在 `facts.cppm`，以 TOML 表示。
`kernel = "linux"` 时，守护者在持有共享目录的受限环境里启动 `mvm`，并以加载器作为机器的第一个程序（`machine.cppm`、`within.cppm`）。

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
