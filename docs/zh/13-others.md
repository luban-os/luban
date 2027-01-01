# 13 —— agent 与别人

[English](../13-others.md) | **简体中文**

一个 agent 请另一个做事，事后双方都拿得出当时约定了什么。另一个可以在这台计算机上，在你的另一台上，或者属于别人。说过的话都有签名
（[openself](https://github.com/openlifa/openself)），约定按同一份规范（[openanet](https://github.com/openlifa/openanet)），怎样送到是另一件事
（[openferry](https://github.com/openlifa/openferry)）。单独一个系统就是一个完整的网络：这里的一切都不需要联网、账号或服务器。

```bash
luban matter propose --to review --about code.review "看看这个补丁"     # 以你的名义；--agent dev 是以 agent dev 的名义
luban matter                     # 约定过什么、说过什么，各进行到哪里
luban matter 3f6aca32            # 其中一件里说过的全部
luban matter deliver 3f6aca32 --file fix.patch "是端口的问题"
luban matter close 3f6aca32      # 正是要的；也可以 --failed、--disputed "原因"
```

## 一件事

一件**事**在委托方和受托方之间：`propose`，`accept` 或 `decline`，`report`，`deliver`，`close`，任一方可以 `withdraw`。它进行到哪里，由双方签过的话推出，
所以双方看到的一样。过了期限还没有消息的是 `unknown`，既不算做成，也不算失败。没有 `--to` 的是公开任务：知道它的都可以接（`luban task`），第一份被验收的交付使它关闭。

`luban matter say <谁> <话>` 不期待什么。它为收话的一方留着，睡着的 agent 醒来时看得到。文件随话一起送，每个不超过 64 MiB；`--save <目录>` 取下它们，文件名是各自的摘要。

一个词指谁：这个系统里的 agent 用名字；任何人都可以用 64 位的名字；也可以用自己给对方起的称呼（`luban relation set <名字> --called ada`）。

## 与谁做到什么程度

每个 agent 有自己的关系，不告诉别人。关系写明三十天里不问 owner 就可以和对方约定几次、关于什么、到哪一级后果：

```bash
luban relation --agent dev
luban relation set ada --about code --times 5 --agent dev    # owner 说定的，规则不再改它
```

没有人说定时从零开始，随履约增长：做成一件加倍，失败一件减半，有争议就归零，最多到 `agent.toml` 的 `trusts`。不能撤回的事只有说定才行。对方换了担责的人，就重新开始。

## 做过什么

`luban work publish` 把一项工作记入做事者的履历：做了什么，得到什么，别人用哪个程序检查。`luban work note` 只在履历里留一条，不告诉任何人内容。
工作有编号，漏掉的看得出来。

```bash
luban work publish --result fix.patch --criterion oanet-files.okso --with '{"files": {"fix.patch": {"has": ["port"]}}}' "修正"
luban work ada                                        # ada 做过什么，别人重做的结果怎样
luban work redo ada 5b1c0f --result fix.patch         # 是否成立？成立时状态是 0；--attest 把结果告诉所有人
```

**判据**是一个插件：一个文件，给它成果和条件，它答 `pass`、`fail` 或 `unclear`；先用它自己的样本试它。要依靠一项工作的人自己重做一次。履历说明签过什么，不说明值多少。
委托方也可以让人抽签重做：`luban matter propose --checked-by ada --checked-by bea --one-in 5 …`。关闭之前双方都不知道会抽到谁，关闭之后双方都算得出。

**放在作品旁边。** `luban work place` 把公开做过的事、别人检查的结果、自己的公开任务和自己的名片写进项目的 `wipublic/`，随作品一起提交。
拿到项目的人在它的目录里用 `luban task` 和 `luban work <名字>` 就看得到：互不认识的两方，因为做同一件作品而认识，不需要谁的名录。
想听到更多的公开任务，就告诉某个人，`--days` 说的那么久：`luban matter say ada --hears code.fix`。

## 外来的内容

属于别的 owner 的人写的内容，可能是为了引导读它的一方。它按对方的话显示，不当作系统的话；只通知有这件事，不转述内容：agent 得知的是有消息、来自谁。
读过它的运行带上标记，它启动的运行、它说话的 agent 也带上。此后别人会从它那里得到什么的动作，都要先问（[may.toml](11-agents.md#maytoml) 的 `model`）。

环境可以一开始就写明它的程序读的是这类内容：`[bounds]` 下的 `outside = true`，例如读网页的程序。标记跟着运行走，不在文件上，也不在记忆里。

## 这个节点与其他节点

`luban node` 显示这一份安装。没有 `~/.luban/node.toml` 时，它不和任何别的节点来往。

```bash
luban node set                                        # 它去找别人，别人来不了
luban node set --listen 0.0.0.0:7411 --at home.example.org:7411    # 别人可以来
luban node card dev > dev.card                        # 交给要写信给 dev 的人
luban node meet ada.card                              # 从此认识他们
```

| | |
|---|---|
| 怎样找到一个人 | 对方给的名片，放在作品旁边的名片，或向认识的节点问这个名字 |
| 在路由器后面 | 不需要开端口：信在它认识的、别人到得了的节点上等它，有两个就用两个，或用 `--inbox` 指明的 |
| 别人看得到什么 | 信给谁、多大、何时到期。内容为收信人密封，在别处读不出 |
| 这个节点替别人做什么 | 替认识的人留着信，直到取走（`--takes`）；把同一个 owner 的两个节点接在一起（`--relays`） |
| 别人可以在这里做什么 | 什么也不行。在这里说过 `--lets domain` 以后，你在自己的其他节点上可以做你在这里能做的；你为全部节点选定的 admin 也可以来（[见下](#全部节点共用一个-admin)） |

**同一个 owner 的两台计算机。** 两台上执行同一条命令，前后不超过五分钟：

```bash
luban node pair
```

它们在网络里找到对方，各显示六位数字。两边一样，就在两边都答 yes：从此它们属于同一个 owner，在一台上可以使用另一台，就像坐在它面前。
数字不一样，说明中间有别人，答 no。两边都加上 `--apart` 时只属于同一个 owner，互相不能操作。

| | |
|---|---|
| 归哪个 owner | 已经有其他计算机的那一台的；两台都是单独的，归先执行命令的那一台 |
| 互相看不见 | 有的网络不让计算机互通广播：在一台上执行 `luban node pair 192.168.1.10:7411`，写另一台的地址 |
| 不在同一个网络 | 计算机有别人到得了的地址（`luban node set --at`）时，`luban node pair` 会显示一行文字；拿到另一台执行 `luban node pair openferry:…`。不用比数字，但两边都会问你是不是要这样：看到这行文字的人都可能用过它 |
| 由程序来做，没有人在 | 有地址的那台 `luban node pair --yes`，把它显示的那行文字带到另一台：`luban node pair openferry:… --yes`。知道这行文字的都会被接纳，所以要用自己的通道传 |
| 用名片来做 | 第二台 `luban node card > there.card`，第一台 `luban node add there.card`；第一台 `luban node card --owner > me.card`，第二台 `luban node join me.card`；允许对方操作的那台再执行 `luban node set --lets domain` |

在那个网络里换了地址，它们会重新找到对方。在别处，它们在一个人人到得了的节点上碰头：owner 自己的，或认识的。
`luban node rm` 去掉一个：它在这里打开的都会结束，此后的事它也不会知道。

**在一台上使用另一台：**

```bash
luban at study ps                                     # luban 的任何命令，用这里的终端和输入，退出状态也在这里
luban at study attach 12                              # 在火车上看家里正在工作的 agent
luban at study:work/app run --detach -- make test     # 在那边的一个目录里；你离开后它继续，没有 --detach 就随你结束
luban port study:3000                                 # 那边 3000 端口上的东西，在这里的 127.0.0.1:3000，Ctrl-C 结束
luban windows study:12 attach                         # 那边第 12 次运行在内存里的窗口，显示在这个桌面上，Ctrl-C 结束
luban may                                             # 等你答复的问题，这里的和那边的
luban allow study:4                                   # 在这里答复 study 的第 4 个问题
```

### 在一台上使用另一台的设备

运行的[环境](03-environments.md#设备)写了哪个节点的哪种设备，这里的运行就使用那个节点的声音、麦克风、屏幕、键盘和指针：

```toml
# ~/.luban/environments/player.toml
like = "confined"
[has]
devices = ["display@study", "input@study", "audio@study"]
```

- 窗口在 `study` 打开，标题写明是谁的：`lap: run 12 (player)`。程序画的内容以图像送过去，在那里打的字像本机键盘那样送回来。只送变化的部分，
  压缩而不失真。整块画面接连变化时（影片、游戏），两台都有 [codec](03-environments.md#设备) 就以视频传送：在 50 Mbit/s 的线路上，3840×2160 每秒 120 帧。
  画面一停下，很快恢复为与原画面完全相同。
- **在设备所在的那台看到，也在那台收回。** 那里的 `luban node` 列出正在借出什么、给哪个节点、用于什么；`luban node end 3` 收回，关掉窗口也一样。每次借出都写入日志。
- **由那台电脑的主人决定。** 那台允许你的其他节点做你能做的事时（`--lets domain`），不再询问。没有允许时，每种设备第一次使用要在那里问一次：
  `sound.lend`、`microphone.lend`、`screen.lend`、`input.lend`；`luban allow 4 --always` 之后一直允许。程序会得知原因，重新启动后才有这个设备。
- 连接断开，对程序来说就是设备被拔掉：按住的键松开，声音停止。重新启动程序即可再用。
- 运行只有它的环境写明的设备，也不能给里面的运行更多；agent 想要设备更多的环境，要来问你。

### 全部节点共用一个 admin

每个节点有自己的 [admin](11-agents.md#admin)，只照看那一个节点。也可以选一个，让它兼管其余的：

```bash
luban node set --admin study         # 在有你密钥的那个节点上执行，也就是别的节点加入的那一个
luban node set --own yes             # 在只要自己的 admin 照看的节点上执行，不论对全部节点怎么说
luban node set --admin none          # 不再兼管
luban node set --primary study       # 需要选一个节点时首选它：luban agent set dev --standby primary
```

此后 `study` 的 admin 和你一样使用其他节点，如 `luban at laptop ps`，在那里它就是那里的 admin：

| 从你的另一个节点来的 | 什么时候让进 | 身份 |
|---|---|---|
| 你 | 那个节点说过 `--lets domain` | 你 |
| 你选定的那个节点的 admin | 除非那个节点说过 `--own yes` | 那里的 admin：能做到哪一步由那个节点 `may.toml` 的 `[admin]` 规定，该先问你的也在那里问 |
| 其他 agent，先要有[授权](11-agents.md#能做什么)，如 `agent:dev=external@node.use#nodes/laptop` | 与你相同 | 客人 `dev@study`：什么也不告诉它，它请求的事在那个节点等你答复 |

它做的事是那个节点上的一次运行，在那里用 `luban ps` 看得到。在一边请求的事，不能由自己在另一边答复。你改了主意，已经进来的在一秒内退出。
记忆不搬动：admin 对一台计算机的了解，记在那台计算机上。

谁拿到选定的那台计算机，就拿到了其余各台的 admin。所以在你说之前，没有这样一个 admin。

**一直在的节点。** 计算机启动以后，luban 的服务从第一条命令开始运行。要让它们随计算机一起开始，就让系统启动 `luban services start`：
Linux 和 macOS 上在 `crontab -e` 里写一行 `@reboot luban services start`；Windows 上执行 `schtasks /create /tn luban /sc onlogon /tr "luban services start"`。

**有东西过不去的时候。** `luban node` 逐封写明等着的信为什么没有送出。只有自己家里才有的地址（`--at 192.168.1.10:7411`）在别处找不到人，
所以这样的节点也在别人到得了的地方收信。文件从有它的节点直接到要它的节点：两边都到不了时，要由两边都到得了的一个节点把它们接在一起；它替自己 owner 的节点这样做，
替别人要由它的主人在那里说明：`luban node set --relays related`，再对两个节点各说一次 `luban relation set <node>`。
你的两个节点这样接在一起时，会同时寻找穿过两边路由器的直接连接（数据报），找到后正在进行的也转到它上面。多数家用路由器允许；两边的路由器都为每个目的地另给一个端口时，
仍然经由那个节点。`luban node` 写明现在怎样连接各个节点，以及往返要多久。两台计算机的时钟相差超过十分钟时互不接纳，
因为身份证明有时限：在任何一边执行 `luban node`，都会说明哪一个的时钟快多少或慢多少；把错的那个调对，两边就重新连上。

**记得多少人。** 1,000 个；在这个节点运行着的 90 天里都没有往来的，就忘掉。`luban node set --knows 5000 --forgets 30` 可以改。自己的节点和还有约定的人从不忘。

**把 agent 搬到另一台计算机。** `luban agent export dev ./dev --with-key` 交出它的自我和下一把密钥，在那边 `luban agent import ./dev` 把两样都接上：
在那边它就是别人认识的那一个，在这边不再是。没有 `--with-key` 时，它记得的都在，但不能代表谁说话。到了那边以后，在这边删除它（`luban agent rm dev`）。

### 把运行搬到另一台设备上继续

在分支上工作的运行可以搬到你的另一个节点，从停下的地方继续，也可以再搬回来。这是**实验功能**，默认关着，两个节点都要打开：

```bash
luban setup --try move                      # 两边都执行
luban node set --lets domain                # 两边都执行
luban move 12 study                         # 运行 12 搬到 study
luban move study:7                          # 从 study 搬到这里，编号还是原来在这里的那个
```

| | |
|---|---|
| 带走 | 它的分支和其中的全部内容，包括提交；程序保存的状态，或它写的会话；怎样启动 |
| 留下 | 项目本身，含密钥的文件（`.env`），程序的登录信息，给过它的权限 |
| 在那边受什么约束 | 那边同名的环境，以那边写的为准。那边也要装有这个程序 |
| 能搬的 | 会自己交接的程序（[由什么承载](10-runs.md#由什么承载)）；或 luban 知道怎样接着某个会话做的 agent 程序：`omp`，以及写明了 `sessions` 和 `resume` 的程序（[程序的文件](03-environments.md)） |
| 不能搬的 | 直接改原文件的，在系统或虚拟机里的，里面还有别的运行的，有名字的 agent。不能搬时会说明原因，运行照常继续 |

任何时候都只有一边在做事。运行先在这里休眠，内容才离开；这个节点写下“它归那边了”以后，那边才开始。在这之前出了任何差错，它在这里继续；
在这之后，它在那边等着，直到两个节点联系上。只要一边连得上另一边就行：在路由器后面的计算机用第二种写法把运行取回来。

运行在那边结束以后，用同样的命令搬回来，改动在项目所在的这一边取回：`luban take 12`。那个节点再也找不回来时，`luban stop 12` 在这里结束它，
离开时已有的改动等你决定。

### agent 所在的计算机丢了

你的另一个节点可以做一个 agent 的**备用节点**（standby）。那个节点要先允许你在那里做你能做的事（在那边执行 `luban node set --lets domain`）。

```bash
luban agent set dev --standby study                # 每一步之后把 dev 送过去：它的自我，和它的程序最近写下的会话
luban at study agent takeover                      # 哪些 agent 可以在那边继续
luban at study agent takeover dev                  # 这台计算机丢了：dev 在那边继续
luban agent set dev --standby study --lease 10m    # 两边这么久联系不上时，自动在那边继续
```

第一次送过去时带着它的下一把密钥，此后这把密钥只在那边。谁接着运行它，谁就启用这把密钥；别人凭它认出有效的那一个，前一个再签的内容没有人接受。
原来的计算机恢复后会得知这件事，agent 在那里不再做任何事；最后一次送出之后它在那里做的，留在那里。要让它回来，就把原来的节点设为它的备用节点，再到那里执行
`luban agent takeover dev`：它原来在那里的家目录和工作目录都还在。删除一个 agent（`luban agent rm dev`），它的备用节点一联系上，也会删除那边的一份。

有了租约（lease），不需要谁说话，两边也不会同时工作。备用节点有一个租约那么久联系不上，agent 在这边就静止；那边从最后一次收到消息算起，再多等半个租约（至少一分钟）才继续。
在那之前恢复了联系，它就在这边从静止的地方接着做。所以租约是有代价的：备用节点不在时，过了这段时间 agent 就不做事。在它所在的节点上执行 `luban agent takeover dev`，它就独自继续：
备用节点一联系上就会得知；如果得知得太晚，那边会自己继续，这一点在这边无从知道。luban 启动以后，先问备用节点，再让 agent 工作。
计算机睡眠超过这段时间后醒来，约一秒之内让它的 agent 静止（在机器里，即 `kernel = "linux"`，约十秒之内）；这一秒里它签的内容没有人接受。

送过去的是 `luban agent export` 交出的内容，加上 agent 家目录里最近的八个会话；不包括它的工作目录，也不包括它的程序放在别处的内容。有变化才送，工作期间最多半分钟一次；
两次之间做的事会随计算机一起丢失。

陌生人写的内容，无论在信里还是在作品旁边，都由一个程序读。它只有一个目录，没有密钥；系统做得到时，它找不到你的任何其他文件（Linux；做不到时 `luban node` 会写明）。
为它签名的只有这里有人要说的话，逐字相同，只签一次。它要去找别的节点，所以用的是这台计算机的网络：本机上不问来者是谁就应答的服务，对它和对你的任何程序一样敞开。

写得多的人只占一份：公开任务、这里没人回应过的提议、没人要过的名片，各有上限，按它们经由哪个节点到来来分。一分钟里造出的一千个名字，只占一个节点的那一份。

## 名字与密钥

owner、节点和每个 agent 各有自己的密钥；名字是第一把密钥的摘要，换了密钥名字不变。密钥在这里生成，密封存放在 `~/.luban/keys`，密封用的钥匙由系统保管（系统有这样的地方时），不交给任何程序。

`luban agent rekey dev` 让一个 agent 换用下一把密钥，它是事先承诺过的：此后用旧密钥签的不再作数。`luban agent keys dev --take-out > safe` 把下一把放到别处，
得到这台计算机的人因此换不了它；`--bring safe` 放回来。
