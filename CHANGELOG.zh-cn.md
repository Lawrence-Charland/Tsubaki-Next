# 更新记录

This document is Chinese-only; there is no English version.

按版本倒序，只列主要变化；逐条细节见提交历史。

- **3.2.2**：修复 3.2.1 引入的 C++17 构建回归：`--help` 的选项列表不再使用 C++20 的 `std::erase_if`。
- **3.2.1**：新增 `--prescan` 与 `--test`；`--help` 按子命令分组列出选项并附一行说明；任务流错误在发现时立即写入 stderr，同时仍保留报告块。
- **3.2.0**: 新增 `--provider` 子命令；添加针对动态算法的 ArgParser 脚本的防御性检查。
- **3.1.0**：新增日志器（级别、颜色、`osyncstream`）；测试迁到 GoogleTest，子进程改用 reproc。
- **3.0.0**：确立 `CONTRACTS.md` 与 `PROVIDER-ABI.md`（ABI v3）契约；新增 man 页与安装脚本，发布包带 man 页；移除 `ARCHITECTURE*.md`；`verify` 接受多条不冲突的 `Algorithm:` 头；（内建）哈希单文件可被中断；Providers 的 ABI 变动，并确立版本号 ABI v3.
- **2.4.2**：内建算法从 20 种扩充到 28 种（14 摘要 + 14 密钥）。
- **2.4.1**：支持无 OpenSSL 构建（`TSUBAKI_NOSSL`）；新增 `--restrict`（`--no-dpf` 别名）与 nomac 预设。
- **2.4.0**：降低 CMake 与 OpenSSL 最低版本要求。
- **2.3.7**：支持 C++17，最低标准降为 C++17；C++17 中使用 `osyncstream` 回退实现。
- **2.3.6**：默认 C++ 标准降为 C++20；版本输出加入分支探测。
- **2.3.5**：支持 macOS 与 libc++；加入 GitHub Actions CI；ArgParser 改为子模块。
- **2.3.4**：新增 `--no-dpf`；发布新增 ppc64le 架构。
- **2.3.3**：修复参数记录；`sum` 加入参数记录。
- **2.3.2**：`verify` 失败退出码改为 2；清单新增 `Argument:` 记录；放宽 provider 名称 ABI。
- **2.3.1**：文档与代码格式整理；版本输出去掉构建时间；Windows 双击提示；平台探测标准化。
- **2.3.0**：支持 Windows 10+；新增 `--crlf`（仅 Windows，输出文件用 CRLF）；发布包附带预编译 provider。
- **2.2.2**：移除 `algo-info`；新增 ABI 黑盒测试；放宽 ABI 要求并修复 DPF。
- **2.2.1**：拆分 `main.cpp`；`cmp` 与 `verify` 默认输出到 stdout（不再默认生成文件）；优化进度渲染。
- **2.2.0**：新增 `USAGE.md` 并拆分 README；新增 shell 补全（`-C`）；清单行解析与写出改为 GNU 风格；报告块格式入约；新增 ASan/UBSan 预设。
- **2.1.4**：清单行改为双空格分隔；`-a` 增加 `EXTRA ARGS` 列；移除 `-l` 的 plain-list 支持。
- **2.1.3**：ABI 支持更多 provider 参数；ArgParser 更新。
- **2.1.2**：ABI 传递密钥长度；`-K` 改读原始文件并新增 `-T` 文本模式（取代 `--strip-crlf`）；新增 `algo-info`；支持类 Unix 平台。
- **2.1.1**：provider ABI 完全改为 C ABI；`dpa` 更名 `dpf`；新增 Clang 预设与示例 provider。
- **2.1.0**：支持动态 provider；新增 `--strip-crlf`。
- **2.0.1**：二进制发布准备；`verify` 支持 stdin 清单；新增 `-u`；修复命令行与头文件宏。
- **2.0.0**：重写后的首个版本：`sum`/`verify`/`cmp`、算法列表、密钥哈希、并行任务流与统一退出码。
