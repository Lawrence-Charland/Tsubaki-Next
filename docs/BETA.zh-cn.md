# Tsubaki-Next 实验性功能

This document is Chinese-only; there is no English version.

实验性构建多出或改动的地方。实验性构建指在 `dev` 分支上用 `TSUBAKI_BETA` 配置出来的
构建；构建系统在其它分支、以及没有 `.git` 的源码树上会拒绝这个选项。它没有任何契约，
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

## 增强的补全

实验性构建多出一个隐藏子命令 `__complete`，为未写完的命令行返回以空格分隔的候选
词。光标之前已输入的词通过 `--` 作为位置参数传入，形如选项的上下文词不会被当成
选项；`--prev=<词>` 传入光标前紧邻的那个词，用来判断光标是否落在某个选项的值上。
第一个词指明子命令，没有时给出子命令与全局选项，第二个词把 `sum` 收窄到某个算法的
选项。末尾的 `__FILE__` 标记表示还应提供文件名补全。

bash 中：

```bash
# tsubaki completion
_tsubaki() {
    local cur="${COMP_WORDS[COMP_CWORD]}"
    local -a ctx=() args=()
    local i out
    for ((i = 1; i < COMP_CWORD; i++)); do
        ctx+=("${COMP_WORDS[i]}")
    done
    (( COMP_CWORD > 1 )) && args=(--prev="${COMP_WORDS[COMP_CWORD - 1]}")
    out=$(tsubaki __complete "${args[@]}" -- "${ctx[@]}" 2>/dev/null)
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
    local -a candidates ctx args
    local has_file=0
    for ((i = 2; i < CURRENT; i++)); do
        ctx+=("${words[i]}")
    done
    (( CURRENT > 2 )) && args=(--prev="${words[CURRENT - 1]}")
    out=$(tsubaki __complete "${args[@]}" -- "${ctx[@]}" 2>/dev/null)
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

`__complete` 没有输出时两个脚本都退回普通文件名补全。发布构建里没有这个子命令，
调用会按未知子命令报错退出；脚本丢弃 stderr，所以仍退回文件名补全。
[USAGE.zh-cn.md](USAGE.zh-cn.md#shell-补全) 描述的 `-C` 扁平词表保持不变。

## 彩蛋

实验性构建里可能有彩蛋，发布构建一定不会包含它。触发方式不在本文档中透露，可自行探索。
