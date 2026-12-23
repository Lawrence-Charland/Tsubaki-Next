# Tsubaki-Next contracts

[中文](CONTRACTS.zh-cn.md)

What a script, a package or a pipeline can rely on has two halves: this document
covers everything outside the module ABI — the command-line surface, the
checksum-file and result-stream formats, the report and comparison blocks, the
diagnostic output and the exit statuses; the module ABI is in
[PROVIDER-ABI.md](PROVIDER-ABI.md). Together they are the contract.
[USAGE.md](USAGE.md) explains the same behaviour from the user's side and is not
part of it; where it disagrees with this document, this document wins, except
for option usage, which follows USAGE.

Every item here holds through 3.x: names are not renamed or removed, formats are
not changed, and no meaning is reassigned. Additions are allowed. 4.x is not
bound.

A version is what the tags say, not what a build reports: for a given commit it
is the nearest tag that commit carries or inherits, and where that differs from
`CMakeLists.txt` the tag wins. The contract has force only on `main` at a 3.x
tag: what `dev` carries binds nothing, and no contract written before 3.0.0
binds anything.

The baseline version of a version is defined thus: the baseline of 3.x.y
(y > 0) is 3.x.0, and the baseline of 3.x.0 is 3.0.0. A version promises all
commands of `tsubaki` at its baseline version; so the whole 3.x series promises
3.0.0, and 3.x.1 and later also promise 3.x.0. 3.x.0 itself promises only
3.0.0, though it serves as the baseline for 3.x.1 and later.

A build configured with `TSUBAKI_BETA` is outside the contract, with one
exception — the first line of `--version` always contains the word `beta`.
Experimental features may be dropped, changed or graduate; an experimental
build's other output and accepted inputs are not promised.

## Contents

