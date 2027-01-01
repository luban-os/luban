# 环境

[English](../03-environments.md) | **简体中文**

环境说明一次运行看到什么、能碰到什么、改动怎样处理。它是数据：同一个文件在每个系统上说的是同一件事，`luban run --explain` 显示它的结果。一开始就有三个：
`direct`、`branch`、`confined`（见[运行](10-runs.md#在哪里运行)）；`luban new` 建立的每个系统按它的名字也是一个；其他的，都是你写的一个文件。

## 自己定义环境

`~/.luban/environments/<名字>.toml`，或者交给 `--in` 的一个文件：

```toml
like = "confined"                              # direct、branch 或 confined；不写时是 confined

[has]
files     = [{ at = "~/notes" },               # 可读；写 `write = true` 才可写
             { at = "~/data", apart = true },  # 可写，写入的内容随运行一起消失
             { at = "project", hide = ["keys"], read_only = ["docs"] }]
connect   = ["packages", "api.example.org"]    # 主机、`models`、`packages`，或 "all"
tools     = ["xim:git", "xim:gcc@16.1.0"]      # xlings 已安装的包，在 PATH 的最前面
devices   = ["gpu", "audio"]                   # 能用这台计算机的哪些设备（见下文）
windows   = true                               # 程序的窗口显示在这个桌面上；"virtual"：只有启动这次运行的一方看得到
variables = ["DEPLOY_TOKEN"]                   # 看起来像密钥，仍然传入
copies    = ["~/.npmrc"]                       # 自己的 home 开始时有的文件
base      = "host"                             # `none`：没有本机系统的目录，只有 `tools`；或者一个系统的名字
proxy     = "http://127.0.0.1:8080"            # 通向那些主机的唯一途径

[bounds]
memory  = "8G"
time    = "2h"
outside = true                                # 它的程序读的是别人写的内容：更多的事要先问（11，may.toml）
```

`hide` 和 `read_only` 写的是项目里的名字：只有一段的（`keys`、`*.pem`）不论在哪一层都算，有几段的（`docs/api`）从项目顶层算起；一段里
`*` 代表任意个字符，`?` 代表一个。藏起来的不在运行的分支里，不论运行做了什么、提交了什么，它都留在项目里；git 已经提交过的那部分在仓库里，
运行拿得到仓库，启动时会说明。只读的，运行改了也不取回；其中已有的目录由系统挡住写入。运行再要求的运行，同样没有这些部分。别的目录里不能藏东西，
可以用一个自己的目录盖住其中的一个：`{ at = "~/notes/private", from = "own:nothing" }`。

项目的仓库可以在别处，worktree 和子模块就是这样。只给列明的东西的运行，在那个仓库自己写明"这个项目是我的工作目录"时才拿得到它。只有项目这样说时，
什么也不启动：项目可能是任何人写的。拒绝时会给出一条 git 命令，用它让那个仓库自己写明。

`luban run --in <名字> --explain -- true` 显示一份定义的结果。定义里的全部错误一次说完，每个都带行号。超过 64 KB 的定义或描述，以及超过 1000 项的列表（程序的参数也算），都不接受；一次运行最多有 60 个目录。

交给 `--in` 的文件不能顶用别的环境的名字：与某个预设同名，或与 `~/.luban/environments/` 里内容不同的文件同名，都会被拒绝。在这样的环境里
启动运行的问题会写明定义是提问者自己写的，以及它比所依照的预设多给了什么。

### 系统

`luban new` 建立的系统（见[系统](12-systems.md)）就是一个环境，名字即它的名字：

```bash
luban enter box                    # 它的 shell
luban run box -- make              # 在那里运行一条命令，等于 luban run --in box -- make
luban run box --temp -- ./try-it   # 写入的内容随运行一起消失
luban stop box                     # 结束在它里面的每次运行
```

运行看到的就是这个系统自己的程序看到的：它的 `/`、它的用户、当前那一代的软件包。本机的东西只有两样：发出要求时所在的项目，在项目自己的路径上；以及网络。
本机的其他文件和别的系统都不在那里。

- **写在那里的会留下**：离开时是什么样，下次还是什么样。项目就是本机上的这一个（`--branch`：它的一个分支）。用 `--temp` 时，两者都随运行消失。
- **进去的人在那里有身份**：是系统里编号相同的用户。没有这样的用户时，在它的 `/etc/passwd` 里写入一个 `user`，并建好 home；本机上的用户名不会带进去。
  无论在那里是谁，系统里的文件都是你的。
- **项目的路径上系统已经有自己的东西时**，或者没有项目时，运行从那个 home 开始；前一种情况会说明。
- **`/tmp`、`/var/tmp`、`/run` 和进程是这次运行自己的。** 要让别的程序也看到，就在它旁边启动：`luban run --in 12 -- …`。
- **软件包在里面装**：`xlings install jq`。存放软件包的地方在那里只读，由本机的 xlings 只为这个系统安装，装好的程序马上就能找到；换了版本的，从下一次运行起生效。
  agent 要先得到 owner 同意（`system.change`）。改动随运行消失的（`--temp`）不能装：装上的包会留下来。

自己定义的环境用 `base` 铺在一个系统上：

```toml
# ~/.luban/environments/try.toml
like = "confined"
[has]
base    = "box"
connect = ["packages"]
```

这时 `box` 是每次这样的运行开始时的样子：写入系统的内容随运行消失，除非 `[keeps]` 写明 `changes = "keep"`。工具是那个系统已有的；`tools` 和 `copies` 在这里没有
意义，会被拒绝。

名字与系统相同的那个环境 `environments/box.toml`，决定 `luban enter box` 和 `luban run box` 是怎样的；`luban config box` 显示它，`--write` 写出它的开头
（[系统](12-systems.md)）。以前为系统定下过策略、`mode = machine` 或 `persist` 的，在有这个文件之前，里面什么也不启动。

### 运行里的服务

写明了主机、或一个主机也没有的运行，有自己的网络：在里面监听的端口只有它自己的程序连得到，桌面上的浏览器连不到。`connect = "all"` 时用的是这台计算机的网络，
端口也是这台计算机的，`direct` 和 `branch` 就是这样；有[自己的内核](#另一个内核)时除外。要从外面访问的服务在这几种环境里启动：`luban run --branch -- npm run dev`。

### 唯一的出口

在 `[has]` 下写 `proxy = "socks5h://127.0.0.1:1080"`，就指定了运行连到主机的唯一途径：每个连接都经过这个代理，与 `connect` 一样走运行自己的回环地址，此外没有
别的网络。旁边的 `connect` 说明可以连哪些主机，不写就是全部。也认得 `http://` 和 `socks5://`。它再要求的运行用同一个代理，不能换别的；外面的运行只写明了主机而没有代理时，
里面的也不能写代理，因为代理本身就是一个地址。

### 外面的计算机

受限的运行也可以使用启动它的那台计算机（**host**）的一部分，由你在外面启动时决定，里面改不了。

```bash
luban host                         # 这里允许哪些，由哪个文件决定
luban host -- git push             # 在 host 上执行，用这里的终端和输入，退出状态也在这里
luban host open https://example.org    # 用 host 的程序打开链接，或打开一个文件来查看
luban host port 5432               # host 的 5432 端口接到这次运行的 127.0.0.1:5432，Ctrl-C 结束
luban host copy "一段文字"          # 放进 host 的剪贴板；`luban host paste` 读出来
```

```toml
[has]
host = "common"                    # none、ask、common 或 all；不写就是 ask

[has.host_may]                     # 五项里要单独改的
run   = ["git", "code"]            # 只允许这些命令；写 "yes" 或 "*" 是任何命令
ports = ["5432"]
```

| | 含义 | `none` | `ask` | `common` | `all` |
|---|---|---|---|---|---|
| `notify` | 向你发通知 | 否 | 是 | 是 | 是 |
| `open` | 用 host 的程序打开链接或文件 | 否 | 问 | 是 | 是 |
| `clipboard` | 读写 host 的剪贴板 | 否 | 问 | 问 | 是 |
| `ports` | 连接 host 的本机端口 | 否 | 问 | 问 | 是 |
| `run` | 在 host 上执行命令 | 否 | 问 | 问 | 是 |

- **问**：第一次提出一个[问题](11-agents.md#能做什么)，准许以后，同一类在这次运行结束前都有效；用 `luban allow 4 --always` 准许，就对同一位请求者以后的运行都有效。
  **是**：谁也不问，agent 请求时也一样。列了清单，清单以外的直接拒绝，不再问。
- 只对一次运行：`luban run --in confined --host=none -- make`，`luban enter box --host=common`。项目里的文件不能写这一项，因为运行里的程序改得了那个文件。
  运行里再开的运行，不会比外层的多。
- 命令以你的身份执行，目录是这次运行所在目录在 host 上的位置；运行用的是项目的分支时，命令操作的是项目本身。它是并列的另一次运行，`luban ps` 看得到，
  提出它的那次运行结束，它就结束。
- 打开不等于执行。能打开的有 `http`、`https`、`mailto` 链接，目录，以及按扩展名看是用来查看的文件；其他的用 `luban host -- <程序> <文件>` 指明由哪个程序打开。
- 写 `none` 时，host 的端口也连不到。系统本来用 host 的网络，这时改用自己的，其中的程序经 luban 设置的代理访问外面的主机。

**能执行任何命令，就等于没有限制。** 一条命令就能改掉这里的设置和 luban 保存的数据；`git`、`docker` 和编辑器也能替别人执行别的程序。所以 `run` 写 `yes`，
或者清单里有这几样，只适合你本来就愿意直接运行的程序。agent 的环境一开始两样都没有，要由你写上。

### 窗口

`windows = true` 让这次运行的程序能在这个桌面上有窗口，除此之外得不到桌面的任何东西。只能用所给内容的程序看不到别人的窗口，按不到别人的按钮，也读不到人在
别处输入的文字；标题里写着它在哪个环境，例如 `[tool] A letter`。人粘贴时它才得到剪贴板，它往剪贴板放内容也要有人的操作。人为它选中的文件，不论环境怎样写
`files`，都由这个选择给它。窗口由 [opensal](https://github.com/openlifa/opensal) 规定，由 [osal](https://github.com/luban-os/osal) 实现：
程序按它编写，在每个系统上运行。为 X11 或 Wayland 编写的程序不会因此得到窗口。

`windows = "virtual"` 给出同样的窗口，但在内存里。只有启动这次运行的一方能看到它们，用的是 `luban windows`：agent 或测试可以这样试用一个程序，人的屏幕上什么
也不出现，也不占用人的键盘（见[运行](10-runs.md#没有人看见的窗口)）。

### 设备

| `devices` | 这次运行能用 |
|---|---|
| `gpu` | 显卡 |
| `display`、`input` | 一块屏幕（在这里是一个窗口），以及在它上面使用的键盘、指针、触摸和笔：用于自己画整块屏幕的程序，例如桌面 |
| `gamepad` | 手柄 |
| `audio` | 播放声音 |
| `microphone` | 录音 |
| `codec` | 视频的编码和解码，有硬件时由显卡或 Mac 的硬件完成：HEVC；VP9 在每个系统上都有，由程序完成 |

环境写了哪个，运行才有哪个。程序按 [openhal](https://github.com/openlifa/openhal) 的方式找到设备，即 `OPENHAL_GPU`、`OPENHAL_DISPLAY`、`OPENHAL_AUDIO`、`OPENHAL_CODEC`，
得到的不是驱动本身：驱动在 [ohal](https://github.com/luban-os/ohal) 的提供者那里，它在运行之外，只为这一个程序启动，随它结束。提供者随 luban 一起安装；
缺了某个时什么也不启动，并说明原因。`direct`、`branch` 这类环境里，设备与系统上的每个程序所有的相同。

#### 显卡

`devices = ["gpu"]` 让这次运行能用这个系统的显卡。它的程序看不到系统驱动的文件，也不需要：[mvulkan](https://github.com/luban-os/mvulkan) 就是经它工作的
Vulkan，在 ok 镜像里和在本机程序里都一样。显存和提供者占用的内存不计入 `[bounds]`。

#### 你的另一台电脑上的设备

设备名后面写 `@` 和[你的一个节点](13-others.md#在一台上使用另一台的设备)的名字，用的就是那台电脑的：`devices = ["audio@study"]`。声音在 `study` 放出，
`microphone@study` 在那里录音，`display@study` 加 `input@study` 是那里的一个窗口，以及在它里面打的字和指针。程序找到它的方式与本机的设备一样。
放音和录音必须来自同一台电脑，屏幕、输入和手柄也是。显卡在它所在的地方使用：把运行放到那里去（`luban at study run`）。

#### 在自己的 Linux 里

自己有一个 Linux 的运行（见下一节）得到的是机器的设备。屏幕在这里是一个窗口，在里面是一台显示器，有 `/dev/dri` 和 `/dev/input`，Linux 的桌面可以在上面运行；
声音是一块声卡，内核从 `6.12.112-r4` 起支持。显卡是 `virtio-gpu`：里面的程序用 Mesa 为它写的 Vulkan 驱动，由这个系统安装（Debian 和 Ubuntu 的
`mesa-vulkan-drivers`）；内存页大于 4 KiB 的系统（例如 Apple 处理器上的）不给它显卡。`windows`、`gamepad` 和 `codec` 在那里没有。给不了的，在启动任何东西之前说明。

### 另一个内核

在 `[has]` 下写 `kernel = "linux"`，这次运行就有一个自己的 Linux：一台机器，环境里的各个目录共享给它。运行看到的、改动的和返回的都不变；
它与这个系统之间隔着第二个内核，而运行这台机器的程序即使出错，也只碰得到那些目录。内核是一个包：`xlings install linux-kernel-virt`，
其余随 luban 一起安装。`[bounds]` 没有写时，机器有 2 GB 内存、最多 4 个处理器；第一个程序在 Linux（KVM）上约 0.6 秒后启动，在 Windows 上约两秒，在 Mac 上约半秒。机器随这个程序结束，目前还
不能从里面要求新的运行。

它有一张网卡，里面的程序照平常那样连接，`ssh`、`git` 也一样。每个连接都带着主机名来到 luban；环境点名了那个主机，或者写了 `connect = "all"`，就由
luban 在这边连上；没有点名的主机被拒绝，并记录下来。数字地址也是一个主机：`"all"` 包括它，列表里写了才算点名。这台计算机自己只有点名才到得了：
`connect = ["127.0.0.1"]` 指在这里监听的程序，机器里的地址是 `10.0.2.2`。别的数据包没有：`ping` 没有回答，除了查询名字没有 UDP 出去，能连进来的只有与它[在同一个 link 上](#在同一个网络里的机器)的机器。

旁边写 `base = "box"` 时，系统 `box` 就是这台机器的根：它的程序、用户和文件，跑在自己的内核上。内存里的内容（包括 `/tmp` 和 `/run`）随机器消失；
系统的软件包，从在本机内核上的一次运行里改。需要 root 的，在 `[has]` 下写 `user = "root"`：程序在这台机器里是 root；文件仍归本人，只读的仍只读。

机器的时钟就是这台计算机的。在 `[has]` 下写 `clock = "+40d"`，它快四十天；写 `"-90m"`，慢九十分钟。这样，过些天才发生的事现在就能看到：
证书过期，或一个月没有用过的程序怎样表现。里面的 Linux 与这个时钟不一致时，例如这台计算机睡眠之后，十秒内调整回来。那里和[系统](12-systems.md)里的时区就是这台计算机的，除非系统自己
写了一个（`/etc/localtime`）。

在 macOS 和 Windows 上，同一份定义给出同一个 Linux。这个系统的程序在那里用不了，所以它们和它们所在的目录都不在里面；`/bin` 和 `/usr/bin`
里是那个 Linux 自己的 shell 和常用工具（busybox），还有一个 `luban`。它运行镜像（`.oke`）和 Linux 程序；遇到给 macOS 或 Windows 的程序，会说明
那是给哪个系统的。更多的程序来自软件包，装在[自己的磁盘](#有自己磁盘的-linux)上。你的变量里，不指向这个系统路径的会传进去，环境写明的也会。以盘符开头的路径在里面位于 `/mnt` 之下：`C:/work` 就是 `/mnt/c/work`。

### 有自己磁盘的 Linux

在 `kernel = "linux"` 旁边写 `disk = true`，这个 Linux 就有自己的文件，并且一直留着：一块磁盘，在这个系统上是一个文件
`~/.luban/disks/<名字>.qcow2`，最多能放 1 TB，实际占用的是写进去的那些。

```toml
# ~/.luban/environments/lab.toml
[has]
kernel  = "linux"
disk    = true
connect = "all"
[bounds]
memory = "8G"          # 不写时是这台计算机的一半，最多这么多
```

```bash
luban run --in lab -- sh       # 启动它；已经在运行时就加入，在旁边启动
luban stop lab                 # 写入的内容都到磁盘上以后，结束它
```

在里面工作的所有程序共用一台机器；最后一个程序结束一分钟后，机器结束。`luban ps` 把它列为一次运行。它的文件不是这个系统的：`files`、`tools`、
`copies`、`base` 不能和它一起写。程序从哪个项目启动，那个项目就在运行期间给它，位置是 `/given/<项目名>`，在那里写入就是写入这里的项目。第一个程序
启动之前，磁盘准备一次：常用的小工具、证书和 xlings，从网上取得。用户在里面有自己的目录 `/home/user`，也有自己的 luban：`luban run --in lab --
luban ps`。同一时间只有一台机器能用这块磁盘；被强行结束的机器留下的磁盘仍然可用，和断电的计算机一样。没有程序在里面时删除这个文件，就是从头开始。

在 macOS 和 Windows 上，`luban new` 的系统就在这样一个 Linux 里，名字是 `linux`（[系统](12-systems.md#这个系统不是-linux-时)）。

### 在同一个网络里的机器

在 `[has]` 下写 `link = "home"`，或者用 `luban run --link home`，机器就在名为 `home` 的 link 上：与那里的其他机器同在一个网络里。凡是 luban 能创建
机器的系统都可以，不需要管理员权限。

```bash
luban run --in lab --link home:server -- serve 8080     # 它在那里叫 server
luban run --in try --link home -- curl http://server:8080
luban link                                              # 有哪些 link，谁在上面，地址是什么
luban link move 12 cafe                                 # 把运行 12 带到另一个 link；写 none 就是拔掉网线
```

机器用名字或地址找到彼此；没有写名字时，名字是环境的名字。它的每个端口都连得到；1024 以下的端口在里面要 root 才能监听，与任何 Linux 一样。数据报可以发给
同一个 link 上的一台，也可以发给全部（`255.255.255.255`）。外面的主机仍然按 `connect` 写的来，与在不在 link 上无关。机器在里面看到的地址是
`10.0.2.15`；别的机器看到的是它在 link 上的地址，换了 link 就换地址。

link 是什么样子，写在 `~/.luban/links.toml` 里；没有写的，就是一个单独的网络。

```toml
[home]
behind  = "city"       # 它的路由器在那个 link 上：从这里能出去，外面的进不来
delay   = 20           # 经过它的都要多花的毫秒数
forgets = "5m"         # 路由器忘记这么久没有数据经过的连接
[cafe]
behind  = "city"
apart   = true         # 上面的机器互相看不见，像公共网络的客人
range   = "192.168.1"  # 它的地址段；不写时由 luban 给出
```

被带走的机器得到另一个地址；它原来打开的连接从此没有声音，两端都不会收到通知。于是，给多台计算机用的程序可以在一台上试：它怎样找到别的计算机，其中一台
被带到别处或者断电时它怎样做，路由器后面的计算机做不到什么。luban 的 `tests/nets` 就这样检验 luban 自己。

## 程序需要什么

`~/.luban/programs/<名字>.toml` 写明每次运行这个名字的程序时成立的事；`--from <文件>` 只对一次运行写明同样的事。命令行最先，其次是文件，
然后是程序自己的，最后是 luban 已知的（`omp`、`codex`、`gemini`、`opencode`、`claude`）；需要的东西累加。

```toml
in     = "confined"
agent  = true
memory = "16G"

[needs]
files   = [{ at = "~/.config/tool", write = true }]
connect = ["models"]
```

`own_sandbox = ["--no-sandbox"]` 写出用哪几个参数关掉这个程序自带的沙箱。在 macOS、Windows，以及程序得不到命名空间的 Linux 上，
`confined` 的运行里不能再建一层沙箱：luban 带上这几个参数启动它，并说明这一点。它执行的命令受这次运行的约束，也读得到给了它的东西，
包括它的登录信息。luban 已知 `codex` 的参数；其他 agent 的沙箱默认是关的。

`sessions = "~/.tool/sessions"` 写明 agent 程序把会话记在哪里，`resume = ["--resume", "${session}"]` 写明用哪几个参数接着某个会话做，
不论这个会话放在哪里：这样的运行可以[搬到另一台设备上继续](13-others.md#把运行搬到另一台设备上继续)。

给了可写的目录，写进去的东西以后谁读都算数。agent 程序得到的是它登录和设置所在的目录（`~/.omp`）：它放进去的东西，包括扩展，下次启动这个程序时
还在，不经 luban 启动时也一样。

### 其他系统的程序

`luban run app.exe` 启动为另一个系统写的程序，和启动别的程序一样：经过在这里能运行它的东西。用哪一个由文件决定；运行仍是那个程序的，
有它的编号、文件和状态。`luban run --explain app.exe` 和 `luban show <运行>` 写出经过了什么；没有合适的时，说明需要什么。

| 写给谁的程序 | 在 Linux 上 | 在 macOS 上 | 在 Windows 上 |
|---|---|---|---|
| openkal（`.oke`） | 加载器 | 加载器 | 加载器 |
| Linux | 系统自己；x86_64 上，另一种处理器的由 `qemu` | 运行自己的 Linux（与本机同一种处理器） | 运行自己的 Linux（与本机同一种处理器） |
| Windows | `wine`（x86_64） | 还没有 | 系统自己 |

`~/.luban/runners/<名字>.toml` 写明自己的一个：

```toml
runs    = ["windows-x86_64"]    # 它启动的格式
on      = "linux-x86_64"        # 它自己的格式
program = "wine"                # 像任何程序那样查找；写 `kernel = "linux"` 则是一台机器
package = "xim:wine"            # 找不到时，说明缺的是哪个包
```

