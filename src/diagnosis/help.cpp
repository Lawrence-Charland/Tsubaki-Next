// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "checksum.hpp"
#include "dpframework.hpp"
#include "diagnoses.hpp"
#include "utilities.hpp"

#include <algorithm>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#define TSUBAKI_ALG_LIST_WIDTH 80

namespace tsubaki
{
const constexpr std::string_view help_body =
    R"HELP(Tsubaki-Next {version} - Generate, verify and compare checksum manifests

Usage:
  {program} sum [options] <algorithm> <file|dir>...
  {program} verify [options] <manifest|->
  {program} cmp [options] <left-manifest> <right-manifest>
  {program} algo <algorithm>
  {program} --help | --version | --algorithm | --completions

Subcommands:
  sum       calculate checksums and write a manifest
  verify    re-check a manifest written by sum
  cmp       compare two manifests
  algo      print what an algorithm is and how to key it

Algorithms:
  Built-in digests:
{digest-list}
  Built-in mac:
{mac-list}
  Dynamic:
{dynamic-list}
General:
  -h, --help                  print this help
  -V, --version               print the version
  -a, --algorithm             list algorithms and exit
  -C, --completions           print words for shell completion and exit
  --restrict, --no-dpf        skip the provider directory scan for this run
  --provider=<path>           load one extra provider module (repeatable)

Options (sum, verify):
  -v, --verbose               progress on stderr
  -t<n>, --thread=<n>         worker threads
  -k<key>, --key=<key>        key for keyed algorithms
  -K<file>, --key-file=<file> key file, "-" for stdin
  -T, --text                  read a key file as text: CRLF to LF, trim endings
  -o<file>, --output=<file>   output file, "-" for stdout (the default)
  --prescan                   scan all inputs before hashing
  --test                      run the scan, then stop without hashing

Options (sum only):
  -e<path>, --exclude=<path>  exclude a path (repeatable)
  -l<file>, --list=<file>     read a "<checksum> <path>" listing (repeatable)
  -s, --follow-symlinks       follow directory symlinks
      --allow-symlinks        alias for -s / --follow-symlinks
  -f, --force-rescan          recompute listed checksums
  -r<arg>, --record=<arg>     record an argument in the manifest (repeatable)
)HELP"
#if defined(_WIN32)
    "      --crlf                  write the output file with CRLF line "
    "endings\n"
#endif
    R"HELP(
Options (verify only):
  -u<algo>, --use-algo=<algo> verify with <algo> instead of the header
  --show-cmd                  print the internal sum command on stderr

Options (cmp only):
  -c, --canonical             absolute, resolve symlinks, normalize separators
  -o<file>, --output=<file>   output file, "-" for stdout (the default)

Option forms:
  -ksecret   -k secret        --key=secret   --key secret
  -llist1    -l list1 list2   --list=list1   --list list1 list2

Examples:
  {program} sum sha256 .
  {program} sum sha256 . -e build -l old.txt
  {program} sum hmac_sha256 . -K key
  {program} verify sums.txt
  {program} cmp old.txt new.txt
  {program} algo sha256

Exit status:
  0 ok  1 error  2 verify found something  64 usage  66 input
  70 startup  73 output  130 interrupted  250 aborted  255 unexpected

Repository:
  https://github.com/Lawrence-Charland/Tsubaki-Next
)HELP";

std::string replace_placeholder(const std::string &body, const std::string &key,
                                const std::string &value)
{
    std::string result;
    result.reserve(body.size() + value.size() * 8);
    for (size_t pos = 0;;)
    {
        const size_t found = body.find(key, pos);
        if (found == std::string::npos)
        {
            result.append(body.substr(pos));
            break;
        }
        result.append(body.substr(pos, found - pos));
        result.append(value);
        pos = found + key.size();
    }
    return result;
}

