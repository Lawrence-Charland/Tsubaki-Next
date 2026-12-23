# Tsubaki-Next

[English](README.md)

生成、核对和比较校验和清单。输入可以是一个文件、一棵目录树、一份已有的清单
或者标准输入，一次运行里任意组合、并行计算。输出是一份清单：每个文件一行
`<校验和> <路径>`，末尾跟一块 `#` 开头的报告，写明算法、处理数、耗时和错误。
清单行与 GNU coreutils 的哈希工具输出互相兼容：`sha256sum -c` 能校验它写出的
清单，它也能读 `sha256sum` 写出的清单。

内建算法覆盖常见摘要与密钥哈希（HMAC、带密钥 BLAKE2），完整名单见
`tsubaki -a`；不够的由 provider 补，见[动态算法](docs/USAGE.zh-cn.md#动态算法)。

四个子命令：`sum` 生成清单，`verify` 按清单重算并报出变了和无法判断的条目，
`cmp` 比较两份清单，`algo` 说明单个算法。`verify` 回答
“和记录相比变了没有”，`cmp` 回答“两次之间具体变了什么”，两者可以接力：先用
`verify` 刷新，再用 `cmp` 和旧清单细比。

## 快速开始

**Linux 和 Windows 平台提供预编译二进制**，从
[发布页](https://github.com/Lawrence-Charland/Tsubaki-Next/releases)获取即可：
静态链接、OpenSSL 已经编进去，解压就能用。每个包里还带 `providers/`（见
[动态算法](docs/USAGE.zh-cn.md#动态算法)）和顶层目录下的 man 页 `tsubaki.1`。
其它平台从源码构建，见[构建](#构建)。

跑一遍：

```sh
tsubaki sum sha256 . -o sums.txt     # 生成清单
tsubaki verify sums.txt              # 重算，结果打到 stdout
tsubaki cmp old.txt new.txt          # 比较两份清单，差异打到 stdout
```

`sum` 的输出就是清单，`verify` 和 `cmp` 都吃这份清单。除非用 `-o` 指定文件，
结果都打到 stdout；`-v` 在 stderr 上显示实时进度。选项写在输入之后，分离写出的值
怎么取见[参数解析](docs/USAGE.zh-cn.md#参数解析)。

## 构建

没有预编译包的平台都要从源码构建。Linux 和 macOS 上推荐用 `tools/install.py`
一步构建并安装；想自己控制每一步，见[手动构建与安装](#手动构建与安装)。

### 依赖

以下几项是 configure 必需的，缺一个就停：

- 用预设要 CMake 3.21+；手工配置的下限是 3.13。
- C++17 编译器——GCC 11+、Clang 18+，macOS 上是 Xcode 15；默认标准是 C++20。
  Linux 预设通过 `PATH` 找 `g++`/`gcc` 或 `clang++`/`clang`。
- Ninja：预设把它指定为生成器；手工配置可以用任何生成器。`tools/install.py`
  新建构建目录时用 Unix Makefiles，不需要 Ninja。
- OpenSSL 1.1.1 或更新，3.0+ 才是完整算法集（1.1.1 只有摘要，没有密钥哈希）。
  不接受 LibreSSL。`-DTSUBAKI_NOSSL=ON` 完全不要 OpenSSL，代价是二进制不带任何
  内建算法，见[支持的平台](#支持的平台)。
- `external/LC-ArgParser` 子仓库，它的源码直接编进 `tsubaki`；`tools/install.py`
  发现它是空的会先替用户拉取。

不在上面列表里的都可以缺：

- Git：只用来给 `tsubaki -V` 填 commit 和分支；没有 git 或没有 `.git` 目录时
  `-V` 打印 `unknown`。
- Python 3：只用来经 `tools/gen-manpage.py` 生成 man 页；没有它 configure 只给
  一句警告，没有 `manpage` 目标，`cmake --install` 也就不装 man 页。`tools/install.py`
  本身是 Python 脚本，需要 Python 3。
- 测试子仓库 `external/googletest` 和 `external/reproc`：测试二进制默认会构建
  （`BUILD_TESTING=ON`），子仓库为空时 configure 会失败，不需要测试就传
  `-DBUILD_TESTING=OFF`。它们只服务测试，而安装脚本不会构建测试，自然也不依赖它们。

### 安装

在 Linux 和 macOS 上，用 `tools/install.py` 一步构建并安装：它按宿主挑
release 预设，`external/LC-ArgParser` 是空的就先拉取，然后在 `build/<预设>` 里
增量构建，最后才问要不要安装。它用 `-DBUILD_TESTING=OFF` 配置，不引入测试框架：

```sh
git clone https://github.com/Lawrence-Charland/Tsubaki-Next
cd ./Tsubaki-Next
./tools/install.py            # 装到 /usr/local
./tools/install.py /opt/tsubaki
```

唯一的位置参数是安装前缀，省略就用 `/usr/local`，另外的可选项有：`--beta` 启用实验性功能
（`main` 分支禁用），`--fresh` 强制刷新构建文件， `--preset <preset-name>` 指定预设而不是
自动判断。它需要 Python 3 和上面同样的 CMake 3.21+，但不需要 Ninja：新建的构建目录用
Unix Makefiles 配置。Windows 上不跑它——那里没有可安装的原生预设，见
[Windows 用户注意](#windows-用户注意)。

安装时产生的文件见[安装出的文件](#安装出的文件)。

### 手动构建与安装

想自己控制每一步时，大致按下面的步骤手动构建并安装：

```sh
git clone https://github.com/Lawrence-Charland/Tsubaki-Next
cd ./Tsubaki-Next
git submodule update --init external/LC-ArgParser
cmake --preset linux-gcc-release -DBUILD_TESTING=OFF
cmake --build --preset linux-gcc-release
sudo cmake --install ./build/linux-gcc-release
```

示例用的是 `linux-gcc-release`；其它平台从[预设](#预设)里挑对应的那份（macOS 是
`macos-release`），Windows 宿主则手工配置（见 [Windows 用户注意](#windows-用户注意)）。

#### 预设

##### 平台预设

日常构建用这些；安装脚本按宿主挑其中的 release 版本。

| 预设                                   | 作用                               |
| -------------------------------------- | ---------------------------------- |
| `linux-gcc-debug`、`linux-gcc-release` | Linux 上的默认 GCC 构建            |
| `macos-debug`、`macos-release`         | Apple 工具链                       |
| `windows-x86_64-debug`                 | 从 POSIX 宿主用 MinGW-w64 交叉编译 |

##### 特殊预设

只在 Linux 上，给开发用的变体——本机检查和 CI。每个只针对一条特殊代码路径，不是
日常构建的选择。

| 预设                                               | 作用                                                                                                        |
| -------------------------------------------------- | ----------------------------------------------------------------------------------------------------------- |
| `linux-clang-debug`、`linux-clang-release`         | 改用 Clang                                                                                                  |
| `linux-clang-libcxx-debug`                         | Clang 配 libc++，只在本机跑                                                                                 |
| `linux-clang-libcxx-cxx17-debug`                   | Clang 配 libc++，C++17                                                                                      |
| `linux-gcc-san`                                    | Debug 加 AddressSanitizer 和 UndefinedBehaviorSanitizer，只用于本机检查                                     |
| `linux-gcc-nomac-debug`、`linux-gcc-nomac-release` | `TSUBAKI_NOMAC=ON`：在新 OpenSSL 上走 1.1.1 的代码路径                                                      |
| `linux-gcc-nossl-debug`、`linux-gcc-nossl-release` | `TSUBAKI_NOSSL=ON`：不要 OpenSSL，没有内建算法，也不构建测试                                                |
| `linux-gcc-cxx17-debug`、`linux-gcc-cxx17-release` | `CMAKE_CXX_STANDARD=17`                                                                                     |
| `linux-gcc-beta-debug`、`linux-gcc-beta-release`   | `TSUBAKI_BETA=ON`：实验性功能，不构建测试，`main` 分支禁用，见[开发分支与实验性构建](#开发分支与实验性构建) |

#### 构建选项

- `TSUBAKI_NOSSL=ON`：兼容性选项，不是正常的运行方式；它整个不要 OpenSSL，二进制
  不带任何内建算法，能算什么全看动态 provider。这条路径不构建 `tsubaki-tests`，
  因为测试套件要用内建算法；除了算法表之外，它编的是和其它预设同一份代码。
- `TSUBAKI_NOMAC=ON`：即使在 OpenSSL 3.0+ 也定义 `TSUBAKI_NOMAC`，让 1.1.1 的
  代码路径能在新 OpenSSL 上被编译和测试。
- `CMAKE_CXX_STANDARD=17`：把标准钉在 C++17；标准库没有 `std::osyncstream`，于是改
  编译手写的回退实现（libc++ 在 C++20 下本来也走回退实现，因为它不提供
  `std::osyncstream`）。
- `TSUBAKI_BETA=ON`：实验性功能，测试二进制也不构建，`main` 分支上不能打开，见
  [开发分支与实验性构建](#开发分支与实验性构建)。
- `BUILD_TESTING=OFF`：不构建测试二进制，见[测试](#测试)。

## 支持的平台

正式支持——GitHub Actions 上会构建并测试这些平台：

| 系统         | 预设                                                                         | 说明                                                       |
| ------------ | ---------------------------------------------------------------------------- | ---------------------------------------------------------- |
| Linux，glibc | `linux-gcc-debug`、`linux-gcc-release`、`linux-gcc-san`、`linux-clang-debug` | x86_64 和 aarch64；预编译包覆盖六个架构                    |
| macOS 12+    | `macos-debug`、`macos-release`                                               | arm64 和 x86_64；Xcode 15+，自动找 Homebrew 的 `openssl@3` |
| Windows 10+  | MSYS2 mingw64 原生构建；`windows-x86_64-debug` 从 POSIX 宿主交叉编译         | x86_64；推荐直接用预编译包                                 |

Linux 和 Windows 每次 push 和 PR 都跑；macOS 只在每周定时任务和手动触发时跑——
GitHub 的 macOS runner 似乎供给紧张，排队要很久。

标准库只支持 libstdc++ 和 libc++。libc++ 主要是为了适配 macOS；Linux + libc++
也能编译、能跑，只是没有 CI——用 `linux-clang-libcxx-debug` 在本机验证。下限是
GCC 11、Clang 18（Ubuntu 22.04 / 24.04 的版本），macOS 是 Xcode 15。

理论上支持——代码路径在，但没有预设、也没有 CI 覆盖：作者对这些平台不熟悉，也
没法在这里验证。

| 系统                                      | 说明                                                |
| ----------------------------------------- | --------------------------------------------------- |
| Linux，musl                               | 用上面那组 Linux 预设，未测过                       |
| FreeBSD 13+                               | 没有预设；系统 clang，`pkg install openssl3`        |
| 其它 POSIX（NetBSD、OpenBSD、Solaris 等） | 没有预设；要 OpenSSL 3.0+ 或 1.1.1，不支持 LibreSSL |
| Windows，MSVC                             | 没有预设，也没有 CI                                 |

FreeBSD 和其它 POSIX 手工配置：
`cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release`。这条路只需要 3.13 的下限，
不用预设要求的 3.21。

### Windows 用户注意

`windows-x86_64-debug` 从 POSIX 宿主交叉编译，不是 Windows 用户拿二进制的方式：
直接在发布页下载 x86_64 预编译包，或者用本机工具链在 Windows 上从源码构建
（Windows 宿主不对应任何预设）。

预编译包和交叉构建的 exe 都静态链接运行时，只依赖系统 DLL。

exe 是控制台程序：考虑到 Windows 用户的操作习惯，不带参数
启动时它会先给出提示、等一次按键，再以 `64` 退出，双击打开的窗口不会一闪而过。

安装脚本 `tools/install.py` 在 Windows 宿主上用不了，它依赖的预设在那里不存在，
应该手动构建，更建议直接使用预编译二进制。

## 文档

- [用法](docs/USAGE.zh-cn.md)：子命令、选项、示例
- [契约](docs/CONTRACTS.zh-cn.md)：固定下来的形状——算法名、清单格式、结果流、报告块与
  比较输出、诊断输出、退出状态
- [provider 契约](docs/PROVIDER-ABI.zh-cn.md)：写一个动态算法模块要导出什么
- [实验性功能](docs/BETA.zh-cn.md)：实验性构建在原版之上多出或改动的地方
- [更新记录](CHANGELOG.zh-cn.md)：按版本归并的主要变化

man 页由英文版[用法](docs/USAGE.md)生成，两者不会各写一份：每次构建时
`tools/gen-manpage.py` 把它渲染成构建目录里的 `tsubaki.1`（只渲染这一个文件用
`--target manpage`），`cmake --install` 会把它装上。

每条规则在这些文档里通常只有一个归属——面向用户的行为在用法，固定的形状在契约，
模块契约在 provider 契约——其它文档只做链接。

## 安装出的文件

`cmake --install`（以及调用它的 `tools/install.py`）会在 `CMAKE_INSTALL_PREFIX`
下装上这些文件，默认前缀是 `/usr/local`：

| 安装路径                                    | 内容                                                        |
| ------------------------------------------- | ----------------------------------------------------------- |
| `bin/tsubaki`                               | 可执行文件                                                  |
| `share/man/man1/tsubaki.1`                  | man 页，由 `docs/USAGE.md` 生成；配置时没有 Python 3 就不装 |
| `share/bash-completion/completions/tsubaki` | bash 补全                                                   |
| `share/zsh/site-functions/_tsubaki`         | zsh 补全                                                    |

## 测试

个人项目，单作者维护。测试覆盖基础行为、provider ABI 契约和内建算法的差分对拍，
用 GoogleTest 框架编写。GoogleTest 和 reproc 是构建期的测试依赖，分别来自
`external/googletest` 和 `external/reproc` 子仓库；只要配置测试二进制就需要它们，
它们不属于安装出的程序。

测试二进制默认就会构建（`BUILD_TESTING=ON`），不要它传 `-DBUILD_TESTING=OFF`。
`TSUBAKI_NOSSL` 和 `TSUBAKI_BETA` 构建不构建测试二进制。
用 `ctest` 运行，也可以直接运行构建目录下的 `tsubaki-tests`。

CI 在每次推送到 `main` 时跑这组预设：`linux-gcc-cxx17-debug` 让 C++17 下限一直
有构建和测试，真正的 OpenSSL 1.1.1w 构建则检查 `linux-gcc-nomac-debug` 强制打开
的那条路径。`TSUBAKI_NOSSL` 构建不跑测试，但除了算法表之外编的是同一份代码，
由其它任务覆盖。

测试程序、安装脚本自身的用法和输出不做稳定性保证。

## 开发分支与实验性构建

`dev` 是干活的分支：提交按原样进，有时还没测过，推上去也不跑 CI。`dev` 里的
非实验部分是开发前沿，做完的功能立即转正。`main` 不同，每次推送和 PR 都过
GitHub Actions，构建和测试都会跑一遍；macOS 例外，只在每周定时任务和手动触发
时跑。`main` 常在打版本号时从 `dev` 快进过来，所以一个发布通常对应从 `main`
构建出来的东西。看进展用 `dev`，要发布用 `main`。`dev` 的历史可能被改写——
rebase、amend 或强推——`main` 则不会。

实验性功能是 `dev` 里单独的自由探索空间：与 `dev` 的非实验部分不同，里面的功能
可能被丢弃，也可能在以后的某个版本转正。`TSUBAKI_BETA`（`-DTSUBAKI_BETA=ON`，
由 `linux-gcc-beta-debug` 和 `linux-gcc-beta-release` 两个配置预设打开）启用它们并
标记构建：`-V` 在版本号后打印 `-beta`；也不构建测试二进制。`TSUBAKI_BETA` 不能在
`main` 分支上打开，configure 阶段会直接报错；其它分支、detached HEAD 以及没有 `.git`
的源码树都可以。实验性构建没有任何契约——
[契约](docs/CONTRACTS.zh-cn.md)和[provider 契约](docs/PROVIDER-ABI.zh-cn.md)都不
约束它——不要拿它写脚本、打包或发布。实验性构建多出或改动的地方见
[实验性功能](docs/BETA.zh-cn.md)，它不一定跟着代码更新；`--help` 文本描述的是标准
构建，只在末尾加一句提示。

## 与旧版 Tsubaki 的关系

本项目是旧版 [Tsubaki](https://github.com/Lawrence-Charland/Tsubaki) 的精神续作。
旧版用 C++17 和 OpenSSL，一个源文件里装着三种模式——计算校验和、查找重复文件、
比较两份结果。旧版对应仓库的 `old` 分支，该仓库现已归档。

重写后代码高度模块化：扫描、哈希、provider 和子命令各占一层，输入统一成任务流
送进工作线程，旧版那个什么都装的 `file_list` 已不存在。

功能上的对比：

- 旧版仅支持 `Linux` 平台，该重写版支持主流的 `POSIX` 平台及 `Windows 10+`。

- 旧版对清单格式没有契约，新版的清单的非注释行对齐 GNU coreutils 的识别格式。

- 旧版只有 `md5`、`sha1`、`sha256`、`sha512` 四种摘要；新版光是内建摘要的数量就
  远超旧版，还多了密钥哈希，算法表也能由 provider 动态扩展。名字冻结，不会删改。

- 新增 `verify` 与 `algo` 两个子命令：前者按清单里的 `Algorithm:` 头重算，报出
  `Changed`/`Unsure`，有差异就退 2；旧版只能重算一遍再用 `cmp` 比两份清单。后者
  说明单个算法的摘要长度和密钥规则。另有 `-V` 版本号与 `-C` 选项词表。

- 去重模式不再单列；按大小过滤、`--focus`、`--plain-list`、`--balance` 排序、
  `--buffer-size`/`--max-buffer-size` 和 `stdin-plain-list` 都没有保留；纯路径
  列表要写成 `<NONE> <路径>`，给 `-` 或放进 `-l` 的文件。旧版的预扫描与
  `--test` 预演回来了，现在是 `--prescan` 和 `--test`（见[用法](docs/USAGE.zh-cn.md#预扫描与预演)）。
  多线程改为默认用硬件并发数，旧版只在总大小超过 1 GiB 时才开，默认还是单线程。

- 旧版 `sum` 的命令行多半不用改：`sum <算法> <路径>` 的顺序没变，`--exclude`、
  `-v`、`--force-rescan` 与 `--allow-symlinks` 原样有效；`--thd-amount`
  改叫 `--thread`，读列表的 `stdin` 换成 `-`。

- 报告字段与退出码成了契约：字段名冻结，旧版只把它当排版；错误条目改成统一的
  `Value`/`Message`/`Operation` 三段。退出码从 0/1 扩到 sysexits 的
  64/66/70/73、`verify` 的 2，以及中断的 130 和 250。

- 大部分情况下，清单两边可以互读，只有报告块的字段换了名字。

名字是旧版就定下的，取自《四月是你的谎言》里的泽部椿（Sawabe Tsubaki），
纯纯个人喜好，和校验和没有关系。

## 许可证

Tsubaki-Next 以 GNU 通用公共许可证第 2 版发布，全文见 [COPYING](COPYING)。

解析库 LC-ArgParser 是同一作者的另一个项目，按 MIT 许可发布；它自带的 `LICENSE`
随源码一起分发，构建时取用的那份仍归 MIT。
