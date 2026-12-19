# Tsubaki-Next 实验性功能

This document is Chinese-only; there is no English version.

实验性构建多出或改动的地方。实验性构建指在 `dev` 分支上用 `TSUBAKI_BETA` 配置出来的
构建；构建系统在其它分支、以及没有 `.git` 的源码树上会拒绝这个选项。它没有任何契约，
只有一个例外：[彩蛋](#彩蛋)——若彩蛋存在，一定不会出现在发布构建里；其余内容都不作
承诺，功能随时可能被丢弃、改动，或转正进正式文档。man 页由[USAGE.md](USAGE.md)
生成，不包含本文件；本文件本身也不保证跟着代码更新。 `--help` 描述的是标准构建，只在末尾
提示本构建启用了实验性功能。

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

## 增强的补全

实验性构建多出一个隐藏子命令 `__complete`，为未写完的命令行返回以空格分隔的候选
词。光标之前已输入的词通过 `--` 作为位置参数传入，形如选项的上下文词不会被当成
选项。第一个词指明子命令，没有时用 `root`，第二个词把 `sum` 收窄到某个算法的
选项。末尾的 `__FILE__` 标记表示还应提供文件名补全。

bash 中：

```bash
# tsubaki completion
_tsubaki() {
    local cur="${COMP_WORDS[COMP_CWORD]}"
    local -a ctx=()
    local i out
    for ((i = 1; i < COMP_CWORD; i++)); do
        ctx+=("${COMP_WORDS[i]}")
    done
    (( ${#ctx[@]} == 0 )) && ctx=(root)
    out=$(tsubaki __complete -- "${ctx[@]}" 2>/dev/null)
    COMPREPLY=()
    if [[ -n $out ]]; then
        mapfile -t COMPREPLY < <(compgen -W "${out%__FILE__}" -- "$cur")
        [[ $out == *__FILE__ ]] &&
            mapfile -t -O "${#COMPREPLY[@]}" COMPREPLY < <(compgen -f -- "$cur")
    else
        mapfile -t COMPREPLY < <(compgen -f -- "$cur")
    fi
}
complete -o filenames -F _tsubaki tsubaki
```

zsh 中（把函数放进 `$fpath` 里的 `_tsubaki` 文件，或在 `compinit` 之后直接
source）：

```zsh
#compdef tsubaki
_tsubaki() {
    local out i
    local -a candidates ctx
    local has_file=0
    for ((i = 2; i < CURRENT; i++)); do
        ctx+=("${words[i]}")
    done
    (( ${#ctx[@]} == 0 )) && ctx=(root)
    out=$(tsubaki __complete -- "${ctx[@]}" 2>/dev/null)
    if [[ -n $out ]]; then
        if [[ $out == *__FILE__ ]]; then
            has_file=1
            out="${out%__FILE__}"
        fi
        candidates=(${=out})
        (( ${#candidates[@]} )) && compadd -- "${candidates[@]}"
        (( has_file )) && _files
    else
        _files
    fi
}
compdef _tsubaki tsubaki
```

`__complete` 没有输出时两个脚本都退回普通文件名补全，发布构建里它总是没有输出。
[USAGE.zh-cn.md](USAGE.zh-cn.md#shell-补全) 描述的 `-C` 扁平词表保持不变。

## 防御性检查脚本

实验性构建里，从动态 provider 的 ArgParser 脚本解析出的每个条目在加入命令行之前
都会检查一遍：

- 长名或短名与内建选项冲突是致命错误：本次运行会报告检查 provider 所需参数失败，
  并以致命状态码退出。
- 选项没有值上限（`max_value_count`）又没有 `no_variadic` 时，会警告它会一直吞到
  下一个选项为止。
- 定义 `group`（默认值之外）、定义 `no_consume`、以及定义位置参数，各记一条警告，
  不会中止运行。

这些检查只作诊断，随时可能变化。脚本怎么写、引来哪些警告都不影响结果：`group` 和
`consume` 会被强制重置，条目只被放进内部的动态组，`no_consume` 也会被改回照常消费
值。

## 彩蛋

实验性构建里可能有彩蛋，发布构建一定不会包含它。触发方式不在本文档中透露，可自行探索。
