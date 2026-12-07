# Tsubaki-Next

[English](README.md)

生成、核对和比较校验和清单。输入可以是一个文件、一棵目录树、一份已有的清单
或者标准输入，一次运行里任意组合、并行计算。输出是一份清单：每个文件一行
`<校验和> <路径>`，末尾跟一块 `#` 开头的报告，写明算法、处理数、耗时和错误。
清单行与 GNU coreutils 的哈希工具输出互相兼容：`sha256sum -c` 能校验它写出的
清单，它也能读 `sha256sum` 写出的清单。

内建算法覆盖常见摘要与密钥哈希（HMAC、带密钥 BLAKE2），完整名单见
`tsubaki -a`；不够的由 provider 补，见[更多的算法支持](#更多的算法支持)。

四个子命令：`sum` 生成清单，`verify` 按清单重算并报出变了和无法判断的条目，
`cmp` 比较两份清单，`algo` 说明单个算法。`verify` 回答
“和记录相比变了没有”，`cmp` 回答“两次之间具体变了什么”，两者可以接力：先用
`verify` 刷新，再用 `cmp` 和旧清单细比。

它是旧版 [Tsubaki](https://github.com/Lawrence-Charland/Tsubaki) 的精神续作，但
不是功能超集：缺什么见[与旧版 Tsubaki 的关系](#与旧版-tsubaki-的关系)。

## 快速开始

部分平台提供预编译二进制，从
[发布页](https://github.com/Lawrence-Charland/Tsubaki-Next/releases)获取即可：
静态链接、OpenSSL 已经编进去，解压就能用。每个包里还带 `providers/`（见
[动态算法](docs/USAGE.zh-cn.md#动态算法)）。其它平台从源码构建，需要 CMake
3.21+、C++17 或更新的编译器（默认 C++20）、OpenSSL 和 Ninja。OpenSSL 3.0+
给出完整的算法集；1.1.1 也能构建，只是没有密钥哈希：

```sh
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
```

二进制落在 `build/linux-gcc-release/tsubaki`；`cmake --install` 装到
`CMAKE_INSTALL_PREFIX/bin`（默认 `/usr/local`）。LC-ArgParser 来自
`external/LC-ArgParser` 子仓库：克隆时带 `--recursive`，已有检出里跑一次
`git submodule update --init`；configure 本身不需要网络。

跑一遍：

```sh
tsubaki sum sha256 . -o sums.txt     # 生成清单
tsubaki verify sums.txt              # 重算，结果打到 stdout
tsubaki cmp old.txt new.txt          # 比较两份清单，差异打到 stdout
```

`sum` 的输出就是清单，`verify` 和 `cmp` 都吃这份清单。除非用 `-o` 指定文件，
结果都打到 stdout；`-v` 在 stderr 上显示实时进度。选项写在输入之后，分离写出的值
怎么取见[用法](docs/USAGE.zh-cn.md#用法)。

## 更多的算法支持

程序本体只提供 20 种内建算法——10 种摘要加 10 种密钥哈希，名单见
[算法](docs/USAGE.zh-cn.md#算法)。用 OpenSSL 3.0 之前的版本构建时只有 10 种摘要，
密钥哈希需要 `EVP_MAC`，见[支持的平台](#支持的平台)。不够用时不必改代码，
交给动态 provider：附属工程
[Tsubaki-Sample-Providers](https://github.com/Lawrence-Charland/Tsubaki-Sample-Providers)
提供一整套现成的，构建、安装和使用方法见
[动态算法](docs/USAGE.zh-cn.md#动态算法)，
具体支持哪些以那个仓库的 README 为准。

`tsubaki algo <名字>` 能看到宽度、密钥格式和它接受的开关；想自己写一个，看
[provider 契约](docs/PROVIDER-ABI.zh-cn.md)。

`--restrict` 在单次运行里关掉 provider 扫描（旧拼写 `--no-dpf` 仍然可用），
细节见[动态算法](docs/USAGE.zh-cn.md#动态算法)。如果启动后立刻崩溃，多半是动态库的
glibc 版本不匹配，可以用该选项暂时避开。

## 支持的平台

正式支持——每次 push 都会在 GitHub Actions 上构建并测试这些平台：

| 系统         | 预设                                                                         | 说明                                                       |
| ------------ | ---------------------------------------------------------------------------- | ---------------------------------------------------------- |
| Linux，glibc | `linux-gcc-debug`、`linux-gcc-release`、`linux-gcc-san`、`linux-clang-debug` | x86_64 和 aarch64；预编译包覆盖六个架构                    |
| macOS 12+    | `macos-debug`、`macos-release`                                               | arm64 和 x86_64；Xcode 15+，自动找 Homebrew 的 `openssl@3` |
| Windows 10+  | MSYS2 mingw64 原生构建；`windows-x86_64-debug` 从 POSIX 宿主交叉编译         | x86_64；推荐直接用预编译包                                 |

标准库只支持 libstdc++ 和 libc++。libc++ 主要是为了适配 macOS；Linux + libc++
也能编译、能跑，只是没有 CI——用 `linux-clang-libcxx-debug` 在本机验证。下限是
GCC 11、Clang 18（Ubuntu 22.04 / 24.04 的版本），macOS 是 Xcode 15。

理论上支持——代码路径在，但没有预设、也没有 CI 覆盖：作者对这些小众平台不熟悉，也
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

`linux-clang-debug` 是 Clang 预设；`linux-clang-libcxx-debug` 用 libc++ 编同一份
代码，只在本机跑。`linux-gcc-san` 在 Debug 构建上开着 ASan 和 UBSan，只用于
本机跑。`linux-gcc-nomac-debug` 强制打开 `TSUBAKI_SSL_NOMAC`，用新的
OpenSSL 走 1.1.1 那条路径；CI 另有一份真 1.1.1w 的构建。

也有完全不装 OpenSSL 的构建：`linux-gcc-nossl-debug` 和 `linux-gcc-nossl-release`
打开 `TSUBAKI_NOSSL`，CMake 跳过 OpenSSL，也不构建测试。剩下的空壳只能跑动态
provider，其余部分由别的预设和 CI 保证。这两个预设主要供作者自用；用户也能用，
只是大多数人没必要。

有三个预设把 `CMAKE_CXX_STANDARD` 钉在 17：标准库里没有 `std::osyncstream`，于是
改编译手写的回退实现——`linux-gcc-cxx17-debug`、`linux-gcc-cxx17-release` 和
`linux-clang-libcxx-cxx17-debug`。CI 跑第一个，所以 C++17 下限每次提交都会被编译
和测试；其它格子想要 C++17 版本，加 `-DCMAKE_CXX_STANDARD=17` 即可。
`linux-clang-libcxx-debug` 在 C++20 下本来就走回退实现，因为 libc++ 不提供
`std::osyncstream`。

`windows-x86_64-debug` 从 POSIX 宿主交叉编译，不是 Windows 用户拿二进制的方式：
直接在发布页下载 x86_64 预编译包，或者用本机工具链在 Windows 上从源码构建
（Windows 宿主不对应任何预设）。预编译包和交叉构建的 exe 都静态链接运行时，
只依赖系统 DLL。exe 是控制台程序：考虑到 Windows 用户的操作习惯，不带参数
启动时它会先给出提示、等一次按键，再以 `64` 退出，双击打开的窗口不会一闪而过。

## 文档

- [用法](docs/USAGE.zh-cn.md)：子命令、选项、清单格式、报告块、退出状态、中断
- [provider 契约](docs/PROVIDER-ABI.zh-cn.md)：写一个动态算法模块要导出什么
- [架构](docs/ARCHITECTURE.zh-cn.md)：模块划分、线程模型、数据流

每条规则在这些文档里只有一个归属——面向用户的行为在用法，模块契约在 provider
契约，实现细节在架构——其它文档只做链接。

文档与程序实际行为不一致时，以文档的解释为准，而不是程序的实际行为；作者保留
修改文档的权利。

## 与旧版 Tsubaki 的关系

旧版用 C++17 和 OpenSSL，一个二进制里装着三种模式——计算校验和、查找重复文件、
比较两份结果，仓库现已归档。重写后模式变成子命令，清单变成能回喂的中间产物，
算法从编译期列表变成可加载的模块。

- 旧版仅支持 `Linux` 平台，该重写版支持主流的 `POSIX` 平台及 `Windows 10+`。

- 旧版对清单格式没有契约，新版的清单的非注释行对齐 GNU coreutils 的识别格式。

- 旧版的算法支持列表是固定的，新版具有动态扩展能力。

- 去重模式不再单列；按大小过滤、`--test` 预演、`--balance` 排序和
  `stdin-plain-list` 没有保留；纯路径列表要写成 `<NONE> <路径>` 或走 `-l`。

- 旧版 `sum` 的命令行多半不用改：`sum <算法> <路径>` 的顺序没变，`--exclude`、
  `-v`、`--force-rescan` 与 `--allow-symlinks` 原样有效；`--thd-amount`
  改叫 `--thread`，读列表的 `stdin` 换成 `-`。

- 大部分情况下，清单两边可以互读，只有报告块的字段换了名字。

名字是旧版就定下的，取自《四月是你的谎言》里的泽部椿（Sawabe Tsubaki），
纯纯个人喜好，和校验和没有关系。

## 状态

个人项目，单作者维护；暂时没有添加安全审计，也没有模糊测试。
测试一定覆盖基础行为、provider ABI 契约和内建算法的差分；测试程序自身的用法和
输出不做稳定性保证。两个不变量：清单行与 coreutils 一致，报告键名冻结。内建算法
全部走 OpenSSL；动态 provider 是第三方代码，用之前先用 `tsubaki algo` 看它的
来源和脚本。

测试二进制用 `-DBUILD_TESTING=ON` 构建，用 `ctest` 运行。

`dev` 是干活的分支：提交按原样进，有时还没测过，推上去也不跑 CI。`main` 常在
打版本号时从 `dev` 快进过来，所以一个发布通常对应从 `main` 构建出来的东西。
看进展用 `dev`，要发布用 `main`。

## 许可证

Tsubaki-Next 以 GNU 通用公共许可证第 2 版发布，全文见 [COPYING](COPYING)。

解析库 LC-ArgParser 是同一作者的另一个项目，按 MIT 许可发布；它自带的 `LICENSE`
随源码一起分发，构建时取用的那份仍归 MIT。
