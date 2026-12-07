// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "checksum.hpp"
#include "dpframework.hpp"
#include "inquirements.hpp"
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

namespace tsubaki
{
const constexpr std::string_view help_body =
    R"HELP(Tsubaki-Next {version} - Generate, verify and compare checksum manifests

Usage:
  {program} sum [options] <algorithm> <file|dir>...
  {program} verify [options] <manifest|->
  {program} cmp [options] <left-manifest> <right-manifest>
  {program} algo <algorithm>
  {program} --help | --version | --algorithm

Subcommands:
  sum       calculate checksums and write a manifest
  verify    re-check a manifest written by sum
  cmp       compare two manifests
  algo      print what an algorithm is and how to key it

Built-in Algorithms:)HELP"
#if !defined(TSUBAKI_NOSSL)
    R"HELP(
  none  md5  sha1  sha224  sha256  sha384  sha512  sha3_256  sha3_512
  blake2b512  blake2s256)HELP"
#else
    R"HELP(
  none)HELP"
#endif
#if !defined(TSUBAKI_SSL_NOMAC) && !defined(TSUBAKI_NOSSL)
    R"HELP(
  hmac_md5  hmac_sha1  hmac_sha224  hmac_sha256  hmac_sha384  hmac_sha512
  hmac_sha3_256  hmac_sha3_512  blake2b512_mac  blake2s256_mac)HELP"
#endif
    R"HELP(
  (Try "{program} -a" to see the whole list, which includes dynamic providers.)

General:
  -h, --help                  print this help
  -V, --version               print the version
  -a, --algorithm             list algorithms and exit
  -C, --completions           print words for shell completion and exit
  --restrict, --no-dpf        skip the dynamic provider scan for this run

Options (sum, verify):
  -v, --verbose               progress on stderr
  -t<n>, --thread=<n>         worker threads
  -k<key>, --key=<key>        key for keyed algorithms
  -K<file>, --key-file=<file> key file, "-" for stdin
  -T, --text                  read a key file as text: CRLF to LF, trim endings
  -o<file>, --output=<file>   output file, "-" for stdout (the default)

Options (sum only):
  -r<arg>, --record=<arg>     record an argument in the manifest (repeatable)
  -e<path>, --exclude=<path>  exclude a path (repeatable)
  -l<file>, --list=<file>     read a "<checksum> <path>" listing (repeatable)
  -s, --follow-symlinks       follow directory symlinks
      --allow-symlinks        the same as -s and --follow-symlinks
  -f, --force-rescan          recompute listed checksums
)HELP"
#if defined(_WIN32)
    "      --crlf                  write the output file with CRLF line "
    "endings\n"
#endif
    R"HELP(
Options (cmp only):
  -c, --canonical             compare canonical paths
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
  0 ok  1 error  64 usage  66 input  70 startup  73 output
  130 interrupted  250 aborted  255 unexpected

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
    os << replace_placeholder(
        replace_placeholder(std::string(help_body), "{program}", program),
        "{version}", version);
}

void list_algorithm(std::ostream &os)
{
    os << "---------- Built-in ----------" << std::endl;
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
    os << "(" << mapper.size() - 1 << " built-in algorithms in total)"
       << std::endl;
    const auto &providers = dpf_instance::ins().show_mapper();
    if (providers.empty())
        return;
    os << std::endl << "---------- Dynamic providers ----------" << std::endl;
    size_t sw = std::string("ALGORITHM").length();
    size_t kw = std::string("KEYED").length() + 2;
    size_t mw = std::string("EXTRA ARGS").length() + 2;
    std::vector<std::pair<std::string, provider>> pros(providers.begin(),
                                                       providers.end());
    std::sort(pros.begin(), pros.end(),
              [](const std::pair<std::string, provider> &l,
                 const std::pair<std::string, provider> &r) -> bool
              {
                  if (l.second.need_args() != r.second.need_args())
                      return l.second.need_args() < r.second.need_args();
                  if (l.second.is_keyed() != r.second.is_keyed())
                      return l.second.is_keyed() < r.second.is_keyed();
                  return l.first < r.first;
              });
    for (auto &it : pros)
        sw = std::max(sw, it.first.length());
    sw += 2;
    os << std::setw(sw) << "ALGORITHM" << std::setw(kw) << "KEYED"
       << std::setw(mw) << "EXTRA ARGS" << "SOURCE" << std::endl;
    for (auto &it : pros)
        os << std::setw(sw) << it.first << std::setw(kw)
           << (it.second.is_keyed() ? "YES" : "NO") << std::setw(mw)
           << (it.second.need_args() ? "YES" : "NO")
           << from_fs_path(it.second.display_path) << std::endl;
    os << "(" << pros.size() << " dynamic algorithms loaded)" << std::endl;
}
} // namespace tsubaki