- [Command line](#command-line)
- [Completion](#completion)
- [Algorithm names](#algorithm-names)
- [Checksum file format](#checksum-file-format)
- [Result stream](#result-stream)
- [Report block](#report-block)
- [Headers read back by verify](#headers-read-back-by-verify)
- [Comparison output](#comparison-output)
- [Diagnostic output](#diagnostic-output)
- [Exit status](#exit-status)
- [Interoperability](#interoperability)

## Command line

The four subcommand names are the contract: `sum`, `verify`, `cmp` and `algo`
keep their spelling, and a later subcommand may be added beside them.

The options of the baseline version are contract too: none is removed and
none changes how it is parsed; a later release only adds beside them. The set
is exactly the words that start with `-` in `tsubaki --restrict --completions`
as that version prints it on the platform at hand. That baseline fixes option
names and parsing only; how each option is used is described in
[USAGE.md](USAGE.md) and follows that document.

`--help` (`-h`), `--version` (`-V`), `--algorithm` (`-a`) and `--completions`
(`-C`) do not need a subcommand. `__complete` is a hidden subcommand used by
[completion](#completion); apart from it, any other word in the subcommand
position is rejected as an unknown subcommand.

Those four flags are checked before argument validation, so they also win over
every argument error: `tsubaki -a junk` prints the algorithm table and exits 0.
When several are given, `--help` wins over `--version`, both win over
`--algorithm`, and that one wins over `--completions`.

`--restrict` is accepted by every subcommand and beside the general flags.
On its own it still needs a subcommand.

With `--restrict` the process touches no provider pointed to by
`TSUBAKI_DYNAMIC_PROVIDER_PATHS`: no directory is walked, no such module file is
opened or loaded, and no provider code runs, not even a call to ask a module its
name. It does not affect `--provider`: explicit loading takes priority. The run
behaves as if `TSUBAKI_DYNAMIC_PROVIDER_PATHS` were unset.

## Completion

There is one completion contract: the completion script shipped with a version
always works with that version's `__complete`. `__complete` is a hidden
subcommand whose arguments and output format serve only that contract and carry
no cross-version promise; the script makes no promise to work with any other
version of `tsubaki`.

`-C` (`--completions`) is kept and not deprecated; relying on it for old-style
completion is no longer recommended, but `tsubaki --restrict --completions`
conveniently lists every option of a build, which is how the option set of
baseline option in [Command line](#command-line) is defined. Its output is
described under [Diagnostic output](#diagnostic-output).

## Algorithm names

What a build carries among the built-in names is promised in two tiers, and a
build may carry more than its tier promises:

- OpenSSL 3.0 or newer: the 28 names below.
- OpenSSL older than 3.0, or a build that turns the keyed half off: the 14
  digests; no keyed name is promised.

A build without OpenSSL is a compatibility option, not a way to use the
program: it promises none of the 28, and beyond `none` anything it can hash
comes from a provider.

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

An `hmac_*` name is HMAC with the digest that follows the prefix, so
`hmac_sha3_512` is HMAC-SHA3-512. `blake2b512_mac` and `blake2s256_mac` are
keyed BLAKE2b-512 and BLAKE2s-256; a keyed BLAKE2 value differs from the
unkeyed one because the key seeds the compression function.

`none` is also a name, and every build has it: it only lists files, nothing is
hashed, and every file counts as `Not hashed`.

Within a tier, a name is not dropped or renamed and what it produces does not
change, so a manifest written with one keeps verifying on any build whose
built-in set carries it.

Digest output is lowercase hexadecimal, and its width is set by the algorithm.

A dynamic provider may add names to any build. A built-in name always wins: a
module that reports one is refused while it loads and never reaches the table.
When two modules report the same name, the first loaded wins — the order in
`TSUBAKI_DYNAMIC_PROVIDER_PATHS`, then the walk order inside each directory.

## Checksum file format

There is one format, not two: every listing this program reads and every
manifest it writes use it. A lone `-` and `-l -` are the same thing, and both
read stdin.

A listing is read line by line. Lines are read the way coreutils reads them, so
a path keeps its own leading and trailing spaces:

- an empty line, or a line whose first non-blank character is `#`, is ignored;
- a line starting with `<NONE>` followed by a whitespace character names the
  path after the separator;
- a line in `<checksum> <path>` form keeps the checksum as it is, writes
  `# Kept: <path>` and the original line to the output, and only rehashes the files
  when `--force-rescan` is given;
- anything else is not a listing line: it is reported as an error and skipped.

A kept line is decoupled from the hashing run: it is not hashed and does not
show up in the report counts. It is written to the result stream while the list
is being read, so it can appear between computed lines. The `# Kept: <path>`
comment and the kept line go out as one unit, comment first and the line
directly after it with nothing between them; the kept line is the text to
parse, because the comment's path is display text only.

`<NONE>` stands in place of a checksum: a line that carries it is read and
written by the same rules as a digest line, escapes included.

Every list entry is treated as a file. A directory on a list line is rejected,
not expanded; only directory arguments on the command line are walked. A line
whose first non-blank character is `#` is a comment, even if it was meant as a
path, so a file named `#name` has to be written as `./#name` or by an absolute
path.

The checksum may be any width, down to a single hexadecimal digit: every line
has the same two-field shape, so a checksum can never be mistaken for a path and
no minimum has to be guessed. The path is everything after the first space, so
it may contain spaces. A file of bare paths is not a listing, and is reported
as an error rather than guessed at.

The reader takes a line apart exactly as coreutils does: leading blanks are
skipped, the checksum ends at the first space or tab, one whitespace character
is consumed, and one more is consumed only when it is a space or the `*` marker
and more than one character follows. Everything after that is the path, so a
name keeps its own leading and trailing spaces and a third space belongs to the
name. A single-space line reads like a two-space one, except that its path may
not start with `*`: write such a path as `./*name`, as an absolute path, or
after two spaces. A trailing `\r` is dropped before parsing, so a CRLF listing
reads like an LF one.

coreutils separates a checksum from its path with two spaces, or with a space
and a `*` for a binary read (`sha256sum --binary`); the `*` is dropped and is
never part of the path, so a listing written either way reads the same.

A name that contains a newline, a carriage return or a backslash is written the
way coreutils writes it: the line starts with `\` and those three characters
become `\n`, `\r` and `\\` inside the name, and such a line is read back the
same way. Any other `\x` sequence makes the line invalid.

Because `<NONE> <path>` is accepted as input as well, the output of one run can
be fed back with `-l` to redo only the files that were not hashed.

A listing that names one path with two different checksums is undefined
behaviour: `sum` writes one without refusing or warning, nothing downstream is
obliged to make sense of it, and `cmp` is the only reader with a fixed answer —
exit 64 (see [Exit status](#exit-status)).

## Result stream

Results go to stdout unless `--output` is given. The stream starts with a
`# tsubaki checksum result` header, then one line per file:

```
<checksum> <path>
```

The two fields are separated by two spaces; a `*` binary marker is accepted on
input but never written, so the output reads back unchanged even when a path
starts with `*`. A result line is a checksum-file line, escapes included; see
[Checksum file format](#checksum-file-format).

Paths always use `/` as the separator, including Windows. That's the way
coreutils writes a path on Windows, so one listing reads the same on both
platforms.

The line ending is LF on every platform. On Windows only, `sum --crlf` asks for
CRLF instead, and then only for a file named with `-o`.

Lines are written in completion order, not input order, so with more than one
worker the order changes between runs and is not part of the format. A path is
printed exactly as its scanner produced it: `./name` for entries found under
`.`, as written for a list entry.

Files that were not hashed — interrupted, or the `none` algorithm, or one that
passed the scan but failed to open, read or hash — are written as
`<NONE> <path>`. A path that is missing when it is taken from the task stream
produces no output line at all; it only adds an entry to the error block, which
still makes the exit status 1.

The report block follows the result lines; see [Report block](#report-block).

`cmp` has its own output format; see [Comparison output](#comparison-output).

## Report block

A report block follows the result stream, every line of which starts with `#`:

```
#
# ---------- Summary ----------
# Algorithm:         sha256
# Processed:         3
# Hashed:            3
# Failed:            0
# Not hashed:        0
# Duration:          1.23456 seconds
# Errors:            0
```

The key names are fixed: they are not renamed, removed or given another
meaning. `Changed` and `Unsure` come from `verify`; the other seven are written
by both subcommands, and a later subcommand may add keys of its own.

| Key          | Meaning                                                               |
| ------------ | --------------------------------------------------------------------- |
| `Algorithm`  | the algorithm the run used; written even when the run was interrupted |
| `Processed`  | `Hashed + Failed`                                                     |
| `Hashed`     | files whose checksum was computed in this run                         |
| `Failed`     | files that could not be opened, read or hashed                        |
| `Not hashed` | files left without a checksum: interrupted, or the `none` algorithm   |
| `Duration`   | how long the run took                                                 |
| `Changed`    | paths whose checksum differs from the manifest                        |
| `Unsure`     | paths that could not be decided: missing, unreadable or not hashed    |
| `Errors`     | recorded errors; this line is always written                          |

`Duration` is printed as a decimal number of seconds followed by the word
`seconds`; how many digits it carries is formatting. `Processed` is
`Hashed + Failed`; files that were not hashed are not counted, and neither are
kept lines or skipped paths.

An `# Errors:` count is always written, even when it is 0. An interrupted run
adds a `#` separator line and a
`# Warning: The process was interrupted halfway through.` line under the count.
When at least one error was recorded, the count is followed by an
`# Error messages:` block with one line per entry:

```
# Errors:            2
#
# Error messages:
# Value: 2, Message: No such file or directory, Operation: determining the file type of plain.txt
```

An error does not have to come from a checksum failure: a missing input path, an
unopenable list file or an exclude that does not exist is recorded here as
well, so a run can have `Failed: 0` and still exit 1.

The headings inside the block are fixed too: `Changed files:`, `Unsure files:`
and `Error messages:` keep their spelling, a later heading may be added beside
them, and each error line is `Value: <code>, Message: <text>, Operation:
<text>`, the code being a `std::errc` value.

Everything else about the block is formatting rather than contract: the spaces
after the colon, the precision of `Duration`, and the order of the result lines
above the block.

When `--output` names a file, the block is additionally written to stderr,
without the per-entry error messages.

## Headers read back by verify

Two `#` comment lines are read back: `# Algorithm:` and `# Argument:`. Every
other comment line is skipped.

`# Algorithm:` names the algorithm the listing was written with. `sum` writes
it as part of the report block, so a listing it produced describes itself even
though the header sits at the end of the file; `verify` reads it from any
comment line in the file, not only from the top. A header edited or written by
hand is the writer's business. The algorithm comes from it unless `-u` names
one. A listing may hold more than one such header, as when two listings are
concatenated: repeats that name the same algorithm are accepted, and headers
that disagree exit 64. A header that says `none` is rejected, because the
listing holds no checksums to compare. A listing that arrives on stdin or
through a pipe is streamed, so its header cannot be read without consuming the
stream the paths still have to come from: such an input requires `-u`.

`# Argument:` is one word of the `sum` command line that `verify` rebuilds
internally. The words are appended in file order, after the options `verify`
forwards on its own and before the leftover positional arguments, and the whole
line is then parsed like any other command line. One line is one word: the text
is trimmed, surrounding quote pairs are dropped until none is left, and nothing
is split further, so an option and its value go in one word (`--length=128`) or
on two lines in that order. Quotes are the only way to keep leading or trailing
spaces in a value. The lines are read from a regular file only; in a streamed
listing they are dropped without a message. `verify` writes the lines it read to
the end of the listing it produces — wrapping a value that contains a space in
double quotes unless it already comes with a matching pair — so the output
carries the parameters on to the next run. Each single-value option is taken
once, so a listing that repeats `-t`, `-k`, `-K` or `-o` after `verify` gave one
is a command-line error (exit 64), while a repeated flag is harmless.

## Comparison output

`cmp` writes `# tsubaki comparison result`, then one section per kind of
difference:

```
# tsubaki comparison result
# [!] Modified:
[!] ./chg.txt

# L = old.txt, R = new.txt
# [D] Moved,copied,merged or renamed:
# [D][1]
# [D][1][L]
[D][1][L]./mv.txt
# [D][1][R]
[D][1][R]./moved.txt

# L = old.txt, R = new.txt
# [U] Deleted or added:
# [U][L]
[U][L]./del.txt
# [U][R]
[U][R]./add.txt

# [=] Matched:
[=] ./same.txt
```

- `[!]` _Modified_: the same path in both listings with a different checksum.
  The left spelling is printed.
- `[D][n]` _Moved, copied, merged or renamed_: one group per checksum held by
  both sides at different paths; `[D][n][L]` lists the left paths and
  `[D][n][R]` the right ones. A checksum that only one side holds produces no
  group; its paths fall under deleted or added.
- `[U]` _Deleted or added_: paths that only the left (`[U][L]`) or only the
  right (`[U][R]`) listing names, with no matching checksum on the other side.
- `[=]` _Matched_: the same path in both listings with the same checksum.
- `[E]` _Error messages_: only when something was recorded — a line without a
  checksum, a path that `-c` could not canonicalize, or a list that failed
  while being read. The comparison continues, and the exit status is then 1.

The `# L = ..., R = ...` lines repeated between sections name the two inputs.

Checksums are compared as lowercase hexadecimal, so an uppercase spelling is not
a change. Only the checksum strings are compared: two listings written with
different algorithms, or with different keys, share no checksums at all, so
every path reads as modified and nothing as matched, moved or deleted.

Without `-c`, paths are compared exactly as written, so `./a.txt` and
`b/../a.txt` are different paths.

## Diagnostic output

A logger message here is a human-facing diagnostic tsubaki writes to stderr; it
is produced by the `logger` singleton, whose details the source defines. Every
logger message contains one of the level words `ERROR`, `WARN` or `INFO` — that
is contract; the characters around the level word (brackets, padding spaces),
the color and the message wording are not part of the contract. Apart
from the `DPF Error:` lines below and the result-stream blocks, what a
diagnostic on stderr says is not promised: rely on the exit status.

### `-V`, `--version`

The first line is `<name> <version>`, and that is the part to parse; for example
`Tsubaki-Next 2.3.0`. An experimental build's first line always contains the
word `beta` — the current implementation appends `-beta` to the version, for
example `Tsubaki-Next 3.1.0-beta`; beyond that it is outside the contract and
none of this section promises what it prints. What follows is a block of
`Key: value` lines for diagnosing a build: `Commit`, `Branch`, `C++ Standard`,
`Compiler`, `Build config`, `OpenSSL`, `Built-in MAC`, `Platform`, `CPU
features`, `CPU threads`, `License` and `Homepage`. `Built-in MAC` reads `no` on
a build that carries no keyed half.

### `-a`, `--algorithm`

Every built-in name except `none` is printed as a two-column table
(`ALGORITHM`, `KEYED`), then the total. A second `ALGORITHM`, `KEYED`,
`EXTRA ARGS`, `SOURCE` table always follows, even when no provider module was
loaded: it keeps its header, has no rows, and with an empty search path its
total reads `(0 dynamic algorithms loaded, from 0 directories)`. The second
count is the number of directories searched, written `directory` when only one
was searched. Rows are ordered by `EXTRA ARGS` first, then by `KEYED`, then by
name.

```
---------- Dynamic providers ----------
ALGORITHM          KEYED  EXTRA ARGS  SOURCE
blake3             NO     NO          /home/user/lib/tsubaki/blake3.so
cshake128          NO     YES         /home/user/lib/tsubaki/cshake128.so
(2 dynamic algorithms loaded, from 1 directory)
```

`SOURCE` is the module path. `EXTRA ARGS` is `YES` for a module that defines
`tsubaki_need_more_args` as `true`.

`tsubaki --help` lists the names too, grouped as built-in digests, built-in MACs
and dynamic algorithms. The dynamic group is empty when nothing is loaded; the
group itself is never left out.

### `algo`

`tsubaki algo <algorithm>` prints a `Source:` line (`built-in`, or the path of
the module that supplied it), the digest width, the key format and a short
note. It falls back to `No information provided.` for a module that does not
export the optional `tsubaki_algo_info`. A provider that declares its own
arguments also gets its ArgParser script printed verbatim, under an
`ArgParser script:` line.

### `-C`, `--completions`

Old-style completion that relies on `-C` is not recommended (see
[Completion](#completion)); `-C` is kept, not deprecated, because
`tsubaki --restrict --completions` conveniently lists every option for defining
the option range. It prints one line and exits: every option name — the
built-in ones and the ones a provider declares — plus every built-in algorithm
and every loaded provider, separated by spaces. With `--restrict` the option
names are all still there; the provider names and their argument switches are
not. Subcommand names are in the list; internal flags are not.

### `DPF Error:` lines

Once `TSUBAKI_DYNAMIC_PROVIDER_PATHS` is set and `--restrict` is absent, every
invocation that can resolve a provider scans those directories at startup —
`--help`, `-a`, `-C`, `algo`, `sum`, `verify` and runs that stay on a built-in
algorithm included; `--version` and `cmp` return before the scan. The scan runs
once per process. Each problem is one line on stderr, printed before any other
output, shaped:

```
Value: <code>, Message: <standard text>, Operation: <what failed>
```

The code is a `std::errc` value chosen for the failure: `invalid_argument` for a
path that cannot be walked, `file_exists` when a module claims a built-in name,
`executable_format_error` when a required symbol is missing.

A file that cannot be loaded, or that does not export the ABI's name symbol, is
not a provider at all and is skipped without a word: a provider directory can
hold other shared libraries, and on Windows the C++ runtime is one of them. From
the name symbol on the file counts as a provider, so every failure after that is
reported and the module never reaches the table.

The scan itself never changes an exit status and never interrupts a run: the
command finishes with the same results it would have produced without the
module. A run that actually asked for the missing algorithm still fails the
usual way, with its missing-algorithm error and exit status 64. Modules in the
table stay loaded for the life of the process; a file rejected before its name
symbol is found is released at once.

## Exit status

| Code  | Meaning                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                 |
| ----- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `0`   | no error was recorded; for `verify` this also means `Changed: 0` and `Unsure: 0`, and a `cmp` run reports every difference without treating it as an error                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              |
| `1`   | at least one error was recorded: a checksum failure, a missing path, an unopenable list file, or a missing exclude; `cmp` also records a list line without a checksum, a path that `-c` could not canonicalize, or a list read error                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    |
| `2`   | a `verify` run found a changed or unsure path; this code is reported only when the run was not interrupted and recorded no error, so `130` and `1` take precedence                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      |
| `64`  | invalid command line: unknown subcommand, unknown algorithm, a keyed algorithm without a key or with a key too long for it, `-k` together with `-K`, `-K -` together with a `-` input, bad thread count, `-r` outside `sum`, or leftover arguments; `verify` also uses 64 for an input without an `Algorithm:` header when `-u` is absent, a `-` or pipe input with no `-u`, a header written with `none`, `Algorithm:` headers that disagree, an unknown `-u` name, an output that is the input file, or a `# Argument:` line that repeats a single-value option `verify` already gave; `cmp` uses 64 when both lists are stdin, when the output names one of the lists, and when one list names the same path more than once with different checksums |
| `66`  | the `--key-file` cannot be read, the key file holds no key, the `verify` input is missing or is a directory, or a `cmp` list cannot be read                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             |
| `70`  | fatal start-up failure: `argc` is 0, or a provider that declares arguments without a usable argument script                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             |
| `73`  | the `--output` file cannot be opened for writing, or the output stream fails                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                            |
| `130` | the run was interrupted with `Ctrl-C`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                   |
| `250` | `Ctrl-C` was pressed five times; the process aborted immediately, so the output can end without its report block                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                        |
| `255` | an unexpected `std::exception` reached the handler at the top of `main()`; output may be incomplete                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                     |

`--help` and `--version` exit with `0`. `64`, `66`, `70` and `73` are the
sysexits values `EX_USAGE`, `EX_NOINPUT`, `EX_SOFTWARE` and `EX_CANTCREAT`;
`130` is the shell convention `128 + SIGINT`. `250` and `255` are outside both
conventions and outside sysexits: `250` means the run was ended on purpose
after five `Ctrl-C` presses, `255` that something unexpected was caught. A
crash is not `255`: a signal or `std::terminate` reports `128 + N`, and an
exception that is not a `std::exception` never reaches the handler.

A run that ends with `250` or `255`, or that crashes, can leave a listing that
stops mid-line. That is not a manifest, and nothing here promises what a later
run makes of it.

An interrupted run exits `130` even when nothing actually failed, so a `1` still
means a real error and a `2` only that `verify` had something to report.

A command line with no arguments at all has its own handling: on Windows the
exe writes a two-line hint to stderr, waits for a key, and exits `64`; other
platforms reject the same empty command line as a missing subcommand, with the
same `64`.

## Interoperability

A line that carries a digest is written exactly as GNU coreutils writes it —
two spaces, and a `\`-escaped name when the name holds a newline, a carriage
return or a backslash — and `sha256sum -c` verifies it. That is the format
`sha256sum`, `b2sum` and `cksum` read, and a listing written by those tools
reads back here.

Two kinds of line are this program's own, and nothing is promised about what
coreutils makes of them:

- `<NONE> <path>` has no coreutils meaning; `sha256sum -c` counts it as
  improperly formatted. Escaping on such a line follows the same rule as on a
  digest line.
- a comment indented with blanks is ignored here and counted as malformed
  there; a `#` in the first column is a comment for both, in coreutils 9.x.

Digests agree with `openssl dgst -<name>`, HMACs with
`openssl dgst -<digest> -hmac <key>`, and the BLAKE2 MACs with
`openssl mac -macopt key:<key> BLAKE2BMAC` (or `BLAKE2SMAC`).
