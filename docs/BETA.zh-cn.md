# Tsubaki-Next 实验性功能

[English](BETA.md)

实验性构建多出或改动的地方。实验性构建指用 `TSUBAKI_BETA` 配置出来的构建，它没有任何
契约：这里写的内容都不作承诺，功能随时可能被丢弃、改动，或转正进正式文档。man 页由
[USAGE.md](USAGE.md) 生成，不包含本文件；本文件本身也不保证跟着代码更新。
`--help` 描述的是标准构建，只在末尾提示本构建启用了实验性功能。

## 构建标记

`--version` 会在版本号后打印 `-beta`，例如 `Tsubaki-Next 3.1.0-beta`，让构建自己
说明站在哪一边。其余各行不变。

## `--provider`

从命令行指定一个 provider 模块加载，作为 `TSUBAKI_DYNAMIC_PROVIDER_PATHS` 目录扫描
之外的补充。重复开关可加载多个模块：

```sh
tsubaki -a --provider ./blake3.so --provider ./crc32.so
tsubaki sum plain ./file --provider ./plain.so
```

- 这是全局选项：对 `sum`、`verify`、`algo`、`--help`、`-a` 和 `-C` 生效。`cmp`
  不计算校验和、也不加载 provider，所以在 `cmp` 下这个开关没有作用。
- 每个 `--provider` 只取一个值；模块要写成带目录的路径（`./x.so`、
  `/opt/providers/x.so`）。裸文件名会原样交给系统加载器，通常解析不到。
- 这样加载的模块会覆盖已加载的同名 provider，无论它来自环境变量扫描还是更早的
  `--provider`。内建算法名仍然拒绝占用。
- 打不开或不是 provider 的模块会报一条 `DPF Error:` 行；目录扫描遇到这类文件仍然
  保持沉默。
- `--restrict`（`--no-dpf`）跳过环境变量扫描，但不会跳过 `--provider`：显式指定的
  模块照常加载。
- `-a` 和 `algo` 会像对待扫描到的 provider 一样列出它和它的路径，`-C` 也会包含
  自带参数脚本的 provider 的选项词。

## `-e`、`-l` 和 `-r` 只取单值

`-e`（`--exclude`）、`-l`（`--list`）和 `-r`（`--record`）每次出现只取一个值。
值后面的普通词不再被该选项吞掉：它成为位置参数，相应地进入文件列表或列表参数。
多个值就重复写开关：

```sh
tsubaki sum sha256 . -e build -e dist -l old.txt -l extra.txt
```

其余贴写与分离写法不变：`-ebuild`、`--exclude=build`、`-e build` 和
`--exclude build` 都排除 `build`，且都不再往后吃词。正式构建在
[USAGE.zh-cn.md](USAGE.zh-cn.md#参数解析) 里描述的多词写法以及
[sum](USAGE.zh-cn.md#sum) 下的 `-r` 示例在这里不成立：`-e a b c` 只排除 `a`，
`b`、`c` 会被当作文件计算；`tsubaki sum crc32 . -r --variant posix` 只记录
`--variant`，把 `posix` 当成路径。记录 provider 开关和它的值时请贴在一起写：
`-r--variant=posix`。
