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

It is the spiritual successor of the original
[Tsubaki](https://github.com/Lawrence-Charland/Tsubaki), but not a feature
superset: what is missing is listed under
[Relationship to the original Tsubaki](#relationship-to-the-original-tsubaki).

## Quick start

Prebuilt binaries for some platforms are available from the
[releases page](https://github.com/Lawrence-Charland/Tsubaki-Next/releases):
statically linked with OpenSSL compiled in, so you unpack and run. Each tarball
also carries the dynamic providers under `providers/` (see
[Dynamic algorithms](docs/USAGE.md#dynamic-algorithms)). Every other platform
builds from source, needing CMake 3.21+, a compiler for C++17 or newer (C++20 is
the default), OpenSSL and Ninja. OpenSSL 3.0 or newer gives the full algorithm
set; 1.1.1 also works, without the keyed algorithms:

```sh
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
```

The binary lands in `build/linux-gcc-release/tsubaki`; `cmake --install` copies
it to `CMAKE_INSTALL_PREFIX/bin` (`/usr/local` by default). LC-ArgParser comes
from the `external/LC-ArgParser` submodule, so clone with `git clone
--recursive`, or run `git submodule update --init` in an existing checkout;
configure itself needs no network access.

A first run:

```sh
tsubaki sum sha256 . -o sums.txt     # write a manifest
tsubaki verify sums.txt              # re-hash, printing the result
tsubaki cmp old.txt new.txt          # compare them, printing the differences
```

The output of `sum` is the manifest, and both `verify` and `cmp` consume it.
Results go to stdout unless `-o` names a file; `-v` shows live progress on
stderr. Put options after the inputs — [Usage](docs/USAGE.md#usage) explains
what a separated value does.

## More algorithms

The program itself ships 20 built-in algorithms — 10 digests and 10 keyed
hashes; the list is under [Algorithms](docs/USAGE.md#algorithms). A build
against OpenSSL older than 3.0 has the digests only, since the keyed half needs
`EVP_MAC`; see [Supported platforms](#supported-platforms). Anything else
comes from a dynamic provider without a code change: the companion project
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

`linux-clang-debug` is the Clang preset; `linux-clang-libcxx-debug` builds the
same code against libc++ for local runs. `linux-gcc-san` adds AddressSanitizer
and UndefinedBehaviorSanitizer to the Debug build for local runs.
`linux-gcc-nomac-debug` forces `TSUBAKI_SSL_NOMAC` on, so the code path
taken with OpenSSL 1.1.1 is built and tested on a modern OpenSSL; CI also
builds against a real 1.1.1w.

A build without OpenSSL also works: `linux-gcc-nossl-debug` and
`linux-gcc-nossl-release` define `TSUBAKI_NOSSL`, CMake then skips OpenSSL and
builds no tests. What is left is a shell that runs dynamic providers only; the
other presets and CI already cover the rest. Both are mainly for the author;
you can use them, but most people will not need to.

Three presets pin `CMAKE_CXX_STANDARD=17`, where the standard library has no
`std::osyncstream`, so the hand-written fallback is built instead:
`linux-gcc-cxx17-debug`, `linux-gcc-cxx17-release` and
`linux-clang-libcxx-cxx17-debug`. CI runs the first, so the C++17 floor is
built and tested on every push; any other cell takes
`-DCMAKE_CXX_STANDARD=17`. `linux-clang-libcxx-debug` already builds the
fallback at C++20, since libc++ does not ship `std::osyncstream`.

`windows-x86_64-debug` cross-compiles from a POSIX host, which is not how a
Windows user gets a binary: take the prebuilt x86_64 tarball from the releases
page, or build from source on Windows with your own toolchain (no preset
applies on a Windows host). Both the prebuilt and the cross-built exe link the
runtime statically, so they need only the system DLLs. The exe is a console
program: with Windows users' habits in mind, started with no arguments it
prints a hint, waits for a key and exits `64`, so a double-clicked exe does not
vanish without a word.

## Documentation

- [Usage](docs/USAGE.md): subcommands, options, manifest format, report block,
  exit status, interrupts
- [Provider contract](docs/PROVIDER-ABI.md): what a dynamic algorithm module
  has to export
- [Architecture](docs/ARCHITECTURE.md): module layout, threading model, data
  flow

Each rule has one home across these documents — user-visible behaviour in
Usage, the module contract in Provider contract, and the implementation in
Architecture — and the other documents link to it.

Where these documents and the program disagree, the documents are what counts,
not the program's actual behavior; the author reserves the right to change them.

## Relationship to the original Tsubaki

The original was written in C++17 against OpenSSL and packed three modes into
one binary — computing checksums, finding duplicates, and comparing two result
files; that repository is now archived. The rewrite turned modes into
subcommands, the manifest into an intermediate that can be fed back, and
algorithms from a compile-time list into loadable modules.

- The original supported only `Linux`; the rewrite supports the mainstream
  `POSIX` platforms and `Windows 10+`.

- The original had no manifest format contract; in the rewrite, non-comment
  manifest lines match the format GNU coreutils recognizes.

- The original's algorithm list was fixed; the rewrite extends it dynamically.

- There is no separate deduplication mode; size filtering, `--test` dry runs,
  `--balance` sorting and `stdin-plain-list` are gone; a plain path list must
  be written as `<NONE> <path>` or passed with `-l`.

- Most old `sum` command lines still work: the order of
  `sum <algorithm> <paths>` is unchanged, and `--exclude`, `-v`,
  `--force-rescan` and `--allow-symlinks` keep their names; `--thd-amount`
  became `--thread`, and the `stdin` positional became `-`.

- In most cases, the manifests are readable by either version; only the report
  fields were renamed.

The name predates the rewrite: it comes from Tsubaki Sawabe in _Your Lie in
April_ — purely personal preference — which has nothing to do with checksumming.

## Status

A single-author project; there has been no security audit, and no fuzzing
has been added yet. The tests cover basic behavior, the provider ABI contract,
and differential checks of the built-in algorithms. The test program's own
usage and output are not guaranteed to stay stable. Two invariants stand:
manifest lines match coreutils, and the report keys are frozen. The built-in
algorithms all go through OpenSSL; dynamic providers are third-party code, so
read a module's `Source:` line and its script with `tsubaki algo` before
trusting it.

The test binary is built with `-DBUILD_TESTING=ON` and run with `ctest`.

`dev` is where the work happens: commits land as they are, sometimes untested,
and a push to it starts no CI. `main` usually fast-forwards from `dev` when a
version is tagged, so a release usually corresponds to a build from `main`.
Follow the work on `dev`; build a release from `main`.

## License

Tsubaki-Next is released under the GNU General Public License, version 2. See
[COPYING](COPYING) for the full text.

The argument parser, LC-ArgParser, is a separate project by the same author,
licensed under MIT; its own `LICENSE` file travels with it, and the copy used at
build time stays under that licence.
