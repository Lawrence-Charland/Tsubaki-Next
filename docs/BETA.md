# Tsubaki-Next experimental features

[中文](BETA.zh-cn.md)

What an experimental build adds or changes. An experimental build is one
configured with `TSUBAKI_BETA`; it carries no contract at all, so nothing
described here is promised, and a feature may be dropped, changed or graduate
into the release documentation at any time. The manual page is generated from
[USAGE.md](USAGE.md) and does not include this file, and this file itself is
not guaranteed to sync with the code. `--help` describes the standard build
and only appends a notice that experimental features are enabled.

## Build marker

`--version` prints `-beta` after the version number, for example
`Tsubaki-Next 3.1.0-beta`, so a build says which side it is on. The other
lines are unchanged.

## `--provider`

Loads one provider module named on the command line, in addition to the
directories `TSUBAKI_DYNAMIC_PROVIDER_PATHS` scans. Repeat the switch to load
more than one module:

```sh
tsubaki -a --provider ./blake3.so --provider ./crc32.so
tsubaki sum plain ./file --provider ./plain.so
```

- The switch is global: it works with `sum`, `verify`, `algo`, `--help`, `-a`
  and `-C`. `cmp` never hashes and does not load providers, so the switch has
  no effect there.
- Each `--provider` takes one value; write the module as a path with a
  directory component (`./x.so`, `/opt/providers/x.so`). A bare file name is
  handed to the system loader as-is and normally fails to resolve.
- A module loaded this way overrides a same-named provider already loaded,
  whether from the environment scan or an earlier `--provider`. A built-in
  algorithm name is still refused.
- A module that cannot be opened or is not a provider is reported as a
  `DPF Error:` line; the directory scan stays silent about such files.
- `--restrict` (`--no-dpf`) skips the environment scan but does not skip
  `--provider`: an explicit module is still loaded.
- `-a` and `algo` list it with its path like any scanned provider, and `-C`
  includes the option words of a provider that declares its own arguments.

## Single-value `-e`, `-l` and `-r`

`-e` (`--exclude`), `-l` (`--list`) and `-r` (`--record`) take exactly one
value per occurrence. A plain word after that value is no longer swallowed by
the option: it is a positional, so it reaches the file list or the listing
argument accordingly. Repeat the switch for each value:

```sh
tsubaki sum sha256 . -e build -e dist -l old.txt -l extra.txt
```

The attached and separated forms are otherwise unchanged: `-ebuild`,
`--exclude=build`, `-e build` and `--exclude build` all exclude `build`, and
each takes nothing after it. The multi-word forms described for release builds
in [USAGE.md](USAGE.md#argument-parsing) and the `-r` examples under
[sum](USAGE.md#sum) do not apply: `-e a b c` excludes only `a` and hashes `b`
and `c`, while `tsubaki sum crc32 . -r --variant posix` records only
`--variant` and treats `posix` as a path. Glue a provider's switch and value
when recording: `-r--variant=posix`.
