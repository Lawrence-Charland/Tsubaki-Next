// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "argparser.hpp"
#include "checksum_api.hpp"
#include "cmdline.hpp"
#include "core_functions.hpp"
#include "exit_codes.hpp"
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
    checksum_api resolved;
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
                es << "Error: cannot read the input file \"" << input << "\"."
                   << std::endl;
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
            resolved.set_algo(content.at(0));
            if (!resolved.ok())
            {
                es << "Error: invalid algorithm: \"" << content.at(0) << "\"."
                   << std::endl;
                return TSUBAKI_INVALID_OPERATION;
            }
            es << "Forced to use algorithm " << content.at(0) << "."
               << std::endl;
        }
        else if (!prefetchable)
        {
            es << "Error: cannot prefetch the \"Algorithm:\" header "
                  "from a stream.\nPlease use -u to specify the algorithm."
               << std::endl;
            return TSUBAKI_INVALID_OPERATION;
        }
        else
        {
            if (manifest_algo.empty())
            {
                es << "Error: no \"Algorithm:\" header in \"" << input << "\"."
                   << std::endl;
                return TSUBAKI_INVALID_OPERATION;
            }
            else if (manifest_algo.size() >= 2)
            {
                es << "Error: multiple \"Algorithm:\" headers in \"" << input
                   << "\"." << std::endl;
                return TSUBAKI_INVALID_OPERATION;
            }
            resolved.set_algo(manifest_algo.at(0));
            if (!resolved.ok())
            {
                es << "Error: unknown algorithm: \"" << manifest_algo.at(0)
                   << "\"." << std::endl;
                return TSUBAKI_INVALID_OPERATION;
            }
            if (!resolved.hashing())
            {
                es << "Error: a listing made with algorithm \"none\" has "
                      "no checksums to verify."
                   << std::endl;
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
            es << "Error: the output file must not be the input file."
               << std::endl;
            return TSUBAKI_INVALID_OPERATION;
        }
    }

    std::vector<std::string> sum_cmd = {std::string(cmdline.argv_zero())};
    sum_cmd.push_back(resolved.name());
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
    sum_cmd.push_back("--force-rescan");
    sum_cmd.push_back("--verify");

    const auto &manifest_args = manifest.at(arg_key);
    sum_cmd.insert(sum_cmd.end(), manifest_args.begin(), manifest_args.end());
    {
        auto &content = cmdline.entry(cmdline_entry::extra_args).content;
        sum_cmd.insert(sum_cmd.end(), content.begin(), content.end());
    }

    std::ostringstream append;
    for (auto &append_arg : manifest_args)
        append << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEYW)
               << arg_key + ':' << quote_if(append_arg) << std::endl;
    if (cmdline.entry(cmdline_entry::show_command).repetition)
    {
        ls << "Internal command: sum";
        for (std::size_t i = 1; i < sum_cmd.size(); ++i)
            ls << " " << quote_if(sum_cmd.at(i));
        ls << std::endl;
    }

    ap_instance sum_cmd_ap = def_args();
    sum_cmd_ap.pre_parse(sum_cmd);
    return sum_main(sum_cmd_ap, is, os, es, ls, true, append.str());
}
} // namespace tsubaki