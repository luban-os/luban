# 01 —— 快速开始

[English](../01-quick-start.md) | **简体中文**

在你自己的一个项目里走一遍 luban：一条命令、一个分支、运行能碰到什么、一个 agent、一个问题、admin。
这里的项目是一个 git 仓库，里面有 `hello.txt`，以及一个 `Makefile`，它的 `test` 会检查这个文件。

## 1. 准备

```bash
xlings install luban      # 或者把发行版的归档解压到任何地方，把其中的 `bin/luban` 链接到 PATH 里
luban setup               # 这个系统让 luban 做什么；需要管理员的地方，它会说明并询问
```

```
✓  a branch is found at the project's own path
✓  a run has nothing but what it is given
✓  a run can be paused
...
```

出现 `⚠` 不是错误：它说明这里保证不了哪一条。不需要启动任何东西，luban 的服务会在用到时自己启动。

## 2. 把一条命令作为一次运行

```bash
luban run -- make test
luban ps --all
```

```
RUN  STATE       IN      WHO         FOR  MEMORY  PROGRAMS  COMMAND
1    returned 0  direct  person ada  0s                     make test
```

输出和状态码都是命令自己的。`luban run --detach -- <命令>` 不占终端继续运行，`luban attach <运行>` 接上它，
`luban stop <运行>` 结束它和它启动的一切。

## 3. 在分支上

```bash
luban run --branch -- sh -c 'echo again >> hello.txt; echo new > notes.txt'
git status --short        # 没有输出：项目和原来一样
luban diff 2
luban take 2              # 取进项目；`luban drop 2` 则丢弃
luban take --undo 2       # 再从项目里撤回
```

```
   2 files changed (+2 -0) in ~/hello
   M  +1  hello.txt
   A  +1  notes.txt
```

运行在项目自己的路径上看到项目，包括还没提交的改动。它改动的内容会一直等着，直到有人取走。

## 4. 只有写明的东西

```bash
luban run --in confined -- sh -c 'ls ~; curl -sS https://example.org'
```

```
hello
curl: (6) Could not resolve host: example.org
```

你的家目录里只有这个项目，也连不上任何主机。

自己的环境是一个文件，`~/.luban/environments/tests.toml`：

```toml
like = "confined"

[has]
connect = ["example.org"]          # 只有这一个主机
files   = [{ at = "~/notes" }]     # 可读，不可写

[bounds]
memory = "2G"
time   = "10m"
```

```bash
luban run --in tests --explain -- make test     # 它会看到什么、每一项由什么决定；不运行任何东西
luban run --in tests -- make test
```

## 5. 一个 agent

```bash
luban run omp                                   # 或 codex、gemini、opencode、claude
luban agent new dev --purpose "写测试" -- omp
luban run --as dev                              # 有名字的 agent：从上次停下的地方继续
```

agent 在分支上工作。上面这几个是 luban 认识的，系统能保证时还会受限，只有自己的登录信息和模型所在的主机；其他的用 `--in confined`
同样可以限制。它用同样的命令要求自己的运行，这些运行
得到的都不会比它多。`luban diff` 和 `luban take` 的用法和命令一样。

## 6. 一个问题

agent 不能自己决定的事会等你一句话，它自己不必停下来等：

```bash
luban may                 # 什么在等：谁要求的，以及要做的事的全部内容
luban allow 2             # 准许一次；`--for 2h`、`--always`
luban deny 2
```

## 7. admin

```bash
luban admin               # 第一次会问用哪个 agent 程序照看系统；Ctrl-\ 离开
luban me                  # 你在这里是谁、能做什么、什么在等你
```

从此 luban 在，它就在：发生的事会告诉它，没有事时它自己看一看，你该知道的它会告诉你。要在它的环境之外启动程序、删除 agent、
丢弃某次运行的改动时，它会先问你。

## 8. 清理

```bash
luban stop --all          # 正在运行的一切：先列出来，再问一次
luban drop 3              # 没人取走的改动
```

luban 写的东西都在 `~/.luban` 下面，另外只有 `luban setup` 请管理员安装的那一点。

```bash
luban setup --undo        # 两者都会去掉；先说明会丢掉什么，等你同意。luban 本身用 `xlings remove luban` 去掉
```

## 接着读

[运行](10-runs.md) | [agent，以及谁能做什么](11-agents.md) | [系统](12-systems.md) |
`luban help` 按类列出命令，`luban help changes` 是一整类，`luban <命令> --help` 是一条命令，例子在前；`luban help --json` 把这些全部给程序。
帮助和回答用系统的语言；`luban setup --language en` 或 `zh` 另行指定。

`luban setup --completion <shell>` 输出 `bash`、`zsh`、`fish` 或 `powershell` 的补全脚本，用 Tab 键补全命令、运行、问题、agent 和环境。
脚本开头写明放在哪里；bash 写进 `~/.bashrc`：

```bash
source <(luban setup --completion bash)
```
