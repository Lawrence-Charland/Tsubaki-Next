# Tsubaki-Next 架构

[English](ARCHITECTURE.md)

本文讲的是 tsubaki 本身。provider 模块必须遵守的契约见
[PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md)；面向用户的行为——选项、格式、
退出状态——见 [USAGE.zh-cn.md](USAGE.zh-cn.md)。本文只讲这些行为怎么实现，不再
复述规则。

## 概览

`sum` 和 `verify` 是一条拉取式流水线：生产者交出路径，汇流把它们合并，工作线程
计算校验和，每个结果由工作线程写成一行。

```
argv --> main --> entrance --> cmdline --> sum_main --> dirscanner-----+
                                           |--> listscanner------------+--> fanin --> work_manager --> out
                                           |--> cached_taskstream------+
                                                                                      |
                                                                                      +--> printer (stderr)
                                                                                      +--> work_result --> report
                                                                                      +--> checksum_api --> digest / MAC / provider
```

`sum_main()` 用算法和密钥构造一个 `checksum_api` 交给 `work_manager`；每个工作线程
都经 `calc()` 计算，由它分派到普通摘要、MAC 或者 provider。

中间没有“文件列表”这种对象：路径一被工作线程取走就开始算，所以输出顺序就是完成
顺序。

`cmp` 不走这条流水线，它把两份清单读进内存，都读完了才下结论：

```
argv --> main --> entrance --> cmdline --> cmp_main --> listscanner x2 --> entries --> compare --> out
```

`algo` 根本没有流水线，只解析一个名字再打印出来：

```
argv --> main --> entrance --> cmdline --> algo_info --> get_info_builtin()
                                                     \--> dpf_instance --> provider::algo_info
                                                                           \--> provider::arg_def
```

`provider::algo_info` 是模块的 `tsubaki_algo_info()`；`provider::arg_def` 是它的
`tsubaki_arg_definition()`，原样印在 `ArgParser script:` 那一行下面，而且只在
`tsubaki_need_more_args()` 回答“是”的时候才去问。

四个驱动都在同一个可执行文件里：一个功能是一个子命令，不是第二个二进制。

## 目录

