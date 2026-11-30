// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
//
// Entry point for the black-box suites. Two roles:
//
//   tsubaki-tests [general|abi|differential|all] [--cxx <path>]
//       runs the cases, printing one PASS/FAIL line each
//   tsubaki-tests --run <tsubaki arguments...>
//       the child every case spawns: calls the program's own entry point
//
// Exit status: 0 = everything passed, 1 = a failure, 2 = nothing could run.

#include "test_cmdline.hpp"

#include "core_functions.hpp"
#include "test_harness.hpp"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

// Only the ABI suite needs the compiler; the other two ignore it.
int run_general(const char *argv0, const std::string &compiler);
int run_abi(const char *argv0, const std::string &compiler);
int run_differential(const char *argv0, const std::string &compiler);

namespace
{
struct suite_entry
{
    const char *name;
    int (*run)(const char *argv0, const std::string &compiler);
};

constexpr suite_entry suites[] = {
    {"general", run_general},
    {"abi", run_abi},
    {"differential", run_differential},
};

// The compiler that built this binary: the fixture modules are loaded into
// this process, so nothing else is known to match its ABI.
std::string default_compiler()
{
#if defined(TSUBAKI_TEST_CXX)
    return TSUBAKI_TEST_CXX;
#else
    return {};
#endif
}

bool known_suite(const std::string &name)
{
    if (name == "all")
        return true;
    for (const auto &entry : suites)
        if (name == entry.name)
            return true;
    return false;
}

// Same shape as error_prompt() in include/cmdline.hpp: a redundant token has
// no entry behind it, so it is reported as it stands.
void report_errors(argparser::ap_instance &cmdline)
{
    for (const auto &[name, result] : cmdline.errors())
    {
        if (result == argparser::ap_result::invalid_arguments)
            std::cerr << "Error: invalid argument: " << name << std::endl;
        else
            std::cerr << "Error: " << argparser::describe(result) << ": "
                      << cmdline.entry(name).explanations.front()
                      << std::endl;
    }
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
    // untouched, so it is split off before the driver parses anything.
    if (args.size() >= 2 && args[1] == "--run")
    {
        std::vector<std::string> program_args{"tsubaki"};
        program_args.insert(program_args.end(), args.begin() + 2, args.end());
        return tsubaki::tsubaki_entrance(program_args, std::cin, std::cout,
                                         std::cerr, std::clog);
    }

    argparser::ap_instance cmdline = tsubakit::def_args();
    cmdline.pre_parse(args);
    cmdline.evaluate();

    if (cmdline.entry(tsubakit::cmdline_entry::help).repetition)
    {
        std::cout << tsubakit::usage();
        return 0;
    }
    if (!cmdline.fine(false))
    {
        report_errors(cmdline);
        return 1;
    }

    std::string suite = "all";
    if (const auto &value =
            cmdline.entry(tsubakit::cmdline_entry::suite).content;
        !value.empty())
        suite = value.front();
    if (!known_suite(suite))
    {
        std::cerr << "unknown argument: " << suite << std::endl;
        return 1;
    }

    std::string compiler = default_compiler();
    if (const auto &value = cmdline.entry(tsubakit::cmdline_entry::cxx).content;
        !value.empty())
        compiler = value.front();
    else if (std::find(args.begin() + 1, args.end(), "--cxx") != args.end())
    {
        std::cerr << "Error: --cxx needs a value" << std::endl;
        return 1;
    }

    const char *argv0 = args.empty() ? "tsubaki-tests" : args[0].c_str();
    const bool everything = suite == "all";
    int status = 0;
    std::vector<std::pair<const char *, int>> results;
    for (const auto &entry : suites)
    {
        if (!everything && suite != entry.name)
            continue;
        std::cout << "\n== " << entry.name << " ==" << std::endl;
        const int rc = entry.run(argv0, compiler);
        results.emplace_back(entry.name, rc);
        if (rc == 1)
            status = 1;
        else if (rc == tsubakit::incomplete && status == 0)
            status = tsubakit::incomplete;
    }

    if (everything)
    {
        std::cout << "\n--------------------------------" << std::endl;
        for (const auto &[name, rc] : results)
        {
            const char *verdict = rc == 0   ? "pass"
                                  : rc == 1 ? "fail"
                                            : "incomplete";
            std::cout << std::left << std::setw(16) << name << std::setw(11)
                      << verdict << std::endl;
        }
    }
    return status;
}
