# Tsubaki-Next experimental features

[中文](BETA.zh-cn.md)

What an experimental build adds or changes. An experimental build is one
configured with `TSUBAKI_BETA` on the `dev` branch; the build system refuses
the option on any other branch or on a source tree without `.git`. It carries
no contract at all, with one exception: if an easter egg exists, it never
appears in a release build; nothing else described here is promised, and a
feature may be dropped, changed or graduate into the release documentation at
any time. The manual page is generated from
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

## Omitted `sum`

In an experimental build, `sum` may be left out. When the first positional
word is not a known subcommand, the arguments are re-run as if `sum` had been
written before them:

```sh
tsubaki blake2b image.bin
tsubaki -T blake2b image.bin
```

are the same as `tsubaki sum blake2b image.bin` and
`tsubaki sum -T blake2b image.bin`. General options such as `--provider` may
still come first, and `-r` is accepted because the run becomes a `sum` run.

Only the first positional word is checked; later inputs are unaffected by this.
A word that already names a subcommand (`sum`, `verify`, `cmp`, `algo`, and the
other subcommands this build adds) keeps its meaning, so an algorithm with such
a name needs `sum` written out: `tsubaki sum verify image.bin`.

## Enhanced completion

An experimental build adds `__complete`, a hidden subcommand that returns
space-separated candidates for a partial command line. The words already typed
before the cursor are passed as positionals after `--`, so option-looking
context words are not taken for options. The first word names the subcommand,
or `root` when there are none, and the second one narrows `sum` to an
algorithm's options. A trailing `__FILE__` marker means filenames should be
offered as well.

In bash:

```bash
# tsubaki completion
_tsubaki() {
    local cur="${COMP_WORDS[COMP_CWORD]}"
    local -a ctx=()
    local i out
    for ((i = 1; i < COMP_CWORD; i++)); do
        ctx+=("${COMP_WORDS[i]}")
    done
    (( ${#ctx[@]} == 0 )) && ctx=(root)
    out=$(tsubaki __complete -- "${ctx[@]}" 2>/dev/null)
    COMPREPLY=()
    if [[ -n $out ]]; then
        mapfile -t COMPREPLY < <(compgen -W "${out%__FILE__}" -- "$cur")
        [[ $out == *__FILE__ ]] &&
            mapfile -t -O "${#COMPREPLY[@]}" COMPREPLY < <(compgen -f -- "$cur")
    else
        mapfile -t COMPREPLY < <(compgen -f -- "$cur")
    fi
}
complete -o filenames -F _tsubaki tsubaki
```

In zsh (put the function in a file named `_tsubaki` in `$fpath`, or source it
after `compinit`):

```zsh
#compdef tsubaki
_tsubaki() {
    local out i
    local -a candidates ctx
    local has_file=0
    for ((i = 2; i < CURRENT; i++)); do
        ctx+=("${words[i]}")
    done
    (( ${#ctx[@]} == 0 )) && ctx=(root)
    out=$(tsubaki __complete -- "${ctx[@]}" 2>/dev/null)
    if [[ -n $out ]]; then
        if [[ $out == *__FILE__ ]]; then
            has_file=1
            out="${out%__FILE__}"
        fi
        candidates=(${=out})
        (( ${#candidates[@]} )) && compadd -- "${candidates[@]}"
        (( has_file )) && _files
    else
        _files
    fi
}
compdef _tsubaki tsubaki
```

Both fall back to plain filename completion when `__complete` prints nothing,
which is always the case in a release build. The flat word list from `-C`
described in [USAGE.md](USAGE.md#shell-completion) is unchanged.

## Defensive script check

In an experimental build, every entry parsed from a dynamic provider's
ArgParser script is checked before it is added to the command line:

- A long or short name that collides with a built-in option is fatal: the run
  reports that checking the provider's arguments failed and exits with the
  fatal status.
- Defining an option without an upper value limit (`max_value_count`) and
  without `no_variadic` warns that it consumes every following argument up to
  the next option.
- Defining `group` (beyond the default), defining `no_consume`, and defining a
  positional entry each log a warning and do not stop the run.

The checks are diagnostics only and may change without notice. Regardless of
what the script says or which warnings it draws, `group` and `consume` are
forcibly reset: the entries are placed in the internal dynamic group alone, and
`no_consume` is turned back into consuming the value as usual.

## Easter egg

An experimental build may contain an easter egg; a release build never does.
How to trigger it is not disclosed in this document; explore on your own.
