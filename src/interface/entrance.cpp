// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "argparser.hpp"
#include "cmdline.hpp"
#include "core_functions.hpp"
#include "diagnoses.hpp"
#include "dpframework.hpp"
#include "exit_codes.hpp"
#include "logger.hpp"
#include "utilities.hpp"
#include <algorithm>
#if defined(TSUBAKI_BETA)
#include "easter.hpp"
#endif

#include <filesystem>
#include <iomanip>
#include <iostream>
#include <istream>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>
#if defined(_WIN32)
#include <conio.h>
#include <cstdio>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <fcntl.h>
#include <io.h>
#endif

namespace tsubaki
{
int tsubaki_entrance(const std::vector<std::string> &args, std::istream &is,
                     std::ostream &os, std::ostream &es, std::ostream &ls)
{
    if (&es != &std::cerr)
        logger::enabled = false;
#if defined(_WIN32)
    // The manifest is a byte contract: no CRLF translation on the streams.
    // Here rather than in main() so every entry point gets it.
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
#endif

    // Early argument check
    if (args.empty())
    {
        logger::ins().write(log_level::error, "argc is 0, refuses to run.");
        return TSUBAKI_FATAL;
    }
#if defined(_WIN32)
    if (args.size() == 1)
    {
        logger::ins().write(
            log_level::info,
            "This is a command-line program. If you started it by "
            "double-clicking, run it from Command Prompt or PowerShell "
            "instead.\nPress any key to exit.");
        _getch();
        return TSUBAKI_INVALID_OPERATION;
    }
#endif
    argparser::ap_instance cmdline = def_args();
    cmdline.pre_parse(args);
    cmdline.evaluate_entry(cmdline.entry_mutable(cmdline_entry::record_arg));
    cmdline.evaluate(cmdline_group::general);
    const std::string program =
        from_fs_path(to_fs_path(std::string(cmdline.argv_zero())).filename());

    dpf_instance::allow =
        !static_cast<bool>(cmdline.entry(cmdline_entry::no_dpf).repetition);
    auto &pro_paths_extra = cmdline.entry(cmdline_entry::provider).content;

    // Help, version and list args. Shouldn't check errors.
    if (cmdline.entry(cmdline_entry::help).repetition)
    {
        dpf_instantiate(es, pro_paths_extra);
        print_help(os, program);
        return TSUBAKI_SUCCESS;
    }
    if (cmdline.entry(cmdline_entry::version).repetition)
    {
        show_version(os);
        return TSUBAKI_SUCCESS;
    }
    if (cmdline.entry(cmdline_entry::list_alg).repetition)
    {
        dpf_instantiate(es, pro_paths_extra);
        list_algorithm(os);
        return TSUBAKI_SUCCESS;
    }
    if (cmdline.entry(cmdline_entry::comp).repetition)
    {
        dpf_instantiate(es, pro_paths_extra);
        print_completion(os);
        return TSUBAKI_SUCCESS;
    }

    // Check error
    if (!cmdline.fine())
    {
        error_prompt(es, cmdline, true);
        return TSUBAKI_INVALID_OPERATION;
    }

    // Assign to subcommands
    const std::string subcommand =
        cmdline.entry(cmdline_entry::subcmd).content.at(0);
    const auto &record = cmdline.entry(cmdline_entry::record_arg).content;
    if (subcommand == subcommands::sum)
    {
        dpf_instantiate(es, pro_paths_extra);
        std::ostringstream oss;
        for (auto &arg : record)
        {
            oss << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEY_WIDTH)
                << "Argument:" << arg << '\n';
        }
        const auto record_quote_off = [&]()
        {
            std::vector<std::string> result;
            for (auto &arg : record)
            {
                std::string tmp(arg);
                quote_off(tmp);
                result.push_back(tmp);
            }
            return result;
        }();
        if (std::find_if(record_quote_off.begin(), record_quote_off.end(),
                         [&](const std::string &arg)
                         {
                             return arg.find("-k") == 0 || arg == "--key" ||
                                    arg.find("--key=") == 0;
                         }) != record_quote_off.end())
            logger::ins().write(log_level::warning,
                                "Recording key is not recommended.");
        cmdline.add_token(record_quote_off);
        cmdline.reparse();
        return sum_main(cmdline, is, os, es, ls, false, oss.str());
    }
    else
    {
#define CHECK_RECORD                                                           \
    if (                                                                       \
        [&]()                                                                  \
        {                                                                      \
            if (!record.empty())                                               \
            {                                                                  \
                logger::ins().write(                                           \
                    log_level::error,                                          \
                    "-r or --record is only available in sum mode.");          \
                return false;                                                  \
            }                                                                  \
            return true;                                                       \
        }() == false)                                                          \
        return TSUBAKI_INVALID_OPERATION;

        if (subcommand == subcommands::verify)
        {
            CHECK_RECORD;
            dpf_instantiate(es, pro_paths_extra);
            return verify_main(cmdline, is, os, es, ls);
        }
        else if (subcommand == subcommands::cmp)
        {
            CHECK_RECORD;
            return cmp_main(cmdline, is, os, es, ls);
        }
        else if (subcommand == subcommands::algo)
        {
            CHECK_RECORD;
            dpf_instantiate(es, pro_paths_extra);
            return algo_info(cmdline, is, os, es, ls);
        }
        else if (subcommand == subcommands::__complete)
        {
            dpf_instantiate(es, pro_paths_extra);
            return f__complete_main(cmdline, is, os, es, ls);
        }
#if defined(TSUBAKI_BETA)
        else if (subcommand == subcommands::tsubaki)
        {
            CHECK_RECORD;
            os << easter_pick_sentence() << '\n';
            return TSUBAKI_SUCCESS;
        }
#endif
#undef CHECK_RECORD
        else
        {
#if defined(TSUBAKI_BETA)
            auto fixed_cmdline = args;
            fixed_cmdline.insert(fixed_cmdline.begin() + 1, "sum");
            return tsubaki_entrance(fixed_cmdline, is, os, es, ls);
#else
            logger::ins().write(log_level::error,
                                "Unknown subcommand \'" + subcommand + "\'.");
            logger::ins().write(log_level::info,
                                "Try \'" + program +
                                    " --help\' for more information.");
            return TSUBAKI_INVALID_OPERATION;
#endif
        }
    }
}
} // namespace tsubaki