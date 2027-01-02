# 92 —— 文件格式

[English](../92-file-formats.md) | **简体中文**

写给开发者。Luban 各仓库自己定义的文件、它们各在哪里说明，以及对所有这些文件都成立的约定。别人定义的照原样使用：`tar`、ISO 9660、FAT、ext4、GPT、
qcow2、PNG。

## 自己的格式

| 文件 | 是什么 | 外壳 | 说明在 |
|---|---|---|---|
| `.oke`、`.okso` | ok 镜像：一个程序，或程序的库、插件，用于同一种处理器的每个系统 | ELF | [openkal](https://github.com/openkal-org/openkal) 第 12 章；[openkal-image](https://github.com/openkal-org/openkal-image/blob/main/docs/abi.md) |
| `.okb` | 一个程序用于几种处理器的镜像 | ZIP | [openkal-image](https://github.com/openkal-org/openkal-image/blob/main/docs/okb.md) |
| `.okrun` | 一个程序名启动哪个镜像、带什么启动 | 文本，一行一件事 | [openkal-image](https://github.com/openkal-org/openkal-image/blob/main/docs/names.md) |
| `.luban` | 一个系统，另一个 luban 由它重新建立 | tar | [05](05-images.md#给另一个-luban)，`modules/image/src/portable.cppm` |
| `.qcow2` | 机器的磁盘：qcow2 的一部分，加上一个身份 | qcow2 | [ohal](https://github.com/luban-os/ohal/blob/main/docs/disk-format.md) |
| `versions/` | 目录的各个版本：一个目录，其中有打包的文件 | 文件 | [xfs](https://github.com/luban-os/xfs/blob/main/docs/store.md) |
| 名片、约定、工作 | 陈述，各由说话的一方签名 | 一行 JSON 和一行证明 | [openself](https://github.com/openlifa/openself/blob/main/SPEC.md) 第 4 章；[openanet](https://github.com/openlifa/openanet/blob/main/SPEC.md) |
| `environments/`、`programs/`、`runners/`、`may.toml`、`node.toml`、`settings.toml` | 人写的定义，或命令替人写的 | TOML | [03](03-environments.md)、[11](11-agents.md#maytoml)、[13](13-others.md#这个节点与其他节点) |
| `keys/` | owner、节点和 agent 的密钥，密封存放；旁边是说明先后次序的那一行 | 文本 | `luban.service.runs.keys` |
| `node/` | 约定过和做过的事、随它们的文件、认识的人、在路上的信 | openself 的文本、文件 | `luban.oanet.keeper`、`luban.oferry.ferry` |
| `runs/<n>/run.json`、`ending.json`、`journal.ndjson` | 一次运行是什么、怎样结束，以及做过什么 | JSON | `luban.run.record`、`luban.journal` |
| `tradeoffs.toml`，在拥有它的源码里 | 一个有两面的选择：得到什么、付出什么、可以是什么 | TOML | `modules/tradeoff/tradeoffs.toml` |

从一台计算机带到另一台的只有前四种、磁盘和签过名的陈述。其余是 luban 自己的，在 `~/.luban` 里。

## 对所有格式都成立

1. **开头是名字和版本。** 版本更高的拒绝，并说明要升级什么。
2. **不认识的内容分两种**，由文件说明是哪一种：必须认识的，按名字拒绝；可以忽略的，跳过。
3. **写到一半的看得出来**：有长度和校验，或者最后才写的标记。
4. **文件里写的名字不会打开别的文件。** 叠在另一块上的磁盘用身份说明是哪一块，由打开它的一方交来；归档里的路径不会离开由它建立的内容。
5. **后缀说明内容是什么，开头说明外壳是什么**：`box.luban` 是一个系统，外壳是 tar。

## 转换

同一类的格式借助共同的内容互相转换。这里有两类：

| 类 | 共同的内容 | 格式 | 由谁转换 |
|---|---|---|---|
| 磁盘 | 按位置读写的字节 | raw、qcow2 | ohal 的 `openhal.disk` |
| 文件树 | 有名字、权限和内容的文件 | 目录、tar、`.luban`、ext4、ISO 9660 | `luban export`，`modules/image/src/medium.cppm` 里的一张表 |

从文件树到磁盘只有一条路：用它造一个文件系统，`luban export box box.img` 做的就是这件事。增加一种格式，是在它那张表里加一行，再加上读或写它的部分。

没有一种包住所有这些的自有外壳：自己的格式很少，ELF 和 tar 有现成的工具能读，再套一层就没有工具能读了。
