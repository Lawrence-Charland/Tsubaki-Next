// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "ap_script.hpp"
#include "argparser.hpp"
#include "checksum.hpp"
#include "cmdline.hpp"
#include "core_functions.hpp"
#include "diagnoses.hpp"
#include "dpframework.hpp"
#include "exit_codes.hpp"

#include <algorithm>
#include <iostream>
#include <ostream>
#include <stddef.h>
#include <string>
#include <unordered_set>
#include <vector>

#define SHELL_FILE_PLACEHOLDER "__FILE__"

namespace tsubaki
{
namespace
{
std::unordered_set<std::string> options_global()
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

template <typename T> void print_options(const T &container, std::ostream &os)
{
    std::vector tmp(container.begin(), container.end());
    std::sort(tmp.begin(), tmp.end());
    for (auto &obj : tmp)
        os << obj << ' ';
}
} // namespace

// Not recommended for completion, just for showing the commands supported.
void print_completion(std::ostream &os)
{
    print_options(options_global(), os);
}

// Enhanced completions
int f__complete_main(argparser::ap_instance &cmdline, std::istream &is,
                     std::ostream &os, std::ostream &es, std::ostream &ls)
{
    cmdline.evaluate(cmdline_group::__complete);
    if (!cmdline.fine(false))
    {
        error_prompt(es, cmdline, false);
        return TSUBAKI_INVALID_OPERATION;
    }

    const auto context = [&]()
    {
        auto context_ = cmdline.entry(cmdline_entry::context).content;
        context_.insert(context_.begin(), "");
        return context_;
    }();
    ap_instance tmp_ins = def_args();
    tmp_ins.pre_parse(context);

    const auto subcommand = [&]() -> std::string
    {
        tmp_ins.evaluate(cmdline_group::general);
        auto &content = tmp_ins.entry(cmdline_entry::subcmd).content;
        if (content.empty())
            return "";
        else
            return content.at(0);
    }();
    const auto prev = [&cmdline]() -> std::string
    {
        const auto &content = cmdline.entry(cmdline_entry::prev).content;
        if (content.empty())
            return "";
        if (content.at(0).back() == '=')
            return content.at(0).substr(0, content.at(0).length() - 1);
        return content.at(0);
    }();

    const auto algo_list = []()
    {
        std::vector<std::string> result(mapper.begin(), mapper.end());
        for (const auto &dynamic : dpf_instance::ins().show_mapper())
            result.push_back(dynamic.first);
        return result;
    }();

    auto exist_algo = [&](const std::string &algo)
    {
        if (false)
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

    if (prev == "--provider") // To make the list clear
        os << SHELL_FILE_PLACEHOLDER;
    else if (prev == "-K" || prev == "--key-file")
        os << SHELL_FILE_PLACEHOLDER;
    else if (prev == "-o" || prev == "--output")
        os << SHELL_FILE_PLACEHOLDER;
    else if (prev == "-e" || prev == "--exclude")
        os << SHELL_FILE_PLACEHOLDER;
    else if (prev == "-l" || prev == "--list")
        os << SHELL_FILE_PLACEHOLDER;
    else if (prev == "-u" || prev == "--use-algo")
        print_options(algo_list, os);
    else if (prev == "-t" || prev == "--thread")
        ;
    else if (prev == "-r" || prev == "--record")
        ;
    else if (prev == "-k" || prev == "--key")
        ;
    else if (prev == "-a" || prev == "--algorithm")
        ;
    else if (prev == "-V" || prev == "--version")
        ;
    else if (prev == "-h" || prev == "--help")
        ;
    else if (prev == "-C" || prev == "--completions")
        ;
    else if (subcommand.empty())
    {
#define PRINT_SUBCOMMANDS(name) os << #name << ' ';
        SUBCOMMAND_LIST_CORE(PRINT_SUBCOMMANDS)
#undef PRINT_SUBCOMMANDS
        print_options(cmdline.ls_options(cmdline_group::general), os);
    }
    else if (subcommand == subcommands::cmp)
    {
        print_options(cmdline.ls_options(cmdline_group::cmp), os);
        os << SHELL_FILE_PLACEHOLDER;
    }
    else if (subcommand == subcommands::verify)
    {
        print_options(cmdline.ls_options(cmdline_group::verify), os);
        os << SHELL_FILE_PLACEHOLDER;
    }
    else if (subcommand == subcommands::algo)
        print_options(algo_list, os);
    else if (subcommand == subcommands::sum)
    {
        if (prev == subcommands::sum)
            print_options(algo_list, os);
        else if (auto target = exist_algo(
                     [&]() -> std::string
                     {
                         tmp_ins.evaluate(cmdline_group::sum);
                         auto &content =
                             tmp_ins.entry(cmdline_entry::algorithm).content;
                         if (content.empty())
                             return "";
                         else
                             return content.at(0);
                     }()))
        {
            auto ls_opt = cmdline.ls_options(cmdline_group::sum_overview);
            ls_opt.insert("--record");
            ls_opt.insert("-r");
            if (!target.keyed)
                for (auto &opt : cmdline.ls_options(cmdline_group::sum_keyed))
                    ls_opt.erase(opt);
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
            os << SHELL_FILE_PLACEHOLDER;
        }
    }
    else
        print_options(cmdline.ls_options(cmdline_group::general), os);

    return TSUBAKI_SUCCESS;
}
} // namespace tsubaki
