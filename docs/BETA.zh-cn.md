# Tsubaki-Next 实验性功能

This document is Chinese-only; there is no English version.

实验性构建多出或改动的地方。实验性构建指用 `TSUBAKI_BETA` 配置出来的构建；构建系统
在 `main` 分支上会拒绝这个选项。它没有任何契约，
只有两个例外：`--version` 第一行一定含有单词 `beta`（见
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md)），以及[彩蛋](#彩蛋)——若彩蛋存在，一定不会
出现在发布构建里；其余内容都不作承诺，功能随时可能被丢弃、改动，或转正进正式文档。man 页由[USAGE.md](USAGE.md)
生成，不包含本文件；本文件本身也不保证跟着代码更新。 `--help` 描述的是标准构建，只在末尾
提示本构建启用了实验性功能。

## 构建标记

`--version` 会在版本号后打印 `-beta`，例如 `Tsubaki-Next 3.1.0-beta`，让构建自己
说明站在哪一边。其余各行不变。

## 省略 `sum`

实验性构建里可以省略 `sum`。第一个位置词不是已知子命令时，程序会把 `sum` 补在
它之前重新运行：

```sh
tsubaki blake2b image.bin
tsubaki -T blake2b image.bin
```

分别等同于 `tsubaki sum blake2b image.bin` 和
`tsubaki sum -T blake2b image.bin`。`--provider` 这类全局选项仍可放在前面；`-r`
也能用，因为这次运行最终就是 `sum`。

只检查第一个位置词，后面的输入不受影响。本身已经是子命令名的词（`sum`、`verify`、
`cmp`、`algo`，以及本次构建多出的其它子命令）保持原本含义，所以名字撞上的算法需要
自己写出 `sum`：`tsubaki sum verify image.bin`。

## 线程数上限

实验性构建给 worker 线程数加了上限，避免 `-t` 或高核数机器开出过多线程：

```
limit = min(2048, max(64, 8 * N))
```

`N` 是 `std::thread::hardware_concurrency()`；它返回 0 时按 `max(64, 0)` 算，上限
就是 64。请求的线程数超过上限时 `sum` 直接报错退出，不会自动截断。默认值（`N`）和
`-t` / `--thread` 指定值都受此限制，`verify` 把 `-t` 原样交给 `sum`，因此也受限。

## `DPF Error:` 改走 logger

实验性构建里，provider 目录扫描和 `--provider` 产生的加载问题不再写标准的
`DPF Error:  <error>` 行，而是交给 logger 以 error 级别写到 stderr，消息前加
`DPF: `：

```
[ERROR] DPF: Value: <code>, Message: <standard text>, Operation: <what failed>
```

时机和退出码与标准构建一致：每个问题仍只报一次，发生在任何其它输出之前，扫描
本身不改变退出状态、也不打断运行。加载过程最外层兜底的异常分支也走同一路 logger
消息。只有输出形状变了——方括号、颜色和 `DPF: ` 文字都可能变，CONTRACTS 里
`DPF Error:` 行那一节在本次构建里不作数。

## 彩蛋

实验性构建里可能有彩蛋，发布构建一定不会包含它。触发方式不在本文档中透露，可自行探索。
