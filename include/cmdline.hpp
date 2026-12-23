// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_CMDLINE_HPP
#define LCPROJECTS_TSUBAKI_CMDLINE_HPP

#include "argparser.hpp"

#include <ostream>
#include <vector>

namespace tsubaki
{
#define SUBCOMMAND_LIST_CORE(X)                                                \
    X(sum)                                                                     \
    X(verify)                                                                  \
    X(cmp)                                                                     \
    X(algo)

#if defined(TSUBAKI_BETA)
#define SUBCOMMAND_LIST(X) SUBCOMMAND_LIST_CORE(X) X(__complete) X(tsubaki)
#else
#define SUBCOMMAND_LIST(X) SUBCOMMAND_LIST_CORE(X) X(__complete)
#endif

#define CMDGROUP_LIST(X)                                                       \
    X(general)                                                                 \
    X(sum)                                                                     \
    X(sum_keyed)                                                               \
    X(sum_greedy)                                                              \
    X(sum_overview)                                                            \
    X(verify)                                                                  \
    X(cmp)                                                                     \
    X(algo_info)                                                               \
    X(__complete)

#define CMDENTRY_LIST(X)                                                       \
    X(subcmd)                                                                  \
    X(record_arg)                                                              \
    X(version)                                                                 \
    X(list_alg)                                                                \
    X(help)                                                                    \
    X(no_dpf)                                                                  \
    X(provider)                                                                \
    X(comp)                                                                    \
    X(key)                                                                     \
    X(key_file)                                                                \
    X(text)                                                                    \
    X(threads)                                                                 \
    X(output)                                                                  \
    X(verbose)                                                                 \
    X(follow_symlinks)                                                         \
    X(force_rescan)                                                            \
    X(prescan)                                                                 \
    X(test)                                                                    \
    X(algorithm)                                                               \
    X(excludes)                                                                \
    X(lists)                                                                   \
    X(files)                                                                   \
    X(to_verify)                                                               \
    X(extra_args)                                                              \
    X(show_command)                                                            \
    X(use_algo)                                                                \
    X(to_compare)                                                              \
    X(canonical)                                                               \
    X(algo_to_info)                                                            \
    X(crlf)                                                                    \
    X(prev)                                                                    \
    X(context)

namespace cmdline_group
{
#define CMDGROUP_GEN(name) inline constexpr const char *name = #name;
CMDGROUP_LIST(CMDGROUP_GEN)
#undef CMDGROUP_GEN
} // namespace cmdline_group

namespace cmdline_entry
{
#define CMDENTRY_GEN(name) inline constexpr const char *name = #name;
CMDENTRY_LIST(CMDENTRY_GEN)
#undef CMDENTRY_GEN
} // namespace cmdline_entry

namespace subcommands
{
#define SUBCOMMANDS_STRINGS(name) inline constexpr const char *name = #name;
SUBCOMMAND_LIST(SUBCOMMANDS_STRINGS)
#undef SUBCOMMANDS_STRINGS
} // namespace subcommands

using namespace argparser;

void error_prompt(std::ostream &es, ap_instance &cmdline, bool ignore_redundant,
                  bool hint = true);

extern const std::vector<ap_entry> global_entries;

ap_instance def_args();
} // namespace tsubaki
#endif
