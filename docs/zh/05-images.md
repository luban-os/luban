# 05 —— 把系统带到别处

[English](../05-images.md) | **简体中文**

`luban export` 把一个系统写成一个文件，文件名决定是哪一种。导出时系统里不能有东西在运行，因为运行中的程序可能改动正在读的内容：
先 `luban stop box`。写出的是系统里一次运行能看到的内容：系统里的链接不会指到别处。

```bash
luban export box box.luban            # for another luban, which makes the same system from it
luban export box box.tar.gz           # for a container or for WSL; also .tar, .tar.xz, .tar.zst
luban export box box-root/            # one directory
luban export box box.img              # a disk a computer starts from; .qcow2: the same for a virtual machine
luban export box box.iso              # a disc a computer starts from, with all of it in memory
```

文件要么完整写出，要么不写；已经存在的保持原样。写出的文件只有你能读，除非你另作安排：系统的账户和用户的文件都在里面。
写的过程中旁边有 `<file>.partial` 或 `<file>.making`。已经存在的这类文件保持原样，也不会导出。

## 给另一个 luban

```bash
luban import box.luban                # what is in it is shown, and you are asked
luban import box.luban --name other   # called otherwise here
```

`box.luban` 里有：系统由什么做成，`/etc`、`/root`、`/home`、`/var`、`/opt` 和 `/srv`，它所依赖的包，以及给出这些包的 index。
系统由此重新建出，不需要网络，是一个新系统的第一代；之前的各代不带过去。运行在里面是什么样（`~/.luban/environments/box.toml`）是你的，
不是系统的，留在你这里。

它的程序只来自这个文件，所以会问你是否信任给你文件的人。归档里若写了系统之外的文件，或同一个名字写了两次，什么都不会建出；
携带的软件包或 index 用了存放处不会有的名字时也一样。

它带来的软件包放进你的所有系统共用的存放处，以后建的系统需要同样的包时就用这些。提问里说明其中有几个这里还没有。原来这里没有的 index
在系统建好后删除。导入失败时，它带来的东西全部删除。没有网络时导入的系统，在有网络之前没有 index：它能运行，这期间从它导出的
`.luban` 文件只能在有网络的地方建出系统。

## 给别的程序

在其他形式里，系统是一棵文件树。生效的那一代就是 `/usr`，它所依赖的包在 `/xlings/data/xpkgs`，xlings 的其他东西都不在里面：
没有别的系统，也没有可以退回的各代。要在上面装东西的人，装进自己的 home。

```bash
docker import box.tar.gz box && docker run -it box /bin/sh
wsl --import box C:\wsl\box box.tar.gz
```

文件属于 root，home 里的属于它的用户。写成目录（`box-root/`）时全部属于你，因为只有 root 能把文件交给别人。

## 用来启动计算机

| | 在哪里启动 | |
|---|---|---|
| `.img` | x86_64 上 BIOS 和 UEFI，aarch64 上 UEFI | 磁盘：写进去的会保留。`--size 8G` 是它的文件系统的大小 |
| `.qcow2` | 同上 | 给虚拟机的同一个磁盘，不含空的部分 |
| `.iso` | 同上，从光盘或写入了它的驱动器启动 | 全部在内存里，什么都不保留 |
| `.ext4` | —— | 只有系统的文件，给自带内核的机器 |

固件启动 limine，limine 启动内核，内核启动系统自己的 `/sbin/init`。所以系统需要：

- **第一个程序**：luban 的各个 edition 用 busybox 的；
- **内核**：`luban run box -- xlings install linux-kernel`，虚拟机用 `linux-kernel-virt`。也可以用 `--kernel <file>` 另给一个。

写镜像的计算机上需要 limine（`xlings install limine`），除 `.iso` 之外还需要 e2fsprogs 的程序。缺什么会说明，并给出安装它的命令。

```bash
qemu-system-x86_64 -m 1024 -drive file=box.qcow2,if=virtio
```

## 写入驱动器

```bash
luban write box.iso /dev/sdb          # an image as it is
luban write box /dev/sdb              # a system: the disk is made, and written
```

驱动器上原有的一切都会丢失。只写整个驱动器，而且没有东西在用它：分区、有分区已挂载或用作交换的驱动器、已挂载的 btrfs 所用的驱动器、
因被占用（例如 ZFS 池）而内核不肯重读分区的驱动器、你的计算机正在运行的那一个，都会拒绝。写入前会再看一次。会要求你输入它的名字；程序则
给出 `--yes --serial <序列号>`，序列号是 udev 记录的那个。没有序列号的驱动器只能由人在终端上写。写完会读回核对。

导出、导入和写入都会指名你的计算机上的文件和驱动器，所以运行里的任何东西都不能替你做。

[系统](12-systems.md) · [Edition](02-editions.md)
