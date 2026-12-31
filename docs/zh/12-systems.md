# 12 —— 系统

[English](../12-systems.md) | **简体中文**

系统是一直留着的、自己的一个 Linux：有自己的包、用户和世代，与你这里的东西并存，别处看不见它。在里面运行的一切都是一次
[运行](10-runs.md)。本页是一条完整的路线：创建、在里面工作、回退一步、里面的运行是怎样的、升级、当作机器、桌面、带到别处、清理。

## 0. 开始之前

系统由 [xlings](https://github.com/openxlings/xlings) 的包组成。各个系统上的命令相同；这个系统不是 Linux 时，由一台机器运行一个供所有系统使用的
Linux，它的内核是一个包：`xlings install linux-kernel-virt`。

```bash
luban setup           # once: what this host has to let luban do
luban status          # which luban and xlings these are, and whether a system can be made
```

### 这个系统不是 Linux 时

在 macOS 和 Windows 上，你的系统都在同一个 Linux 里（[有自己磁盘的 Linux](03-environments.md#有自己磁盘的-linux)）：它是怎样的写在
`~/.luban/environments/linux.toml`，文件都在一块磁盘 `~/.luban/disks/linux.qcow2` 上。第一条需要它的命令启动它，要几秒；最后一条结束一分钟后它
结束。建立第一个系统之前，它准备一次。

- **你所在的项目**在里面位于 `/given/<项目名>`，在那里改动就是改动这里的项目。大项目放在系统里更快。
- **给 `luban export` 和 `luban import` 的文件名**是这台计算机上的文件。
- **在系统里运行的**是里面那个 luban 的运行：`luban run --in linux -- luban ps` 列出它们。在这边只有一次运行，就是那个 Linux；`luban stop linux`
  结束它和里面的一切。
- **运行里的程序还不能在那里建立或进入系统**：由它的所有者来做。

## 1. 一个系统

```bash
luban new box                           # core, the default: shells, editors, git, compilers
luban new small --edition tiny          # or tiny, nano, tiny-musl, agent-workspace, desktop
luban new mine --xpkg myindex:myos      # a system of any index (02)
luban new box --xpkg xim:jq             # with this package in it; as often as you like
luban new box --dry-run                 # what it would be made of, and nothing is made
luban search                            # what there is: systems, and desktops
```

创建时有一行说明正在做什么、做到了哪里。然后在里面试着启动一个程序，再说明它是什么、下一步是什么：

```
box  Luban core 2026.10.24.1, 25 packages, generation 26
  go into it: luban enter box
```

系统在专为它准备的环境里建立。xlings 在那里安装包，除了这些包，只找得到 luban 带来的一个小 shell 和一份网站证书，看不到这台电脑上的
任何东西。所以在哪台电脑上建出来都一样，也不需要管理员。

建不成的系统，或者里面什么也启动不了的系统，不会留下：已经开始的部分被清掉，下载过的包留给下一次。`nano` 没有 shell，不在里面试。创建中途被杀掉的系统会说明没有建完：里面什么也不运行，`luban rm` 删除它。

不是 luban 自己的东西会先给你看：它带来什么；你同意后才创建（没有人可问时用 `--yes`）。同一样东西不再问第二次；它的另一个版本、
另一份内容会再问。

## 2. 在里面工作

```bash
luban enter box               # a shell in it; the prompt says where: [luban] user@host:~$
luban run box -- uname -a     # one command in it, from outside
luban run box -- xlings install -y cmake
```

两者都是一次运行（见[环境](03-environments.md#系统)）：`luban ps` 列出它，`luban stop` 结束它，运行的选项都能用。命令从发出要求时所在的项目开始，那就是项目本身；
不在项目里时，从那里的 home 开始。有一行说明你在哪里、怎样离开：

```
luban: in the system box (Luban Core 2026.10.24.1): `exit` leaves it
```

系统不与你这里共享任何包文件，你在这里叫什么，在里面也不会出现。

装软件和别处一样用 xlings：在系统里 `xlings install <package>`。由外面的 xlings 来做，只为这一个系统；在终端里提出时，它在自己的终端上运行，问的话就在这里回答。要写出包名：在系统里还不能用
`xlings install` 为一个项目安装它需要的包。

### 里面是谁

一次运行不需要专门的用户：它就是系统里编号与你相同的那个用户，没有时在系统里写入一个 `user`。要有自己起名的用户，创建时说明：

```bash
luban new box --user alice                    # asks for a password, typed hidden
luban new box --user alice --no-password      # logs in without one, and sudo asks for none
echo "$word" | luban new box --user alice --password-stdin
```

密码是给 `login` 用的，也就是由机器启动这个系统的时候。它只以哈希形式保存在系统自己的 `/etc/shadow` 里。没有谁都没选过的密码：
没有给出、也没有人可问时，谁也不能用密码登录。这个用户在 `wheel` 组里，`sudo` 允许其成员以 root 操作。

属于系统自己的东西在系统里用它自己的程序改：`chsh`、`passwd`、`ln -s /usr/share/zoneinfo/… /etc/localtime`。

## 3. 回退一步

```bash
luban history box             # its generations: one for each change of its packages
luban rollback box            # to the one before: cmake is gone again
luban rollback box --to 3     # to that one
```

一个世代包括软件包和这个系统由什么做成，两样一步退回。你和里面的程序写在 `/etc`、`/var`、`/home` 的东西留着不动，新版本的程序写成新格式的也是。

一次运行从开始到结束都用同一个世代。`luban run --in box@3 -- …` 用另一个世代的软件包运行，系统并不退回。

最新的五个世代和正被运行使用的世代会留着，`luban history` 列出它们。创建和改动系统需要 xlings 2026.12.31.1 或更新的版本：`xlings self update`。

## 4. 里面的运行是怎样的

你什么也没说时，系统里的运行只受系统本身约束：用本机的网络，写下的都留着。其他情形写成一个环境，名字与系统相同：

```bash
luban config box              # how runs are in it now, and which file says so
luban config box --write      # begins that file, with what holds now
```

```toml
# ~/.luban/environments/box.toml
like = "system"
[has]
base    = "box"
connect = ["packages"]                    # these hosts; or proxy = "...", the only way out
files   = [{ at = "~/notes" }]
devices = ["gpu"]
[keeps]
changes = "discard"
```

此后 `luban enter box`、`luban run box -- …` 和 `luban run --in box` 都照它来（[自己的环境](10-runs.md)）。这个文件是你的：没有程序
会改它，系统被删除时它也留着。

在有这种文件之前为系统定下的东西（`luban config` 的策略、代理、挂载、`persist`），`luban config` 会用这种文件的写法显示，`--write`
把它们写进去。在那之前这样的系统里什么也不启动，否则原本约束它的东西就被漏掉了。带策略的 edition（`agent-workspace`）建出的系统也是这样开始。

## 5. 升级

```bash
luban upgrade box --dry-run   # what would move, and nothing is moved
luban upgrade box             # one generation more
luban upgrade box --to 2026.10.18.1
```

edition 带来的包随它一起走；你自己装的、自己换过版本的仍是你的；edition 不再有的仍然装着。新的世代在旁边完整地做好，先在里面试着启动
一个程序，再一步换上。换上之前，在系统里开始的运行用的都是原来的世代；新的世代不能用，或者升级被打断，系统就留在原来的世代。
不会替你升级。

在系统有自己的包之前创建的系统不再能使用：用创建它的那个 luban 导出，或者另建一个。

## 6. 把它当作机器运行

用一个环境给系统配上自己的 Linux 内核：

```toml
# ~/.luban/environments/boxed.toml
[has]
base   = "box"
kernel = "linux"
[keeps]
changes = "keep"      # 不写这一行，写进系统的内容随运行消失
```

```bash
xlings install linux-kernel-virt          # 内核，装一次
luban run --in boxed -- sh                # 就是这个系统，跑在自己的内核上
```

机器用的是系统本身，不是拷贝：在里面写下的就是系统的。它随启动它的那个程序结束；`luban ps`、`luban stop` 和环境写明的限制，
与每次运行相同。见[另一个内核](03-environments.md#另一个内核)。

## 7. 桌面

```bash
luban new desk --edition desktop         # with luban's own desktop, xdesk
luban new desk --desktop lxqt            # or: labwc, compositor, lxqt, kde
```

桌面在系统里，`luban enter desk` 进去是它的 shell。它的画面现在还不显示。

## 离线使用

系统自己的 home 从宿主的 index 拷贝开始，不联网也能读 index。导出的系统带着它运行所需的一切：

```bash
luban export box box.luban      # the system, its packages and its index
luban import box.luban          # elsewhere: made again with no network
luban export box box.tar.gz     # for docker or WSL: one tree of files
```

## 8. 启动盘（可选）

系统里有内核时，计算机就能从它启动，由系统自己的 `/sbin/init` 开始：

```bash
luban run box -- xlings install linux-kernel
luban write box /dev/sdb      # all that is on the drive is lost; it asks first
luban export box box.iso      # or a disc, with all of it in memory
```

其余见[把系统带到别处](05-images.md)。

## 9. 清理

```bash
luban rm box                  # says how much is in it, and asks
xlings remove gcc --older-than 16 --dry-run
```

系统连同里面的每个文件一起删除，里面还有东西在运行时不删（`luban stop box`）。`xlings remove <package> --older-than <version>`
删除一个包不再被使用的旧版本；`--dry-run` 先列出它们。

## 从一次运行里

运行里的程序给出同样的命令，在运行之外执行。你自己启动的程序以你的身份来做。agent，以及只有被给予之物的运行（`--in confined`），
要等你一句话（`luban may`）；你允许的就是那一条命令，不是同名的另一条。不是 luban 自己的东西，由你在所有运行之外亲自同意。

在系统里，你在那里启动的程序以你的身份改动这个系统：它的软件包、`upgrade`、`rollback`。别的系统和新建系统要等你一句话。那里的
agent 能查看自己所在的系统，其余要等。

## 在宿主上第一次使用

Ubuntu 23.10 及以后，AppArmor 不允许没有 profile 的程序建立系统所需的名字。`luban setup` 先为 luban、再为 xlings 准备好，
各向管理员问一次。

## 更多

```bash
luban ls                      # the systems you have; `luban ls b`: those with b in their name
luban status box --check      # what it is made of and who is there, and whether something runs in it
luban help --all              # every command
luban <command> --help        # one of them; --json with any of them: the same for a program
```

[Edition](02-editions.md) · [运行](10-runs.md) · [镜像](05-images.md) · [环境](03-environments.md)
