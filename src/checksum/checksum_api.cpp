// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "checksum_api.hpp"
#include "ap_script.hpp"
#include "argparser.hpp"
#include "checksum.hpp"
#include "cmdline.hpp"
#include "dpframework.hpp"
#include "dpheader.hpp"
#include "exit_codes.hpp"
#include "logger.hpp"
#include "utilities.hpp"

#include <atomic>
#include <iostream>
#include <optional>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace tsubaki
{
bool checksum_api::ok() const
{
    return err == checksum_error::none;
}

checksum_error checksum_api::error() const
{
    return err;
}

bool checksum_api::hashing() const
{
    return algo != algorithm::none && algo != algorithm::error;
}

bool checksum_api::keyed() const
{
    if (algo == algorithm::dynamic)
        return pro.is_keyed;
    return is_keyed(algo);
}

const std::string &checksum_api::name() const
{
    return display_algo_name;
}

bool checksum_api::set_algo(const std::string &name)
{
    algo = str_to_alg(name);
    pro = dpf_instance::not_found;
    if (algo != algorithm::error)
    {
        display_algo_name = alg_to_str(algo);
        err = checksum_error::none;
        return true;
    }
    pro = dpf_instance::ins().find_provider(name);
    if (pro.error != provider_msg::success)
    {
        err = checksum_error::unknown_algorithm;
        display_algo_name.clear();
        return false;
    }
    algo = algorithm::dynamic;
    // algorithm::dynamic has no row in mapper; the provider names itself.
    display_algo_name = pro.name;
    err = checksum_error::none;
    return true;
}

bool checksum_api::set_key(std::string key_)
{
    if (!ok())
        return false;
    if (!keyed())
        return true;
    if (key_.empty())
    {
        err = checksum_error::missing_key;
        return false;
    }
    if (algo == algorithm::dynamic)
    {
        if (pro.check_key == nullptr ||
            !pro.check_key(key_.data(), key_.size()))
        {
            err = checksum_error::invalid_key;
            return false;
        }
    }
    else if (!check_key_validity(key_, algo))
    {
        err = checksum_error::invalid_key;
        return false;
    }
    key = std::move(key_);
    return true;
}

namespace
{
// Throw or print to logger.
void check_entry(const ap_entry &entry, ap_instance &cmdline)
{
#if defined(TSUBAKI_BETA)
    const std::string where_log =
        "Bad script in entry \'" + entry.name + "\':\n";
    const std::string where_throw = "In entry \'" + entry.name + "\': ";
    if (entry.group.size() > 1)
        logger::ins().write(log_level::warning,
                            where_log + "defining \'group\' has no effort.");
    if (!entry.consume)
        logger::ins().write(log_level::warning,
                            where_log +
                                "defining \'no_consume\' has no effort.");
    if (entry.type == ap_type::option && entry.valcnt_range.second < 0 &&
        !entry.no_variadic)
        logger::ins().write(log_level::warning,
                            where_log + "it consumes all following arguments "
                                        "until the next option.");
    else if (entry.type == ap_type::positional)
        logger::ins().write(
            log_level::warning,
            where_log + "defining a positional is strongly not recommended.");
    static auto internal_opt = cmdline.ls_options();
    for (auto &long_name : entry.long_names)
        if (internal_opt.find("--" + long_name) != internal_opt.end())
            throw std::invalid_argument(
                where_throw + "conflicting long name: --" + long_name);
    for (auto short_name : entry.short_names)
        if (internal_opt.find(std::string("-") + short_name) !=
            internal_opt.end())
            throw std::invalid_argument(
                where_throw + "conflicting short name: -" + short_name);
#endif
}
} // namespace

// Might throw!
std::optional<std::string>
checksum_api::check_args(argparser::ap_instance &cmdline, std::ostream &os)
{
    if (algo != algorithm::dynamic)
        return {};
    if (!pro.need_args) // need_args==true <=> arg_def!=nullptr
        return {};
    if (pro.arg_def == nullptr)
    {
        os << "Fatal: the provider needs more args but didn't define "
              "the ArgParser script."
           << '\n';
        _Exit(TSUBAKI_FATAL);
    }
    auto get_argdef = argparser::parse_script(std::string(pro.arg_def));
    std::vector<std::string> names;
    for (auto &entry : get_argdef)
    {
        entry.name += "@dynamic";
#if defined(TSUBAKI_BETA)
        check_entry(entry, cmdline);
        entry.group.clear(); // Discarding 'default' makes no sense
        entry.consume = true;
#endif
        entry.group.insert("#dynamic");
        names.push_back(entry.name);
    }
    for (auto &entry : get_argdef)
        cmdline.add_entry(entry);
    cmdline.reparse();
    std::vector<std::vector<const char *>> argv_storage;
    std::vector<tsubaki_pass_content> pass;
    argv_storage.reserve(get_argdef.size());
    pass.reserve(get_argdef.size());
    cmdline.evaluate("#dynamic");
    for (auto &name : names)
    {
        const auto &entry = cmdline.entry(name);
        auto &argv = argv_storage.emplace_back();
        argv.reserve(entry.content.size());
        for (auto &it : entry.content)
            argv.push_back(it.c_str());
        pass.emplace_back(tsubaki_pass_content{.contentc = argv.size(),
                                               .contentv = argv.data()});
    }
    // Check for the provider
    if (!cmdline.fine())
    {
        std::stringstream ss;
        error_prompt(ss, cmdline, true, false);
        return ss.str();
    }
    // entry.content holds the strings and stays alive until this returns.
    std::string check(pro.take_args(pass.data(), pass.size()));
    if (check.empty())
        return {};
    return check;
}

checksum_result checksum_api::calc(const std::filesystem::path &target,
                                   std::atomic<bool> *signal) const
{
    if (algo == algorithm::error)
        return std::make_error_code(std::errc::invalid_argument);
    if (algo != algorithm::dynamic)
    {
#if !defined(TSUBAKI_NOMAC) && !defined(TSUBAKI_NOSSL)
        if (keyed())
            return checksum_file_key(target, key, algo, signal);
#endif
        return checksum_file(target, algo, signal);
    }
    if (pro.implement == nullptr)
        return std::make_error_code(std::errc::operation_not_supported);
    auto result =
        pro.implement(from_fs_path(target).c_str(), key.c_str(), key.size());
    auto ec = std::make_error_code(static_cast<std::errc>(result.errcode));
    if (ec)
        return ec;
    return std::string(result.result);
}
} // namespace tsubaki
