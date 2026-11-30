// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "inquirements.hpp"
#include "ap_script.hpp"
#include "argparser.hpp"
#include "checksum.hpp"
#include "cmdline.hpp"
#include "dpframework.hpp"

#include <iostream>
#include <string>
#include <unordered_set>

namespace tsubaki
{
namespace
{
std::unordered_set<std::string> option_words()
{
    auto result = def_args().ls_options();
    // Must exist, or it is unexpected error.
    result.erase(result.find("--verify"));
    result.insert(mapper.begin(), mapper.end());
    auto dynamic_mapper = dpf_instance::ins().show_mapper();
    for (auto &look : dynamic_mapper)
    {
        result.insert(look.first);
        if (!look.second.need_args())
            continue;
        auto dynamic_options =
            ap_instance(parse_script(std::string(look.second.arg_def())))
                .ls_options();
        result.insert(dynamic_options.begin(), dynamic_options.end());
    }
#define SUBCOMMAND_COMP(name) result.insert(#name);
    SUBCOMMAND_LIST(SUBCOMMAND_COMP)
#undef SUBCOMMAND_COMP
    return result;
}
} // namespace

void print_completion(std::ostream &os)
{
    auto completions = option_words();
    for (auto &comp : completions)
        os << comp << ' ';
    os << std::endl;
}
} // namespace tsubaki
