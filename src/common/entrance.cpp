// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "argparser.hpp"
#include "cmdline.hpp"
#include "core_functions.hpp"
#include "dpframework.hpp"
#include "exit_codes.hpp"
#include "inquirements.hpp"
#include "utilities.hpp"

#include <exception>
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

int tsubaki::tsubaki_entrance(const std::vector<std::string> &args,
                              std::istream &is, std::ostream &os,
                              std::ostream &es, std::ostream &ls)
{
    using namespace tsubaki;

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
        es << "Error: argc is 0, refuses to run." << std::endl;
        return TSUBAKI_FATAL;
    }
#if defined(_WIN32)
    if (args.size() == 1)
    {
        es << "This is a command-line program. If you started it by "
              "double-clicking, run it from Command Prompt or PowerShell "
              "instead.\nPress any key to exit.\n";
        _getch();
        return TSUBAKI_INVALID_OPERATION;
    }
#endif
    argparser::ap_instance cmdline = def_args();
    cmdline.pre_parse(args);
    cmdline.evaluate(cmdline_group::general);
    const std::string program =
        from_fs_path(to_fs_path(std::string(cmdline.argv_zero())).filename());

    dpf_instance::allow =
        !static_cast<bool>(cmdline.entry(cmdline_entry::no_dpf).repetition);
    try
    {
        auto dpf_errors = dpf_instance::ins().show_errors();
        if (!dpf_errors.empty())
            for (auto error : dpf_errors)
                es << "DPF Error: " << error << std::endl;
    }
    catch (const std::exception &e)
    {
        es << "DPF Error: what(): " << e.what() << std::endl;
        dpf_instance::allow = false;
    }

    // Help, version and list args. Shouldn't check errors.
    if (cmdline.entry(cmdline_entry::help).repetition)
    {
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
        list_algorithm(os);
        return TSUBAKI_SUCCESS;
    }
    if (cmdline.entry(cmdline_entry::comp).repetition)
    {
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
        std::ostringstream oss;
        for (auto &arg : record)
        {
            oss << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEYW)
                << "Argument:" << arg << std::endl;
        }
        auto record_quote_off = [&]()
        {
            std::vector<std::string> result;
            for (auto &arg : record)
            {
                std::string tmp(arg);
                quote_off(tmp);
                result.push_back(tmp);
            }
            return result;
        };
        cmdline.add_token(record_quote_off());
        cmdline.reparse();
        return sum_main(cmdline, is, os, es, ls, false, oss.str());
    }
    else
    {
        if (!record.empty())
        {
            es << "Error: -r or --record is only available in sum mode."
               << std::endl;
            return TSUBAKI_INVALID_OPERATION;
        }
        if (subcommand == subcommands::verify)
            return verify_main(cmdline, is, os, es, ls);
        else if (subcommand == subcommands::cmp)
            return cmp_main(cmdline, is, os, es, ls);
        else if (subcommand == subcommands::algo)
            return algo_info(cmdline, is, os, es, ls);
        else
        {
            es << "Error: unknown subcommand \"" << subcommand << "\""
               << std::endl;
            es << "Try '" << program << " --help' for more information."
               << std::endl;
            return TSUBAKI_INVALID_OPERATION;
        }
    }
}