# 运行

[English](../10-runs.md) | **简体中文**

一次**运行**是一个程序，加上对它怎样运行的描述。`luban run` 启动一次运行：可以是镜像（`.oke`），也可以是系统自己的程序；可以是一条
命令，也可以是一个 agent。从这时起，luban 知道哪些程序属于它、用了多少、改了什么、怎样结束。Linux、macOS、Windows 上是同一套；某个
系统做不到的地方，`luban setup` 和那次运行自己会说明。

```bash
luban run -- make test             # 一条命令，作为一次运行
luban run --branch -- make test    # 在项目的一个分支上：项目保持原样
luban run omp                      # 一个 agent，它的环境里只有它需要的东西
luban ps                           # 正在运行什么、谁要求的、用了多少
luban diff 3 && luban take 3       # 运行 3 改了什么；把它并入项目
```

## 一次运行

| 状态 | |
|---|---|
| `preparing` | 正在准备它的环境，还没有启动任何程序 |
| `running`、`paused` | 有程序在运行；暂停时，它的程序都停在原处 |
| `stopping` | 已被要求结束，不再启动新的程序 |
| `ended` | 它的程序一个也不剩 |
| `lost` | 是否还有程序无从得知；它不会被当作已经结束 |

一次运行启动的每个程序都属于它，它的程序要求的运行也属于它：`luban ps` 把每个运行列在要求它的那个下面。`luban stop` 先要求结束，等待，
再结束剩下的，连同它下面的一切；`luban pause` 让它们都停在原处。程序结束后留下的东西作为这次运行继续，直到结束或被停止；系统不给
luban 保留它的办法时，它随程序一起结束，并会说明。

`luban run` 等待程序结束，并返回程序自己的状态；程序被结束时是 128 加信号的编号；什么都没有启动时是 125，在等 owner 一句话时是 2，文件无法启动时是 126，没有这个
程序时是 127。`--detach` 启动的运行自己继续，并有自己的终端：`luban attach <运行>` 接入，<kbd>Ctrl</kbd>+<kbd>\\</kbd> 离开；结束以后，`luban show <运行>` 里有它最后写在终端上的内容。运行写出的内容原样显示，只有会移动接入者窗口或改变其大小的序列除外。

用 `luban new` 建立的系统直接写名字，不用选项：`luban run box -- make` 在 `box` 里运行一条命令，`luban stop box` 关掉它（见
[环境](03-environments.md)）。程序与系统同名时，`luban run -- <名字>` 指程序。

## 在哪里运行

`--in` 指明环境。一开始就有三个：

| | 文件 | 其他 |
|---|---|---|
| `direct` | 项目本身 | 与任何程序一样 |
| `branch` | 项目的一个分支，在项目自己的路径上 | 与任何程序一样 |
| `confined` | 项目的一个分支 | 只有写明的东西 |

没有另外说明时，命令在 `direct` 里运行，agent 在 `branch` 上运行；luban 已知的那些 agent 在系统做得到时在 `confined` 里运行。
`--branch` 是 `--in branch` 的简写。`luban run --in 3 -- git status`
在运行 3 的程序旁边运行，用它的文件，并随它一起结束（状态 137）。`luban run --explain` 说明将运行什么、每一项由什么决定，并不运行。

项目是发出要求时所在的 git 工作区的顶层目录；没有 git 工作区时就是那个目录。

**confined** 的运行能找到下面这些，此外什么都没有：

- 项目，以及它的环境和它的程序写明的目录；
- 系统程序离不开的目录，以及使用者的工具，都只读；工具自己的存放处（`~/.cargo/registry`、`~/.npm` 等）可读，写入的内容随运行一起消失；
- 自己的 home、`/tmp` 和 `/var/tmp`；
- 写明的主机，经过它自己回环地址上的代理（`HTTPS_PROXY` 等变量指明在哪里）；不使用代理的程序什么都连不到；
- 通向 luban 的一条路，它的程序因此能要求自己的运行。

看起来像密钥的变量不会传入，除非写明；没有传入时会说明。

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
variables = ["DEPLOY_TOKEN"]                   # 看起来像密钥，仍然传入
copies    = ["~/.npmrc"]                       # 自己的 home 开始时有的文件
base      = "host"                             # `none`：没有系统的目录，只有 `tools`

