# Tsubaki-Next 用法

[English](USAGE.md)

怎么运行 Tsubaki-Next：子命令、选项和示例。这些命令承诺的形状固定在
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md)，模块 ABI 在
[PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md)，构建与平台支持在
[README](../README.zh-cn.md)。

## 目录

- [名称](#名称)
- [概要](#概要)
- [描述](#描述)
- [选项](#选项)
  - [全局选项](#全局选项)
  - [sum 选项](#sum-选项)
  - [verify 选项](#verify-选项)
  - [预扫描与预演](#预扫描与预演)
  - [cmp 选项](#cmp-选项)
  - [参数解析](#参数解析)
  - [密钥哈希](#密钥哈希)
- [命令](#命令)
  - [sum](#sum)
  - [verify](#verify)
  - [cmp](#cmp)
  - [algo](#algo)
- [算法](#算法)
- [输入](#输入)
- [输出](#输出)
- [环境](#环境)
- [动态算法](#动态算法)
- [shell 补全](#shell-补全)
- [退出状态](#退出状态)
- [信号](#信号)
- [另见](#另见)

## 名称

tsubaki - 计算、校验和比较文件与目录树的校验和。

## 概要

```
tsubaki sum [-v] [-t<n>] [-k<key> | -K<file> [-T]] [-o<file>] [--crlf]
            [--prescan | --test] [-e<path>]... [-l<file>]... [-s] [-f]
            [-r<arg>]... [--restrict] [--provider=<path>]...
            <algorithm> <file|dir>...
tsubaki verify [-v] [-t<n>] [-k<key> | -K<file> [-T]] [-o<file>]
               [-u<algo>] [--show-cmd] [--prescan | --test] [--restrict]
               [--provider=<path>]... <checksum-file|->
tsubaki cmp [-c] [-o<file>] [--restrict] [--provider=<path>]...
            <left-list> <right-list>
tsubaki algo <algorithm>
tsubaki -h | --help
tsubaki -V | --version
tsubaki -a | --algorithm
tsubaki -C | --completions
```

## 描述

`sum` 算校验和，`verify` 复检 `sum` 写出的文件，`cmp` 比较两个这样的文件，
`algo` 解释一个算法。

- 一个输入是目录、文件或 `-`（stdin），三种可以混用，前提是别覆盖同一批文件：
  一棵树的遍历和同一棵树的清单是同一份记录的两次快照，不是两个输入。
- 稳妥的形状是：算法在前，所有输入一次给完，选项放最后：
  `tsubaki sum sha256 dir1 file2 - -e build -l another.txt`。
- 输入可以完全不给：`tsubaki sum sha256` 对空流计算，只打印报告块，每个计数都
  是 0。
- `verify` 复用校验和文件格式和 `-v`、`-t`、`-k`、`-K`、`-T`、`-o`、`-u`
  选项；`cmp` 复用该格式，只接受 `-o` 和 `-c`；`algo` 不接受选项。

子命令是必需的，四个名字固定（[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#命令行)）。

- `--help`、`--version`、`--algorithm`（`-a`）和 `--completions`（`-C`）是
  唯一不需要子命令的调用。
- `__complete` 是补全脚本用的隐藏子命令（见 [shell 补全](#shell-补全)），
  其余任何子命令位置上的词都是未知子命令。
- 这四个在参数校验之前检查，所以压过所有参数错误：`tsubaki -a junk` 打印
  算法表并退 0。

## 选项

`tsubaki --help` 也会按子命令分组列出这些选项，每项带一行说明；完整含义以下表为准。

### 全局选项

那四个标志不需要子命令；`--restrict` 和 `--provider` 可以和它们并列，也可以跟子命令，
单独出现时仍需子命令。它们都在参数校验之前检查。

| 选项                  | 含义                                                                             |
| --------------------- | -------------------------------------------------------------------------------- |
| `-h`、`--help`        | 打印帮助并退出                                                                   |
| `-V`、`--version`     | 打印版本并退出                                                                   |
| `-a`、`--algorithm`   | 打印算法及其是否密钥型，[provider](#动态算法) 还附带额外参数和模块路径，然后退出 |
| `-C`、`--completions` | 打印选项与算法词表，然后退出                                                     |
| `--restrict`          | 跳过环境变量目录的 [provider](#动态算法) 扫描；`--no-dpf` 是旧拼法；到处都可用   |
| `--provider=<path>`   | 额外加载一个 [provider](#动态算法) 模块；可重复                                  |

`-V` 第一行是 `<name> <version>`，例如 `Tsubaki 2.3.0`——要解析的就是这部分。
实验性构建——用 `TSUBAKI_BETA` 配置出来的那种——第一行一定含有单词 `beta`，
当前是在版本号后追加 `-beta`，例如 `Tsubaki-Next 3.1.0-beta`；这类构建是探索性
的，除了这一点之外没有任何契约，所以这里的任何内容以及
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md) 里的任何内容都可能改变或缺失。

下面那些 `Key: value` 行描述这次构建，名字列在
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#诊断输出)。`Platform` 给出操作系统、架构，
以及构建所链接的 libc 和标准库；构建不带密钥那一半时（OpenSSL 3.0 之前，或者
干脆不用 OpenSSL），`Built-in MAC` 读作 `no`，密钥型算法也不出现在 `-a` 里。

### sum 选项

| 选项                                          | 含义                                                                                                |
| --------------------------------------------- | --------------------------------------------------------------------------------------------------- |
| `-v`、`--verbose`                             | 在 stderr 上显示实时进度                                                                            |
| `-t<n>`、`--thread=<n>`                       | 工作线程数，正整数；默认硬件并发数（未知时 1）                                                      |
| `-k<key>`、`--key=<key>`                      | 密钥型算法的密钥；其它算法忽略并给出警告                                                            |
| `-K<file>`、`--key-file=<file>`               | 从文件（`-` 为 stdin）逐字节读密钥；普通摘要忽略                                                    |
| `-T`、`--text`                                | 把密钥文件（或 `-K -` 的 stdin）按文本读：CRLF 折成 LF，结尾 CR/LF 丢掉，其它 CR 保留；普通摘要忽略 |
| `-o<file>`、`--output=<file>`                 | 把结果写进文件（创建或截断）而不是 stdout；`-` 是 stdout，也是默认                                  |
| `--crlf`                                      | 仅 Windows：输出文件用 CRLF 换行；输出到 stdout 时忽略                                              |
| `-e<path>`、`--exclude=<path>`                | 遍历目录时跳过 `<path>` 及其下所有内容；可重复                                                      |
| `-l<file>`、`--list=<file>`                   | 从文件读取 `"<checksum> <path>"` 清单；可重复                                                       |
| `-s`、`--follow-symlinks`、`--allow-symlinks` | 跟随指向目录的符号链接                                                                              |
| `-f`、`--force-rescan`                        | 重算输入里已经列出的校验和                                                                          |
| `-r<arg>`、`--record=<arg>`                   | 把一个参数记进清单（可重复）；见 [sum](#sum)                                                        |
| `--prescan`、`--test`                         | 哈希前先扫描全部输入，或扫描完就停下不算；见[预扫描与预演](#预扫描与预演)                          |

### verify 选项

`verify` 接受 `-v`、`-t`、`-k`、`-K`、`-T`（`--text`）和 `-o`，含义同
[sum 选项](#sum-选项)，另外还有：

| 选项                            | 含义                                       |
| ------------------------------- | ------------------------------------------ |
| `-u<algo>`、`--use-algo=<algo>` | 用 `<algo>` 校验，而不用 `Algorithm:` 头部 |
| `--show-cmd`                    | 把内部 `sum` 命令行打到 stderr；排障用     |
| `--prescan`、`--test`           | 原样转给内部 `sum` 运行；见[预扫描与预演](#预扫描与预演) |

它不接受算法或文件位置参数，并以 64 拒绝 `-e`、`-l`、`-s`、`-f` 和 `-r`：
路径、`-u` 缺席时的算法、以及无条件重扫，全都来自校验和文件。

### 预扫描与预演

`sum` 与 `verify` 接受一个开关的两个长名：`--prescan` 和 `--test`。`verify` 把收到的
那个原样转给内部的 `sum` 运行。

`--prescan` 在算出第一个校验和之前，先把所有输入——直接给出的文件、目录遍历和
`-l` 清单——读进内存。对正常跑完的运行，结果与不加它时相同：同样的校验和行和
保留行、报告块里同样的错误条目、同样的退出状态；变化的只是行序，而行序本来就不
固定。开局知道总量（`N files in total.`）（`N` 是 1 的时候用单数 `file`）、开始
计算后只需排空队列，代价是启动更慢、内存随条目数增长。

```sh
tsubaki sum sha256 . --prescan
```

`--test` 走同样的预扫描，以及普通运行在开始哈希之前会做的每一步——参数、密钥和
线程检查，打开 `-o`，读取清单和遍历目录——然后停下，不做哈希。这些步骤里的错误
仍按平常的退出状态失败：`-o` 打不开仍退 `73`，扫描记到错误则退 `1` 而不是 `0`。
它是对“除计算以外一切”的试跑，因为什么都不算，永远不会退 `2`。输出文件仍会被
打开，结果流头部照写，读清单时该写的 `# Kept:` 行也照写，但后面没有校验和行，也没有
报告块。

```sh
tsubaki sum sha256 . --test
tsubaki verify sums.txt --test
```

stderr 上的进度提示（`Pre-scanning...`、`N files in total.`、`Calculating...`）是
诊断消息，文案不固定。使用 `--prescan` 或 `--test` 时，在扫描阶段按 `Ctrl-C` 会立即
以 `250` 退出；开始计算之后才适用下面那套优雅的中断处理。

### cmp 选项

| 选项                          | 含义                                               |
| ----------------------------- | -------------------------------------------------- |
| `-c`、`--canonical`           | 比较前把两边路径变绝对、解析符号链接、归一化分隔符 |
| `-o<file>`、`--output=<file>` | 把比较结果写进 `<file>` 而不是 stdout              |

`cmp` 只接受 `-o`、`-c` 和全局的 `--restrict`、`--provider`（后者在 `cmp` 下没有
作用），并以 64 拒绝 `-v`、`-t`、`-k`、`-K`、`-T`、`-e`、`-l`、`-s` 和 `-f`。它从不
计算任何东西，所以它的两个位置参数是结果文件，不是要算的路径。

### 参数解析

值的写法照惯例：长选项用 `=`，短选项的值可以粘连，也可以堆叠。不接受值的选项会
吞掉后面的那一个参数。

```sh
tsubaki sum sha256 . --exclude=build -lanother.txt
tsubaki sum hmac_sha256 . --key=secret
tsubaki sum sha256 . -svo./sum.txt     # -s -v -o ./sum.txt
```

有两处与 getopt 式解析器不同：

- `-e` 和 `-l` 可以取多个值，规则同 Python `argparse` 的 `nargs='+'`，而不是
  一开关一值：分开写（`-e a b c`）会一直吃普通参数，直到下一个开关，适合手敲
  命令；贴在一起写（`--exclude=a`、`-ea`）只取贴上的那一个值，后面的一概不动，
  适合脚本集成。
- `tsubaki sum sha256 . -e a b c -l list1 list2` 是三个排除和两个清单。`-e` 在
  `-l` 前停下，因为 `-l` 是已注册的选项名；文件列表在最后，所以这两个留下的
  东西仍然能到它那里。
- `tsubaki sum sha256 . --exclude=build src` 只排除 `build`，`src` 是要计算的
  路径；要排除多个就重复写开关。

tsubaki 不认识的开关不是选项错误：它留作普通参数，被当成路径处理，所以
`--exlude=build` 会作为缺失文件失败。stderr 上立刻给出诊断，错误块里也记下一条，
运行以 1 退出。程序不会去猜原本想写哪个开关，所以拼错能通过解析，稍后作为缺失
路径失败；补全（[shell 补全](#shell-补全)）会在那之前把正确的拼法摆到你面前。

### 密钥哈希

密钥来自两个地方之一，绝不会同时来自两处。

- `--key` 把它当字面字符串：参数字节原样使用，不做 hex 或转义解码，所以
  `-k 00ff` 是四字节密钥 `0`、`0`、`f`、`f`。
- `--key-file` 从文件读，路径为 `-` 时从 stdin 读。整个流被读出，字节原样成为
  密钥，所以 `echo secret > key` 得到的是 `secret` 加一个换行（七字节），不是
  `secret`；`xxd key | tail` 能告诉你真正的密钥是什么。
- 文件缺失、不可读或为空以 66 退出。
- `-T`（`--text`）改成按文本读：每个 CRLF 折成 LF，结尾剩下的 CR 或 LF 全部
  丢掉，其它 CR 留在密钥里。于是 `secret\r\n` 和 `secret\r` 都得到 `secret`，
  `a\r\nb\r\n` 得到 `a\nb`；它从不改写 `--key` 字面量。

`-k` 与 `-K` 同时出现以 64 拒绝，`-K -` 与一个 `-` 输入同时出现也一样：stdin
只能被点名一次。用普通摘要时，`-k`、`-K` 和 `-T` 被忽略并给出警告，密钥文件
根本不会被打开。

`--key` 把密钥放上命令行：进程运行期间，机器上任何用户都能从 `ps` 或
`/proc/<pid>/cmdline` 读到它，shell 还会在历史里留一份。

`--key-file` 让密钥不进这两处，但文件本身只和它的权限一样私密（用
`chmod 600`）。无论哪种方式，密钥在运行期间都留在进程内存里，并且绝不会出现在
结果中——除非用 `-r` 记录下来。不要在共享主机上用真密钥。

## 命令

### sum

不给输入时，`sum` 只打印报告块。`none` 会遍历输入但不计算任何东西。

一次运行对所有文件用同一个密钥；要在两个密钥下检查同一棵树，跑两次。密钥型
BLAKE2 对密钥长度有上限：`blake2b512_mac` 最多 64 字节，`blake2s256_mac` 最多
32；超长的密钥在打开任何文件之前就以 64 退出。HMAC 不限长度。

密钥型结果照常打印为 `<checksum> <path>`，没有任何标记说明某行是密钥型；只有
报告块里的算法名能把 HMAC 文件和摘要运行区分开。

**记录参数。** `sum` 能把以后再跑 `verify` 需要的开关写进清单，免去重敲：

```sh
tsubaki sum blake2b image.bin -r--length=32 -o sums.txt
tsubaki verify sums.txt                 # rehashes with --length=32
```

- 每个 `-r`（`--record`）的值都会变成清单末尾、报告块之后的一行
  `# Argument:`，并且也参与写入它的那次运行。
- 把值粘在开关上（`-r-v`、`-r--length=32`）：只有 tsubaki 不认识的词才会被当作
  独立参数拿走，所以 `-r -v` 什么也不记录，只给这次运行开 verbose；而 provider
  的 `--length` 是个值，`-r --length 32` 会把两个词都记下。
- 像 `-r 4` 这样的裸词会被记录，之后每次回放都把它当成路径；值首尾有空格时
  自带引号：`-r"'  name  '"`。
- `-r` 属于 `sum`；其它子命令会以 64 拒绝它。
- provider 的开关在分离形式下是安全的：`-r --variant posix` 记录开关和它的值，
  `posix` 不会被当成路径，所以 `tsubaki sum crc32 . -r --variant posix` 可以照写。

行的语法在 [CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#verify-回读的头部)。

记录开关，别记录秘密：被记录的 `-k` 在清单里是明文，`verify --show-cmd` 也会
把密钥连同内部命令一起打出来。程序不会拒绝它。

### verify

`verify` 重新读取 `sum` 写出的校验和文件，对其中每个路径重新计算：

```sh
tsubaki verify sums.txt                 # prints the refreshed checksums
tsubaki verify sums.txt -o new.txt      # writes new.txt
tsubaki verify sums.txt -u sha256       # uses sha256 instead of the header
cat sums.txt | tsubaki verify - -u sha256   # reads the listing from stdin
```

清单可以是 `-`（stdin）。其它任何存在的路径都按流读取，所以 FIFO 或
`/dev/fd/N` 也能用。流式清单没有可以预先读到的头部，因此必须给 `-u`，否则以 64
退出；stdin 只能被点名一次，所以 `-K -` 不能和 `-` 清单同时出现。结果默认写到
stdout，`-o` 指定文件时改写文件。

算法取自 `# Algorithm:` 头部，除非 `-u`（`--use-algo`）点了名。强制指定的名字
会在 stderr 上声明并完全取代头部，所以它也能接受完全没有头部或头部过期的清单；
未知名字以 64 退出。`-u` 可以点名 `none`，但那样什么也不会计算：每个路径都停在
`Not hashed` 并按 unsure 计数。路径、`<NONE>` 标记和注释行按 `-l` 的规则读取，
但每个校验和都会重算——`verify` 隐含 `--force-rescan`。头部规则在
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#verify-回读的头部)。

输出与一次 `sum` 运行同形：先是 `<checksum> <path>` 行，然后是多两个计数的报告块。

- _changed_：文件里存的校验和与重算出的不一致。
- _unsure_：这次运行无法判断——清单没给它校验和（`<NONE> <path>`），或者根本
  没能计算（被中断、失败，或算法是 `none`）。

受影响的路径跟在结果流里每个计数下面；stderr 上那份报告省略它们。`Changed` 或
`Unsure` 非零就以 2 退出，脚本不必读报告就能把“查过了但对不上”和干净通过区分
开；被中断的运行仍是 130，记录到错误仍是 1。

密钥型算法必须再给一次密钥，因为清单记算法名不记密钥；例外是用 `-r` 记录
下来的密钥，[sum](#sum) 不建议这么做。

- 不同的密钥算出不同的校验和，所以错的密钥表现为每个文件都变了，而不是报错；
  带额外参数的[动态算法](#动态算法)同理：`-u` 只点名算法，`sum` 不会自己记录
  那些参数。
- 用 `none` 写出的清单会被拒绝（退 64），因为里面没有可比的校验和；`-u` 换成
  任何别的算法都能继续，而 `-u none` 会运行并把每个路径留作 unsure。
- `-o` 不能指向输入文件（退 64），否则输入会在被读取之前截断。

`# Argument:` 注释是 `verify` 在内部重建的 `sum` 命令行里的一个词，所以把选项和
它的值写成一个词（`--length=128`），或者按这个顺序写成两行：

```sh
printf '# Argument: --length=128\n' >> sums.txt
printf '# Argument: -t\n# Argument: 4\n' >> sums.txt
```

引号是保留值首尾空格的唯一办法。这些行只从普通文件读取：流式清单会静默丢掉
它们。`-l` 从不读它们；只有 `verify` 读，并把它读到的写回去，好让参数延续到
下一次运行，而 `--show-cmd` 把内部命令行打到 stderr，别的什么都不做。完整语法在
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#verify-回读的头部)。

### cmp

`cmp` 读取 `sum` 写出的两个结果文件，报告它们的差异：

```sh
tsubaki cmp old.txt new.txt               # prints the comparison
tsubaki cmp old.txt new.txt -o diff.cmp   # writes diff.cmp
```

两个输入都用校验和文件格式，`#` 行（包括整段报告块）被忽略。不是
`<checksum> <path>` 对的行——包括裸路径——以及 `<NONE> <path>` 行会被记为错误并
剔除，因为没有校验和可比。两个文件里可以有一个是 `-`（stdin），但不能都是。

校验和按小写十六进制比较，所以大写写法不算变化。只比较校验和字符串：用不同
算法或不同密钥写出的清单没有任何共同校验和，于是每个路径都读作已修改，没有
任何路径 matched、moved 或 deleted。同一路径在一个清单里重复且校验和相同，只
比较一次；同一路径校验和不同，以 64 退出。

不加 `-c` 时路径按原样比较，所以 `./a.txt` 和 `b/../a.txt` 是不同路径。加 `-c`
（`--canonical`）时两边先变绝对路径、解析符号链接、归一化分隔符；已删除的文件
无法规范化，于是按原样比较并报一条错误。

结果默认写 stdout，`-o` 指定文件时改写文件，并在 stderr 上提示该文件名；`-o`
不能指向任何一个输入（退 64）。各段之间重复出现的 `# L = ..., R = ...` 行是
两个输入的名字；开头会往 stderr 也写一份，这样结果写进文件时它仍可见。打印哪些
段、每段什么意思，见
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#比较输出)。

`cmp` 从不计算、遍历或扫描：它只读两个文件，所以 `Ctrl-C` 直接杀掉进程。

### algo

`algo <algorithm>` 打印一个名字是什么：`Source:`、摘要宽度、密钥格式和备注，以及
provider 自己声明参数时它接受的整段 ArgParser 脚本。它不接受选项也不接受文件。
布局见 [CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#诊断输出)。

## 算法

`none` 只列出文件：不计算任何东西，每个文件都记为 `Not hashed`。其它名字要么是
普通摘要，要么是密钥哈希。

普通摘要：

```
md5  sha1  sha224  sha256  sha384  sha512  sha512_224  sha512_256
sha3_224  sha3_256  sha3_384  sha3_512  blake2b512  blake2s256
```

密钥哈希：

```
hmac_md5  hmac_sha1  hmac_sha224  hmac_sha256  hmac_sha384  hmac_sha512
hmac_sha512_224  hmac_sha512_256  hmac_sha3_224  hmac_sha3_256
hmac_sha3_384  hmac_sha3_512  blake2b512_mac  blake2s256_mac
```

密钥型算法不带密钥会以 64 退出并给出 `needs a key` 消息；给普通摘要的密钥会被
忽略并给出警告。

内建名字分两档——28 个全有、只有 14 个摘要——带得比这一档多也行；不带 OpenSSL
的构建只是兼容性选项，不是正常用法，它不带任何内建算法。每个名字的含义见
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#算法名)。

`-a`（`--algorithm`）打印内建名字和 provider 表；`--help` 也会列出名字，按内建
摘要、内建 MAC、动态算法分组。

## 输入

命令行上的文件和目录被直接扫描。

清单文件（`-l`，或经 `-` 从 stdin）逐行读取，每行都是 `<checksum> <path>` 对：
只有一种格式，不是两种。单独的 `-` 和 `-l -` 是一回事——一个把它当输入源，另一
个把它当 `-l` 的文件名，两者都读 stdin。清单行里的目录会被拒绝，而不是展开：
只有命令行上的目录参数才会被遍历。以 `#` 开头的行即使本意是路径也是注释，所以
名为 `#name` 的文件要写成 `./#name` 或用绝对路径。

保留的行——校验和来自清单的行——原样写出，不计算，也不出现在报告计数里。不加
`-f` 时它不会被重算，`sum -l old.txt` 只是把旧校验和抄下来；加了 `-f` 则清单里
每一行都重算，不只是目录没有覆盖到的文件。裸路径组成的文件不是清单，会被报成
错误，而不是去猜。`<NONE> <path>` 同样被接受为输入，所以一次运行的输出可以用
`-l` 喂回去，只重做那些没算过的文件。

行语法、空白与分隔符规则以及转义在
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#校验和文件格式)。要计算裸路径文件，给每行
加 `<NONE> ` 前缀，或者在命令行上传进去：

```sh
sed 's/^/<NONE> /' paths.txt | tsubaki sum sha256 -
xargs -d '\n' tsubaki sum sha256 < paths.txt   # GNU xargs; keeps spaces
```

`$(cat paths.txt)` 也行，但仅在没有路径含空格时：shell 会在 tsubaki 看到之前把
结果按空白拆开。

排除项按路径而不是模式匹配：排除项会和目录遍历中遇到的每个条目比较，所以
`-e build` 丢掉那棵子树，而 `-e '*.tmp'` 什么都匹配不到。它们只影响目录扫描——
命令行上点名的文件、或清单里读到的文件，即使被排除也照样计算——而排除项如果
就是被扫描的目录本身或它的父目录，匹配不到任何东西，会被静默忽略。不要用 `-e`
去掉一个你同时也作为输入传进去的目录。

命令行上或清单里点名的设备或 FIFO 会被打开并按流读取：`/dev/null` 算作空内容，
`/dev/stdin` 算 stdin 上到达的内容，进程替换来的 `/dev/fd/N` 也行。这样的流可能
阻塞或永不结束；见[信号](#信号)。socket 读不了，点名它是错误。目录遍历则只产出
普通文件：遍历途中遇到的设备、FIFO 或 socket 会被跳过，连错误条目都不留，所以
`sum sha256 ~` 不会卡在别人留下的管道上。Windows 没有 `/dev`，那些名字在那边是
普通路径，命名管道则像任何其它路径一样打开。

重复条目不会合并：同一路径点两次就处理两次。程序也不拦着输入互相重叠，同一路径
可能带着两个校验和记进清单，那是未定义行为——见
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#校验和文件格式)。稀疏文件按其逻辑长度
计算：空洞读作零，所以 1 TB 的稀疏镜像仍要花 1 TB 的读取，哪怕它在磁盘上只占
几 MB。

## 输出

结果默认写 stdout，`--output` 指定文件时改写文件。

结果流、`# tsubaki checksum result` 头、报告块及其九个键固定在
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#结果流) 和
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#报告块)。那里没有固定的只是排版——冒号后
的空格、`Duration` 的打印方式、结果行的顺序。

错误、警告和提示写到 stderr，每条都含有级别词 `ERROR`、`WARN` 或 `INFO`。级别词
周围的字符（方括号、对齐空格）、颜色以及消息文字不固定，请以退出状态和 stdout
的错误消息、而不是文字为准；`DPF Error:` 行和结果流里的块是例外，见
[动态算法](#动态算法)。

任务流记录的错误——缺失的路径、打不开的清单、扫描或校验和失败——在发现时还会
立即作为 logger 消息写到 stderr，同时照旧进末尾的报告块。`--output` 写文件时，
stderr 上那份摘要仍不带逐条错误块，但那些消息早已在发生时打出来了。

行按完成顺序出现，不是输入顺序，所以多 worker 时顺序每次运行都可能变。路径按
扫描器产出它的样子打印：`.` 下找到的条目是 `./name`，清单条目按原文。没算的
文件——被中断、`none` 算法、或者通过扫描后打开/读取/计算失败——显示为
`<NONE> <path>`，最后一类同时计入 failed。

缺失的路径在从任务流取出时被丢弃：没有结果行，没有计数，只有错误块里一条，运行
仍退 1；清单里写的目录也按同样方式拒绝。错误也不一定来自校验和失败——缺失的
输入路径、打不开的清单文件、不存在的排除项也会落进错误块，所以一次运行可以
`Failed: 0` 却仍退 1。

`--output` 指定文件时，报告块会额外写一份到 stderr，不带逐条错误消息，这样结果
进文件时摘要仍在终端上可见。打开 `-v` 时，进度指示器只写 stderr，绝不进结果流；
排版、文字和刷新频率都不进入契约，可能变动。

写入失败——磁盘满、描述符坏、文件所在挂载被移除——以 `73` 退出；结果流在运行
结束时检查。如果结果写往一个读端已经关闭的管道，进程改为被 `SIGPIPE` 杀掉
（shell 报 141），所以到不了 `73` 那条路。

## 环境

`TSUBAKI_DYNAMIC_PROVIDER_PATHS` 列出扫描 provider 模块的目录，用 `:` 分隔
（Windows 上是 `;`）。每个目录递归遍历，扩展名匹配的每个文件都被当作 provider
试一次（`libx.so.1` 会被跳过）；空段忽略。未设置表示不扫描，`--restrict` 让本次
运行忽略它。

被搜索目录里的每个模块在每次运行时都会被打开、解析符号，`--help` 也不例外，所以
列表要短：把想要的 provider 放在自己的目录里，把变量指向那里。发行压缩包会把为
目标构建好的 provider 放在二进制旁边的 `providers/` 目录里，把变量指向它就够
拿到全部。

## 动态算法

不在内建的算法可以来自共享模块：POSIX 上是 `.so`，Windows 上是 `.dll`。不是自己
构建的模块，放进 `TSUBAKI_DYNAMIC_PROVIDER_PATHS` 之前值得先看看：

```sh
tsubaki -a                  # everything loaded, and the path each came from
tsubaki algo blake3         # width, key, note, and the switches it claims
```

`--provider <path>` 可以不依赖 `TSUBAKI_DYNAMIC_PROVIDER_PATHS` 直接加载模块，作为
目录扫描之外的补充；可重复：

```sh
tsubaki -a --provider ./blake3.so --provider ./crc32.so
tsubaki sum plain ./file --provider ./plain.so
```

每个 `--provider` 只取一个值，模块路径要带目录（`./x.so`、
`/opt/providers/x.so`），裸文件名会原样交给系统加载器，通常解析不到。

`--restrict` 只跳过环境变量目录扫描，不跳过 `--provider`。`--provider` 指定的
模块打不开或不是 provider 时会报一条 `DPF Error:`；目录扫描遇到这类文件仍然
保持沉默。`--provider` 是全局选项；`cmp` 不加载 provider，所以在 `cmp` 下没有
作用。`-a` 和 `algo` 会像对待扫描到的 provider 一样列出它和它的路径；补全与
`-C` 也会包含自带参数脚本的 provider 的选项词。

`algo` 打印模块路径，provider 声明了参数时还打印它接受的整段脚本——足以看清
这个路径是不是你要的那份、它会占用哪些开关。遵循契约的 provider 还会在那段文字
里写上自己的项目或 URL；上面那行 `Source:` 是 tsubaki 自己的，只会携带路径。它
会为了回答而加载模块，所以它告诉你的是模块的声称，不是它可不可信：`algo` 的回答
只有 `No information provided.` 的模块什么也没说自己，除非你知道文件来自哪里，
不要用这种模块。
- **名字在哪里生效。** 任何接受算法名的地方，包括 `verify` 的 `-u`。内建名字
  永远赢：报告内建名字的模块在加载时就被拒绝，进不了表，所以模块无法遮蔽
  `sha256`。
- **重名。** 目录扫描里两个模块报同一个名字时，先加载的赢：先看
  `TSUBAKI_DYNAMIC_PROVIDER_PATHS` 的顺序，再看每个目录内部的遍历顺序。
- `--provider` 显式加载的模块覆盖已加载的同名 provider（无论来自扫描还是更早的
  `--provider`）。
- **密钥。** 密钥型 provider 和任何内建密钥型算法一样索要密钥
  （`needs a key`，退 64）。
- **额外命令行参数。** 需要多于一个文件名的算法可以声明自己的开关，
  `tsubaki algo <name>` 打印说明它们的脚本。这些开关放在算法名之后，`verify`
  会把它不认识的都转过去，所以 `verify -u shake128 file.sum -L 128` 也能用；
  provider 的开关先匹配，所以不能复用 `tsubaki` 自己的字母。清单记录算法名，
  但这些参数除非用 `-r` 记录否则不会进清单（见 [sum](#sum)），`verify` 推断不
  出来，漏掉或改动它们会让模块用别的设置计算，于是每个条目都读作已变更。

**出问题的时候。** 加载问题意味着那个模块本该提供的算法缺席，但扫描从不改变
退出码，也从不打断运行：命令照常给出没有该模块时的结果。每个问题都是 stderr 上
的一行 `DPF Error:`，打印在任何其它输出之前；行形状、携带的代码以及扫描何时运行
在 [CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#dpf-error-行)。

写 provider——要导出哪些符号、摘要缓冲区上限、构建要求、参数脚本语法——见
[PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md) 和 `include/dpheader.hpp`。现成的
provider 在
[Tsubaki-Sample-Providers](https://github.com/Lawrence-Charland/Tsubaki-Sample-Providers)
里，是一个 CMake 工程；那个仓库的 README 列出了它带的东西。

`--algorithm` 把找到的东西列在第二张表里，列为 `ALGORITHM`、`KEYED`、
`EXTRA ARGS` 和 `SOURCE`，什么都没找到时也照样打印。`SOURCE` 是模块路径，两个
目录各有一份同一算法的构建时，陈旧的那份一眼可辨；`EXTRA ARGS` 在模块自带命令
行参数时是 `YES`。布局和它的计数在
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#诊断输出)。

## shell 补全

补全脚本在仓库的 `completion/` 下：
[tsubaki-completion.bash](../completion/tsubaki-completion.bash) 和
[tsubaki-completion.zsh](../completion/tsubaki-completion.zsh)。

- `cmake --install` 把它们装到 `share/bash-completion/completions/tsubaki` 和
  `share/zsh/site-functions/_tsubaki`；用 `tools/install.py` 安装时也一样。

bash 里 `source` 前者（装好后就是上面那个路径）；zsh 把后者作为 `_tsubaki` 放进
`$fpath` 里的目录，或在 `compinit` 之后直接 source。脚本同时支持 source 和 fpath
自动加载。

补全由隐藏子命令 `__complete` 驱动：它针对未写完的命令行返回以空格分隔的候选
词。`--prev=<词>` 传入光标前紧邻的那个词，光标前的词经 `--` 作为位置参数传入；
末尾的 `__FILE__` 标记表示还应提供文件名补全。这个接口不承诺跨版本兼容——唯一
的契约是随某个版本分发的补全脚本与该版本的 `__complete` 配合工作，见
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#补全)。

依赖 `-C`（`--completions`）的旧式补全不建议使用；`-C` 仍然保留、不弃用：
`tsubaki --restrict --completions` 能方便地列出这个构建的全部选项，适合用来
定义选项支持范围。`-C` 把选项名、算法名和已加载的 provider 打成一行；这一行
包含什么、`--restrict` 从里面去掉什么，见
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#诊断输出)。

## 退出状态

代码固定在 [CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md#退出状态)：

- `0` —— 干净。
- `1` —— 记录到错误。
- `2` —— `verify` 发现了问题。
- `64` —— 命令行错误。
- `66` —— 输入不可读。
- `70` —— 启动失败。
- `73` —— 写入失败。
- `130` —— 被中断。
- `250` —— 中止，可能来自五次 `Ctrl-C`，也可能来自预扫描阶段的 `Ctrl-C`。
- `255` —— 意外异常。

`--help` 和 `--version` 退 0。被中断的运行即使什么都没出错也退 130，所以 `1`
仍然意味着真的出错，`2` 只意味着 `verify` 有东西要报告。

完全不带参数的命令行有一套自己的处理。Windows 上 exe 往 stderr 写两行提示，等
一次按键，以 `64` 退出——双击运行的 exe 否则会在任何人读到错误之前关掉控制台。
其它平台把同样的空命令行当作缺子命令拒绝，同样是 `64`。

## 信号

第一次 `Ctrl-C` 停止运行。

- 还没开始处理文件的 worker 在碰它之前停下：路径仍被取出、写成 `<NONE>`、计为
  `Not hashed`，所以报告对扫描器产出的每个文件都有交代。
- 内建算法也会在文件中途放弃，因为每处理 64 KiB 之前都会检查信号，所以大文件、
  设备或 FIFO 立刻结束。那个文件同样是 `<NONE>` 和 `Not hashed`，不是 failed，
  也不为它记录错误。
- 动态 provider 无法这样停下——provider ABI 不带信号——所以运行会等它正在算的
  文件结束。
- 阻塞在 `open()` 里、或阻塞在一次永不返回的读取里的 worker 没机会检查，所以单次
  `Ctrl-C` 停不住它。

按五次 `Ctrl-C` 则彻底放弃：处理器往 stderr 写一条固定消息，当场调用
`_Exit(250)`。之后什么都不刷新，所以输出可能在报告块之前结束，计数也丢了。

使用 `--prescan` 或 `--test` 时，在预扫描阶段按 `Ctrl-C` 会立即以 `250` 中止，
不会走上面那套优雅处理；开始计算之后才适用。

这让被中断的运行可以续做。把输出文件当作 `-l` 输入喂回去：已经带校验和的行原样
保留，`<NONE>` 行重新计算。报告块以 `#` 开头，所以会被忽略，文件可以直接用。

## 另见

`sha256sum(1)`、`b2sum(1)`、`cksum(1)`、`openssl(1)`。模块契约在
[PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md)；本页交给它的固定形状在
[CONTRACTS.zh-cn.md](CONTRACTS.zh-cn.md)。
