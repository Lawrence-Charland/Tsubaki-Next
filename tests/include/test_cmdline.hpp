// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// The test driver's command line, laid out the way include/cmdline.hpp lays
// out the program's: entries come from one macro list, and def_args() is the
// only place that maps names to kinds and arities.

#ifndef TSUBAKI_TESTS_TEST_CMDLINE_HPP
#define TSUBAKI_TESTS_TEST_CMDLINE_HPP

#include "argparser.hpp"

#include <string>

namespace tsubakit
{
#define TESTCMDGROUP_LIST(X)                                                   \
    X(general)

#define TESTCMDENTRY_LIST(X)                                                   \
    X(suite)                                                                   \
    X(cxx)                                                                     \
    X(help)

namespace cmdline_group
{
#define TESTCMDGROUP_GEN(name) inline constexpr const char *name = #name;
TESTCMDGROUP_LIST(TESTCMDGROUP_GEN)
#undef TESTCMDGROUP_GEN
} // namespace cmdline_group

namespace cmdline_entry
{
#define TESTCMDENTRY_GEN(name) inline constexpr const char *name = #name;
TESTCMDENTRY_LIST(TESTCMDENTRY_GEN)
#undef TESTCMDENTRY_GEN
} // namespace cmdline_entry

// Options are declared before the positional: entries are evaluated in this
// order, so `--cxx g++ abi` must have its value taken before the positional
// can mistake it for the suite name.
inline argparser::ap_instance def_args()
{
    using namespace argparser;

    // clang-format off
    return ap_instance(
        {
            // No min_value_count: it is checked even when the option is
            // absent, which would make --cxx mandatory. A trailing --cxx is
            // caught by the caller instead.
            ap_entry(
                cmdline_entry::cxx,
                ap_type::option,
                {
                    {ap_defkey::group, cmdline_group::general},
                    {ap_defkey::explanations,"--cxx <compiler>"},
                    {ap_defkey::long_name,"cxx"},
                    {ap_defkey::max_value_count,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::help,
                ap_type::flag,
                {
                    {ap_defkey::group, cmdline_group::general},
                    {ap_defkey::explanations,"-h or --help"},
                    {ap_defkey::long_name,"help"},
                    {ap_defkey::short_name,"h"},
                    {ap_defkey::max_repetition,"1"},
                }
            ),
            ap_entry(
                cmdline_entry::suite,
                ap_type::positional,
                {
                    {ap_defkey::group, cmdline_group::general},
                    {ap_defkey::explanations,
                     "general, abi, differential or all"},
                    {ap_defkey::max_positional_count,"1"},
                }
            ),
        }
    );
    // clang-format on
}

inline std::string usage()
{
    return "usage: tsubaki-tests [general|abi|differential|all] "
           "[--cxx <compiler>]\n";
}
} // namespace tsubakit

#endif
