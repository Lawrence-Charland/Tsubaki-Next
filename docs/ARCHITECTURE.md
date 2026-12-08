# Tsubaki-Next Architecture

[中文](ARCHITECTURE.zh-cn.md)

This document is about tsubaki itself. The contract a provider module has to
keep is [PROVIDER-ABI.md](PROVIDER-ABI.md); the user-facing behaviour —
options, formats, exit statuses — is [USAGE.md](USAGE.md). This document
explains how that behaviour is implemented and does not restate its rules.

## Overview

`sum` and `verify` are a pull-based pipeline: producers hand out paths, a
fan-in merges them, workers hash them, and each worker writes its result as one
line.

```
argv --> main --> entrance --> cmdline --> sum_main --> dirscanner-----+
                                           |--> listscanner------------+--> fanin --> work_manager --> out
                                           |--> cached_taskstream------+
                                                                                      |
                                                                                      +--> printer (stderr)
                                                                                      +--> work_result --> report
                                                                                      +--> checksum_api --> digest / MAC / provider
```

`sum_main()` builds one `checksum_api` from the algorithm and key and hands it
to `work_manager`; every worker hashes through `calc()`, which routes to a plain
digest, a MAC or a provider.

No intermediate "file list" object exists: a path is hashed as soon as a worker
takes it, so output order is completion order.

`cmp` does not use that pipeline. It reads two listings into memory and decides
once both are loaded:

```
argv --> main --> entrance --> cmdline --> cmp_main --> listscanner x2 --> entries --> compare --> out
```

`algo` has no pipeline at all. It resolves one name and prints it:

```
argv --> main --> entrance --> cmdline --> algo_info --> get_info_builtin()
                                                     \--> dpf_instance --> provider::algo_info
                                                                           \--> provider::arg_def
```

`provider::algo_info` is the module's `tsubaki_algo_info()`; `provider::arg_def`
is its `tsubaki_arg_definition()`, printed verbatim under an `ArgParser script:`
line, and only asked for when `tsubaki_need_more_args()` says yes.

All four drivers live in one executable: a feature is a subcommand, not a second
binary.

## Contents