[bounds]
memory = "8G"
time   = "2h"
```

`luban run --in <名字> --explain -- true` 显示一份定义的结果。定义里的全部错误一次说完，每个都带行号。超过 64 KB 的定义或描述，以及超过 1000 项的列表（程序的参数也算），都不接受。

交给 `--in` 的文件不能顶用别的环境的名字：与某个预设同名，或与 `~/.luban/environments/` 里内容不同的文件同名，都会被拒绝。在这样的环境里
启动运行的问题会写明定义是提问者自己写的，以及它比所依照的预设多给了什么。

### 另一个内核

在 `[has]` 下写 `kernel = "linux"`，这次运行就有一个自己的 Linux：一台机器，环境里的各个目录共享给它。运行看到的、改动的和返回的都不变；
它与这个系统之间隔着第二个内核，而运行这台机器的程序即使出错，也只碰得到那些目录。内核是一个包：`xlings install linux-kernel-virt`，
其余随 luban 一起安装。`[bounds]` 没有写时，机器有 2 GB 内存、最多 4 个处理器；第一个程序大约在半秒后启动。机器随这个程序结束，目前还
不能从里面要求新的运行。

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

### 其他系统的程序

`luban run app.exe` 启动为另一个系统写的程序，和启动别的程序一样：经过在这里能运行它的东西。用哪一个由文件决定；运行仍是那个程序的，
有它的编号、文件和状态。`luban run --explain app.exe` 和 `luban show <运行>` 写出经过了什么；没有合适的时，说明需要什么。

| 写给谁的程序 | 在 Linux 上 | 在 macOS 上 | 在 Windows 上 |
|---|---|---|---|
| openkal（`.oke`） | 加载器 | 加载器 | 加载器 |
| Linux | 系统自己；x86_64 上，另一种处理器的由 `qemu` | 还没有 | 还没有 |
| Windows | `wine`（x86_64） | 还没有 | 系统自己 |

`~/.luban/runners/<名字>.toml` 写明自己的一个：

```toml
runs    = ["windows-x86_64"]    # 它启动的格式
on      = "linux-x86_64"        # 它自己的格式
program = "wine"                # 像任何程序那样查找；写 `kernel = "linux"` 则是一台机器
package = "xim:wine"            # 找不到时，说明缺的是哪个包
```

## 它改了什么

分支上的运行从项目当时的样子开始，包括没有提交的改动；项目保持原样。运行结束后，它的改动等待一句话：

- `luban diff <运行>` 显示改动：先是提交，再是文件。
- `luban take <运行>` 把改动并入项目：提交由 git 自己合并，其余逐个文件合并，并与这里同时发生的改动合到一起。合不到一起的，在写入任何
  东西之前就说明；`--mine` 和 `--theirs` 决定取哪一边。git 忽略的文件不带来，除非写 `--ignored`，它们随分支一起消失，取回之前会说明；一次运行只改动了这类文件时，什么也不取回。`.git` 本身从不复制，所以运行里的钩子
  和设置不会过来。
- `luban drop <运行>` 丢弃改动。

并入中途被结束时，再执行一次就会完成。

### 密钥

运行拿到的是项目文件的原样，包括带密钥的 `.env`：构建、打包、调用服务往往需要真实内容。启动 agent 的一方说明哪些文件里的密钥
不给它看：

```bash
luban run --agent --hide-secrets-in .env --hide-secrets-in deploy omp
```

这些文件在分支里，每个密钥的位置上是一个标记，例如 `<secret:openai:3f9a>`。程序读到的是标记，用不了这把密钥；项目自己的文件不动。
在描述里写作 `hide_secrets_in = [".env"]`。在写明的文件里，`password` 这类名字后面的值一律当作密钥，不论它多么普通；它在这个
文件里别处再出现，也一样隐去。

- 改动过的部分并回时，标记处换回原来的密钥；没有动过的部分不算改动。
- 取回从不删除这样的文件：运行没有看到里面有什么。少了哪些密钥会说明。
- 被带到别的文件里的标记按标记原样并入，`luban take` 会说明；打包文件里有标记时也会说明。
- 提交的文件或说明里带着标记的不取回，除非写 `--marks`：否则项目的历史里会用标记代替密钥。每个提交都算，下一个提交又把标记去掉的
  也算。
- 它再要求的运行，对同一批密钥拿到的也是标记，不论它在这期间把周围的文字改成了什么。
- 启动时说明哪些文件里有标记，哪些里没有找到密钥。
- git 里已有的密钥按原样给出，并说明：每个克隆里都有它。之后才写进去、没有提交的，照样隐去。
- `.git` 按原样给出。交给过 `git add` 或 `git stash`、却不在任何提交里的密钥，在那里读得到；启动时会说明。
- 写的是一个链接，或者路径经过一个链接时，隐去的是它最终指向的文件里的密钥；指到项目外面的会说明。

luban 自己写下或显示的内容（日志、问题、事件、记忆、会话）从不包含它认识的密钥。`~/.luban/secrets.toml` 可以补充它认识的：
`names = ["licence"]` 是值前面的词。

## Agent

`--agent` 表示这个程序替自己行动：一个新的 agent，以程序命名。`--as <名字>` 表示它就是那个名字的 agent。agent 和人用同一个命令
要求运行；每个都是它自己运行之下的一次运行，从 agent 看到的文件开始，改动由 agent 收进自己的分支。

任何运行都不会比要求它的那一个多：文件、主机、变量、内存、时间都一样。超出的会被拒绝，并说明怎样才行。有名字的 agent、照看
系统的那个 agent，以及谁能做什么，见 [agent](11-agents.md)。

## 这个系统

`luban setup` 说明系统让 luban 做到哪些；需要管理员时，由管理员准备一次。

| | Linux | macOS | Windows |
|---|---|---|---|
| 分支出现在项目自己的路径上 | 限制用户命名空间的系统上，在 `luban setup` 之后 | 在另一个路径上 | 在另一个路径上 |
| `confined` | 同上 | 人写明要它时拒绝；agent 在 `branch` 上运行，admin 用 `direct` | 与 macOS 相同 |
| 另一个内核 | x86_64 上有 `/dev/kvm` 时 | 还没有 | 还没有 |
| 程序离不开它的运行 | 服务管理器给出单元时 | 后台服务可能离开，`luban ps` 会标明 | 是 |

## luban 自己的服务

命令背后是几个小程序：总线、运行的管理者、文件的版本、网络、agent。它们在需要时启动，没有人要时结束，所以不需要去启动或停止什么。失败的会
重新启动，其间正在运行的程序照常继续。

```bash
luban services                     # 哪些在运行
luban show service/runs            # 其中一个在做什么、应答要多久，以及它日志的末尾
luban services restart runs        # 换一个新的
```

## 文件

全部在 `~/.luban` 或 `$LUBAN_HOME` 之下：`environments/`、`programs/`、`runners/`、`agents/`、`may.toml`、`secrets.toml`；`runs/<编号>/` 是每次运行的描述和结束；
`versions/` 是分支所依据的历史；`secrets.key` 是生成标记所用的密钥；`journal.ndjson` 记录谁要求了什么；`log/` 是 luban 的服务写出的内容。它的私密程度与使用者的 home 目录相同。
