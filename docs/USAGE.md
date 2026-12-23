# Tsubaki-Next Usage

[中文](USAGE.zh-cn.md)

How to run Tsubaki-Next: subcommands, options and worked examples. The shapes
those commands promise are fixed in [CONTRACTS.md](CONTRACTS.md), the module ABI
is in [PROVIDER-ABI.md](PROVIDER-ABI.md), and building and platform support are
in the [README](../README.md).

## Contents

- [Name](#name)
- [Synopsis](#synopsis)
- [Description](#description)
- [Options](#options)
  - [Global options](#global-options)
  - [sum options](#sum-options)
  - [verify options](#verify-options)
  - [Pre-scan and test](#pre-scan-and-test)
  - [cmp options](#cmp-options)
  - [Argument parsing](#argument-parsing)
  - [Keyed hashes](#keyed-hashes)
- [Commands](#commands)
  - [sum](#sum)
  - [verify](#verify)
  - [cmp](#cmp)
  - [algo](#algo)
- [Algorithms](#algorithms)
- [Inputs](#inputs)
- [Output](#output)
- [Environment](#environment)
- [Dynamic algorithms](#dynamic-algorithms)
- [Shell completion](#shell-completion)
- [Exit status](#exit-status)
- [Signals](#signals)
- [See also](#see-also)

## Name

tsubaki - calculate, verify and compare checksums of files and directory trees.

## Synopsis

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

## Description

`sum` calculates checksums, `verify` re-checks a file written by `sum`, `cmp`
compares two such files, and `algo` explains one algorithm.

- An input is a directory, a file or `-` for stdin, and the kinds mix freely
  as long as they do not cover the same files: a walk and a listing of one tree
  are two records of that tree, not two inputs.
- The safe shape is algorithm first, every input in one go, options last:
  `tsubaki sum sha256 dir1 file2 - -e build -l another.txt`.
- No input is required: `tsubaki sum sha256` hashes an empty stream and prints
  the report block alone, every counter at 0.
- `verify` reuses the checksum-file format and the `-v`, `-t`, `-k`, `-K`, `-T`,
  `-o` and `-u` options; `cmp` reuses the format and takes only `-o` and `-c`;
  `algo` takes no options.

A subcommand is required, and the four names are fixed
([CONTRACTS.md](CONTRACTS.md#command-line)).

- `--help`, `--version`, `--algorithm` (`-a`) and `--completions` (`-C`) are
  the only invocations that need no subcommand.
- `__complete` is a hidden subcommand used by the completion scripts (see
  [Shell completion](#shell-completion)); any other word in the subcommand
  position is an unknown subcommand.
- Those four are checked before argument validation, so they win over every
  argument error: `tsubaki -a junk` prints the algorithm table and exits 0.

## Options

`tsubaki --help` lists these options grouped by subcommand, each with a one-line
description; the tables below carry the full meanings.

### Global options

The four flags need no subcommand; `--restrict` and `--provider` may join them
or a subcommand, and on their own still need one. All of them are checked before
argument validation.

| Option                | Meaning                                                                                                                   |
| --------------------- | ------------------------------------------------------------------------------------------------------------------------- |
| `-h`, `--help`        | print help and exit                                                                                                       |
| `-V`, `--version`     | print the version and exit                                                                                                |
| `-a`, `--algorithm`   | print the algorithms, their keyed state and the [provider](#dynamic-algorithms) table (`EXTRA ARGS`, `SOURCE`), then exit |
| `-C`, `--completions` | print the option and algorithm word list, then exit                                                                     |
| `--restrict`          | skip the environment-directory [provider](#dynamic-algorithms) scan; `--no-dpf` is the older spelling; valid everywhere    |
| `--provider=<path>`   | load one extra [provider](#dynamic-algorithms) module; repeatable                                                         |

`-V` prints `<name> <version>` on its first line, for example `Tsubaki 2.3.0` —
the part to parse. An experimental build — one configured with `TSUBAKI_BETA` —
always contains the word `beta` on that first line, currently by appending
`-beta` to the version, for example `Tsubaki-Next 3.1.0-beta`; such builds are
exploratory and carry no contract apart from that, so anything here or in
[CONTRACTS.md](CONTRACTS.md) may change or be absent from one.

The `Key: value` lines under it describe the build and are named in
[CONTRACTS.md](CONTRACTS.md#diagnostic-output). `Platform` names the OS, the
architecture, and the libc and standard library the build links against;
`Built-in MAC` reads `no` when the keyed half is built out — OpenSSL older than
3.0, or no OpenSSL at all — and the keyed algorithms are then absent from `-a`.

### sum options

| Option                                        | Meaning                                                                                                                        |
| --------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------ |
| `-v`, `--verbose`                             | live progress indicator on stderr                                                                                              |
| `-t<n>`, `--thread=<n>`                       | worker threads, a positive integer; defaults to hardware concurrency (1 if unknown)                                            |
| `-k<key>`, `--key=<key>`                      | secret key for the keyed algorithms; ignored with a warning by the others                                                      |
| `-K<file>`, `--key-file=<file>`               | read the key from `<file>` (`-` for stdin), byte for byte; ignored by plain digests                                            |
| `-T`, `--text`                                | read the key file (or `-K -` stdin) as text: CRLF folds to LF, trailing CR/LF dropped, other CR kept; ignored by plain digests |
| `-o<file>`, `--output=<file>`                 | write results to `<file>`, created or truncated, instead of stdout; `-` is stdout and the default                              |
| `--crlf`                                      | Windows only: write the output file with CRLF line endings; ignored when the output is stdout                                  |
| `-e<path>`, `--exclude=<path>`                | skip `<path>` and everything below it when walking a directory; repeatable                                                     |
| `-l<file>`, `--list=<file>`                   | read a `"<checksum> <path>"` listing from `<file>`; repeatable                                                                 |
| `-s`, `--follow-symlinks`, `--allow-symlinks` | follow symbolic links to directories                                                                                           |
| `-f`, `--force-rescan`                        | recompute checksums already listed in the input                                                                                |
| `-r<arg>`, `--record=<arg>`                   | record an argument in the manifest (repeatable); see [sum](#sum)                                                               |
| `--prescan`                                   | scan every input before hashing                                                                                                |
| `--test`                                      | stop after the scan without hashing; see [Pre-scan and test](#pre-scan-and-test)                                               |

### verify options

`verify` accepts `-v`, `-t`, `-k`, `-K`, `-T` (`--text`) and `-o` with the same
meanings as [sum options](#sum-options), plus:

| Option                          | Meaning                                                                           |
| ------------------------------- | ----------------------------------------------------------------------------------|
| `-u<algo>`, `--use-algo=<algo>` | verify with `<algo>` instead of the `Algorithm:` header                           |
| `--show-cmd`                    | print the internal `sum` command line on stderr; troubleshooting aid              |
| `--prescan`                     | scan every input before hashing                                                   |
| `--test`                        | stop after the scan without hashing; see [Pre-scan and test](#pre-scan-and-test)  |

It takes no algorithm or file positional, and rejects `-e`, `-l`, `-s`, `-f`
and `-r` with exit status 64: the paths, the algorithm when `-u` is absent and
the unconditional rescan all come from the checksum file.

### Pre-scan and test

`sum` and `verify` accept one flag with two spellings, `--prescan` and `--test`.
`verify` forwards the spelling it was given to the internal `sum` run.

`--prescan` reads every input — direct files, directory walks and `-l` listings
— into memory before the first checksum is calculated. For a run that finishes,
the result is the same as without it: the same checksum lines and kept lines,
the same error entries in the report block, and the same exit status. Only the
order of lines may differ, and that order is not fixed anyway. Knowing the
total up front (`N files in total.`) and draining a queue once hashing starts
comes at the cost of a slower start and memory proportional to the number of
entries.

```sh
tsubaki sum sha256 . --prescan
```

`--test` performs the same pre-scan and every other step a normal run performs
before hashing — argument, key and thread checks, opening `-o`, reading lists
and walking directories — and then stops without hashing. Errors those steps
report still fail the run with their usual exit status: an unopenable `-o`
still exits `73`, and a recorded scan error exits `1` instead of `0`. It is a
dry run of everything except calculation; it never exits `2`, since nothing is
hashed. The output file is still opened, the result-stream header is written,
and `# Kept:` lines from a list are still written while the list is read, but
no checksum lines and no report block follow.

```sh
tsubaki sum sha256 . --test
tsubaki verify sums.txt --test
```

The progress messages on stderr (`Pre-scanning...`, `N files in total.`,
`Calculating...`) are diagnostics and their wording is not fixed. With
`--prescan` or `--test`, a `Ctrl-C` during the scan phase exits `250` at once;
the graceful interrupted-run behavior applies once hashing starts.

### cmp options

| Option                        | Meaning                                                                              |
| ----------------------------- | ------------------------------------------------------------------------------------ |
| `-c`, `--canonical`           | make both paths absolute, resolve symlinks and normalize separators before comparing |
| `-o<file>`, `--output=<file>` | write the comparison to `<file>` instead of stdout                                   |

`cmp` accepts only `-o`, `-c` and the global `--restrict` and `--provider` (the
latter has no effect under `cmp`), and rejects `-v`, `-t`, `-k`, `-K`, `-T`,
`-e`, `-l`, `-s` and `-f` with exit status 64. It never hashes anything, so its
two positionals are result files, not paths to hash.

### Argument parsing

Values are written the usual way: `=` for long options, and a short option may
carry its value sticky or be stacked. An option that takes no value consumes the
one argument after it.

```sh
tsubaki sum sha256 . --exclude=build -lanother.txt
tsubaki sum hmac_sha256 . --key=secret
tsubaki sum sha256 . -svo./sum.txt     # -s -v -o ./sum.txt
```

Two details differ from getopt-style parsers:

- `-e` and `-l` take more than one value, using the `nargs='+'` rule of Python's
  argparse rather than one value per switch: spaced out (`-e a b c`) they keep
  taking plain arguments until the next switch, handy when typing a command by
  hand, while attached (`--exclude=a`, `-ea`) they take exactly that value and
  nothing after it, which fits script integration.
- `tsubaki sum sha256 . -e a b c -l list1 list2` is three excludes and two
  lists. `-e` stops before `-l` because `-l` is a registered option name; the
  file list comes last, so whatever those two leave behind still reaches it.
- `tsubaki sum sha256 . --exclude=build src` excludes `build` and hashes `src`;
  repeat the switch to name more values.

A switch tsubaki does not know is not an option error: it stays a plain argument
and is treated as a path, so `--exlude=build` fails as a missing file. Stderr
gets an immediate diagnostic, the error block records it, and the run exits 1.
The program does not try to guess which switch was meant, so a typo passes
parsing and fails later as a missing path; completion
([Shell completion](#shell-completion)) puts the correct spelling in front of
you before that can happen.

### Keyed hashes

A key comes from one of two places, never both.

- `--key` takes it as a literal string: the bytes of the argument are used as
  they are, with no hex or escape decoding, so `-k 00ff` is the four-byte key
  `0`, `0`, `f`, `f`.
- `--key-file` reads it from a file, or from stdin when the path is `-`. The
  whole stream is read and the bytes become the key as they are, so
  `echo secret > key` yields `secret` plus one newline (seven bytes), not
  `secret`; `xxd key | tail` tells you what the key really is.
- A missing, unreadable or empty key file exits 66.
- `-T` (`--text`) reads the file as text instead: every CRLF folds to LF, every
  CR or LF left at the tail is dropped, and any other CR stays in the key. That
  makes `secret\r\n` and `secret\r` both give `secret`, and `a\r\nb\r\n` give
  `a\nb`; it never rewrites a `--key` literal.

`-k` and `-K` together are rejected with exit status 64, and so is `-K -`
together with a `-` input: stdin may be named only once. With a plain digest,
`-k`, `-K` and `-T` are ignored with a warning and the key file is not even
opened.

`--key` puts the key on the command line: while the process runs, any user on
the machine can read it from `ps` or `/proc/<pid>/cmdline`, and the shell
keeps a copy in its history.

`--key-file` keeps it out of both, but the file itself is only as private as
its permissions (use `chmod 600`). Either way the key stays in process memory
while the run lasts and never appears in the results — unless it is recorded
with `-r`. Do not use a real key on a shared host.

## Commands

### sum

Without an input, `sum` only prints the report block. `none` walks the inputs
without hashing anything.

One run uses one key for every file; run it twice to check a tree under two
keys. Keyed BLAKE2 caps the key: `blake2b512_mac` takes at most 64 bytes and
`blake2s256_mac` at most 32; a longer key exits 64 before any file is opened.
HMAC takes any length.

Keyed results print like any other, `<checksum> <path>`, and nothing marks a
line as keyed: only the algorithm name in the report block tells an HMAC file
from a digest run.

**Recording arguments.** `sum` can write the switches a later `verify` needs
into the manifest, so they need not be typed again:

```sh
tsubaki sum blake2b image.bin -r--length=32 -o sums.txt
tsubaki verify sums.txt                 # rehashes with --length=32
```

- Each `-r` (`--record`) value becomes one `# Argument:` line at the end of the
  manifest, after the report block, and takes part in the recording run too.
- Glue the value to the switch (`-r-v`, `-r--length=32`): a separate word is
  taken only when tsubaki does not know it, so `-r -v` records nothing and only
  turns on verbose, because `-v` is tsubaki's own, while a provider's `--length`
  is a value and `-r --length 32` records both words.
- A plain word such as `-r 4` is recorded, and every replay reads it as a path;
  a value with leading or trailing spaces carries its own quotes:
  `-r"'  name  '"`.
- `-r` belongs to `sum`; the other subcommands refuse it with exit status 64.
- A provider switch is safe in the separated form: `-r --variant posix` records
  the switch and its value, and `posix` is not taken as a path, so
  `tsubaki sum crc32 . -r --variant posix` works as written.

The line grammar is in
[CONTRACTS.md](CONTRACTS.md#headers-read-back-by-verify).

Record switches, not secrets: a recorded `-k` is plain text in the manifest,
and `verify --show-cmd` prints the key along with the internal command. The
program does not refuse it.

### verify

`verify` re-reads a checksum file written by `sum` and recomputes every path it
names:

```sh
tsubaki verify sums.txt                 # prints the refreshed checksums
tsubaki verify sums.txt -o new.txt      # writes new.txt
tsubaki verify sums.txt -u sha256       # uses sha256 instead of the header
cat sums.txt | tsubaki verify - -u sha256   # reads the listing from stdin
```

The listing may be `-` for stdin. Any other existing path is read as a stream,
so a FIFO or `/dev/fd/N` works. A streamed listing has no header that can be read
first, so it requires `-u` and exits 64 without it; stdin can be named only
once, so `-K -` is refused beside a `-` listing. Output goes to stdout unless
`-o` names a file.

The algorithm comes from the `# Algorithm:` header unless `-u` (`--use-algo`)
names one. A forced name is announced on stderr and replaces the header, so it
also accepts a listing with no header or a stale one; an unknown name exits 64.
`-u` may name `none`, but nothing is hashed then: every path stays `Not hashed`
and counts as unsure. Paths, `<NONE>` markers and comment lines are read as `-l`
reads them, but every checksum is recomputed — `verify` implies
`--force-rescan`. Header rules are in
[CONTRACTS.md](CONTRACTS.md#headers-read-back-by-verify).

The output has the shape of a `sum` run: `<checksum> <path>` lines, then the
report block with two extra counters.

- _Changed_: the stored checksum differs from the recomputed one.
- _Unsure_: the run could not decide — the listing gave no checksum
  (`<NONE> <path>`), or the file could not be hashed at all (interrupted,
  failed, or `none`).

The affected paths follow each count in the result stream; the copy of the
report on stderr omits them. A non-zero `Changed` or `Unsure` exits 2, so a
script can tell "checked and something did not match" from a clean pass without
reading the report; an interrupted run still exits 130 and a recorded error
still exits 1.

The key must be supplied again for a keyed algorithm, because the manifest
records the algorithm name but not the key; the exception is a key recorded
with `-r`, which [sum](#sum) advises against.

- A different key produces different checksums, so a wrong key reads as every
  file changed, not as an error; a [dynamic algorithm](#dynamic-algorithms) with
  extra parameters is the same story, since `-u` names only the algorithm and
  `sum` does not record those parameters on its own.
- A listing written with `none` is rejected (exit 64), because it holds no
  checksums to compare; `-u` with any other algorithm proceeds, while `-u none`
  runs and leaves every path unsure.
- `-o` must not name the input file (exit 64), because the input would be
  truncated before it is read.

An `# Argument:` comment is one word of the `sum` command line that `verify`
rebuilds internally, so write an option and its value in one word
(`--length=128`), or on two lines in that order:

```sh
printf '# Argument: --length=128\n' >> sums.txt
printf '# Argument: -t\n# Argument: 4\n' >> sums.txt
```

Quotes are the only way to keep leading or trailing spaces in a value. These
lines are read from a regular file only: a streamed listing drops them without a
message. `-l` never reads them; `verify` writes back the ones it read, so the
parameters carry on to the next run, and `--show-cmd` prints the internal
command line on stderr and does nothing else. The full grammar is in
[CONTRACTS.md](CONTRACTS.md#headers-read-back-by-verify).

### cmp

`cmp` reads two result files written by `sum` and reports how they differ:

```sh
tsubaki cmp old.txt new.txt               # prints the comparison
tsubaki cmp old.txt new.txt -o diff.cmp   # writes diff.cmp
```

Both inputs use the checksum-file format, and `#` lines, including a whole
report block, are ignored. A line that is not a `<checksum> <path>` pair —
including a bare path — and a `<NONE> <path>` line are recorded as errors and
left out, because there is no checksum to compare. One of the two files may be
`-` for stdin, but not both.

Checksums are compared as lowercase hexadecimal, so an uppercase spelling is not
a change. Only the checksum strings are compared: listings written with
different algorithms, or with different keys, share no checksums at all, so
every path reads as modified and nothing as matched, moved or deleted. A path
repeated in one listing with the same checksum is compared once; the same path
repeated with different checksums exits 64.

Without `-c`, paths compare exactly as written, so `./a.txt` and `b/../a.txt`
are different paths. With `-c` (`--canonical`) each is made absolute, symlinks
are resolved and separators normalized; a deleted file cannot be canonicalized,
so it is compared as written, with an error reported.

The result goes to stdout unless `-o` names a file, and a notice on stderr names
that file; `-o` must not name either input (exit 64). The `# L = ..., R = ...`
lines repeated between sections name the two inputs; an initial copy goes to
stderr so it stays visible when the result goes to a file. The sections printed,
and what each one means, are in
[CONTRACTS.md](CONTRACTS.md#comparison-output).

`cmp` never hashes, walks or scans anything: it reads two files, so a `Ctrl-C`
simply kills the process.

### algo

`algo <algorithm>` prints what one name is: its `Source:`, digest width, key
format and note, and, for a provider that declares its own arguments, the whole
ArgParser script it accepts. It takes no options and no file. The layouts are
in [CONTRACTS.md](CONTRACTS.md#diagnostic-output).

## Algorithms

`none` only lists the files: nothing is hashed, and every file is counted as
`Not hashed`. Every other name is a plain digest or a keyed hash.

Plain digests:

```
md5  sha1  sha224  sha256  sha384  sha512  sha512_224  sha512_256
sha3_224  sha3_256  sha3_384  sha3_512  blake2b512  blake2s256
```

Keyed hashes:

```
hmac_md5  hmac_sha1  hmac_sha224  hmac_sha256  hmac_sha384  hmac_sha512
hmac_sha512_224  hmac_sha512_256  hmac_sha3_224  hmac_sha3_256
hmac_sha3_384  hmac_sha3_512  blake2b512_mac  blake2s256_mac
```

A keyed algorithm without a key is rejected with exit status 64 and a
`needs a key` message; a key given to a plain digest is ignored with a
warning.

A build carries one of two tiers of built-in names — all 28, or the 14 digests —
and may carry more than its tier promises; a build without OpenSSL is a
compatibility option rather than a way to use the program, and carries no
built-in algorithm. What each name means is in
[CONTRACTS.md](CONTRACTS.md#algorithm-names).

`-a` (`--algorithm`) prints the built-in names and the provider table;
`--help` lists the names too, grouped as built-in digests, built-in MACs and
dynamic algorithms.

## Inputs

Files and directories on the command line are scanned directly.

A list file (`-l`, or stdin via `-`) is read line by line, and every line is a
`<checksum> <path>` pair: there is one format, not two. A lone `-` and `-l -`
are the same thing — one treats it as an input source, the other as the file
name for `-l`, and both read stdin. A directory on a list line is rejected, not
expanded: only directory arguments on the command line are walked. A line
beginning with `#` is a comment even if it was meant as a path, so a file named
`#name` has to be written as `./#name` or by an absolute path.

A kept line — one whose checksum came from the listing — is written straight
through, is not hashed and does not show up in the report counts. Without `-f`
it is not recomputed at all, so `sum -l old.txt` copies the old checksums; with
`-f` every listed line is recomputed, not only those a directory did not reach.
A file of bare paths is not a listing, and is reported as an error rather than
guessed at. `<NONE> <path>` is accepted as input as well, so the output of one
run can be fed back with `-l` to redo only the files that were not hashed.

The line grammar, the whitespace and separator rules and the escaping are in
[CONTRACTS.md](CONTRACTS.md#checksum-file-format). To hash a file of bare
paths, give them a `<NONE> ` prefix or pass them on the command line:

```sh
sed 's/^/<NONE> /' paths.txt | tsubaki sum sha256 -
xargs -d '\n' tsubaki sum sha256 < paths.txt   # GNU xargs; keeps spaces
```

`$(cat paths.txt)` also works, but only while no path contains a space: the
shell splits the result on whitespace before tsubaki sees it.

Excludes name paths, not patterns: an exclude is compared against every entry
met during a directory walk, so `-e build` drops that directory tree while
`-e '*.tmp'` matches nothing. They only affect directory scans — a file named
on the command line, or read from a list, is hashed even when it is excluded —
and an exclude that is the scanned directory itself, or a parent of it, matches
nothing and is silently ignored. Do not use `-e` to drop a directory that you
also pass as an input.

A device or a FIFO named on the command line or in a list is opened and read as
a stream: `/dev/null` hashes as empty content, `/dev/stdin` hashes whatever
arrives on stdin, and `/dev/fd/N` from process substitution works as well. Such
a stream can block or never end; see [Signals](#signals). A socket cannot be
read, so naming one is an error. A directory walk, by contrast, yields regular
files only: a device, a FIFO or a socket met while walking is skipped without so
much as an error entry, so `sum sha256 ~` cannot stall on a pipe somebody left
behind. Windows has no `/dev`, so those names are ordinary paths there, and a
named pipe is opened like any other path.

Duplicate entries are not merged: the same path named twice is processed twice.
Overlapping inputs are not prevented either, so one path can end up recorded
with two checksums, which is undefined — see
[CONTRACTS.md](CONTRACTS.md#checksum-file-format). Sparse files are hashed over
their logical length: holes read as zeros, so a 1 TB sparse image still costs
1 TB of reads even if it occupies a few megabytes on disk.

## Output

Results go to stdout unless `--output` names a file.

The result stream, the `# tsubaki checksum result` header, the report block and
its nine keys are fixed in [CONTRACTS.md](CONTRACTS.md#result-stream) and
[CONTRACTS.md](CONTRACTS.md#report-block). What is not fixed there is formatting
— the spaces after a colon, the way `Duration` prints, and the order of the
result lines.

Errors, warnings and informational notices go to stderr, and every one contains
a level word among `ERROR`, `WARN` and `INFO`. The characters around the level
word (brackets, padding spaces), the color and the message wording are not fixed,
so rely on the exit status and the error messages on stdout rather than the text;
`DPF Error:` lines and the result-stream blocks are the exceptions, see
[Dynamic algorithms](#dynamic-algorithms).

Errors recorded by the task streams — a missing path, an unopenable list, a
failed scan or checksum — are also written to stderr as logger messages when
they occur, as well as appearing in the report block at the end. The
`--output` summary still leaves out the per-entry error block on stderr, but
those immediate messages were already printed as they happened.

Lines appear in completion order, not input order, so with more than one worker
the order changes between runs. A path is printed as its scanner produced it:
`./name` for entries found under `.`, as written for a list entry. Files that
were not hashed — interrupted, the `none` algorithm, or one that passed the scan
and then failed to open, read or hash — appear as `<NONE> <path>`, and the last
kind is also counted as failed.

A path that is missing is dropped when it is taken from the task stream: no
result line, no counter, only an entry in the error block, and the run still
exits 1; a directory written in a list file is rejected the same way. An error
does not have to come from a checksum failure either — a missing input path, an
unopenable list file or an exclude that does not exist also lands in the error
block, so a run can have `Failed: 0` and still exit 1.

When `--output` names a file, the report block is additionally written to stderr,
without the per-entry error messages, so the summary stays visible on the
terminal while the results go to the file. With `-v`, the progress indicator
goes to stderr and never into the result stream; its layout, wording and refresh
rate are not part of the contract and may change.

A failed write — a full disk, a broken descriptor, a file on a removed mount —
exits `73`; the result stream is checked when the run ends. If the results go to
a pipe whose reader has already closed it, the process is killed by `SIGPIPE`
instead (a shell reports 141), so the `73` path is not reached.

## Environment

`TSUBAKI_DYNAMIC_PROVIDER_PATHS` lists directories to scan for provider modules,
separated by `:` (`;` on Windows). Each one is walked recursively and every file
whose extension matches is tried as a provider (`libx.so.1` is skipped); empty
segments are ignored. Unset means no scan, and `--restrict` ignores it for one
run.

Every module in a searched directory is opened and its symbols resolved on each
run, `--help` included, so keep the list short: put the providers you want in a
directory of their own and point the variable there. A release tarball carries
the providers already built for the target in a `providers/` directory next to
the binary, so pointing the variable at it is enough to get every one of them.

## Dynamic algorithms

An algorithm that is not built in can come from a shared module: `.so` on
POSIX, `.dll` on Windows. A module you did not build yourself is worth a look
before it goes into `TSUBAKI_DYNAMIC_PROVIDER_PATHS`:

```sh
tsubaki -a                  # everything loaded, and the path each came from
tsubaki algo blake3         # width, key, note, and the switches it claims
```

`--provider <path>` loads a module directly, without
`TSUBAKI_DYNAMIC_PROVIDER_PATHS`, as a supplement to the directory scan; it may
be repeated:

```sh
tsubaki -a --provider ./blake3.so --provider ./crc32.so
tsubaki sum plain ./file --provider ./plain.so
```

Each `--provider` takes one value, and the module path must include a
directory (`./x.so`, `/opt/providers/x.so`); a bare file name goes to the
system loader unchanged and usually will not resolve.

`--restrict` skips only the environment-directory scan, not `--provider`. A
module named by `--provider` that cannot be opened or is not a provider prints
one `DPF Error:` line; the directory scan still stays silent about such files.
`--provider` is a global option; `cmp` loads no providers, so it has no effect
under `cmp`. `-a` and `algo` list it and its path just like a scanned provider,
and both completion and `-C` include the option words of providers that carry an
argument script.

`algo` prints the module's path and, when the provider declares arguments, the
whole script it accepts — enough to see whether the path is the copy you meant
and which switches it will claim. A provider that follows the contract also
names its own project or URL in that text; the `Source:` line above it is
tsubaki's own and only ever carries the path. It loads the module in order to
answer, so it tells you what the module claims, not whether it can be trusted: a
module whose `algo` answer is nothing but `No information provided.` has said
nothing about itself, so do not use such a module unless you know where the file
came from.
- **Where the name works.** Everywhere an algorithm name is accepted, `verify`
  `-u` included. A built-in name always wins: a module that reports one is
  refused while it loads and never reaches the table, so a module cannot shadow
  `sha256`.
- **Duplicate names.** When two modules in the directory scan report the same
  name, the first loaded wins: the order in `TSUBAKI_DYNAMIC_PROVIDER_PATHS`,
  then the walk order inside each directory.
- A module loaded explicitly with `--provider` overrides an already loaded
  provider of the same name (whether from the scan or an earlier `--provider`).
- **Keys.** A keyed provider is asked for a key like any built-in keyed
  algorithm (`needs a key`, exit status 64).
- **Extra command-line arguments.** An algorithm that needs more than a file
  name can declare its own switches, and `tsubaki algo <name>` prints the script
  that documents them. The switches go after the algorithm name, and `verify`
  forwards whatever it does not recognise: `verify -u shake128 file.sum -L 128`
  works too; a provider's switches are matched first, so they must not reuse
  `tsubaki`'s own letters. A manifest records the algorithm name but not these
  parameters unless they are recorded with `-r` (see [sum](#sum)), so `verify`
  cannot infer them, and leaving them out or changing them makes the module hash
  with other settings, with every entry then reading as changed.

**What goes wrong.** A load problem means the algorithm that module would have
provided is absent, but the scan never changes an exit status and never
interrupts a run: the command finishes with the same results it would have
produced without the module. Each problem is one `DPF Error:` line on stderr,
printed before any other output; the line shape, the codes it carries and when
the scan runs are in [CONTRACTS.md](CONTRACTS.md#dpf-error-lines).

Writing a provider — the symbols to export, the digest buffer limit, the build
requirements and the argument-script syntax — is described in
[PROVIDER-ABI.md](PROVIDER-ABI.md) and in `include/dpheader.hpp`. Ready-made
providers live in
[Tsubaki-Sample-Providers](https://github.com/Lawrence-Charland/Tsubaki-Sample-Providers)
as one CMake project; that repository's README lists what it ships.

`--algorithm` lists what it found in a second table with the columns `ALGORITHM`,
`KEYED`, `EXTRA ARGS` and `SOURCE`, and prints it even when nothing was found.
`SOURCE` is the module path, which makes a stale duplicate easy to spot when two
directories both hold a build of the same algorithm; `EXTRA ARGS` is `YES` for a
module that takes command-line arguments of its own. The layout and its counts
are in [CONTRACTS.md](CONTRACTS.md#diagnostic-output).

## Shell completion

The completion scripts live in the repository under `completion/`:
[tsubaki-completion.bash](../completion/tsubaki-completion.bash) and
[tsubaki-completion.zsh](../completion/tsubaki-completion.zsh).

- `cmake --install` installs them as
  `share/bash-completion/completions/tsubaki` and
  `share/zsh/site-functions/_tsubaki`; `tools/install.py` does the same.

In bash, `source` the first one (the installed path above once installed); in
zsh, put the second in a directory on `$fpath` under the name `_tsubaki`, or
`source` it directly after `compinit`. The scripts support both sourcing and
fpath autoloading.

Completion is driven by the hidden subcommand `__complete`, which answers an
unfinished command line with space-separated candidate words. `--prev=<word>`
passes the word immediately before the cursor, the words before the cursor go
after `--` as positional arguments, and a trailing `__FILE__` marker asks for
filename completion. That interface is not promised across versions — the one
contract is that the script shipped with a version works with that version's
`__complete`, see [CONTRACTS.md](CONTRACTS.md#completion).

Old-style completion that relies on `-C` (`--completions`) is not recommended;
`-C` is kept and not deprecated: `tsubaki --restrict --completions` conveniently
lists every option of this build, which makes it useful for defining the option
range. `-C` prints the option names, algorithms and loaded providers on one
line; what the line contains, and what `--restrict` removes from it, is in
[CONTRACTS.md](CONTRACTS.md#diagnostic-output).

## Exit status

The codes are fixed in [CONTRACTS.md](CONTRACTS.md#exit-status):

- `0` — clean.
- `1` — an error was recorded.
- `2` — `verify` found something.
- `64` — bad command line.
- `66` — unreadable input.
- `70` — start-up failure.
- `73` — write failure.
- `130` — interrupted.
- `250` — aborted, after five `Ctrl-C` presses or during the pre-scan phase.
- `255` — unexpected exception.

`--help` and `--version` exit 0. An interrupted run exits 130 even when nothing
actually failed, so a `1` still means a real error and a `2` only that `verify`
had something to report.

A command line with no arguments at all has its own handling. On Windows the exe
writes a two-line hint to stderr, waits for a key, and exits `64` — a
double-clicked exe would otherwise close its console before anyone could read an
error. Other platforms reject the same empty command line as a missing
subcommand, with the same `64`.

## Signals

The first `Ctrl-C` stops the run.

- A worker that has not started a file yet stops before touching it: the path
  is still popped, written as `<NONE>` and counted as `Not hashed`, so the
  report accounts for every file the scanners produced.
- A built-in algorithm also gives up mid-file, because the signal is checked
  before every 64 KiB chunk, so a large file, a device or a FIFO ends at once.
  That file is `<NONE>` and `Not hashed` too, not failed, and no error is
  recorded for it.
- A dynamic provider cannot be stopped this way — the provider ABI carries no
  signal — so the run waits for the file it is hashing to finish.
- A worker blocked in `open()`, or in a read that never returns, gets no chance
  to check, so a single `Ctrl-C` cannot stop it.

Pressing `Ctrl-C` five times gives up altogether: the handler writes a fixed
message to stderr and calls `_Exit(250)` on the spot. Nothing is flushed after
that, so the output can end without its report block and the counters are lost.

With `--prescan` or `--test`, a `Ctrl-C` during the pre-scan phase aborts
immediately with `250`, before the graceful handling above takes over; that
handling applies once hashing has started.

This makes an interrupted run resumable. Feed the output file back as a `-l`
input: lines that already carry a checksum are kept unchanged, and the `<NONE>`
lines are hashed again. The report block starts with `#`, so it is ignored and
the file can be used as it is.

## See also

`sha256sum(1)`, `b2sum(1)`, `cksum(1)`, `openssl(1)`. The module contract is in
[PROVIDER-ABI.md](PROVIDER-ABI.md); the fixed shapes this page leaves to it are
in [CONTRACTS.md](CONTRACTS.md).
