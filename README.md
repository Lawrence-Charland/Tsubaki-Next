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
provider, see [More algorithms](#more-algorithms).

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

## More algorithms

The program itself ships 28 built-in algorithms — 14 digests and 14 keyed
hashes, and those names are fixed for 3.x: none will be removed or renamed. The
list is under [Algorithms](docs/USAGE.md#algorithms). A build against OpenSSL
older than 3.0 has the digests only, since the keyed half needs `EVP_MAC`; see
[Supported platforms](#supported-platforms). Anything else comes from a
dynamic provider without a code change: the companion project
[Tsubaki-Sample-Providers](https://github.com/Lawrence-Charland/Tsubaki-Sample-Providers)
builds a set of them, and [Dynamic algorithms](docs/USAGE.md#dynamic-algorithms)
explains how to build, install and use providers. That repository's README
lists what it contains.

`tsubaki algo <name>` shows the digest width, the key format and the switches a
module accepts; to write one yourself, see the
[provider contract](docs/PROVIDER-ABI.md).

`--restrict` turns the provider scan off for one run (the earlier spelling,
`--no-dpf`, still works); the details are under
[Dynamic algorithms](docs/USAGE.md#dynamic-algorithms). A crash right at startup
usually means a provider library was built against a newer glibc; this switch
sidesteps it for now.

## Supported platforms

Formally supported — GitHub Actions builds and tests these platforms on every
push:

| System       | Presets                                                                      | Notes                                                                   |
| ------------ | ---------------------------------------------------------------------------- | ----------------------------------------------------------------------- |
| Linux, glibc | `linux-gcc-debug`, `linux-gcc-release`, `linux-gcc-san`, `linux-clang-debug` | x86_64 and aarch64; release tarballs cover six architectures            |
| macOS 12+    | `macos-debug`, `macos-release`                                               | arm64 and x86_64; Xcode 15+, Homebrew's `openssl@3` found automatically |
| Windows 10+  | MSYS2 mingw64 build; `windows-x86_64-debug` cross-compiles from POSIX        | x86_64; the prebuilt tarball is the recommended way                     |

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

`windows-x86_64-debug` cross-compiles from a POSIX host, which is not how a
Windows user gets a binary: take the prebuilt x86_64 tarball from the releases
page, or build from source on Windows with your own toolchain (no preset
applies on a Windows host). Both the prebuilt and the cross-built exe link the
runtime statically, so they need only the system DLLs. The exe is a console
program: with Windows users' habits in mind, started with no arguments it
prints a hint, waits for a key and exits `64`, so a double-clicked exe does not
vanish without a word.

## Building

Every platform without a prebuilt tarball builds from source, needing CMake
3.21+, a compiler for C++17 or newer (C++20 is the default), OpenSSL and Ninja.
OpenSSL 3.0 or newer gives the full algorithm set; 1.1.1 also works, without the
keyed algorithms:

```sh
git clone https://github.com/Lawrence-Charland/Tsubaki-Next --recursive
cd ./Tsubaki-Next
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
```

The binary lands in `build/linux-gcc-release/tsubaki`; `cmake --install` copies
it to `CMAKE_INSTALL_PREFIX/bin` (`/usr/local` by default) and the man page to
`CMAKE_INSTALL_PREFIX/share/man/man1`. LC-ArgParser comes from the
`external/LC-ArgParser` submodule; the tests depend on GoogleTest from the
`external/googletest` submodule and reproc from the `external/reproc` submodule,
so clone with `git clone --recursive`, or run `git submodule update --init` in
an existing checkout; configure itself needs no network access.

Installing into the system has a script: `tools/install.py` picks the release
preset for the host (the no-OpenSSL configuration when OpenSSL is missing),
fetches `external/LC-ArgParser` when it is empty, reuses `build/<preset>`
incrementally, builds and only then asks whether to install. It configures with
`-DBUILD_TESTING=OFF` and does not fetch the test dependencies, so installing
the program does not pull in the test framework:

```sh
./tools/install.py            # into /usr/local
./tools/install.py /opt/tsubaki
```

Its only argument is an optional prefix. It needs Python 3 and the same CMake
3.21+, but not Ninja: a new build directory is configured with Unix Makefiles.
It does not run on Windows, where there is no native preset.

The presets differ in the details below; each name replaces `linux-gcc-release`
in the two commands above.

`linux-clang-debug` is the Clang preset; `linux-clang-libcxx-debug` builds the
same code against libc++ for local runs. `linux-gcc-san` adds AddressSanitizer
and UndefinedBehaviorSanitizer to the Debug build for local runs.
`linux-gcc-nomac-debug` forces `TSUBAKI_NOMAC` on, so the code path
taken with OpenSSL 1.1.1 is built and tested on a modern OpenSSL; CI also
builds against a real 1.1.1w.

A build with no OpenSSL at all is a compatibility option, not the normal way to
run the program; it carries no built-in algorithm, so dynamic providers are all
it can hash with. `-DTSUBAKI_NOSSL=ON` skips `find_package(OpenSSL)` entirely,
and the `linux-gcc-nossl-debug` and `linux-gcc-nossl-release` presets set it.
That build leaves `tsubaki-tests` out, since the suites need the built-in
algorithms; apart from those tables it compiles the same code as the other
presets, whose tests therefore cover it too.

Three presets pin `CMAKE_CXX_STANDARD=17`, where the standard library has no
`std::osyncstream`, so the hand-written fallback is built instead:
`linux-gcc-cxx17-debug`, `linux-gcc-cxx17-release` and
`linux-clang-libcxx-cxx17-debug`. CI runs the first, so the C++17 floor is
built and tested on every push; any other cell takes
`-DCMAKE_CXX_STANDARD=17`. `linux-clang-libcxx-debug` already builds the
fallback at C++20, since libc++ does not ship `std::osyncstream`.

`TSUBAKI_BETA` (`-DTSUBAKI_BETA=ON`, set by the `linux-gcc-beta-debug` and
`linux-gcc-beta-release` configure presets) enables experimental features and
marks the build: `-V` prints `-beta` after the version. Experimental features
are the free exploration space. Unlike the non-experimental part of `dev`,
which is the development frontier and graduates finished work at once,
experimental features may be dropped or may graduate in some later version. An
experimental build carries no contract at all — nothing in
[Contracts](docs/CONTRACTS.md) or [Provider contract](docs/PROVIDER-ABI.md)
binds it — so do not rely on it in scripts, packages or releases. What an
experimental build adds or changes is in [Experimental features](docs/BETA.md),
which may lag behind the code. The `--help` text describes the standard build
and says so only in a notice at the end.

## Documentation

- [Usage](docs/USAGE.md): subcommands, options, worked examples
- [Contracts](docs/CONTRACTS.md): the fixed shapes — algorithm names, the
  checksum-file format, the result stream, report and comparison blocks,
  diagnostic output, exit status
- [Provider contract](docs/PROVIDER-ABI.md): what a dynamic algorithm module
  has to export
- [Experimental features](docs/BETA.md): what experimental builds add or
  change, on top of the standard build

The man page is generated from the English [Usage](docs/USAGE.md), so the two
cannot drift apart: `tools/gen-manpage.py` renders it to `tsubaki.1` in the
build tree on every build (`--target manpage` renders that one file), and
`cmake --install` installs it.

Each rule usually has one home across these documents — user-visible behaviour in
Usage, the fixed shapes in Contracts, the module contract in Provider contract —
and the other documents link to it.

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
  rules. `-V` prints the version and `-C` a completion word list.

- There is no separate deduplication mode; size filtering, `--focus`,
  `--plain-list`, `--test` dry runs, `--balance` sorting,
  `--buffer-size`/`--max-buffer-size` and `stdin-plain-list` are gone; a plain
  path list must be written as `<NONE> <path>`, given to `-` or placed in a
  file passed to `-l`. Threads now default to the hardware concurrency; the
  original only started them above 1 GiB total and defaulted to one.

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

## Testing

A single-author project. The tests cover basic behavior, the provider ABI
contract, and differential checks of the built-in algorithms, and they are
written against GoogleTest. GoogleTest and reproc are build-time test
dependencies taken from the `external/` submodules; they are required whenever
the test binary is configured and are not part of the installed program. The
provider ABI fixtures under `tests/fixtures/abi` are compiled as shared modules
by CMake alongside the test binary.

The test binary is built with `-DBUILD_TESTING=ON`. Use `ctest`, or run
`tsubaki-tests` from the build directory.

The test program's and the install script's own usage and output are not
guaranteed to stay stable.

`dev` is where the work happens: commits land as they are, sometimes untested,
and a push to it starts no CI. The non-experimental part of `dev` is the
development frontier, where finished features graduate at once; experimental
features are separate, a free exploration space whose features may be dropped or
may graduate in a later version, and an experimental build has no contract (see
[Building](#building)). `main`
is different: every push and pull request goes through GitHub Actions,
building and testing the tree. `main` usually fast-forwards from `dev` when a
version is tagged, so a release usually corresponds to a build from `main`.
Follow the work on `dev`; build a release from `main`.

## License

Tsubaki-Next is released under the GNU General Public License, version 2. See
[COPYING](COPYING) for the full text.

The argument parser, LC-ArgParser, is a separate project by the same author,
licensed under MIT; its own `LICENSE` file travels with it, and the copy used at
build time stays under that licence.
