// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.
//
// Entry point for the black-box suites. Two roles:
//
//   tsubaki-tests [general|abi|differential|all] [GoogleTest flags...]
//       runs the tests through GoogleTest; the suite word maps to a filter
//   tsubaki-tests --run <tsubaki arguments...>
//       the child every case spawns: calls the program's own entry point
//
// Exit status: 0 = everything passed, 1 = a failure, 2 = nothing could run.

#include "core_functions.hpp"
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

#if defined(_WIN32)
int wmain(int argc, wchar_t **argv)
#else
int main(int argc, char **argv)
#endif
{
    const std::vector<std::string> args = tsubakit::command_line(argc, argv);

    // `--run` is the boundary between the two roles: everything after it is
    // the program's own command line and has to reach tsubaki_entrance()
    // untouched, so it is split off before GoogleTest sees anything.
    if (args.size() >= 2 && args[1] == "--run")
    {
        std::vector<std::string> program_args{args[0] + " --run"};
        program_args.insert(program_args.end(), args.begin() + 2, args.end());
        return tsubaki::tsubaki_entrance(program_args, std::cin, std::cout,
                                         std::cerr, std::clog);
    }

    tsubakit::set_program(args.empty() ? "" : args[0].c_str());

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
