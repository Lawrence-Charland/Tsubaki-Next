// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.
//
// Entry point for the black-box suites:
//
//   tsubaki-tests [general|abi|differential|all] [GoogleTest flags...]
//       runs the tests through GoogleTest; the suite word maps to a filter
//
// Exit status: 0 = everything passed, 1 = a failure, 2 = nothing could run.

#include "test_harness.hpp"

#include <gtest/gtest.h>

#include <iostream>
#include <string>
#include <vector>

namespace
{
struct suite_entry
{
    const char *name;
    const char *filter;
};

constexpr suite_entry suites[] = {
    {"general", "general_test.*:verify_test.*:manifest_test.*"},
    {"abi", "abi_test.*"},
    {"differential", "*differential_test*"},
};

std::string filter_for(const std::string &suite)
{
    if (suite == "all")
        return {};
    for (const auto &entry : suites)
        if (suite == entry.name)
            return entry.filter;
    return {};
}

bool known_suite(const std::string &suite)
{
    if (suite == "all")
        return true;
    for (const auto &entry : suites)
        if (suite == entry.name)
            return true;
    return false;
}
} // namespace

int main(int argc, char **argv)
{
    const std::vector<std::string> args = tsubakit::command_line(argc, argv);

    std::vector<std::string> gtest_args;
    if (!args.empty())
        gtest_args.push_back(args[0]);
    for (size_t i = 1; i < args.size(); ++i)
    {
        if (i == 1 && !args[i].empty() && args[i][0] != '-')
        {
            if (!known_suite(args[i]))
            {
                std::cerr << "unknown argument: " << args[i] << '\n';
                return 1;
            }
            const std::string filter = filter_for(args[i]);
            if (!filter.empty())
                gtest_args.push_back("--gtest_filter=" + filter);
            continue;
        }
        gtest_args.push_back(args[i]);
    }

    std::vector<char *> argv_ptrs;
    argv_ptrs.reserve(gtest_args.size());
    for (auto &arg : gtest_args)
        argv_ptrs.push_back(arg.data());
    int gtest_argc = static_cast<int>(argv_ptrs.size());
    ::testing::InitGoogleTest(&gtest_argc, argv_ptrs.data());
    const int result = RUN_ALL_TESTS();
    if (result == 0 && tsubakit::test_incomplete())
        return tsubakit::incomplete;
    return result;
}
