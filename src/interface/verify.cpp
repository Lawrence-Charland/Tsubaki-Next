// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "argparser.hpp"
#include "cmdline.hpp"
#include "core_functions.hpp"
#include "exit_codes.hpp"
#include "logger.hpp"
#include "utilities.hpp"

#include <cstddef>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace tsubaki
{
int verify_main(argparser::ap_instance &cmdline, std::istream &is,
                std::ostream &os, std::ostream &es, std::ostream &ls)
{
    using namespace std::filesystem;

    cmdline.evaluate(cmdline_group::verify);
    if (!cmdline.fine(false))
    {
        error_prompt(es, cmdline, false);
        return TSUBAKI_INVALID_OPERATION;
    }

    std::string input = cmdline.entry(cmdline_entry::to_verify).content.at(0);
    std::string output;
    std::string resolved;
    const std::string alg_key = "Algorithm";
    const std::string arg_key = "Argument";
    std::unordered_map<std::string, std::vector<std::string>> manifest{
        {alg_key, {}}, {arg_key, {}}};

    {
        std::error_code ec;
        bool prefetchable = false;
        if (input != "-")
        {
            const auto in_path = to_fs_path(input);
            if (!exists(in_path, ec) || is_directory(in_path, ec))
            {
                logger::ins().write(log_level::error,
                                    "Cannot read the input file \'" + input +
                                        "\'.");
                return TSUBAKI_FILE_READ_FAILED;
            }
            // A stream can be read only once.
            prefetchable = is_regular_file(in_path, ec);
            if (prefetchable)
                get_comment_values(in_path, manifest);
        }
        auto &manifest_algo = manifest.at(alg_key);
        auto &content = cmdline.entry(cmdline_entry::use_algo).content;
        if (!content.empty())
        {
            resolved = content.at(0);
            logger::ins().write(log_level::info, "Forced to use algorithm \'" +
                                                     content.at(0) + "\'.");
        }
        else if (!prefetchable)
        {
            logger::ins().write(
                log_level::error,
                "Cannot prefetch the \'Algorithm:\' header from a "
                "stream.\nPlease use -u to specify the algorithm.");
            return TSUBAKI_INVALID_OPERATION;
        }
        else
        {
            if (manifest_algo.empty())
            {
                logger::ins().write(log_level::error,
                                    "No \'Algorithm:\' header in \'" + input +
                                        "\'.");
                return TSUBAKI_INVALID_OPERATION;
            }
            else if (manifest_algo.size() >= 2 &&
                     [&manifest_algo]()
                     {
                         for (int i = 0;
                              i < static_cast<int>(manifest_algo.size()) - 1;
                              ++i)
                             if (manifest_algo.at(i) != manifest_algo.at(i + 1))
                                 return true;
                         return false;
                     }())
            {
                logger::ins().write(log_level::error,
                                    "Conflicted \'Algorithm:\' headers in \'" +
                                        input + "\'.");
                return TSUBAKI_INVALID_OPERATION;
            }
            resolved = manifest_algo.at(0);
            if (resolved == alg_to_str(algorithm::none))
            {
                logger::ins().write(
                    log_level::error,
                    "A listing made with algorithm \'none\' has no checksums "
                    "to verify.");
                return TSUBAKI_INVALID_OPERATION;
            }
        }
    }
    {
        auto &content = cmdline.entry(cmdline_entry::output).content;
        if (content.empty() || content.at(0) == "-")
            output = "-";
        else
            output = content.at(0);
    }
    if (output != "-")
    {
        std::error_code ec;
        if (equivalent(to_fs_path(input), to_fs_path(output), ec))
        {
            logger::ins().write(log_level::error,
                                "The output file must not be the input file.");
            return TSUBAKI_INVALID_OPERATION;
        }
    }

    std::vector<std::string> sum_cmd = {std::string(cmdline.argv_zero())};
    sum_cmd.push_back(resolved);
    sum_cmd.push_back("-l");
    sum_cmd.push_back(input);
    {
        auto &content = cmdline.entry(cmdline_entry::threads).content;
        if (!content.empty())
        {
            sum_cmd.push_back("-t");
            sum_cmd.insert(sum_cmd.end(), content.begin(), content.end());
        }
    }
    {
        auto &content = cmdline.entry(cmdline_entry::key).content;
        if (!content.empty())
        {
            sum_cmd.push_back("-k");
            sum_cmd.insert(sum_cmd.end(), content.begin(), content.end());
        }
    }
    {
        auto &content = cmdline.entry(cmdline_entry::key_file).content;
        if (!content.empty())
        {
            sum_cmd.push_back("-K");
            sum_cmd.insert(sum_cmd.end(), content.begin(), content.end());
        }
    }
    if (output != "-")
    {
        sum_cmd.push_back("-o");
        sum_cmd.push_back(output);
    }
    if (cmdline.entry(cmdline_entry::verbose).repetition)
        sum_cmd.push_back("-v");
    if (cmdline.entry(cmdline_entry::text).repetition)
        sum_cmd.push_back("--text");
#if defined(TSUBAKI_BETA)
    if (auto prescan_entry = cmdline.entry(cmdline_entry::prescan);
        prescan_entry.repetition)
        sum_cmd.push_back("--" + prescan_entry.content.at(0));
#endif
    sum_cmd.push_back("--force-rescan");

    const auto &manifest_args = manifest.at(arg_key);
    sum_cmd.insert(sum_cmd.end(), manifest_args.begin(), manifest_args.end());
    {
        auto &content = cmdline.entry(cmdline_entry::extra_args).content;
        sum_cmd.insert(sum_cmd.end(), content.begin(), content.end());
    }

    std::ostringstream append;
    for (auto &append_arg : manifest_args)
        append << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEY_WIDTH)
               << arg_key + ':' << quote_if(append_arg) << '\n';
    if (cmdline.entry(cmdline_entry::show_command).repetition)
    {
        ls << "Internal command: sum";
        for (size_t i = 1; i < sum_cmd.size(); ++i)
            ls << " " << quote_if(sum_cmd.at(i));
        ls << '\n';
    }

    ap_instance sum_cmd_ap = def_args();
    sum_cmd_ap.pre_parse(sum_cmd);
    return sum_main(sum_cmd_ap, is, os, es, ls, true, append.str());
}
} // namespace tsubaki