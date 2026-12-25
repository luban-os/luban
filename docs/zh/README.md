# Luban

[English](../README.md) | **简体中文**

Luban OS 运行程序和 agent，每个都在一个环境里；环境说明它看到什么、能碰到什么、改动怎么处理。先读前两页。

| 页面 | 回答什么 |
|---|---|
| [00 —— Luban 是什么](00-what-luban-is.md) | 模型：运行、环境、人和 agent，以及 luban 在哪一层 |
| [01 —— 快速开始](01-quick-start.md) | 在你自己的项目里走一遍 |

## 运行和 agent

| 页面 | 回答什么 |
|---|---|
| [10 —— 运行](10-runs.md) | `luban run`：程序在哪里运行、需要什么、改动了什么，以及其他系统的程序 |
| [11 —— agent](11-agents.md) | agent 是一个名字；admin；谁能做什么、问谁；事件、记忆、技能 |
| [91 —— 架构](91-architecture.md) | 给开发者：程序、模块、服务，以及谁和谁接在一起 |

## 系统和机器

完整的系统，有自己的包和用户。这些命令比“运行”更早，保留到“运行”能做同样的事为止（[native/](../../native/README.md)）。

| 页面 | 回答什么 |
|---|---|
| [12 —— 系统](12-systems.md) | 一条完整路线：创建、在里面工作、回退、升级、机器、桌面 |
| [02 —— Edition](02-editions.md) | 每个包含什么，版本怎样选择 |
| [03 —— 环境](03-environments.md) | 一个系统的设置、授权、升级、回滚 |
| [04 —— Agent 工作区](04-agent-workspace.md) | 给 agent 的私有系统 |
| [05 —— 镜像](05-images.md)、[06 —— 机器](06-machine.md) | ISO、驱动器、qcow2、tar 以及启动它们；Luban 作为一台机器的系统 |
| [07 —— 宿主支持](07-host-support.md) | 什么在哪里运行、一次性设置、失败时怎么办 |
| [08 —— 桌面](08-desktop.md)、[09 —— 总线](09-bus.md) | Luban OS 窗口和桌面；系统的对象和宿主的对象 |

这部分的全部命令：[生成的参考](../../native/docs/generated/luban-command-reference.md)。编写 edition：索引的
[Luban 包](https://github.com/openxlings/xim-pkgindex/blob/main/docs/zh/12-luban-packages.md)。
