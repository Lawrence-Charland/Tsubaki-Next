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

## 预扫描与预演（`--prescan` / `--test`）

`sum` 与 `verify` 多了一个开关，两个长名共用同一项：`--prescan` 把扫描阶段整体
提前到计算之前，`--test` 在预扫描做完后停在那里，不进入计算。这是旧版预扫描与
`--test` 预演的回归，也算是向旧版的致敬。

预扫描先把所有输入项解析、检查并收进内存队列，再交给 worker 计算。开启后
stderr 上会依次出现 `Pre-scanning...`、`N files in total.`，进入计算时再出现
`Calculating...`（前缀、颜色与文案都不作承诺）。

`N files in total.` 数的是通过检查、真正等着计算的文件数。直接给出的文件、目录
遍历、`-l` 文件清单都在这个阶段读完，目录、socket 之类无法计算的项此时就被过滤。
这些错误与计算阶段的错误一样，仍会进结果流的错误列表，并随[错误即时报告](#错误即时报告)
写到 stderr。清单模式下写出的 `# Kept:` 行也会先于任何计算结果出现。

不开预扫描时，扫描与计算是交错的：worker 一边从任务流取文件，一边算。预扫描的
代价是所有输入项先攒在内存里，换来的是先看到输入总数和扫描错误，以及扫描 I/O 与
计算 I/O 不互相干扰。预扫描阶段本身是单线程顺序读取的。

`--test` 走完预扫描的全部步骤（同样打印 `Pre-scanning...` 和 `N files in total.`），
然后不进计算，也不产生结果流与报告块：先打印 `Calculation will not be started for
argument: --test.`；扫描期间有过错误时再多打一条 `Several errors detected.` 警告，
并以哈希错误（退出码 1，与 `sum` 出错时相同）退出，没有错误则成功退出。错误本身
靠[错误即时报告](#错误即时报告)当场出现在 stderr 上，所以 `--test` 适合拿来试跑路径、
清单与排除项检查。由于不经过结果流，它不报 `Error messages:`，有没有出错只能看
即时日志与退出状态。

`verify` 把 `--prescan` 与 `--test` 原样传给内部调用的 `sum`，因此校验清单时同样
生效。

实验性构建的 `sum` 无论是否加 `--prescan`，都会在计算前打印 `Calculating...`；
标准构建没有这一行。

## 错误即时报告

实验性构建里，经任务流报告的错误——输入路径校验失败、目录遍历与文件检查失败、
`-l` 清单解析与读取失败、计算失败——不再等到运行结束才汇总，而是发现时立刻经
logger 以 error 级别写到 stderr。错误仍会照常记进结果流末尾的报告块，退出状态
不变。

标准构建只在结果流末尾的 `Error messages:` 里给出这些错误；`--output` 写文件时，
终端上的摘要还刻意不带逐条错误。即时报告让长时间运行能尽早发现路径缺失、文件打
不开、目录混进输入等问题，用户可以当场中断。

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
