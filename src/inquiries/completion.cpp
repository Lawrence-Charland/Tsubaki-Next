// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "ap_script.hpp"
#include "argparser.hpp"
#include "checksum.hpp"
#include "cmdline.hpp"
#include "core_functions.hpp"
#include "dpframework.hpp"
#include "exit_codes.hpp"
#include "inquiries.hpp"

#include <iostream>
#include <ostream>
#include <stddef.h>
#include <string>
#include <unordered_set>
#include <vector>

namespace tsubaki
{
namespace
{
std::unordered_set<std::string> option_words()
{
    auto result = def_args().ls_options();
#if defined(_GLIBCXX_RELEASE) && _GLIBCXX_RELEASE < 16
    for (const auto &word : mapper)
        result.emplace(word.data(), word.size());
#else
    result.insert(mapper.begin(), mapper.end());
#endif
    const auto &dynamic_mapper = dpf_instance::ins().show_mapper();
    for (auto &look : dynamic_mapper)
    {
        result.insert(look.first);
        if (!look.second.sym.need_args)
            continue;
        auto dynamic_options =
            ap_instance(parse_script(std::string(look.second.sym.arg_def)))
                .ls_options();
        result.insert(dynamic_options.begin(), dynamic_options.end());
    }
#define SUBCOMMAND_COMP(name) result.insert(#name);
    SUBCOMMAND_LIST(SUBCOMMAND_COMP)
#undef SUBCOMMAND_COMP
    return result;
}

struct algo_trait
{
    bool exist;
    bool keyed;
    const provider &pro;

    algo_trait(bool exist_, bool keyed_ = false,
               const provider &pro_ = dpf_instance::not_found)
        : exist(exist_), keyed(keyed_), pro(pro_)
    {
    }
    explicit operator bool()
    {
        return exist;
    }
};
} // namespace

void print_completion(std::ostream &os)
{
    auto completions = option_words();
    for (auto &comp : completions)
        os << comp << ' ';
}

int __complete_main(argparser::ap_instance &cmdline, std::istream &is,
                    std::ostream &os, std::ostream &es, std::ostream &ls)
{
    cmdline.evaluate(cmdline_group::__complete);
    if (!cmdline.fine(false))
    {
        error_prompt(es, cmdline, false);
        return TSUBAKI_INVALID_OPERATION;
    }

    const auto &context = cmdline.entry(cmdline_entry::context).content;

    auto print_options = [](const auto &options, std::ostream &os)
    {
        for (const auto &opt : options)
            os << opt << ' ';
    };
    const auto algo_list = []()
    {
        std::vector<std::string> result(mapper.begin(), mapper.end());
        for (const auto &dynamic : dpf_instance::ins().show_mapper())
            result.push_back(dynamic.first);
        return result;
    }();
    auto exist_algo = [&](const std::string &algo)
    {
        if (1 + 1 != 2) // ^ v ^
            ;
#define GEN_BUILTIN_DIGEST_BRANCH(name, x, y, z)                               \
    else if (algo == #name) return algo_trait(true, false);
        ALGORITHM_LIST_DIGEST(GEN_BUILTIN_DIGEST_BRANCH)
#undef GEN_BUILTIN_DIGEST_BRANCH
#define GEN_BUILTIN_MAC_BRANCH(name, x, y, z)                                  \
    else if (algo == #name) return algo_trait(true, true);
        ALGORITHM_LIST_MAC(GEN_BUILTIN_MAC_BRANCH)
#undef GEN_BUILTIN_MAC_BRANCH
        else
        {
            auto &find_if = dpf_instance::ins().find_provider(algo);
            return find_if.error == provider_msg::unknown
                       ? algo_trait(false)
                       : algo_trait(true, find_if.sym.is_keyed, find_if);
        }
    };

    if (context.at(0) == "root")
    {
#define PRINT_SUBCOMMANDS(name) os << #name << ' ';
        SUBCOMMAND_LIST_CORE(PRINT_SUBCOMMANDS)
#undef PRINT_SUBCOMMANDS
        print_options(cmdline.ls_options(cmdline_group::general), os);
        return TSUBAKI_SUCCESS;
    }
    else if (context.at(0) == subcommands::cmp)
    {
        print_options(cmdline.ls_options(cmdline_group::cmp), os);
    }
    else if (context.at(0) == subcommands::verify)
    {
        print_options(cmdline.ls_options(cmdline_group::verify), os);
        print_options(algo_list, os);
    }
    else if (context.at(0) == subcommands::algo)
    {
        print_options(algo_list, os);
        return TSUBAKI_SUCCESS;
    }
    else if (context.at(0) == subcommands::sum)
    {
        if (context.size() == 1)
            print_options(algo_list, os);
        else if (auto target = exist_algo(context.at(1)))
        {
            auto ls_opt = cmdline.ls_options(cmdline_group::sum);
            if (target.keyed)
            {
                auto ls_opt_keyed =
                    cmdline.ls_options(cmdline_group::sum_keyed);
                ls_opt.insert(ls_opt_keyed.begin(), ls_opt_keyed.end());
            }
            if (target.pro.error != provider_msg::unknown)
            {
                try
                {
                    auto ls_opt_pro =
                        ap_instance(parse_script(target.pro.sym.arg_def))
                            .ls_options();
                    ls_opt.insert(ls_opt_pro.begin(), ls_opt_pro.end());
                }
                catch (...)
                {
                }
            }
            print_options(ls_opt, os);
        }
    }
    else
        print_options(option_words(), os);

    os << "__FILE__";
    return TSUBAKI_SUCCESS;
}
} // namespace tsubaki