- [启动与分发](#启动与分发)
- [校验](#校验)
- [比较](#比较)
- [命令行层](#命令行层)
- [任务流层](#任务流层)
- [线程安全规则](#线程安全规则)
- [哈希计算](#哈希计算)
- [工作线程、进度与报告](#工作线程进度与报告)
- [输出流](#输出流)
- [并发模型](#并发模型)
- [退出码](#退出码)
- [数据流示例](#数据流示例)
- [扩展点](#扩展点)
- [构建系统](#构建系统)
- [源码映射](#源码映射)

## 启动与分发

`main()`（`src/common/main.cpp`）只把 `tsubaki_entrance()` 包在 try/catch 里，逃出的
异常映射成 255，并把四个标准流（`std::cin`、`std::cout`、`std::cerr`、
`std::clog`）交给它；核心代码不读写全局 iostream。`tsubaki_entrance()`
（`src/common/entrance.cpp`）用 `def_args()` 解析 `general` 组——`subcmd`
位置参数加上 `--help`、`--version`、`--algorithm`、`--completions`、`--restrict`
（旧名 `--no-dpf`）；`def_args()` 声明在 `include/cmdline.hpp`，定义在
`src/common/cmdline.cpp`。
四个标志在校验之前处理；给了 `--restrict` 时，在扫描发生之前把
`dpf_instance::allow` 置为 false。`fine()` 校验完 `general` 后，`subcmd` 选择
`sum_main()`、
`verify_main()`、`cmp_main()` 或 `algo_info()`；其它值退出 64。`sum` 模式下，
`-r`/`--record` 的取值会变成 `# Argument:` 行交给 `sum_main()` 写在清单末尾，同时
用 `add_token()`、`reparse()` 塞回命令行，让本次运行也生效；其它子命令一律拒绝这个
选项。四个标志之间的用户可见优先级见 [USAGE.zh-cn.md](USAGE.zh-cn.md#用法)。

`sum_main(cmdline, internal)` 评估 `sum` 组（`internal` 为真时再加上 `sum_int`，
`verify` 就是这样传入隐藏标志的），校验条目，读取算法/密钥/线程数/输出，把每个输入
变成生产者，然后运行 `work_manager`。最后打印报告，退出码按
[USAGE.zh-cn.md](USAGE.zh-cn.md#退出状态) 里的规则映射。

## 校验

`verify_main()` 是套在 `sum` 上的薄驱动，而不是第二套流水线：

- 它先确定算法——给了 `-u`/`--use-algo` 就用它，否则取 `# Algorithm:`
  注释（`get_comment_values()`），多次出现时必须同名，否则退出 64——再重新拼出内部
  `sum` 命令行：已确定的算法、`-l <输入>`、`--force-rescan`、隐藏的 `--verify` 标志，
  按原样转发的
  `-t`、`-k`、`-K`、`-T`、`-o`、`-v`，清单里的 `# Argument:` token（按文件顺序），
  最后是它没认出的位置参数（provider 自己的开关就是这样送进去的）。`--show-cmd`
  会把这条命令线打到 stderr。读到的 `# Argument:` token 还会交给 `sum_main()`
  写在刷新后清单的末尾，下次校验直接沿用。`-u` 不会被转发，因为它在这之前就已经
  解开。
  哪些输入和文件头会被拒绝、各自返回什么退出码，见
  [USAGE.zh-cn.md](USAGE.zh-cn.md#校验)。
- `listscanner` 从每条 `<校验和> <路径>` 行填入 `task_token::sum`。工作线程忽略
  大小写地比较：`sum` 为空或该行是 `<NONE>` 的记入 `unsure`，不相同的记入
  `changed`；没有被真正计算哈希的路径同样记入 `unsure`。刷新后的清单可以再次校验。

## 比较

`cmp_main()` 完全不计算哈希，两份清单都读完之后才下结论。除 `listscanner` 之外，
它与流水线没有共用代码，本可单开一个二进制；留在这里只是不想多一份维护成本。

- 它评估 `cmp` 组（`--canonical`、`to_compare`、`-o`），先定输出端：没给 `-o` 或
  给的是 `-` 时用 stdout，否则用指定文件并在 stderr 上提示。输出能指向哪些输入、
  打不开时怎么退出，见 [USAGE.zh-cn.md](USAGE.zh-cn.md#比较)。
- 每份清单都经 `rescan = true`、`trust = true` 的 `listscanner` 读入：校验和来自
  清单，文件类型过滤关闭（路径可能已被删除），没有校验和的行记一条错误。分隔符后面
  紧跟的 `*` 是 `sha256sum --binary` 的二进制标记，会被丢掉。
- 校验和统一转成小写；除此之外没有任何东西标识一个校验和。给了 `-c` 时，每条路径
  先经 `std::filesystem::canonical()`；路径不存在时保留未规范化的写法，并记录错误。
- 先丢掉同一侧同一路径的重复项；同一侧同一路径带着不同校验和会被拒绝。然后按路径
  排序遍历，把两侧同路径的条目配成 `[!]`（修改）或 `[=]`（相同）。剩下的按校验和
  排序再走一遍：只被一侧持有的变成 `[U][L]`/`[U][R]`，两侧共有的校验和各成一个带
  编号的 `[D][n]` 组。
- 各节顺序是修改、移动、删除/新增、相同，最后写 `[E]` 错误。流像 `sum` 一样刷出
  并检查。

## 命令行层

解析交给 `LC-ArgParser`：一个独立的 C++17 库，放在 `external/LC-ArgParser`
子仓库里，作为源文件编入。
Tsubaki-Next 只用 `ap_instance`、`ap_entry`、`ap_defkey`；
`include/cmdline.hpp` 只描述本程序的命令行，`def_args()` 与 `error_prompt()`
的定义在 `src/common/cmdline.cpp`。

- `pre_parse()` 给 token 打风格标记。匹配不到任何条目的 `-x`/`--foo` 是
  `simple`，`reparse()` 时还会被重新切分；`--` 之后的词是 `forced_simple`，
  重新切分时原样跳过，所以它永远只是位置参数。拼错的选项因此落到位置参数上，
  而不是报成选项错误，`--` 后面的内容也不会在 provider 注册后被重新认作选项。
- 长选项是 `--name=value`，短选项是 `-ovalue`；分离式取值一直收集到下一个开关或
  条目的取值上限，所以只取一个值的选项都显式声明 `max_value_count = 1`。
- `evaluate()` 按声明顺序处理条目并删掉各自消费的参数，这个顺序决定了分离式取值
  落到谁手里；`evaluate(group)` 只处理一个组。

`def_args()` 里的条目可以同时属于多个组：`general` 放 `subcmd`、
`--help`、`--version`、`--algorithm`、`--completions`、`--restrict`；`key-file`、`key`、`text`、
`threads`、`verbose` 属于 `sum` 和 `verify`；`output` 属于 `sum`、`verify` 和
`cmp`；`sum` 还有 excludes、lists、follow-symlinks、force-rescan、algorithm、files；`sum_int` 放
内部的 `verify_sumint` 标志；`verify` 加 `to_verify` 和 `use_algo`；`cmp` 加
`canonical` 和 `to_compare`。每个驱动只评估自己那一组。

读代码时值得记住这几点：`subcmd` 拿走第一个普通参数；短名只比较第一个字符；
`-` 既能当 `files` 的输入源，也能当 `-l` 的值，两条路最后都变成读 stdin 的
`listscanner`，所以 `-` 和 `-l -` 等价。这些顺序落到用户那里是什么效果——选项写在
输入之后、`--help` 优先于校验——见 [USAGE.zh-cn.md](USAGE.zh-cn.md#用法)。

`excludes` 和 `lists` 有意不设 `no_variadic`：排除项和清单常成串出现，
`-e a b c` 比 `-e a -e b -e c` 省事，代价是分离式写法会一直吞到下一个开关为止。
喜欢 getopt 那种一次一个值的人，可以给这两条加上 `no_variadic` 重新编译；
`-e a b c` 会变成 `-e a` 加两个路径参数，不报错，语义却变了，用法文档里“只有两处
不合惯例”也就只剩一处。

## 任务流层

`basic_taskstream`（`include/basic_taskstream.hpp`）是生产者的接口：

```cpp
virtual std::optional<task_token> pop();           // 公开入口
virtual std::optional<task_token> pop_raw() = 0;   // 由子类实现
void report_error(const error_entry &);
std::vector<error_entry> take_errors();
```

`task_token` 用 `p` 放路径、用 `sum` 放可选的校验和；只有重扫模式下的
`listscanner` 会填 `sum`。这两个值类型都来自低一层的 `include/utilities.hpp`，
`basic_taskstream.hpp` 反过来依赖它。`pop()` 在互斥锁下调用 `pop_raw()`，然后过滤
候选：普通文件直接返回；不存在的路径、目录或 socket 变成一条 `error_entry`；FIFO
和设备作为流交给工作线程。

| 类                  | 职责                                                                                           |
| ------------------- | ---------------------------------------------------------------------------------------------- |
| `dirscanner`        | 递归遍历目录，处理排除项与软链接；只交出普通文件，遍历中遇到的特殊文件和被排除的子目录静默跳过 |
| `listscanner`       | 读列表文件或 stdin，每行一条 `<校验和> <路径>`；输出 `# Kept:` 行，或者在重扫模式下填 `sum`    |
| `cached_taskstream` | 按命令行顺序回放普通文件参数                                                                   |
| `fanin_taskstream`  | 把多个子流合成一条，子流枯竭时用原子游标推进                                                   |

汇流本身不加锁：每个子流自己串行化 `pop()`，所以工作线程会排队等在当前交出路径的
那个子流上，只有计算真正并行。`listscanner` 卡在 stdin 上就会卡住整条流。

排除项用 `std::filesystem::equivalent()` 比较，所以比对的是 inode 而不是拼写：
既不是通配模式，也不是字符串前缀。排除项就是被扫描的目录本身、或它的上级目录时，
什么都匹配不到。

## 线程安全规则

- `pop_raw()` 在持有 `mutex_` 时运行；可以碰自己的状态，但不能调用
  `report_error()` 或 `pop()`（互斥锁不可重入）。`take_errors()` 不加锁，所以必须
  在工作线程 join 之后调用。
- 只能在持锁时或单线程阶段访问 `errors`。
- 子流不能回调父级的加锁方法。
- `pop_raw()` 要短：`listscanner` 在等 stdin 时是持锁的。
- 返回错误，不要抛异常：`pop_raw()` 之上没有处理者。

## 哈希计算

`include/checksum.hpp` 里的 `ALGORITHM_LIST` 是唯一的内建名字清单，分成
`ALGORITHM_LIST_DIGEST` 和 `ALGORITHM_LIST_MAC`，好让一行顺带记下算法自己需要的
东西。每行四个字段：枚举名、`EVP_MAC` 名字、它的摘要参数、密钥长度上限；摘要行的
后三个留空。`ALGORITHM_LIST` 本身无条件定义，开头就是 `none`，两份子清单则在
`TSUBAKI_NOSSL` 下展开为空（`ALGORITHM_LIST_MAC` 还额外受 `TSUBAKI_NOMAC`
控制），所以一份定义就覆盖所有构建。同一批行生成 `algorithm` 枚举和
`mapper`（字面量向量，`str_to_alg()` 与 `alg_to_str()` 在这里查找）。基于它们的
辅助函数——`str_to_alg()`、`alg_to_str()`、`is_keyed()`、`check_key_validity()`，
以及只在本文件使用的 `max_key_length()`——都定义在 `src/checksum/checksum.cpp`，和
`digest_for()`、`mac_for()` 放在一起。摘要行展开成 `EVP_<名字>()`，密钥行展开成
自己的 MAC 名字和摘要参数，所以只要 OpenSSL 提供对应的函数或 MAC，加一行就够了。
`check_key_validity()` 把这两个密钥开关合成密钥策略。

`--algorithm` 表也是同一套路生成的：`list_algorithm()` 遍历 `mapper` 取名字
（跳过 `none`），`KEYED` 一列问 `is_keyed()`，所以表格不会和实现跑偏。

OpenSSL 的哈希调用都在 `src/checksum/checksum.cpp`：`digest_for()` 返回行里点名的
`EVP_MD`，`mac_for()` 用行里的 MAC 名字和摘要参数拼出 `mac_spec`，`stream_file()` 按
64 KiB 分块喂给回调。
`checksum_file()` 走 `EVP_Digest*`，`checksum_file_key()` 在有 `EVP_MAC` 的构建里走
`EVP_MAC*`。

程序其余部分只接触 `checksum_api`（`include/checksum_api.hpp`、`src/checksum/checksum_api.cpp`）
这一个句柄：`set_algo()` 解析字面算法名，失败时记下 `unknown_algorithm` 而不是返回
一个哨兵；`set_key()` 是提供密钥的唯一入口，失败时记下 `missing_key` 或
`invalid_key`；`hashing()`、`keyed()`、`name()`、`calc(path, signal)` 回答各
driver 需要的问题。调用方因此完全不碰 `algorithm` 枚举，provider 才能加入
`ALGORITHM_LIST` 里没有的算法。失败一律以携带 `std::error_code` 的
`checksum_result` 返回，不抛异常；`algorithm::none` 不打开文件，直接返回 `<NONE>`。

文件用普通 `read()` 按逻辑长度读取，只经过一块 64 KiB 缓冲；这对稀疏文件、FIFO
和设备意味着什么，见 [USAGE.zh-cn.md](USAGE.zh-cn.md#输入)。`calc()` 把中断标志
当可选参数收下：内建路径每读一块就查一次，查到就返回 `std::errc::interrupted`；
provider 那条路没有可查的东西，因为 ABI 里不传信号。

### 动态 provider

模块必须遵守的契约——导出什么、内存规则、摘要与密钥规则、参数脚本、构建要求、
兼容性——见 [PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md)。这一节只讲加载器。

`algorithm::dynamic` 是哨兵而不是表里的一行：`mapper` 里没有它，`alg_to_str()` 会抛
异常，报告里显示的名字由 provider 自己给出。加载逻辑在 `dpf_instance`
（`include/dpframework.hpp`）里，构造函数是私有的：唯一的入口是
`dpf_instance::ins()`，它在首次调用时构造对象，之后一直交出同一个。

- `dpf_instance::allow` 为 false 时构造函数直接返回，`--restrict` 设的就是它：
  不读环境变量、不加载模块，`errors` 保持为空。
- 否则按 `:`（Windows 上是 `;`）切分 `TSUBAKI_DYNAMIC_PROVIDER_PATHS`，
  丢掉空段，然后用 `dirscanner` 逐个遍历，所以扫描是递归的，且不跟随指向目录的
  软链接。路径不存在或不是目录时 `dirscanner` 抛 `std::invalid_argument`，
  构造函数按路径接住、记成一条 `error_entry` 放进 `errors`，然后继续。
- 后缀是 `.so`（Windows 上是 `.dll`）的文件才会被当作 `provider` 试一下：先 `dlopen()`
  （`RTLD_NOW | RTLD_LOCAL`）或者 `LoadLibraryW()`，再用 `dlsym()` 或
  `GetProcAddress()` 取 `tsubaki_provider_name()`，拿它自报的名字去问
  `str_to_alg()`；内建名字在这一步就被拒掉，其余符号根本不会去查（契约见
  [PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md#名字)）。活下来的模块继续解析其余
  的每个符号；头文件里标为可选的符号缺失时，指针换成同一文件里的默认函数
  （`no_algo_info()`、`not_keyed()`、`fake_check_key()`、`dont_need_args()`），
  之后无论哪种情况程序调的都是同一个函数。哪些符号必需由头文件决定，不在这一节。
  `provider_msg` 记下走到哪一步，只要不是 `success` 就不进表。`not_a_provider`
  （打不开，或没导出名字）不吭声，这条路上返回前就把句柄关掉；`refused` 与
  `dlsym_fail` 各记成 `errors` 里的一条 `error_entry`，由入口在启动时打印。过了名字
  这一关的句柄永不关闭，模块与进程同寿。
- `provider_mapper` 以模块自报的名字为键，用 `emplace()` 填充，所以重名时保留先
  认领那个名字的模块；决定“先”的顺序见
  [USAGE.zh-cn.md](USAGE.zh-cn.md#动态算法)。
- provider 也可以声明自己的算法需要哪些命令行参数。开关是
  `tsubaki_need_more_args()`，缺这个符号与它返回 false 完全等价：
  `provider::provider()` 在两种情况下都跳到同一个 `no_args` 标签，把指针换成
  `dont_need_args()`，所以之后每次调用走的都是同一个函数。只有它返回 true 时，
  才会去查 `tsubaki_arg_definition()` 与 `tsubaki_take_args()`，而这两个此时必须
  都在；只声明一半就会像缺任何必需符号一样加载失败。`checksum_api::check_args()` 用
  `argparser::parse_script()` 解析参数表（说明在 LC-ArgParser 的 `docs/USAGE.md`
  的“Script language”；`external/LC-ArgParser` 固定在哪个提交，就以哪份
  为准），把每个条目以 `<名字>@dynamic` 注册进 `#dynamic` 组——后缀既避免和
  tsubaki 自己的条目撞名，也让报错能看出这是内部要求还是外部要求——再调
  `reparse()` 让命令行认得这些新名字，然后求值该组，再按解析出的条目向量逐个
  打包成 `tsubaki_pass_content` 交给 `tsubaki_take_args()`——数量与顺序因此和脚本
  定义完全一致。调用前它会先查 `fine()`，所以声明数量在 `tsubaki_take_args()`
  之前就被强制执行；面向 provider 作者的规则见
  [PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md#额外的命令行参数)。
- `algo_info()` 也把脚本写出来：`tsubaki_need_more_args()` 返回真时它去取
  `tsubaki_arg_definition()`，原封不动印在 “ArgParser script:” 之下，自己并不解析
  脚本，所以脚本写错只会在后面由 `check_args()` 报出来；返回空指针则当场就是致命
  错误，状态码 70。
- `sum_main()` 先求值 `sum` 组，再调 `check_args()`，最后才求值 `sum_greedy`——
  `--exclude`、`--list` 和文件列表。这个顺序正是 provider 选项不会被当成文件名的
  原因：名字必须先注册，位置参数才会开始收词，而 `pre_parse()` 留下的词只有
  `reparse()` 才会重新检查。代价是 provider 的名字会盖过 tsubaki 自己的，
  provider 契约里对此有警告；这对用户意味着什么见
  [USAGE.zh-cn.md](USAGE.zh-cn.md#动态算法)。

`dpf_instance::ins()` 交出的是同一个函数内静态对象，所以扫描从第一个调用者开始，之后
每个调用者都复用那张表：`sum` 与 `verify` 共用一次扫描，尽管 `verify` 会构造两个
`checksum_api`（自己那个加上内部 `sum` 的那个）；`-a` 和 `-C` 也复用它，不再各自造
一个。加载失败因此每个模块只记一次，而不是每次查找一次。但入口在越过空参数与双击
检查之后先解析 `general` 组（扫描之前就得知道 `--restrict`），然后才调 `ins()`，所以
扫描不再只属于需要 provider 的命令：`--help`、`-a`、`-C`、`algo`、`sum`、
`verify` 和只用内建算法的运行同样会走这些目录，也照样打印那些 `DPF Error:` 行；
`--version` 和 `cmp` 在调用之前就返回了，从不扫描。一行是
`DPF Error:` 加上 `error_entry` 的
`Value: <码>, Message: <文本>, Operation: <失败在哪>`，码是按失败类型选的
`std::errc`：目录走不了是 `invalid_argument`，撞内建名字是 `file_exists`，缺符号是
`executable_format_error`。`show_errors()` 不清空，所以同一进程里第二次
`tsubaki_entrance()` 会把这些错误再打一遍。这些行不改变退出码，也不影响计算结果；
它们存在的意义就是让用户知道某个目录没被用上。选成员函数
而不是命名空间作用域对象，正是为了让这件事成立：扫描会调 `str_to_alg()`，而它读的是
`include/checksum.hpp` 里的 `mapper`，惰性构造的静态对象不可能跑在那个 vector 初始化
之前。`set_algo()` 先试 `str_to_alg()` 再问
`find_provider()`，所以按名字查找同样碰不到内建名字对应的 provider。对
provider 来说，`keyed()` 问 `tsubaki_is_keyed()`，`set_key()` 问
`tsubaki_check_key()` 而不是 `check_key_validity()`，`calc()` 调
`tsubaki_checksum_file()`，它按值返回一个 `tsubaki_checksum_result`：一块
`TSUBAKI_MAX_RESULT_LENGTH` 字节、归 `checksum_api` 所有的摘要缓冲，加上一个
errno 风格的错误码，模块无论成败都必须填好。

这条边界上走的是纯数据：`calc()` 把结果留在自己的栈上，交给模块的只有路径和密钥两个
只读的 `const char *`（密钥带着自己的长度，因为它是字节串），模块把摘要写进随结构体
一起回来的缓冲，用 `int` 报错。返回的 `checksum_result` 里那个 `std::error_code` 由
`checksum_api` 用 `std::make_error_code()` 从那个 `int` 造出来，category 和它产生的
消息都留在 tsubaki 自己那份标准库里。分配与生命周期规则见
[PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md#内存与生命周期)。

模块必须自己守住的那套规则见 [PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md)；其中
违反即未定义行为的几条，在 `include/dynamic_provider_header.hpp` 顶部又列了一遍。

## 工作线程、进度与报告

`work_manager` 持有工作线程数组与进度线程，并以引用的方式使用任务流、输出流和一个
`const checksum_api`，另外持有中断标志、停止进度线程的标志、计数器，以及校验模式下
的 `changed`/`unsure` 向量。`run(n)`
在需要时装好 SIGINT 处理函数，写出 `# tsubaki checksum result` 头，启动 `n` 个
工作线程和进度线程，然后等待。

- 工作线程取一条路径；已中断就打印 `<NONE>` 并计入未计算（校验模式下同时计为
  unsure）；否则调用 `api.calc(path, g_interrupt)`，经 `tsubaki::osyncstream`
  写一行，并更新计数器、`changed` 或 `unsure`。内建算法因标志而停下时返回
  `std::errc::interrupted`，走的也是这条路：写 `<NONE>`、计入未计算、校验模式下
  计为 unsure，不记错误。
- 进度线程每 100 ms 往 stderr 重画一行——只在 `-v` 时启动，但所有算法都画，`none`
  也不例外——直到运行结束。行内给出已处理的文件数，指示器在终端宽度 80% 的范围里
  移动；一旦看到 `SIGINT`，指示器就换成 `Completing the output manifest, please
wait...`，直到运行结束。
- `run()` 返回 `work_result`（算法名、verify 标志、错误、changed、unsure、计数器、
  中断标志、耗时），打印到哪里由调用方决定。

`work_result::print(os, details)` 写 [USAGE.zh-cn.md](USAGE.zh-cn.md#报告字段)
里描述的报告块；`details` 为真时再写错误列表和各计数下的路径列表。

`SIGINT` 只置管理器的标志：工作线程取到路径后先查一次，内建算法每读一块
（64 KiB）再查一次，所以内建算法能当场停下；provider 没有这个检查，运行只能等它
把手上的文件算完。工作线程仍会把流取空，所以扫描器产出的每条路径都有交代；进度线程
一直重画到工作线程 join 完成，等待消息因此留在屏幕上。用户看到的行为——哪个文件
中途停下、没开 `-v` 时第一次 `Ctrl-C` 不打印、第五次 `Ctrl-C`——见
[USAGE.zh-cn.md](USAGE.zh-cn.md#中断)。

## 输出流

`sum_main` 只选定一个输出端（stdout 或 `--output` 打开的文件），由工作线程、列表
扫描器和报告共用；并发写入走 `tsubaki::osyncstream`——C++17 以上就是
`std::osyncstream` 的别名。C++17 的回退实现 `tsubaki_osyncstream` 继承
`std::ostream`，底下每行一个 `ostringstream`，所以调用点写同样的 `<<`；析构时拿
那一把静态互斥锁，把缓存的这一行写到目标流并刷出。只绑两个流——结果流和错误流，
后者还只用于进度行——一把锁就够了。别名、`<syncstream>` 的 include 和回退实现的
声明都在 `include/utilities.hpp`，回退的成员函数定义在
`src/common/utilities.cpp`，所以使用方不必再自己带条件编译的 include。
`work_manager::run()` 先写
`# tsubaki checksum result` 头。`cmp_main` 直接往自己的输出端写，开头是
`# tsubaki comparison result`。

不属于清单本身的东西都写往错误流：参数和输入问题、警告、`cmp` 打开 `-o` 文件时的
文件名提示，以及最后写失败时的提示。`sum`/`verify` 的结果写往文件时，报告还会再写
一份到日志流（`print(ls, false)`），而不是结果流。结果流在结束时刷出并检查；刷出失败
或被管道读端断开时怎么退出，见 [USAGE.zh-cn.md](USAGE.zh-cn.md#退出状态)。四个流都是
`tsubaki_entrance()` 的参数，调用者可以把任意一个重定向；核心代码不读写任何全局
iostream。有两处仍然落在真实文件描述符上：进度行用 `terminal_width(stderr)` 量终端
宽度，而且只在 `es` 就是 `std::cerr` 时这样做（其它流只打印文件数，没有指示器）；
第五次 `Ctrl-C` 的消息直接写 fd 2。

## 并发模型

| 线程     | 数量    | 工作                                               |
| -------- | ------- | -------------------------------------------------- |
| 主线程   | 1       | 搭好各条流，调用 `run()`，由它 join 工作线程       |
| 工作线程 | `-t` 个 | 取一条路径、算哈希、写一行（校验模式下再比较一次） |
| 进度线程 | 1       | 每 100 ms 重画进度行，中断后也继续                 |

- 每条任务流一把互斥锁，只在取路径时持有。
- `interrupted`、`stop_printer` 标志和计数器是原子变量；算法待在 manager 的
  `const checksum_api` 里，运行期间不变。
- 计算时不持任何锁，文件 I/O 完全并行。

## 退出码

这些码定义在 `include/exit_codes.hpp`，由 `main()`、`tsubaki_entrance()`、
`sum_main()`、`verify_main()`、`cmp_main()` 共用。每种情况对应哪个退出码属于用户
契约，列在 [USAGE.zh-cn.md](USAGE.zh-cn.md#退出状态)；这里只把宏对应到值和
`sysexits` 名字。

| 宏                          | 值  | sysexits       |
| --------------------------- | --- | -------------- |
| `TSUBAKI_SUCCESS`           | 0   | —              |
| `TSUBAKI_HASH_ERROR`        | 1   | —              |
| `TSUBAKI_VERIFY`            | 2   | —              |
| `TSUBAKI_INVALID_OPERATION` | 64  | `EX_USAGE`     |
| `TSUBAKI_FILE_READ_FAILED`  | 66  | `EX_NOINPUT`   |
| `TSUBAKI_FATAL`             | 70  | `EX_SOFTWARE`  |
| `TSUBAKI_FILE_WRITE_FAILED` | 73  | `EX_CANTCREAT` |
| `TSUBAKI_INTERRUPTED`       | 130 | —              |
| `TSUBAKI_TERMINATED`        | 250 | —              |
| `TSUBAKI_UNEXPECTED`        | 255 | —              |

`interrupted` 优先于 `errors`，`errors` 又优先于校验结果的 `2`；写失败之前，
管道读端消失会先让 `SIGPIPE` 杀掉进程。

## 数据流示例

```
tsubaki sum sha256 . -e build -l old.txt
```

1. `files` 收走 `.`，`excludes` 取走 `build`，`old.txt` 变成一个列表。
2. `.` 变成带 `build` 排除项的 `dirscanner`；`old.txt` 变成 `listscanner`；两者
   连同空的 `cached_taskstream` 一起加进汇流。
3. 工作线程先取目录、再取列表。带校验和的行立刻以 `# Kept: <路径>` 写出，从不进入
   计算路径。
4. 汇流枯竭后，`run()` 返回的 `work_result` 由 `sum_main` 打印。

`cmp` 没有这条流程：`cmp_main()` 把两份清单导入同一个向量，排两次序并写出各节，
不涉及任务流或工作线程。

## 扩展点

- **新增子命令**：加一个 `subcommands` 常量、一个 `cmdline_group`、
  `tsubaki_entrance()` 里的一个分支，以及 `src/controller/` 里一个像
  `sum_main()` 的驱动。`cmp` 是最小的例子：复用了 `listscanner`，但没有工作线程池。
- **新增输入源**：在 `src/stream/` 里从 `basic_taskstream` 派生，实现
  `pop_raw()`；需要自己的语法就在 `def_args()` 里加条目。
- **换输出端**：`work_manager` 是唯一的消费者，换一个 `std::ostream` 或整个替换。
- **新增算法**：在 `ALGORITHM_LIST_DIGEST` 或 `ALGORITHM_LIST_MAC` 里加一行，枚举、
  名字表和各个 `switch` 都从它重新生成。摘要行要求 OpenSSL 有对应的
  `EVP_<名字>()`，密钥行在行里写明自己的 MAC 和摘要参数。这一行还会波及什么，见
  [哈希计算](#哈希计算)。
- **不重新编译本项目就加算法**：照 `include/dynamic_provider_header.hpp` 写一个
  provider 动态库，把 `TSUBAKI_DYNAMIC_PROVIDER_PATHS` 指向它。名字随后经
  `dpf_instance` 解析，`--algorithm` 会连 `SOURCE` 和是否接受额外参数一起列出，
  `verify -u` 也认；契约见 [PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md)。

## 构建系统

`CMakeLists.txt` 接受 CMake 3.13，`CMakePresets.json` 要求 3.21；README 里写的是
预设那条路，3.13 这个下限只在手工配置时才用得上。POSIX 调用都收在 `_WIN32` 分支
后面：`dlfcn.h` 换成 `LoadLibraryW`/`GetProcAddress`，`unistd.h` 和 `fcntl.h`
换成带 `_O_BINARY` 的 `_wopen`/`_read`/`_close`，`write` 在 `_WIN32` 下写成
`_write`，其余平台用 `::write`，`sys/ioctl.h` 换成 `GetConsoleScreenBufferInfo`。
`wmain` 拿到 UTF-16 命令行后转成 UTF-8，程序内部一律用 UTF-8；路径只在文件系统
边界上转回 UTF-16，清单里的路径在所有平台上都写成正斜杠。OpenSSL 没有下限：
`EVP_MAC` 和 `<openssl/core_names.h>` 是 3.0 才有的，`find_package` 报出更老的
版本时 CMake 定义 `TSUBAKI_NOMAC`，密钥那一半整个编译掉——算法枚举只剩摘要，
`checksum_file_key()` 不再存在，help、`algo` 和 `-a` 也不再列 MAC。这条路径对准的是
OpenSSL 1.1.1（1.1.0 没有 SHA-3）；1.1.1 已经 EOL，所以它只是兼容路径，不推荐新
部署。`TSUBAKI_FORCE_OPENSSL_NOMAC=ON` 在更新的 OpenSSL 上走同一条路径，
`linux-gcc-nomac-debug` 和 CI 就是这么测的。`FindOpenSSL` 会把 LibreSSL 报成
2.0.0——头文件里的 `OPENSSL_VERSION_NUMBER` 就是那个值——所以按 `opensslv.h` 里的
`LIBRESSL_VERSION_NUMBER` 判断，是 LibreSSL 就直接报错，而不是拖到第一个
include 才失败。CMake 3.18 之前的 `FindOpenSSL` 读不出 OpenSSL 3.0+
的版本号（那个宏是多行表达式，不是字面量）；版本号为空时 configure 直接报错，
不会再悄悄把密钥那一半编译掉，除非显式给了 `TSUBAKI_FORCE_OPENSSL_NOMAC`。所以
3.13 这个下限只配 1.1.1 用，3.0+ 要 3.18 以上。`TSUBAKI_NOSSL=ON`（`linux-gcc-nossl-debug`/`-release` 预设就是打开它）则整个跳过
`find_package(OpenSSL)`，`tsubaki-tests` 也不构建：测试套件要用内建算法，而那个
构建里一个都没有。macOS 需要 Xcode 15 及以上。

语言下限是 C++17，默认是 C++20。`CMAKE_CXX_STANDARD` 可以取 17、20、23 或 26，
更低的直接让 configure 报错。`tsubaki::osyncstream` 在 C++20 以上就是
`std::osyncstream`；C++17 下走 [输出流](#输出流)一节描述的回退实现。

`LC-ArgParser` 放在 `external/LC-ArgParser` 子仓库里，作为两个源文件编进目标，而
不是链接成库。子仓库的 gitlink 固定在一个提交上：上游没有语义化版本管理。为什么
要锁定、以哪份脚本文档为准、推进锁定保证什么，见
[PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md#参数脚本)。

Linux 预设用绝对路径固定了 GCC（`/usr/bin/g++`），环境里残留的 `CC` 无法悄悄换掉
工具链；预设清单与各平台的说明见 README。`linux-gcc-san` 继承 Debug 预设，编译
旗标加上 `-fsanitize=address,undefined`、`-fno-omit-frame-pointer` 和
`-fno-sanitize-recover=undefined`，链接旗标加上 `-fsanitize=address,undefined`，
产出一个只供本机检查的插桩二进制；UBSan 报错直接中止，不会带着问题继续跑。

`-V` 通过三个编译定义报告构建来源：`TSUBAKI_VERSION` 取自 `project()`；
`TSUBAKI_GIT_COMMIT` 取自 `git rev-parse --short=12 HEAD`，跟踪文件有改动时追加
`-dirty`；`TSUBAKI_GIT_BRANCH` 取自 `git rev-parse --abbrev-ref HEAD`，不在任何
分支上时读出 `detached`。这三个定义只落在 `version.cpp` 上，所以一次新提交只重编
这个文件并重新链接，不会牵动每个翻译单元。它们是配置期读的，所以 `.git/HEAD` 或
`.git/index` 一变就让 configure 重跑；否则构建会一直报第一次配置时看到的状态。
编译定义里没有构建时间戳，所以整块内容不会随构建时刻变化。

## 源码映射

### 类型

| 类型                               | 种类       | 基类                                                          | 职责                                                                                                                                 |
| ---------------------------------- | ---------- | ------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------ |
| `tsubaki::basic_taskstream`        | class      | —                                                             | 所有任务流类的虚基类：`pop()` 负责过滤候选，`pop_raw()` 是子类实现的钩子，`errors` + `report_error()` + `take_errors()` 承载错误     |
| `tsubaki::dirscanner`              | class      | `basic_taskstream`                                            | 递归遍历目录，处理排除项与软链接                                                                                                     |
| `tsubaki::listscanner`             | class      | `basic_taskstream`                                            | 解析列表文件或 stdin，输出 `# Kept: <路径>` 行；重扫模式下填 `task_token::sum`                                                       |
| `tsubaki::cached_taskstream`       | class      | `basic_taskstream`                                            | 按给定顺序回放一组固定的路径                                                                                                         |
| `tsubaki::fanin_taskstream`        | class      | `basic_taskstream`                                            | 汇流多个子流，用 `unique_ptr` 持有它们                                                                                               |
| `tsubaki::work_manager`            | class      | —                                                             | 工作线程池、进度行、中断标志，以及校验运行用的 `changed`/`unsure` 向量                                                               |
| `tsubaki::work_result`             | class      | —                                                             | `run()` 返回的值快照，带 `print()`；不引用 manager                                                                                   |
| `tsubaki::checksum_api`            | class      | —                                                             | 解析字面算法名、持有密钥，回答 `hashing()` / `keyed()` / `name()`，把 `calc()` 分到摘要路径、MAC 路径或 provider                     |
| `tsubaki::checksum_error`          | enum class | —                                                             | `checksum_api` 不可用的原因：`none`、`unknown_algorithm`、`missing_key`、`invalid_key`                                               |
| `tsubaki::dpf_instance`            | class      | —                                                             | `ins()` 首次调用时构造唯一实例；`allow` 控制是否扫描，扫描把 provider 名字映射到已加载模块，加载失败记进 `errors`，由入口打印        |
| `tsubaki::provider`                | struct     | —                                                             | 一个已经 `dlopen` 的模块：句柄、已经解析到的符号，以及停在哪个 `provider_msg`                                                        |
| `tsubaki::provider_msg`            | enum class | —                                                             | `success`、`not_a_provider`、`dlsym_fail`、`refused`、`unknown`：模块走到了哪一步                                                    |
| `tsubaki::tsubaki_checksum_result` | struct     | —                                                             | provider 返回的值：`TSUBAKI_MAX_RESULT_LENGTH` 字节的摘要缓冲加一个 `int` 错误码                                                     |
| `tsubaki::tsubaki_pass_content`    | struct     | —                                                             | tsubaki 把参数脚本的一个条目交给 provider 时的形式：条目数加一个指向这些 NUL 结尾值的指针数组，归 tsubaki 所有，只在本次调用期间有效 |
| `tsubaki::checksum_result`         | class      | —                                                             | 一次哈希的结果：校验和字符串或 `error_code`；带错误时 `operator bool` 为假，`value()` / `error()` 分别取值                           |
| `tsubaki::task_token`              | struct     | —                                                             | 一条任务：路径加上清单里读到的校验和（重扫模式之外为空）                                                                             |
| `tsubaki::error_entry`             | struct     | —                                                             | `std::error_code` 加上出错时的操作描述                                                                                               |
| `tsubaki::fd_guard`                | class      | —                                                             | 析构时关闭文件描述符，哈希代码在用                                                                                                   |
| `tsubaki::osyncstream`             | alias      | `std::osyncstream`，C++17 下是 `tsubaki::tsubaki_osyncstream` | 工作线程写一行所用的流；回退实现继承 `std::ostream`，把这一行缓存在 `ostringstream` 里，析构时在一把静态互斥锁下写入并刷出           |
| `tsubaki::algorithm`               | enum class | —                                                             | 由 `ALGORITHM_LIST` 生成的内建枚举，外加表示 provider 算法的 `dynamic` 和表示 `str_to_alg()` 失败的 `error`                          |
| `tsubaki::mac_spec`                | struct     | —                                                             | 只在 `src/checksum/checksum.cpp` 内部使用：`EVP_MAC` 名字和摘要参数（如果有）                                                        |

### 文件

`src/` 每层一个目录：`common/`（入口、共用的参数表与字符串/格式化工具）、
`stream/`（任务流与喂给它们的两个扫描器）、`checksum/`（哈希、名字解析与工作
线程池）、`provider/`（动态加载）、`inquirement/`（`-h`/`-V`/`-a`/`-C`
的输出）与 `controller/`（每个子命令一个驱动）。头文件仍平铺在 `include/`：
provider 编译时对照的是 `dynamic_provider_header.hpp`，那个路径本身属于 ABI。

| 路径                                                                | 内容                                                                                                                                                                                                                                                                                                                        |
| ------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `src/common/main.cpp`                                               | 调用 `tsubaki_entrance()`，最后的异常兜底                                                                                                                                                                                                                                                                                   |
| `src/common/entrance.cpp`                                           | 子命令分发、`general` 参数组、提前处理的标志                                                                                                                                                                                                                                                                                |
| `src/common/cmdline.cpp`                                            | `def_args()`（各驱动评估的条目表）与 `error_prompt()`                                                                                                                                                                                                                                                                       |
| `include/core_functions.hpp`                                        | `tsubaki_entrance()`、`sum_main()`、`verify_main()`、`cmp_main()`、`algo_info()` 与 `get_info_builtin()` 的声明                                                                                                                                                                                                             |
| `include/exit_codes.hpp`                                            | 四个驱动共用的退出码宏                                                                                                                                                                                                                                                                                                      |
| `src/controller/sum.cpp`                                            | `sum` 参数组的检查、provider 参数声明及其后的贪婪阶段、启动流程、流的组装                                                                                                                                                                                                                                                   |
| `src/controller/verify.cpp`                                         | `verify` 参数组、`-u` 覆盖、头部查找、内部 `sum` 调用                                                                                                                                                                                                                                                                       |
| `src/controller/cmp.cpp`                                            | `cmp` 参数组、两份清单的导入、路径与校验和匹配、分节输出                                                                                                                                                                                                                                                                    |
| `src/controller/algo_info.cpp`                                      | `algo_info` 参数组、`get_info_builtin()`，以及打印内建或 provider 说明、外加 provider 参数脚本的驱动                                                                                                                                                                                                                        |
| `include/basic_taskstream.hpp`, `src/stream/basic_taskstream.cpp`   | 基类流与它的 `pop()` 过滤                                                                                                                                                                                                                                                                                                   |
| `include/dirscanner.hpp`, `src/stream/dirscanner.cpp`               | 目录遍历                                                                                                                                                                                                                                                                                                                    |
| `include/listscanner.hpp`, `src/stream/listscanner.cpp`             | 列表文件与 stdin 解析                                                                                                                                                                                                                                                                                                       |
| `include/cached_taskstream.hpp`, `src/stream/cached_taskstream.cpp` | 固定路径回放                                                                                                                                                                                                                                                                                                                |
| `include/fanin_taskstream.hpp`, `src/stream/fanin_taskstream.cpp`   | 多源汇流                                                                                                                                                                                                                                                                                                                    |
| `include/checksum.hpp`                                              | `ALGORITHM_LIST_DIGEST`、`ALGORITHM_LIST_MAC` 及二者合成的 `ALGORITHM_LIST`、`algorithm` 枚举、`mapper`、`none_checksum`、`str_to_alg()` / `alg_to_str()` / `is_keyed()` / `check_key_validity()` 的声明，以及 `checksum_file()` / `checksum_file_key()` 的声明                                                             |
| `src/checksum/checksum.cpp`                                         | OpenSSL 那一侧：由上面两份清单生成的 `digest_for()` 与 `mac_for()`、名字与密钥辅助函数（`str_to_alg()`、`alg_to_str()`、`is_keyed()`、`check_key_validity()`，以及本文件内部的 `max_key_length()`）、`stream_file()`、`checksum_file()`、`checksum_file_key()`                                                              |
| `include/checksum_api.hpp`, `src/checksum/checksum_api.cpp`         | `checksum_error` 与 `checksum_api`：名字解析、密钥处理、经 `check_args()` 声明 provider 参数、`calc()` 分派                                                                                                                                                                                                                 |
| `include/dpframework.hpp`, `src/provider/dpframework.cpp`           | `provider_msg`、`provider`（一次 `dlopen`/`dlsym`）、`dpf_instance`（环境变量扫描），以及顶替可选 provider 符号的空实现                                                                                                                                                                                                     |
| `include/dynamic_provider_header.hpp`                               | provider 编译时对照的 ABI：导出的符号与两个结构体；哪些是可选符号见 [PROVIDER-ABI.zh-cn.md](PROVIDER-ABI.zh-cn.md)                                                                                                                                                                                                          |
| `include/worker.hpp`, `src/checksum/worker.cpp`                     | `work_result`、`work_manager`、它的工作线程与进度线程，以及 SIGINT 处理函数                                                                                                                                                                                                                                                 |
| `include/utilities.hpp`, `src/common/utilities.cpp`                 | 各流与报告共用的值类型（`checksum_result`、`error_entry`、`task_token`）、清单行的解析与写入（`parse_line()` / `write_line()`）、名字加引号、UTF-8 与路径之间的转换、密钥文件读取、注释查找、终端宽度、`fd_guard`，以及 `osyncstream`：库里有就是 `std::osyncstream`，否则是手写回退，在这里声明、在 `utilities.cpp` 里定义 |
| `include/cmdline.hpp`                                               | 参数条目表（`CMDGROUP_LIST`、`CMDENTRY_LIST`、`SUBCOMMAND_LIST`）与 `def_args()` / `error_prompt()` 的声明                                                                                                                                                                                                                  |
| `include/inquirements.hpp`                                          | `TSUBAKI_VERSION` 及其回退、`TSUBAKI_HAS_SYNCSTREAM`、`version` 常量，以及 `print_help()` / `list_algorithm()` / `show_version()` / `print_completion()` 的声明                                                                                                                                                             |
| `src/inquirement/help.cpp`                                          | 帮助文本与 `--algorithm` 表格                                                                                                                                                                                                                                                                                               |
| `src/inquirement/version.cpp`                                       | `--version` 输出：提交、工具链、构建配置、OpenSSL、平台、CPU                                                                                                                                                                                                                                                                |
| `src/inquirement/completion.cpp`                                    | `-C` 词表：选项名、内建算法、provider 及其参数脚本的选项、子命令                                                                                                                                                                                                                                                            |
| `LC-ArgParser`（子仓库）                                            | 独立的参数解析库，作为源文件编入                                                                                                                                                                                                                                                                                            |
