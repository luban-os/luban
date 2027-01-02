# 宿主支持

[English](../07-host-support.md) | **简体中文**

每个系统上有什么、需要什么，以及缺了什么时怎么办。

## 什么在哪里运行

| | Linux | macOS | Windows |
|---|---|---|---|
| 运行：`direct` 和 `branch` | 有 | 有 | 有 |
| `confined`：只有写明的东西 | 有 | 有（[名字上的差别](#一个目录只有一个名字时)） | 人要求时有，并有[限制](#由容器限制一次运行时) |
| 自己的内核（`kernel = "linux"`） | 需要 KVM | Apple 芯片，macOS 15 | x86_64，需要 Windows Hypervisor Platform |
| 运行使用显卡（`devices = ["gpu"]`） | x86_64 | 有 | 有 |
| 运行有声音 | 有 | 有 | 有 |
| 运行有窗口、屏幕和手柄 | 需要 glibc 2.38 或更新（Ubuntu 24.04、Debian 13、Fedora 39） | 有 | 有 |
| 没有人看见的窗口（`windows = "virtual"`） | 有 | 有 | 有 |
| 运行休眠、叫醒、更换程序 | 有 | 有 | 有 |
| 与别人约定，在这台或别的计算机上 | 有 | 有 | 有 |
| 从一台计算机使用自己的另一台（`luban at`） | 有 | 有 | 有 |
| 读陌生人所写内容的程序找不到你的其他文件 | 有 | 有 | 还没有：`luban node` 会写明 |
| 插件 | 任何的 | 任何的 | 只有随 luban 带来的 |
| 系统（`luban new`） | 有 | 在一个共用的 Linux 里，条件与“自己的内核”相同 | 与 macOS 相同 |

Luban 支持 Linux 的 x86_64 和 aarch64、macOS 的 aarch64、Windows 的 x86_64。各个系统上运行的是同一批程序。

## 在哪里检查

每次改动都在 Linux（x86_64、aarch64）、macOS 和 Windows 上运行全部用例，并在每个系统上检查装好的安装包：一次运行、一个分支、清除。
在 x86_64 的 Linux 和 Windows 上还会建立一个系统并在里面工作，也会启动机器；在 Linux x86_64 上还会过一遍一天的工作，并从上一个版本升级再换回去。用的是 GitHub 的 Ubuntu 24.04、Windows Server 2025 和 macOS 15；其中的 macOS 启动不了机器，
机器的用例在一台真正的 Mac（macOS 15.5）上由人运行过。
用例也在不给命名空间的 Linux 上运行；在 Android 14、16 的模拟器（x86_64）上，应用里会过一遍一天的工作。还没有在真手机上试过。

## 宿主需要有什么

它的内核；不需要从它的包管理器装任何东西。在 Linux 上，运行由 user namespace 限制；系统的软件包、机器的内核和 `openhal-gpu` 来自
[xlings](https://github.com/openxlings/xlings) 或随 luban 一起安装。需要 git 的地方，用 PATH 上的那个 git。

## Linux 不给命名空间时

有的 Linux 不给程序命名空间：管理员还没有准备过的机器、容器、Android 上的应用。这时由 luban 的装载器自己给出名字：它启动运行里的程序，
程序按名字向内核要东西时由它来答。不需要管理员，分支就在项目原来的路径上，系统也可以建立、可以进去工作（x86_64 与 aarch64）。

名字不是边界。从 Linux 6.2 起，内核仍然能把一次运行限制在它的文件、程序和网络之内（Landlock 与 seccomp），`confined` 可以用。更早的内核
做不到：`confined` 会被拒绝，`luban show <运行>` 写明这次运行只凭约定。每启动一个程序比有命名空间时多 0.1 到 0.2 毫秒，构建最多慢 10 %。

在这里，一个目录和它里面的一切只能一起限制。环境要在可写的目录里藏起一部分，或让一部分只读时，运行会被拒绝，并写明是哪一部分；luban
自己认识的程序这时改在 `branch` 上运行，并说明原因。写进系统的内容，和写进项目以外目录的内容（`apart`），没法单独留在一边：系统里的
改动直接生效，那样的目录只能读。运行期间由人选出的文件可以用，选出的目录会被拒绝。能请管理员时，`luban setup` 补上这些。

## 一个目录只有一个名字时

macOS 不能让一个目录以别的名字出现。受限的运行由系统的沙箱限制：只有给它的文件、它自己的程序和它自己的网络，碰不到剪贴板、钥匙串，
也碰不到替人启动程序的系统服务。差别在名字上：

- 分支在另一个路径上；运行里的 `HOME`、`TMPDIR` 和 `XDG_` 变量写的是目录真正的位置；
- 你给运行的目录，在它的 `HOME` 下以链接出现，所以程序能在惯常的位置找到登录信息。如果其中一部分归 agent 自己（例如它的会话），在旁边新建的文件留在
  agent 自己的家目录里；
- 大多数程序也能按平常的名字找到 `~`、`/tmp` 和项目，由 luban 的一个库替它们回答。`/bin` 和 `/usr/bin` 里的程序不接受这个库，所以脚本
  的临时文件写到 `$TMPDIR`，不写 `/tmp`；
- `/tmp` 是这次运行自己的。本机 `/tmp` 里的东西，比如放在那里的项目，在 `/private/tmp`，这是它在 macOS 上的本名；
- 一个目录以两个名字给出时仍是一个目录：隐藏的部分按较严的算，能写的按能写的算。
- 系统判断证书的服务只在 `connect = "all"` 时可用，因为它会访问证书里写的任何地址。用它判断证书的程序（Go 写的都是）连不上 `connect` 里按名字列出的主机。

工具在这里同样来自 xlings 的包。`/usr/bin` 里的 `git`、`clang`、`python3` 和 `make` 只是去启动 Xcode 里的那一个；要让运行用到它，由人在环境里
给出：`files = [{ at = "/Applications/Xcode.app" }, { at = "/Library/Developer" }]`。Homebrew 所在的 `/opt` 由人自己装，不属于系统，同样要写明：
`files = [{ at = "/opt/homebrew" }]`。

## 由容器限制一次运行时

Windows 把受限的运行放进它自己的容器（AppContainer）：只有给它的文件、它自己的程序和它自己的网络，碰不到剪贴板，也碰不到外面的程序。只有人要求时
luban 才这样做（`--in confined`，或在环境里写明）：`git` 和 `node` 在里面看不了自己所在的各级目录，不是管理员的人用不了它们。agent 在 `branch`
上工作，luban 会说明原因。

- 给运行的每个文件，访问列表里会加上一项，结束后收回；一万个文件大约要一秒；
- 运行期间移进目录的文件，它读不了；这期间由人选出的文件和目录都能用；
- 除了它自己开的，它连不上这台计算机在 `127.0.0.1` 上的服务；
- 环境没有写明的窗口、声音和显卡，luban 不给它；为 Windows 做的程序仍然能在你的桌面上显示自己的窗口，这个容器不拦；
- 有盘符的卷里只要有一个没有访问列表（FAT、exFAT），就什么也限制不了：运行会被拒绝，并写明原因；
- 可写目录里的一部分藏不起来，与[没有命名空间的 Linux](#linux-不给命名空间时) 相同。

## 在 Android 应用里

应用可以像携带别的程序一样携带 luban：Android 14 及以后，x86_64 和 aarch64，映像与其他系统上的相同，不需要 root。

| 应用要提供的 | 放在哪里 |
|---|---|
| 装载器，改名为 `libokrun.so`；终端程序，改名为 `libopenhal-terminal.so`。两个都取自 Linux 安装包 | 应用的原生库目录，安装时解开：Android 只允许从那里启动文件 |
| luban 的映像，连同 `machine` 目录 | 应用自己的一个目录 |
| `HOME`，应用自己的一个目录 | `libokrun.so <映像目录>/luban.oke <参数>` 的环境变量 |
| `KAL_ETC`，里面有 `resolv.conf` 的目录；内容由应用按 Android 告诉它的网络写 | 同上 |

运行、分支、终端和系统都可以用。没有边界，没有自己的内核，也没有能留住全部程序的单元，`luban setup --check --json` 会逐项说明。
不是映像的程序由装载器启动，项目自己的文件也一样。

整台 Android 设备上应用的子进程超过 32 个时，系统会结束其中一些，命令以 137 结束。luban 自己约占六个。构建时并行数要小；项目打开了
mcpp 的 `bmi_schedule` 时，加上 `MCPP_BMI_SCHEDULE=off`。在 Android 14 模拟器的应用里，mcpp 用 `-j 3` 这样构建了它自己，最多 23 个子进程，用时
23 分钟。Android 14 及以后，也可以在开发者选项里打开“停用子进程限制”。

## 一次性设置

```bash
luban setup --check      # 这个系统允许 luban 做什么，其余的缺什么
luban setup              # 需要管理员准备的，对所有用户做一次；动手之前会问
luban setup --undo       # 收回那些准备，并清除 luban 为你保存的内容，都要先得到同意
```

Ubuntu 23.10 及以后，不许没有 AppArmor profile 的程序使用 user namespace。这项设置安装一个 profile，只允许 luban 的一个程序使用；对其他程序的限制不变。
建立系统不需要再准备别的；只有 2026.12.29.2 之前的 xlings 还要准备它自己的那一份，`luban setup` 会一并做。无人值守时用 `luban setup -y`。

## 出问题时

```bash
luban me                 # 你在这里是谁、什么在等你、最近发生了什么
luban show 12            # 一次运行：在做什么、在等什么；怎样结束的，为什么
luban show service/runs  # luban 的一个服务，以及它日志的末尾
luban status box --check # 一个系统：由什么组成，里面能不能运行程序
```

| 看到 | 含义 | 怎么办 |
|---|---|---|
| macOS 上的运行里出现 "Operation not permitted" | 程序用了没有给它的文件，或系统自带的程序用了 `/tmp` | 改用 `$TMPDIR`；或在环境里给出这个目录，`luban run --in <文件>` |
| 退出码 125 和一个列表 | 环境要求的东西，这个系统做不到 | 每一行写明是什么、怎样才行 |
| 退出码 2 和一个问题的编号 | 需要有人同意 | `luban may`、`luban allow <编号>` |
| 分支出现在另一个路径上 | 系统不能让一个目录以别的名字出现：macOS、Windows，以及还没有 `luban setup` 的 Linux | `luban setup --check` 会写明 |
| Windows 上，大项目建一个分支要几秒 | 分支是每个文件的一份副本，而这个系统建文件慢 | `luban tradeoff set xfs.spare on` |
| `luban show` 里的 "one that made itself a background service may have left the run" | 系统没有给 luban 控制组 | 不用处理：写出来，是为了不高估 `luban stop` 的效果 |
| 系统里的 `/etc/...` 被当成 `C:/Program Files/Git` 下的路径 | Windows 上的 Git Bash 会改写这样的参数 | 在命令前写 `MSYS_NO_PATHCONV=1`，或者用 PowerShell |
| "nobody answers" 和一个文件名 | luban 的服务没有启动 | 看那个文件的末尾；`luban services` |