void print_help(std::ostream &os, const std::string &program)
{
    std::vector<std::pair<std::string, std::string>> placeholders = {
        {"{program}", program},
        {"{version}", version},
    };
    std::vector<std::string> alg_list;
    {
        alg_list.clear();
#define GEN_ALG_LIST_DIGEST(name, x, y, z) alg_list.push_back(#name);
        ALGORITHM_LIST_DIGEST(GEN_ALG_LIST_DIGEST)
#undef GEN_ALG_LIST_DIGEST
        placeholders.emplace_back(
            "{digest-list}",
            auto_endl(alg_list, TSUBAKI_ALG_LIST_WIDTH, "", "  ", "    "));
    }
    {
        alg_list.clear();
#define GEN_ALG_LIST_MAC(name, x, y, z) alg_list.push_back(#name);
        ALGORITHM_LIST_MAC(GEN_ALG_LIST_MAC)
#undef GEN_ALG_LIST_MAC
        placeholders.emplace_back(
            "{mac-list}",
            auto_endl(alg_list, TSUBAKI_ALG_LIST_WIDTH, "", "  ", "    "));
    }
    {
        alg_list.clear();
        for (const auto &name : dpf_instance::ins().show_mapper())
            alg_list.push_back(name.first);
        std::sort(alg_list.begin(), alg_list.end());
        placeholders.emplace_back(
            "{dynamic-list}",
            auto_endl(alg_list, TSUBAKI_ALG_LIST_WIDTH, "", "  ", "    "));
    }
    std::string help(help_body);
    for (auto &ph : placeholders)
        help = replace_placeholder(help, ph.first, ph.second);
    os << help;
#if defined(TSUBAKI_BETA)
    os << "\nExperimental features:\n"
          "  This build has experimental features enabled. The text above\n"
          "  describes the standard build and may not be correct here.\n";
#endif
}

void list_algorithm(std::ostream &os)
{
    os << "---------- Built-in ----------" << '\n';
    size_t w = std::string("ALGORITHM").length();
    for (const auto &it : mapper)
        if (it != "none")
            w = std::max(w, std::string(it).length());
    w += 2;
    os << std::left << std::setw(w) << "ALGORITHM" << "KEYED\n";
    for (const auto &it : mapper)
        if (it != "none")
            os << std::left << std::setw(w) << it
               << (is_keyed(str_to_alg(it)) ? "YES" : "NO") << '\n';
    os << "(" << mapper.size() - 1 << " built-in algorithms in total)" << '\n';
    const auto &providers = dpf_instance::ins().show_mapper();
    os << '\n' << "---------- Dynamic providers ----------" << '\n';
    size_t sw = std::string("ALGORITHM").length();
    size_t kw = std::string("KEYED").length() + 2;
    size_t mw = std::string("EXTRA ARGS").length() + 2;
    using provider_entry = std::pair<const std::string, provider>;
    std::vector<const provider_entry *> pros;
    pros.reserve(providers.size());
    for (const auto &entry : providers)
        pros.push_back(&entry);
    std::sort(pros.begin(), pros.end(),
              [](const provider_entry *l,
                 const provider_entry *r) -> bool
              {
                  if (l->second.sym.need_args != r->second.sym.need_args)
                      return l->second.sym.need_args < r->second.sym.need_args;
                  if (l->second.sym.is_keyed != r->second.sym.is_keyed)
                      return l->second.sym.is_keyed < r->second.sym.is_keyed;
                  return l->first < r->first;
              });
    for (auto it : pros)
        sw = std::max(sw, it->first.length());
    sw += 2;
    os << std::setw(sw) << "ALGORITHM" << std::setw(kw) << "KEYED"
       << std::setw(mw) << "EXTRA ARGS" << "SOURCE" << '\n';
    for (auto it : pros)
        os << std::setw(sw) << it->first << std::setw(kw)
           << (it->second.sym.is_keyed ? "YES" : "NO") << std::setw(mw)
           << (it->second.sym.need_args ? "YES" : "NO")
           << from_fs_path(it->second.display_path) << '\n';
    os << "(" << pros.size() << " dynamic algorithms loaded, from "
       << dpf_instance::ins().show_paths().size()
       << (dpf_instance::ins().show_paths().size() == 1 ? " directory)"
                                                        : " directories)")
       << '\n';
}
} // namespace tsubaki
