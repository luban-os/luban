# Luban

[English](../README.md) | **简体中文**

Luban OS 运行程序和 agent，每个都在一个环境里；环境说明它看到什么、能碰到什么、改动怎么处理。先读前两页。

| 页面 | 回答什么 |
|---|---|
| [00 —— Luban 是什么](00-what-luban-is.md) | 模型：运行、环境、人和 agent，以及 luban 在哪一层 |
| [01 —— 快速开始](01-quick-start.md) | 在你自己的项目里走一遍 |

## 页面

| 页面 | 回答什么 |
|---|---|
| [10 —— 运行](10-runs.md) | `luban run`：程序在哪里运行、改动了什么、怎样取回和撤回、密钥 |
| [03 —— 环境](03-environments.md) | 自己定义环境：文件、主机、工具、显卡、另一个内核、其他系统的程序 |
| [11 —— agent](11-agents.md) | agent 是一个名字；admin；谁能做什么、问谁；事件、记忆、技能 |
| [13 —— agent 与别人](13-others.md) | agent 与别人约定什么，在这里或在别处；别人可以检查的履历；这个节点；名字与密钥 |
| [14 —— 动作流](14-action-flows.md) | 一个请求里的代码提出多个请求，不超出事先写明的范围 |
| [12 —— 系统](12-systems.md) | 自己的一个 Linux，有自己的软件包和用户：建立、在里面工作、回退、升级 |
| [02 —— Edition](02-editions.md)、[05 —— 镜像](05-images.md) | 系统由什么建立；系统成为一个文件、一块驱动器或容器的根 |
| [07 —— 宿主支持](07-host-support.md) | 什么在哪里运行、一次性设置、出问题时怎么办 |
| [91 —— 架构](91-architecture.md) | 给开发者：程序、模块、服务，以及谁和谁接在一起 |
| [92 —— 文件格式](92-file-formats.md) | 给开发者：Luban 各仓库定义的文件、各在哪里说明，以及对所有格式都成立的约定 |
| [93 —— 选择文件](93-desktop-pick.md) | 给开发者：程序怎样请人为它选择文件（`desktop/pick`） |
| [94 —— 给程序用](94-for-programs.md) | 给开发者：应用、脚本或 agent 用 `--json` 读到什么，可以依赖什么 |

每条命令都会说明自己：`luban help`、`luban <命令> --help`；给程序看的是 `luban help --json`；中文或英文（`luban setup --language zh`）。编写 edition：索引的
[Luban 包](https://github.com/openxlings/xim-pkgindex/blob/main/docs/zh/12-luban-packages.md)。
