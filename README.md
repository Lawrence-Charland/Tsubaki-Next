# Tsubaki-Next

[中文](README.zh-cn.md)

Generate, verify and compare checksum manifests. Input can be a file, a
directory tree, an existing manifest or standard input, combined freely in one
run and hashed in parallel. The result is a manifest: one `<checksum> <path>`
line per file, followed by a `#` report block naming the algorithm, the counts,
the duration and the errors. Manifest lines interoperate with GNU coreutils hash
tools: `sha256sum -c` verifies what it writes, and it reads what `sha256sum`
writes.

Built-in algorithms cover the common digests and keyed hashes (HMAC, keyed
BLAKE2), and `tsubaki -a` lists them all; anything missing comes from a
provider, see [Dynamic algorithms](docs/USAGE.md#dynamic-algorithms).

Four subcommands: `sum` generates a manifest, `verify` re-hashes the paths a
manifest names and reports what changed and what it could not decide, `cmp`
compares two manifests, and `algo` describes a single algorithm.
`verify` answers "did anything change since the record?",
`cmp` answers "what exactly changed between two runs?", and they chain: refresh
with `verify`, then compare the result against the old manifest with `cmp`.

## Quick start

Prebuilt binaries for some platforms are available from the
[releases page](https://github.com/Lawrence-Charland/Tsubaki-Next/releases):
statically linked with OpenSSL compiled in, so you unpack and run. Each tarball
also carries the dynamic providers under `providers/` (see
[Dynamic algorithms](docs/USAGE.md#dynamic-algorithms)) and the man page as
`tsubaki.1` in its top directory. Every other platform builds from source, see
[Building](#building).

A first run:

```sh
tsubaki sum sha256 . -o sums.txt     # write a manifest
tsubaki verify sums.txt              # re-hash, printing the result
tsubaki cmp old.txt new.txt          # compare them, printing the differences
```

The output of `sum` is the manifest, and both `verify` and `cmp` consume it.
Results go to stdout unless `-o` names a file; `-v` shows live progress on
stderr. Put options after the inputs — [Argument
parsing](docs/USAGE.md#argument-parsing) explains what a separated value does.

## Building

Every platform without a prebuilt tarball builds from source. On Linux and
macOS, `tools/install.py` builds and installs in one step; to control each step
yourself, see [Manual build and install](#manual-build-and-install).

### Dependencies

Configure cannot proceed without:

- CMake 3.21+ for the presets; configuring by hand has a floor of 3.13.
- A C++17 compiler — GCC 11+, Clang 18+, or Xcode 15 on macOS — with C++20 the
  default. The Linux presets resolve `g++`/`gcc` or `clang++`/`clang` through
  `PATH`.
- Ninja, because the presets name it as the generator; configuring by hand
  accepts any generator. `tools/install.py` configures a new build directory
  with Unix Makefiles and does not need Ninja.
- OpenSSL 1.1.1 or newer, 3.0+ for the full algorithm set (1.1.1 builds the
  digests only, without the keyed algorithms). LibreSSL is rejected.
  `-DTSUBAKI_NOSSL=ON` drops OpenSSL entirely and leaves the binary with no
  built-in algorithm; see [Supported platforms](#supported-platforms).
- The `external/LC-ArgParser` submodule, whose sources are compiled into
  `tsubaki`; `tools/install.py` fetches it first when it is empty.

Configure tolerates anything missing from this list:

- Git, only for the commit and branch that `tsubaki -V` reports; without git
  or a `.git` directory `-V` prints `unknown`.
- Python 3, only for the man page via `tools/gen-manpage.py`; without it
  configure warns and there is no `manpage` target, so `cmake --install`
  installs no man page. `tools/install.py` is a Python script and does need
  Python 3.
- The test submodules `external/googletest` and `external/reproc`: the test
  binary is on by default (`BUILD_TESTING=ON`) and configure fails when they
  are empty, so pass `-DBUILD_TESTING=OFF` to build without them. They serve
  the tests only, and the install script builds no tests, so it needs none of
  them.

### Installing

On Linux and macOS, `tools/install.py` builds and installs in one step: it
picks the release preset for the host, fetches `external/LC-ArgParser` when it
is empty, reuses `build/<preset>` incrementally, builds and only then asks
whether to install. It configures with `-DBUILD_TESTING=OFF` and does not fetch
the test dependencies, so installing the program does not pull in the test
framework:

```sh
git clone https://github.com/Lawrence-Charland/Tsubaki-Next
cd ./Tsubaki-Next
./tools/install.py            # into /usr/local
./tools/install.py /opt/tsubaki
```

The only positional argument is the install prefix, `/usr/local` when omitted;
the optional flags are `--beta` to enable experimental features (disabled on
`main`), `--fresh` to refresh the build files, and
`--preset <preset-name>` to pick the preset instead of choosing one
automatically. It needs Python 3 and the same CMake 3.21+ as above, but not
Ninja: a new build directory is configured with Unix Makefiles. It does not run
on Windows, where there is no native preset; see
[For Windows users](#for-windows-users).

### Manual build and install

To control each step yourself:

```sh
git clone https://github.com/Lawrence-Charland/Tsubaki-Next
cd ./Tsubaki-Next
git submodule update --init external/LC-ArgParser
cmake --preset linux-gcc-release -DBUILD_TESTING=OFF
cmake --build --preset linux-gcc-release
sudo cmake --install ./build/linux-gcc-release
```

The example uses `linux-gcc-release`; on other platforms pick the matching
preset from [Presets](#presets) — `macos-release` on macOS — and on Windows
configure by hand (see [For Windows users](#for-windows-users)).

See [Installed files](#installed-files) for what `cmake --install` installs.

#### Presets

##### Platform presets

Day-to-day builds; the install script picks the release one for the host.

| Preset                                 | What it changes                                |
| -------------------------------------- | ---------------------------------------------- |
| `linux-gcc-debug`, `linux-gcc-release` | Default GCC build on Linux                     |
| `macos-debug`, `macos-release`         | Apple toolchain                                |
| `windows-x86_64-debug`                 | Cross-compile from a POSIX host with MinGW-w64 |

##### Special presets

Linux-only variations meant for development — local checks and CI. Each
exercises one code path and is not a daily build choice.

| Preset                                             | What it changes                                                                                                                                                                |
| -------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `linux-clang-debug`, `linux-clang-release`         | Clang instead of GCC                                                                                                                                                           |
| `linux-clang-libcxx-debug`                         | Clang against libc++, for local runs                                                                                                                                           |
| `linux-clang-libcxx-cxx17-debug`                   | Clang against libc++ under C++17                                                                                                                                               |
| `linux-gcc-san`                                    | Debug plus AddressSanitizer and UndefinedBehaviorSanitizer, for local checks only                                                                                              |
| `linux-gcc-nomac-debug`, `linux-gcc-nomac-release` | `TSUBAKI_NOMAC=ON`: takes the OpenSSL 1.1.1 code path on a modern OpenSSL                                                                                                      |
| `linux-gcc-nossl-debug`, `linux-gcc-nossl-release` | `TSUBAKI_NOSSL=ON`: no OpenSSL, no built-in algorithms, no test binary                                                                                                         |
| `linux-gcc-cxx17-debug`, `linux-gcc-cxx17-release` | `CMAKE_CXX_STANDARD=17`                                                                                                                                                        |
| `linux-gcc-beta-debug`, `linux-gcc-beta-release`   | `TSUBAKI_BETA=ON`: experimental features, no test binary, disabled on `main`; see [Development branches and experimental builds](#development-branches-and-experimental-builds) |

#### Build options

- `TSUBAKI_NOSSL=ON`: a compatibility option, not the normal way to run the
  program; it skips OpenSSL entirely and carries no built-in algorithm, so
  dynamic providers are all it can hash with. `tsubaki-tests` is left out,
  since the suites need the built-in algorithms; apart from those tables it
  compiles the same code as the other presets.
- `TSUBAKI_NOMAC=ON`: defines `TSUBAKI_NOMAC` even on OpenSSL 3.0+, so the code
  path taken with OpenSSL 1.1.1 is built and tested on a modern OpenSSL.
- `CMAKE_CXX_STANDARD=17`: pins C++17, where the standard library has no
  `std::osyncstream`, so the hand-written fallback is built instead (libc++
  takes that fallback at C++20 too, since it does not ship `std::osyncstream`).
- `TSUBAKI_BETA=ON`: experimental features; the test binary is left out
  too, and the `main` branch rejects it. See [Development branches and
  experimental builds](#development-branches-and-experimental-builds).
- `BUILD_TESTING=OFF`: leave out the test binary; see [Testing](#testing).

## Supported platforms

Formally supported — GitHub Actions builds and tests these platforms:

| System       | Presets                                                                      | Notes                                                                   |
| ------------ | ---------------------------------------------------------------------------- | ----------------------------------------------------------------------- |
| Linux, glibc | `linux-gcc-debug`, `linux-gcc-release`, `linux-gcc-san`, `linux-clang-debug` | x86_64 and aarch64; release tarballs cover six architectures            |
| macOS 12+    | `macos-debug`, `macos-release`                                               | arm64 and x86_64; Xcode 15+, Homebrew's `openssl@3` found automatically |
| Windows 10+  | MSYS2 mingw64 build; `windows-x86_64-debug` cross-compiles from POSIX        | x86_64; the prebuilt tarball is the recommended way                     |

Linux and Windows run on every push and pull request. macOS runs only on the
weekly schedule and on manual dispatch: GitHub's macOS runners seem to be in
short supply and queue for a long time.

Only libstdc++ and libc++ are supported standard libraries. libc++ is there
mainly for macOS; Linux + libc++ builds and works too, it just has no CI job —
`linux-clang-libcxx-debug` is how to check it locally. The floors are GCC 11 and
Clang 18 (the versions in Ubuntu 22.04 and 24.04); on macOS, Xcode 15.

Theoretically supported — the code paths exist, but no preset and no CI job
cover them, the author is not familiar enough with these systems to promise
anything, and there is no way to test them here:

| System                                      | Notes                                   |
| ------------------------------------------- | --------------------------------------- |
| Linux, musl                                 | the Linux presets above apply, untested |
| FreeBSD 13+                                 | base clang, `pkg install openssl3`      |
| other POSIX (NetBSD, OpenBSD, Solaris, ...) | OpenSSL 3.0+ or 1.1.1; no LibreSSL      |
| Windows, MSVC                               | no preset, no CI job                    |

On FreeBSD and the other POSIX systems, configure by hand:
`cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release`. That path only needs the
3.13 floor, not the 3.21 the presets require.

### For Windows users

`windows-x86_64-debug` cross-compiles from a POSIX host, which is not how a
Windows user gets a binary: take the prebuilt x86_64 tarball from the releases
page, or build from source on Windows with your own toolchain (no preset
applies on a Windows host).

Both the prebuilt and the cross-built exe link the runtime statically, so they
need only the system DLLs.

The exe is a console program: with Windows users' habits in mind, started with
no arguments it prints a hint, waits for a key and exits `64`, so a
double-clicked exe does not vanish without a word.

The install script `tools/install.py` does not work on a Windows host, since
the presets it drives do not exist there; build by hand instead, or better, use
the prebuilt binary.

## Documentation

- [Usage](docs/USAGE.md): subcommands, options, worked examples
- [Contracts](docs/CONTRACTS.md): the fixed shapes — algorithm names, the
  checksum-file format, the result stream, report and comparison blocks,
  diagnostic output, exit status
- [Provider contract](docs/PROVIDER-ABI.md): what a dynamic algorithm module
  has to export
- [Experimental features](docs/BETA.zh-cn.md) (Chinese only): what experimental
  builds add or change, on top of the standard build
- [Changelog](CHANGELOG.zh-cn.md) (Chinese only): major changes by release

The man page is generated from the English [Usage](docs/USAGE.md), so the two
cannot drift apart: `tools/gen-manpage.py` renders it to `tsubaki.1` in the
build tree on every build (`--target manpage` renders that one file), and
`cmake --install` installs it.

Each rule usually has one home across these documents — user-visible behaviour in
Usage, the fixed shapes in Contracts, the module contract in Provider contract —
and the other documents link to it.

## Installed files

`cmake --install` (and `tools/install.py`, which calls it) installs these files
under `CMAKE_INSTALL_PREFIX`, `/usr/local` by default:

| Installed path                              | What it is                                                                                      |
| ------------------------------------------- | ----------------------------------------------------------------------------------------------- |
| `bin/tsubaki`                               | the executable                                                                                  |
| `share/man/man1/tsubaki.1`                  | the man page, generated from `docs/USAGE.md`; left out when Python 3 was missing at configure   |
| `share/bash-completion/completions/tsubaki` | bash completion                                                                                 |
| `share/zsh/site-functions/_tsubaki`         | zsh completion                                                                                  |

## Testing

A single-author project. The tests cover basic behavior, the provider ABI
contract, and differential checks of the built-in algorithms, and they are
written against GoogleTest. GoogleTest and reproc are build-time test
dependencies taken from the `external/` submodules; they are required whenever
the test binary is configured and are not part of the installed program. The
provider ABI fixtures under `tests/fixtures/abi` are compiled as shared modules
by CMake alongside the test binary.

The test binary is built by default (`BUILD_TESTING=ON`); pass
`-DBUILD_TESTING=OFF` to leave it out. A `TSUBAKI_NOSSL` or `TSUBAKI_BETA` tree
builds no test binary. Use `ctest`, or run `tsubaki-tests` from the build
directory.

CI runs the preset matrix on every push to `main`: `linux-gcc-cxx17-debug`
keeps the C++17 floor built and tested, and a real OpenSSL 1.1.1w build checks
the path `linux-gcc-nomac-debug` forces on. The `TSUBAKI_NOSSL` build leaves the
tests out; apart from the algorithm tables it compiles the same code, so the
other jobs cover it.

The test program's and the install script's own usage and output are not
guaranteed to stay stable.

## Development branches and experimental builds

`dev` is where the work happens: commits land as they are, sometimes untested,
and a push to it starts no CI. The non-experimental part of `dev` is the
development frontier, where finished features graduate at once. `main` is
different: every push and pull request goes through GitHub Actions, building
and testing the tree, except macOS, which only runs on the weekly schedule and
manual dispatch. `main` usually fast-forwards from `dev` when a version is
tagged, so a release usually corresponds to a build from `main`. Follow the
work on `dev`; build a release from `main`. The history of `dev` may be
rewritten — rebased, amended or force-pushed — while `main` is never rewritten.

Experimental features are a separate, free exploration space within `dev`:
unlike the non-experimental part there, they may be dropped or may graduate in
some later version. `TSUBAKI_BETA` (`-DTSUBAKI_BETA=ON`, set by the
`linux-gcc-beta-debug` and `linux-gcc-beta-release` configure presets) enables
them and marks the build: `-V` prints `-beta` after the version; the test binary
is left out. `TSUBAKI_BETA` cannot be enabled on `main`, where configure fails;
every other branch, a detached HEAD and a source tree without `.git` are
accepted. An experimental build carries no contract at all — nothing in
[Contracts](docs/CONTRACTS.md) or [Provider contract](docs/PROVIDER-ABI.md)
binds it — so do not rely on it in scripts, packages or releases. What an
experimental build adds or changes is in [Experimental features](docs/BETA.zh-cn.md),
which may lag behind the code. The `--help` text describes the standard build
and says so only in a notice at the end.

## Relationship to the original Tsubaki

This project is the spiritual successor of the original
[Tsubaki](https://github.com/Lawrence-Charland/Tsubaki). The original was
written in C++17 against OpenSSL and packed three modes into one source file —
computing checksums, finding duplicates, and comparing two result files. That
code lives on the repository's `old` branch; the repository is now archived.

The rewrite is modular: scanning, hashing, providers and the subcommands each
sit in their own layer, input reaches the workers as a task stream, and the
original's catch-all `file_list` is gone.

A feature comparison:

- The original supported only `Linux`; the rewrite supports the mainstream
  `POSIX` platforms and `Windows 10+`.

- The original had no manifest format contract; in the rewrite, non-comment
  manifest lines match the format GNU coreutils recognizes.

- The original had four digests — `md5`, `sha1`, `sha256` and `sha512`; the
  rewrite's built-in digests alone far outnumber them, it adds keyed hashes,
  and providers can extend the list. The built-in names are frozen: none is
  removed or renamed.

- Two subcommands are new: `verify` re-hashes against the manifest's
  `Algorithm:` header and reports `Changed`/`Unsure`, exiting 2 when there is
  a difference, where the original had to re-hash and compare two manifests
  with `cmp`; `algo` describes a single algorithm's digest length and key
  rules. `-V` prints the version and `-C` an option word list.

- There is no separate deduplication mode; size filtering, `--focus`,
  `--plain-list`, `--balance` sorting, `--buffer-size`/`--max-buffer-size` and
  `stdin-plain-list` are gone; a plain path list must be written as
  `<NONE> <path>`, given to `-` or placed in a file passed to `-l`. The old
  pre-scan and `--test` dry run return as `--prescan` and `--test` (see
  [USAGE](docs/USAGE.md#pre-scan-and-test)). Threads now default to the
  hardware concurrency; the original only started them above 1 GiB total and
  defaulted to one.

- Most old `sum` command lines still work: the order of
  `sum <algorithm> <paths>` is unchanged, and `--exclude`, `-v`,
  `--force-rescan` and `--allow-symlinks` keep their names; `--thd-amount`
  became `--thread`, and the `stdin` positional became `-`.

- The report fields and exit codes became a contract: field names are frozen,
  where the original treated the block as layout; error entries became the
  uniform `Value`/`Message`/`Operation` lines. Exit codes grew from 0/1 to the
  sysexits 64/66/70/73, `verify`'s 2, and 130/250 on interrupt.

- In most cases, the manifests are readable by either version; only the report
  fields were renamed.

The name predates the rewrite: it comes from Tsubaki Sawabe in _Your Lie in
April_ — purely personal preference — which has nothing to do with checksumming.

## License

Tsubaki-Next is released under the GNU General Public License, version 2. See
[COPYING](COPYING) for the full text.

The argument parser, LC-ArgParser, is a separate project by the same author,
licensed under MIT; its own `LICENSE` file travels with it, and the copy used at
build time stays under that licence.
