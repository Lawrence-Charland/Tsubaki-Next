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

#include "harness.hpp"
#include "test_cmdline.hpp"

#include "core_functions.hpp"

#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#if defined(_WIN32)
#include "utilities.hpp"
#endif

int run_general(const char *argv0);
int run_abi(const char *argv0, const std::string &compiler);
int run_differential(const char *argv0);

namespace
{
constexpr int incomplete = 2;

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
    return name == "general" || name == "abi" || name == "differential" ||
           name == "all";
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
    std::vector<std::string> args;
#if defined(_WIN32)
    for (int i = 0; i < argc; ++i)
        args.push_back(tsubaki::from_fs_path(std::filesystem::path(argv[i])));
#else
    args.assign(argv, argv + argc);
#endif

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

    argparser::ap_instance cmdline = tests::def_args();
    cmdline.pre_parse(args);
    cmdline.evaluate();

    if (cmdline.entry(tests::cmdline_entry::help).repetition)
    {
        std::cout << tests::usage();
        return 0;
    }
    if (!cmdline.fine(false))
    {
        report_errors(cmdline);
        return 1;
    }

    std::string suite = "all";
    if (const auto &value = cmdline.entry(tests::cmdline_entry::suite).content;
        !value.empty())
        suite = value.front();
    if (!known_suite(suite))
    {
        std::cerr << "unknown argument: " << suite << std::endl;
        return 1;
    }

    std::string compiler = default_compiler();
    if (const auto &value = cmdline.entry(tests::cmdline_entry::cxx).content;
        !value.empty())
        compiler = value.front();
    else if (std::find(args.begin() + 1, args.end(), "--cxx") != args.end())
    {
        std::cerr << "Error: --cxx needs a value" << std::endl;
        return 1;
    }

    const char *argv0 = args.empty() ? "tsubaki-tests" : args[0].c_str();
    int status = 0;
    std::vector<std::pair<const char *, int>> results;
    auto run_suite = [&](const char *name, int rc)
    {
        results.emplace_back(name, rc);
        if (rc == 1)
            status = 1;
        else if (rc == incomplete && status == 0)
            status = incomplete;
    };

    if (suite == "general" || suite == "all")
    {
        std::cout << "\n== general ==" << std::endl;
        run_suite("general", run_general(argv0));
    }
    if (suite == "abi" || suite == "all")
    {
        std::cout << "\n== abi ==" << std::endl;
        if (compiler.empty())
        {
            std::cerr << "no C++ compiler found; the ABI suite needs one. "
                         "Pass --cxx or set CXX=/path/to/c++."
                      << std::endl;
            run_suite("abi", incomplete);
        }
        else
        {
            run_suite("abi", run_abi(argv0, compiler));
        }
    }
    if (suite == "differential" || suite == "all")
    {
        std::cout << "\n== differential ==" << std::endl;
        run_suite("differential", run_differential(argv0));
    }

    if (suite == "all")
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