- [Startup and dispatch](#startup-and-dispatch)
- [Verification](#verification)
- [Comparison](#comparison)
- [Command line layer](#command-line-layer)
- [Task streams](#task-streams)
- [Thread-safety rules](#thread-safety-rules)
- [Hashing](#hashing)
- [Workers, progress and report](#workers-progress-and-report)
- [Output streams](#output-streams)
- [Concurrency model](#concurrency-model)
- [Exit codes](#exit-codes)
- [Data flow example](#data-flow-example)
- [Extension points](#extension-points)
- [Build system](#build-system)
- [Source map](#source-map)

## Startup and dispatch

`main()` (`src/common/main.cpp`) only wraps `tsubaki_entrance()` in a try/catch that
maps an escaped exception to 255, and hands it the four standard streams
(`std::cin`, `std::cout`, `std::cerr`, `std::clog`); the core reads or writes
no global iostream. `tsubaki_entrance()` (`src/common/entrance.cpp`)
parses the `general` group — the `subcmd` positional plus `--help`,
`--version`, `--algorithm`, `--completions` and `--restrict` (earlier
`--no-dpf`) — with `def_args()`, declared in `include/cmdline.hpp` and defined
in `src/common/cmdline.cpp`. The four flags are handled before validation;
`--restrict`, when given, sets `dpf_instance::allow` to false before the scan
runs. After `fine()` validates `general`, `subcmd` selects one of `sum_main()`,
`verify_main()`, `cmp_main()` or `algo_info()`; anything else exits 64. In
`sum` mode the `-r`/`--record` values become `# Argument:` lines that
`sum_main()` appends to the manifest, and are pushed back onto the command line
with `add_token()` and `reparse()` so the current run uses them too; the other
subcommands refuse the option. The user-facing precedence between the four
flags is in [USAGE.md](USAGE.md#usage).

`sum_main(cmdline, internal)` evaluates the `sum` group (`sum_int` too when
`internal` is set, which is how `verify` passes its hidden flag), validates the
entries, reads algorithm/key/threads/output, turns each input into a producer,
and runs `work_manager`. It then prints the report and maps the run to an exit
code as [USAGE.md](USAGE.md#exit-status) describes.

## Verification

`verify_main()` is a thin driver over `sum`, not a second pipeline:

- It resolves the algorithm — `-u`/`--use-algo` when given, otherwise the
  `# Algorithm:` comments through `get_comment_values()`, which must all name
  the same algorithm or the run exits 64 — then rebuilds an internal `sum`
  command line: the resolved algorithm, `-l <input>`,
  `--force-rescan`, the hidden `--verify` flag, `-t`, `-k`, `-K`, `-T`, `-o`
  and `-v` as given, the listing's `# Argument:` tokens in file order, and
  finally whatever positional words it did not recognise, which is how a
  provider's own switches reach the internal run. `--show-cmd` prints that line
  on stderr. The `# Argument:` tokens are also handed to `sum_main()` to be
  written at the end of the refreshed listing, so the next run keeps them.
  `-u` is not forwarded because it is already resolved. The
  validation rules, including which inputs and headers are rejected and with
  which exit status, are in [USAGE.md](USAGE.md#verifying).
- `listscanner` fills `task_token::sum` from each `<checksum> <path>` line.
  Workers compare case-insensitively: an empty or `<NONE>` token goes to
  `unsure`, a mismatch to `changed`, and a path the run does not hash goes to
  `unsure` as well. The refreshed listing can be verified again.

## Comparison

`cmp_main()` never hashes; it decides only after both listings are read. It
shares nothing with the pipeline but `listscanner`, and could live in a separate
binary; it stays in the same target only to avoid a second thing to maintain.

- It evaluates the `cmp` group (`--canonical`, `to_compare`, `-o`) and chooses
  the sink first: stdout when `-o` is absent or `-`, otherwise the named file
  (announced on stderr). Which inputs an output may name, and how a failure
  exits, is in [USAGE.md](USAGE.md#comparing).
- Each list goes through `listscanner` with `rescan = true` and
  `trust = true`: checksums are taken from the listing, the file-type filter is
  off because a path may have been deleted, and a line without a checksum
  becomes an error entry. A `*` right after the separator is the binary marker
  of `sha256sum --binary` and is dropped.
- Checksums are lowercased; nothing else identifies them. With `-c`, each path
  is replaced by `std::filesystem::canonical()`; a path that does not exist
  keeps its uncanonicalized spelling and contributes an error.
- Duplicates of one path on one side are dropped; a second checksum for one path
  is refused. A pass over path-sorted entries then pairs the same path on both
  sides as `[!]` (modified) or `[=]` (matched). A second pass over the
  checksum-sorted leftovers emits `[U][L]`/`[U][R]` for runs held by one side
  and one numbered `[D][n]` group per checksum shared by both sides.
- Sections are written as modified, moved, deleted/added, matched, then `[E]`
  errors. The stream is flushed and checked like `sum`.

## Command line layer

Parsing is done by `LC-ArgParser`, a standalone C++17 library kept in the
`external/LC-ArgParser` submodule and compiled in as a source file.
Tsubaki-Next only uses `ap_instance`, `ap_entry` and `ap_defkey`;
`include/cmdline.hpp` only describes this program's command line, and
`src/common/cmdline.cpp` holds `def_args()`, which fills in the entries, and
`error_prompt()`.

- `pre_parse()` tags tokens. An unmatched `-x`/`--foo` is `simple` and is
  re-tokenized by `reparse()`; a word after `--` is `forced_simple` and is
  skipped there as it stands, so it stays a positional for good. A misspelled
  option therefore reaches a positional instead of becoming an option error,
  and nothing after `--` is re-read as an option once a provider registers.
- Long options take `--name=value`, short ones take `-ovalue`; a separated value
  is collected up to the next switch or the entry's value limit, so
  single-value options declare `max_value_count = 1` explicitly.
- `evaluate()` processes entries in declaration order and erases what each one
  consumed, so that order decides who sees a separated value;
  `evaluate(group)` restricts this to one group.

Entries in `def_args()` may join several groups: `general` holds
`subcmd`, `--help`, `--version`, `--algorithm`, `--completions`, `--restrict`;
`key-file`,
`key`, `text`,
`threads` and `verbose` belong to `sum` and `verify`; `output` joins `sum`,
`verify` and `cmp`; `sum` also has excludes, lists, follow-symlinks,
force-rescan, algorithm
and files; `sum_int` holds the internal `verify_sumint` flag; `verify` adds
`to_verify` and `use_algo`; `cmp` adds `canonical` and `to_compare`. Each
driver evaluates only its own group.

Reading the code, these parser facts matter: `subcmd` takes the first plain
argument, a short name only compares its first character, and `-` can be an
input source in `files` or a value of `-l`, so `-` and `-l -` both end up as a
`listscanner` reading stdin. How the ordering reaches the user — options after
the inputs, `--help` over validation — is in [USAGE.md](USAGE.md#usage).

`excludes` and `lists` deliberately leave `no_variadic` unset: excludes and
listings tend to come in runs, and `-e a b c` is less typing than
`-e a -e b -e c`. The price is that a separated value keeps consuming until the
next switch. Anyone who prefers getopt's one-value-per-option can add
`no_variadic` to those two entries and rebuild; `-e a b c` then becomes `-e a`
plus two path arguments, with no error and a silently different meaning, and the
usage reference's "only two things break with convention" loses one of them.

## Task streams

`basic_taskstream` (`include/basic_taskstream.hpp`) is the producer interface:

```cpp
virtual std::optional<task_token> pop();           // public entry
virtual std::optional<task_token> pop_raw() = 0;   // implemented by subclasses
void report_error(const error_entry &);
std::vector<error_entry> take_errors();
```

`task_token` holds the path in `p` and an optional checksum in `sum`; only
`listscanner` in rescan mode fills `sum`. Both value types come from
`include/utilities.hpp`, the lower layer `basic_taskstream.hpp` builds on.
`pop()` calls `pop_raw()` under the mutex, then filters the candidate: a
regular file is returned; a missing path, a directory or a socket becomes an
`error_entry`; a FIFO or device is passed on to the worker as a stream.

| Class               | Responsibility                                                                                                                                        |
| ------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------- |
| `dirscanner`        | recursive walk with excludes and symlink control; yields regular files only, silently skipping special files and subdirectories that match an exclude |
| `listscanner`       | reads a list file or stdin, one `<checksum> <path>` per line; writes `# Kept:` lines, or fills `sum` in rescan mode                                   |
| `cached_taskstream` | replays the plain file arguments in command-line order                                                                                                |
| `fanin_taskstream`  | merges children behind one stream, advancing an atomic cursor when a child is exhausted                                                               |

The fan-in holds no lock of its own: each child serialises `pop()`, so workers
queue on whichever child is yielding and only hashing runs in parallel. A
`listscanner` blocked on stdin therefore blocks the whole stream.

Excludes are compared with `std::filesystem::equivalent()`, so an exclude names
an inode rather than a spelling: neither a glob pattern nor a string prefix. An
exclude that is the scanned directory itself, or a parent of it, matches nothing.

## Thread-safety rules

- `pop_raw()` runs under `mutex_`; it may touch its own state, but must not call
  `report_error()` or `pop()` (the mutex is not recursive). `take_errors()`
  locks nothing, so it must run after the workers are joined.
- `errors` is touched only under the mutex or by a single thread.
- A child must not call back into its parent's locking methods.
- Keep `pop_raw()` short: `listscanner` holds the lock while waiting on stdin.
- Return errors; never throw from `pop_raw()`, which has no handler above it.

## Hashing

`ALGORITHM_LIST` in `include/checksum.hpp` is the single list of built-in
names, split into `ALGORITHM_LIST_DIGEST` and `ALGORITHM_LIST_MAC` so a row can
also carry what the algorithm needs. Each row has four fields: the enum name,
the `EVP_MAC` name, its digest parameter, and the maximum key length; digest
rows leave the last three empty. `ALGORITHM_LIST` itself is unconditional and
leads with `none`, while the two halves expand to nothing under
`TSUBAKI_NOSSL` (`ALGORITHM_LIST_MAC` also under `TSUBAKI_NOMAC`), so one
definition covers every build. The same rows generate the `algorithm` enum and
`mapper` (the literal vector that `str_to_alg()` and `alg_to_str()` index). The
helpers built on them —
`str_to_alg()`, `alg_to_str()`, `is_keyed()`, `check_key_validity()` and the
file-local `max_key_length()` — are defined in `src/checksum/checksum.cpp`,
next to `digest_for()` and `mac_for()`. A digest row expands to `EVP_<name>()`,
a keyed row to its MAC name and digest parameter, so adding a row is enough as
long as OpenSSL provides that function or MAC. `check_key_validity()` turns the
key switches into the key policy.

The `--algorithm` table is generated the same way: `list_algorithm()` walks
`mapper` for the names (skipping `none`) and asks `is_keyed()` for the `KEYED`
column, so the table cannot drift from the implementation.

`src/checksum/checksum.cpp` holds the OpenSSL hashing code: `digest_for()`
returns the `EVP_MD` its row names, `mac_for()` builds a `mac_spec` from the
row's MAC name and digest parameter, and `stream_file()` feeds 64 KiB chunks to
a callback. `checksum_file()` runs that stream through `EVP_Digest*`, and
`checksum_file_key()` through `EVP_MAC*` in a build that has it.

`checksum_api` (`include/checksum_api.hpp`, `src/checksum/checksum_api.cpp`) is the only
handle the rest of the program uses. `set_algo()` resolves a literal algorithm
name and records `unknown_algorithm` instead of handing back a sentinel;
`set_key()` is the only way to supply a key and records `missing_key` or
`invalid_key`; `hashing()`, `keyed()`, `name()` and `calc(path, signal)` answer
the questions the drivers ask. Callers never touch the `algorithm` enum, which
is what lets a provider add an algorithm `ALGORITHM_LIST` does not name.
Failures come back as a `checksum_result` carrying a `std::error_code`, never as
exceptions, and `algorithm::none` returns `<NONE>` without opening the file.

Files are read with plain `read()` calls over their logical length, through one
64 KiB buffer; what that means for sparse files, FIFOs and devices is in
[USAGE.md](USAGE.md#inputs). `calc()` takes the interrupt flag as an optional
argument: the built-in paths check it before each chunk and return
`std::errc::interrupted`, while the provider path has nothing to check, because
the ABI carries no signal.

### Dynamic providers

The contract a module has to keep — exports, memory rules, digest and key rules,
the argument script, build requirements, compatibility — is
[PROVIDER-ABI.md](PROVIDER-ABI.md). This section is only the loader.

`algorithm::dynamic` is a sentinel, not a table row: `mapper` has no entry for
it, so `alg_to_str()` would throw and the name shown in the report comes from
the provider instead. `dpf_instance` (`include/dpframework.hpp`) does
the loading, and its constructor is private: `dpf_instance::ins()` is the only
way in, and it builds the object on first use and hands out the same one after
that.

- The constructor returns at once when `dpf_instance::allow` is false, which
  is what `--restrict` sets: the variable is not read, no module is loaded and
  `errors` stays empty.
- Otherwise it splits `TSUBAKI_DYNAMIC_PROVIDER_PATHS` on `:` (`;` on
  Windows), drops empty segments, and walks each one with `dirscanner`, so the
  scan is recursive and does not follow symlinked directories. `dirscanner` rejects a path that does
  not exist or is not a directory with `std::invalid_argument`; the constructor
  catches it per path, records an `error_entry` in `errors` and moves on.
- Every `.so` (`.dll` on Windows) file is tried as a `provider`:
  `dlopen()` with `RTLD_NOW | RTLD_LOCAL`, or `LoadLibraryW()`, then `dlsym()`
  or `GetProcAddress()` for `tsubaki_provider_name()`, whose answer is checked
  against `str_to_alg()`; a built-in name is refused there, before the other
  symbols are looked up (see [PROVIDER-ABI.md](PROVIDER-ABI.md#the-name)). What
  survives gets resolved for every other symbol; when one the header lists as
  optional is missing, the pointer becomes a default shim in the same file
  (`no_algo_info()`, `not_keyed()`, `fake_check_key()`, `dont_need_args()`), so
  the rest of the program calls one function either way. Which symbols are
  required is the header's business, not this section's. `provider_msg` records
  how far that got, and anything but `success` stays out of the table.
  `not_a_provider` — the file would not open, or it exports no name — is the
  silent one, and that branch closes the handle before returning. `refused` and
  `dlsym_fail` each become one `error_entry` in `errors`, which the entrance
  prints at startup. A handle that got past the name is never closed, so such a
  module lives as long as the process.
- `provider_mapper` is keyed by the name the module reports and filled with
  `emplace()`, so a duplicate keeps the module that claimed the name first; the
  order that decides "first" is in [USAGE.md](USAGE.md#dynamic-algorithms).
- A provider may also declare the command-line arguments its algorithm needs.
  `tsubaki_need_more_args()` is the switch, and a missing symbol is treated
  exactly like one that returns false. `provider::provider()` wires that up by
  jumping to the same `no_args` label in both cases and replacing the pointer
  with `dont_need_args()`, so every later call goes through one function. Only a
  true return leads to looking up `tsubaki_arg_definition()` and
  `tsubaki_take_args()`, which then both have to be there; a half-declared trio
  fails the load like any missing required symbol.
  `checksum_api::check_args()` parses the definition with
  `argparser::parse_script()`, whose script language is documented in
  LC-ArgParser's `docs/USAGE.md` under "Script language"
  (`external/LC-ArgParser` is pinned to one commit, so that copy is the
  authority), registers
  every entry in
  the `#dynamic` group under `<name>@dynamic` — the suffix keeps a provider from
  colliding with, or being confused for, one of tsubaki's own entries — calls
  `reparse()` so the command line recognises the new names, evaluates that
  group, and builds one `tsubaki_pass_content` per parsed entry by iterating the
  script's own vector, which is what makes the count and the order match the
  definition exactly. It calls `fine()` first, so the declared counts are
  enforced before `tsubaki_take_args()` is called; the author-facing rules are
  in [PROVIDER-ABI.md](PROVIDER-ABI.md#extra-command-line-arguments).
- `algo_info()` writes the script out too: when `tsubaki_need_more_args()`
  returns true it asks for `tsubaki_arg_definition()` and prints it untouched
  under `ArgParser script:`, so it never parses the script and a malformed one
  is only reported later, by `check_args()`. A null return is fatal, status 70.
- `sum_main()` evaluates the `sum` group, then `check_args()`, and only then
  `sum_greedy` — `--exclude`, `--list` and the file list. That order is what
  keeps a provider option out of the file list: the name has to be registered
  before the positional collects tokens, and a word left over from
  `pre_parse()` is only re-examined by `reparse()`. The price is that a provider
  name wins over tsubaki's own, which the contract warns about; what that means
  for the user is in [USAGE.md](USAGE.md#dynamic-algorithms).

`dpf_instance::ins()` hands out one function-local static, so the scan starts at
the first caller and every later one reuses the same map: `sum` and `verify`
share a single scan even though `verify` builds two `checksum_api` objects (its
own and the one inside the internal `sum`), and `-a` and `-C` reuse it too
instead of building one of their own. That is also why a loader failure is
recorded once per module and not once per lookup. The entrance parses the
`general` group right after the empty-argument and double-click checks — it
needs `--restrict` before the scan — and then calls `ins()`, so the scan is no
longer limited to the commands that resolve a provider: `--help`, `-a`, `-C`,
`algo`, `sum`, `verify` and runs that stay on built-in algorithms walk the same
directories and print the same `DPF Error:` lines. `--version` and `cmp` return
before that call and never scan. Each line is `DPF Error:` followed by the
`error_entry` form `Value: <code>, Message: <text>, Operation: <what failed>`,
with a `std::errc` value chosen for the failure — `invalid_argument` for a
search path that cannot be walked, `file_exists` for a built-in name,
`executable_format_error` for a missing symbol. `show_errors()` does not consume the list, so a second
`tsubaki_entrance()` in the same process prints the same errors again. None of
these lines changes an exit status or the results; they exist so the user knows
a directory was not used.
A member rather than a namespace-scope object
is what makes this safe: the scan calls `str_to_alg()`, which reads `mapper` in
`include/checksum.hpp`, and a lazily built static cannot run before that vector
is initialized.
`set_algo()` tries `str_to_alg()` before `find_provider()`, so name lookup
cannot reach a provider for a built-in name either. For a provider,
`keyed()` asks `tsubaki_is_keyed()`, `set_key()` asks `tsubaki_check_key()`
instead of `check_key_validity()`, and `calc()` calls `tsubaki_checksum_file()`,
which returns a `tsubaki_checksum_result` by value: a digest buffer of
`TSUBAKI_MAX_RESULT_LENGTH` bytes that belongs to `checksum_api`, plus an
errno-style code the module must fill on every path.

The boundary carries plain data only: `calc()` keeps the result on its own
stack, hands the module the path and the key as read-only `const char *` (the
key with its own length because it is a byte string), receives the digest in
the buffer that came back with the struct, and reads failure as an `int`. The
`std::error_code` in the returned `checksum_result` is built by `checksum_api`
from that `int` with `std::make_error_code()`, so its category and message
stay in tsubaki's own standard library. The allocation and lifetime rules are
in [PROVIDER-ABI.md](PROVIDER-ABI.md#memory-and-lifetime).

The rules a module must keep are in [PROVIDER-ABI.md](PROVIDER-ABI.md); the ones
whose violation is undefined behaviour are repeated at the top of
`include/dynamic_provider_header.hpp`.

## Workers, progress and report

`work_manager` owns the worker vector and the printer thread, and holds
references to the task stream, the output streams and a `const checksum_api`,
plus the interrupt flag, the flag that stops the printer, the counters and — in
verification mode — the `changed` and `unsure` vectors. `run(n)`
installs the SIGINT handler when asked, writes the
`# tsubaki checksum result` header, starts `n` workers plus the printer, and
waits.

- A worker pops a path; when interrupted it prints `<NONE>` and counts the file
  as not hashed (and unsure in a verify run); otherwise it calls
  `api.calc(path, g_interrupt)`, writes one line through `tsubaki::osyncstream`
  and updates the counters, `changed` or `unsure`. A built-in hash that stops on
  the flag returns `std::errc::interrupted`, which takes the same route:
  `<NONE>`, not hashed, unsure in a verify run, and no error entry.
- The printer repaints one stderr line every 100 ms — only under `-v`, but for
  every algorithm, `none` included — until the run finishes. The line counts the
  files handled so far and moves an indicator across 80 % of the terminal
  width; once `SIGINT` is seen, the indicator is replaced by `Completing the
output manifest, please wait...` until the run ends.
- `run()` returns a `work_result` (algorithm name, verify flag, errors,
  changed, unsure, counters, interrupt flag, duration), so the caller decides
  where to print it.

`work_result::print(os, details)` writes the report block described in
[USAGE.md](USAGE.md#report-keys); `details` adds the error list and the
per-count path lists.

`SIGINT` sets the manager flag: a worker checks it after popping a path, and
built-in hashing checks it before every 64 KiB chunk, so a built-in file stops
at once. A provider has no such check, so the run waits for the file it is on.
Workers still drain the stream, so every path a scanner produced is accounted
for; the printer keeps repainting until the workers are joined, which is what
keeps the wait message on screen. What the user sees — a file that stops
mid-way, the silent first `Ctrl-C` without `-v`, the fifth `Ctrl-C` — is in
[USAGE.md](USAGE.md#interrupt).

## Output streams

`sum_main` picks one sink (stdout or the `--output` file) shared by the workers,
the list scanners and the report; concurrent lines go through
`tsubaki::osyncstream`, an alias for `std::osyncstream` unless the build is
C++17. The C++17 fallback, `tsubaki_osyncstream`, derives from `std::ostream`
over a per-line `ostringstream`, so call sites spell the same `<<`; on
destruction it takes the one static mutex and writes the buffered line to its
target, then flushes. A single lock is enough because only two streams are ever
wrapped — the result stream and the error stream, the latter only for the
progress line. The alias, the `<syncstream>` include and the fallback's
declaration sit in `include/utilities.hpp`, the fallback's members in
`src/common/utilities.cpp`; no consumer needs a conditional include of its own.
`work_manager::run()` writes the
`# tsubaki checksum result` header first. `cmp_main` writes its own stream
directly and starts with `# tsubaki comparison result`.

The error stream carries everything outside the listing: argument and input
problems, warnings, `cmp`'s notice naming an `-o` file, and the final
write-failure message. A `sum` or `verify` run whose results go to a file also
writes the report there a second time, through the log stream
(`print(ls, false)`) rather than the result stream. The result stream is
flushed and checked at the end; how a failed flush or a closed pipe maps to an
exit status is in [USAGE.md](USAGE.md#exit-status). All four streams are
parameters of `tsubaki_entrance()`, so a caller can redirect any of them; the
core reads or writes no global iostream. Two things stay on a real file
descriptor: the progress line asks `terminal_width(stderr)` for the terminal
width, and only when `es` is `std::cerr` — any other stream gets the file count
with no indicator — and the message for a fifth `Ctrl-C` is written straight to
fd 2.

## Concurrency model

| Thread  | Count | Work                                                                  |
| ------- | ----- | --------------------------------------------------------------------- |
| main    | 1     | builds the streams, then calls `run()`, which joins the workers       |
| worker  | `-t`  | pop one path, hash it, write one line (and compare it in verify mode) |
| printer | 1     | repaint the progress line every 100 ms, past an interrupt too         |

- One mutex per task stream, held only while a path is taken out.
- The `interrupted` and `stop_printer` flags and the counters are atomics; the
  algorithm lives in the manager's `const checksum_api` and never changes
  during a run.
- No lock is held while hashing, so file I/O is fully parallel.

## Exit codes

The codes live in `include/exit_codes.hpp` and are shared by `main()`,
`tsubaki_entrance()`, `sum_main()`, `verify_main()` and `cmp_main()`. Which
condition produces which code is part of the user contract and is listed in
[USAGE.md](USAGE.md#exit-status); this table only maps the macro to the value
and to the `sysexits` name where there is one.

| Macro                       | Value | sysexits       |
| --------------------------- | ----- | -------------- |
| `TSUBAKI_SUCCESS`           | 0     | —              |
| `TSUBAKI_HASH_ERROR`        | 1     | —              |
| `TSUBAKI_VERIFY`            | 2     | —              |
| `TSUBAKI_INVALID_OPERATION` | 64    | `EX_USAGE`     |
| `TSUBAKI_FILE_READ_FAILED`  | 66    | `EX_NOINPUT`   |
| `TSUBAKI_FATAL`             | 70    | `EX_SOFTWARE`  |
| `TSUBAKI_FILE_WRITE_FAILED` | 73    | `EX_CANTCREAT` |
| `TSUBAKI_INTERRUPTED`       | 130   | —              |
| `TSUBAKI_TERMINATED`        | 250   | —              |
| `TSUBAKI_UNEXPECTED`        | 255   | —              |

`interrupted` wins over `errors`, which wins over the `verify` result of `2`;
`SIGPIPE` kills the process before a write failure is reported.

## Data flow example

```
tsubaki sum sha256 . -e build -l old.txt
```

1. `files` collects `.`, `excludes` takes `build`, and `old.txt` becomes a list.
2. `.` becomes a `dirscanner` with `build` excluded; `old.txt` becomes a
   `listscanner`; both join an empty `cached_taskstream` in the fan-in.
3. Workers pull from the directory first, then the list. Kept lines are written
   immediately as `# Kept: <path>` and never enter the hashing path.
4. When the fan-in is exhausted, `run()` returns the `work_result` that
   `sum_main` prints.

`cmp` has no such flow: `cmp_main()` imports both listings into one vector,
sorts it twice and writes the sections; no task stream or worker is involved.

## Extension points

- **New subcommand**: add a `subcommands` constant, a `cmdline_group`, a branch
  in `tsubaki_entrance()`, and a driver in `src/controller/` like `sum_main()`.
  `cmp` is the minimal example: it reuses `listscanner` but no worker pool.
- **New input source**: derive from `basic_taskstream` in `src/stream/`,
  implement `pop_raw()`, and add an entry to `def_args()` if it needs its own
  syntax.
- **New output sink**: `work_manager` is the only consumer; hand it a different
  `std::ostream` or replace it.
- **New algorithm**: add one row to `ALGORITHM_LIST_DIGEST` or
  `ALGORITHM_LIST_MAC`; the enum, the name table and the switches are
  regenerated from it. A digest row needs the matching `EVP_<name>()` in
  OpenSSL, a keyed row names its MAC and digest parameter in the row. What
  follows from the row is in [Hashing](#hashing).
- **New algorithm without rebuilding this tree**: write a provider `.so` against
  `include/dynamic_provider_header.hpp` and point
  `TSUBAKI_DYNAMIC_PROVIDER_PATHS` at it. The name then resolves through
  `dpf_instance`, `--algorithm` lists it with its `SOURCE` and whether it takes
  extra arguments, and `verify -u` accepts it. The contract is in
  [PROVIDER-ABI.md](PROVIDER-ABI.md).

## Build system

`CMakeLists.txt` accepts CMake 3.13 and `CMakePresets.json` requires 3.21; the
presets are what the README documents, and the older floor only matters when
configuring by hand. The POSIX calls sit behind `_WIN32` branches: `dlfcn.h`
becomes `LoadLibraryW`/`GetProcAddress`, `unistd.h` and `fcntl.h` become
`_wopen`/`_read`/`_close` with `_O_BINARY`, `write` is `_write` under `_WIN32`
and `::write` elsewhere, `sys/ioctl.h` becomes `GetConsoleScreenBufferInfo`.
`wmain` takes the UTF-16 command line and converts it to UTF-8, the encoding
used everywhere inside; a path crosses back to UTF-16 only at the filesystem
boundary, and a manifest path is written with forward slashes on every
platform. OpenSSL has no floor. `EVP_MAC` and `<openssl/core_names.h>` arrived
in 3.0, so when `find_package` reports anything older, CMake defines
`TSUBAKI_NOMAC` and the keyed half is compiled out: the algorithm enum
keeps only the digests, `checksum_file_key()` disappears, and the help, `algo`
and `-a` outputs stop naming the MACs. OpenSSL 1.1.1 is what that path targets
(1.1.0 lacks SHA-3); it is end-of-life, so it is a compatibility path, not a
recommendation. `TSUBAKI_FORCE_OPENSSL_NOMAC=ON` takes the same path on a newer
OpenSSL, which is how `linux-gcc-nomac-debug` and CI exercise it. `FindOpenSSL`
reports LibreSSL as 2.0.0, because that is what the header puts in
`OPENSSL_VERSION_NUMBER`, so the configure check looks for
`LIBRESSL_VERSION_NUMBER` instead and rejects LibreSSL with a message rather
than letting the first include fail. Before CMake 3.18, `FindOpenSSL` cannot
read the version of OpenSSL 3.0+, since the macro is a multi-line expression
rather than a literal; an empty version stops configure instead of quietly
compiling the keyed half out, unless `TSUBAKI_FORCE_OPENSSL_NOMAC` is set. The
3.13 floor therefore pairs with 1.1.1 only, and 3.0+ needs 3.18+.
`TSUBAKI_NOSSL=ON` — what the `linux-gcc-nossl-debug` and `-release` presets
set — skips `find_package(OpenSSL)` entirely and leaves `tsubaki-tests` out of
the build: the suites hash with the built-in algorithms, and that build has
none.
macOS needs Xcode 15 or newer.

The language floor is C++17 and the default is C++20. `CMAKE_CXX_STANDARD` may
be 17, 20, 23 or 26; anything older stops configure with an error. C++20 is what
provides `std::osyncstream` behind `tsubaki::osyncstream`; under C++17 the
fallback described in [Output streams](#output-streams) takes over.

`LC-ArgParser` lives in the `external/LC-ArgParser` submodule and is compiled
into the target as two source files rather than linked as a library. The
submodule's gitlink pins one commit: upstream carries no semantic versioning.
Why the pin exists, which copy of the script document is authoritative, and what
a bump guarantees are in [PROVIDER-ABI.md](PROVIDER-ABI.md#the-argument-script).

The Linux presets pin GCC by absolute path (`/usr/bin/g++`) so a stray `CC` in
the environment cannot silently change the toolchain; the preset list and its
platform notes are in the README. `linux-gcc-san` inherits the Debug preset and
adds `-fsanitize=address,undefined`,
`-fno-omit-frame-pointer` and `-fno-sanitize-recover=undefined` to the compile
flags and `-fsanitize=address,undefined` to the link flags; it produces an
instrumented binary for local checks, and a UBSan diagnostic aborts instead of
continuing.

`-V` reports build provenance through three compile definitions:
`TSUBAKI_VERSION` from `project()`, `TSUBAKI_GIT_COMMIT` from `git rev-parse
--short=12 HEAD` with `-dirty` appended when tracked files are modified, and
`TSUBAKI_GIT_BRANCH` from `git rev-parse --abbrev-ref HEAD`, which reads
`detached` when the head is not on a branch. All three land on `version.cpp`
alone, so a new commit recompiles that file and relinks instead of rebuilding
every translation unit. They are read while configure runs, so configure is told
to re-run whenever `.git/HEAD` or `.git/index` changes; a build on its own would
keep reporting whatever the first configure saw. No build timestamp is compiled
in, so nothing in the block changes with the clock.

## Source map

### Types

| Type                               | Kind       | Base                                                              | Responsibility                                                                                                                                                                                                                 |
| ---------------------------------- | ---------- | ----------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `tsubaki::basic_taskstream`        | class      | —                                                                 | virtual base of every task stream: `pop()` filters the candidate, `pop_raw()` is the hook each subclass implements, `errors` + `report_error()` + `take_errors()` carry failures                                               |
| `tsubaki::dirscanner`              | class      | `basic_taskstream`                                                | recursive directory walk with excludes and symlink control                                                                                                                                                                     |
| `tsubaki::listscanner`             | class      | `basic_taskstream`                                                | parses a list file or stdin, one `<checksum> <path>` per line, writing `# Kept: <path>` lines or filling `task_token::sum` in rescan mode                                                                                      |
| `tsubaki::cached_taskstream`       | class      | `basic_taskstream`                                                | replays a fixed queue of paths, in the order given                                                                                                                                                                             |
| `tsubaki::fanin_taskstream`        | class      | `basic_taskstream`                                                | merges child streams; owns them through `unique_ptr`                                                                                                                                                                           |
| `tsubaki::work_manager`            | class      | —                                                                 | worker pool, progress line, interrupt flag, and the `changed`/`unsure` vectors of a verify run                                                                                                                                 |
| `tsubaki::work_result`             | class      | —                                                                 | value snapshot returned by `run()`, with `print()`; it holds no reference to the manager                                                                                                                                       |
| `tsubaki::checksum_api`            | class      | —                                                                 | resolves a literal algorithm name, holds the key, answers `hashing()` / `keyed()` / `name()`, declares a provider's extra arguments through `check_args()`, and routes `calc()` to the digest path, the MAC path or a provider |
| `tsubaki::checksum_error`          | enum class | —                                                                 | why a `checksum_api` is unusable: `none`, `unknown_algorithm`, `missing_key`, `invalid_key`                                                                                                                                    |
| `tsubaki::dpf_instance`            | class      | —                                                                 | `ins()` builds the one instance on first use; `allow` gates the scan, which maps provider names to loaded modules and lands load failures in `errors`, which the entrance prints                                               |
| `tsubaki::provider`                | struct     | —                                                                 | one `dlopen`ed module: its handle, the symbols resolved so far, and the `provider_msg` of the step that stopped it                                                                                                             |
| `tsubaki::provider_msg`            | enum class | —                                                                 | `success`, `not_a_provider`, `dlsym_fail`, `refused` or `unknown`: how far a module got                                                                                                                                        |
| `tsubaki::tsubaki_checksum_result` | struct     | —                                                                 | the value a provider returns: a digest buffer of `TSUBAKI_MAX_RESULT_LENGTH` bytes and an `int` error code                                                                                                                     |
| `tsubaki::tsubaki_pass_content`    | struct     | —                                                                 | one entry of a provider's argument script as tsubaki hands it over: a count and a pointer to that many NUL-terminated values, owned by tsubaki and valid for the call only                                                     |
| `tsubaki::checksum_result`         | class      | —                                                                 | one hash's outcome: a checksum string or an `error_code`; `operator bool` is false when it carries an error, and `value()` / `error()` read either                                                                             |
| `tsubaki::task_token`              | struct     | —                                                                 | the path a worker processes plus the checksum read from the listing, empty outside rescan mode                                                                                                                                 |
| `tsubaki::error_entry`             | struct     | —                                                                 | `std::error_code` plus the operation that failed                                                                                                                                                                               |
| `tsubaki::fd_guard`                | class      | —                                                                 | closes a file descriptor on destruction; used by the hashing code                                                                                                                                                              |
| `tsubaki::osyncstream`             | alias      | `std::osyncstream`, or `tsubaki::tsubaki_osyncstream` under C++17 | the stream a worker writes one line through; the fallback derives from `std::ostream`, buffers the line in an `ostringstream`, and writes and flushes it on destruction under one static mutex                                 |
| `tsubaki::algorithm`               | enum class | —                                                                 | the built-in enum generated from `ALGORITHM_LIST`, plus `dynamic` for a provider-backed name and `error` for a failed `str_to_alg()`                                                                                           |
| `tsubaki::mac_spec`                | struct     | —                                                                 | internal to `src/checksum/checksum.cpp`: the `EVP_MAC` name and the digest parameter, if any                                                                                                                                   |

### Files

`src/` holds one directory per layer: `common/` (the entry points, the shared
argument table and the string/format helpers), `stream/` (the task streams and
the two scanners that feed them), `checksum/` (hashing, name resolution and the
worker pool), `provider/` (dynamic loading), `inquirement/` (the
`-h`/`-V`/`-a`/`-C` output) and `controller/` (one driver per subcommand).
Headers stay flat in `include/`: a provider compiles against
`dynamic_provider_header.hpp`, so that path is part of the ABI.

| Path                                                                | Contents                                                                                                                                                                                                                                                                                                                                                                                                               |
| ------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `src/common/main.cpp`                                               | calls `tsubaki_entrance()`, last-resort exception handler                                                                                                                                                                                                                                                                                                                                                              |
| `src/common/entrance.cpp`                                           | subcommand dispatch, `general` argument group, early flags                                                                                                                                                                                                                                                                                                                                                             |
| `src/common/cmdline.cpp`                                            | `def_args()` (the entry table every driver evaluates) and `error_prompt()`                                                                                                                                                                                                                                                                                                                                             |
| `include/core_functions.hpp`                                        | `tsubaki_entrance()`, `sum_main()`, `verify_main()`, `cmp_main()`, `algo_info()` and `get_info_builtin()` declarations                                                                                                                                                                                                                                                                                                 |
| `include/exit_codes.hpp`                                            | the exit-code macros shared by the four drivers                                                                                                                                                                                                                                                                                                                                                                        |
| `src/controller/sum.cpp`                                            | `sum` argument group checks, provider argument declaration, the greedy stage that follows it, startup sequence, stream construction                                                                                                                                                                                                                                                                                    |
| `src/controller/verify.cpp`                                         | `verify` argument group, `-u` override, header lookup, internal `sum` invocation                                                                                                                                                                                                                                                                                                                                       |
| `src/controller/cmp.cpp`                                            | `cmp` argument group, import of both listings, path and checksum matching, section output                                                                                                                                                                                                                                                                                                                              |
| `src/controller/algo_info.cpp`                                      | `algo_info` argument group, `get_info_builtin()` and the driver that prints a built-in or provider description, plus a provider's argument script                                                                                                                                                                                                                                                                      |
| `include/basic_taskstream.hpp`, `src/stream/basic_taskstream.cpp`   | the base stream and its `pop()` filter                                                                                                                                                                                                                                                                                                                                                                                 |
| `include/dirscanner.hpp`, `src/stream/dirscanner.cpp`               | directory walk                                                                                                                                                                                                                                                                                                                                                                                                         |
| `include/listscanner.hpp`, `src/stream/listscanner.cpp`             | list-file and stdin parsing                                                                                                                                                                                                                                                                                                                                                                                            |
| `include/cached_taskstream.hpp`, `src/stream/cached_taskstream.cpp` | fixed path replay                                                                                                                                                                                                                                                                                                                                                                                                      |
| `include/fanin_taskstream.hpp`, `src/stream/fanin_taskstream.cpp`   | multi-source merge                                                                                                                                                                                                                                                                                                                                                                                                     |
| `include/checksum.hpp`                                              | `ALGORITHM_LIST_DIGEST`, `ALGORITHM_LIST_MAC` and their union `ALGORITHM_LIST`, the `algorithm` enum, `mapper`, `none_checksum`, the `str_to_alg()` / `alg_to_str()` / `is_keyed()` / `check_key_validity()` declarations, and the `checksum_file()` / `checksum_file_key()` declarations                                                                                                                              |
| `src/checksum/checksum.cpp`                                         | the OpenSSL side: `digest_for()` and `mac_for()`, both generated from the lists above, the name and key helpers (`str_to_alg()`, `alg_to_str()`, `is_keyed()`, `check_key_validity()` and the file-local `max_key_length()`), `stream_file()`, `checksum_file()` and `checksum_file_key()`                                                                                                                             |
| `include/checksum_api.hpp`, `src/checksum/checksum_api.cpp`         | `checksum_error` and `checksum_api`: name resolution, key handling, provider argument declaration through `check_args()`, `calc()` routing                                                                                                                                                                                                                                                                             |
| `include/dpframework.hpp`, `src/provider/dpframework.cpp`           | `provider_msg`, `provider` (one `dlopen`/`dlsym` load), `dpf_instance` (the environment scan), and the no-op stubs that stand in for the optional provider symbols                                                                                                                                                                                                                                                     |
| `include/dynamic_provider_header.hpp`                               | the ABI a provider compiles against: the exported symbols and the two structures; [PROVIDER-ABI.md](PROVIDER-ABI.md) says which are optional                                                                                                                                                                                                                                                                           |
| `include/worker.hpp`, `src/checksum/worker.cpp`                     | `work_result`, `work_manager`, its worker and printer threads, and the SIGINT handler                                                                                                                                                                                                                                                                                                                                  |
| `include/utilities.hpp`, `src/common/utilities.cpp`                 | the value types every stream and report shares (`checksum_result`, `error_entry`, `task_token`), manifest line parsing and writing (`parse_line()` / `write_line()`), name quoting, the UTF-8/path bridge, key-file reading, comment lookup, terminal width, `fd_guard`, and `osyncstream`: `std::osyncstream` when the library has it, otherwise a hand-written fallback declared here and defined in `utilities.cpp` |
| `include/cmdline.hpp`                                               | the argument entry tables (`CMDGROUP_LIST`, `CMDENTRY_LIST`, `SUBCOMMAND_LIST`) and the `def_args()` / `error_prompt()` declarations                                                                                                                                                                                                                                                                                   |
| `include/inquirements.hpp`                                          | `TSUBAKI_VERSION` and its fallback, `TSUBAKI_HAS_SYNCSTREAM`, the `version` constant, and the `print_help()` / `list_algorithm()` / `show_version()` / `print_completion()` declarations                                                                                                                                                                                                                               |
| `src/inquirement/help.cpp`                                          | the help text and the `--algorithm` table                                                                                                                                                                                                                                                                                                                                                                              |
| `src/inquirement/version.cpp`                                       | the `--version` output: commit, toolchain, build config, OpenSSL, platform, CPU                                                                                                                                                                                                                                                                                                                                        |
| `src/inquirement/completion.cpp`                                    | the `-C` word list: option names, built-in algorithms, providers and their argument scripts' options, subcommands                                                                                                                                                                                                                                                                                                      |
| `LC-ArgParser` (submodule)                                          | standalone argument parser, compiled in as a source file                                                                                                                                                                                                                                                                                                                                                               |
