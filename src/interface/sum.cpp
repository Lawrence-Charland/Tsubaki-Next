// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "argparser.hpp"
#include "checksum_api.hpp"
#include "cmdline.hpp"
#include "core_functions.hpp"
#include "exit_codes.hpp"
#include "logger.hpp"
#include "taskstreams.hpp"
#include "utilities.hpp"
#include "worker.hpp"

#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <istream>
#include <memory>
#include <queue>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace tsubaki
{
int sum_main(argparser::ap_instance &cmdline, std::istream &is,
             std::ostream &os, std::ostream &es, std::ostream &ls,
             bool verify_mode, const std::string &append)
{
    using namespace std::filesystem;

    cmdline.evaluate(cmdline_group::sum_keyed);
    cmdline.evaluate(cmdline_group::sum);

    const std::string program =
        from_fs_path(to_fs_path(std::string(cmdline.argv_zero())).filename());

    // Check errors (early stage)
    if (!cmdline.fine())
    {
        error_prompt(es, cmdline, true);
        return TSUBAKI_INVALID_OPERATION;
    }

    basic_taskstream::trust = verify_mode;

    // Basic values
    fanin_taskstream tasks;
    checksum_api api;
    unsigned threads = 0;
    std::queue<path> files;
    std::vector<std::unique_ptr<std::ifstream>> lists;
    std::vector<path> excludes;
    bool follow_symlinks = static_cast<bool>(
             cmdline.entry(cmdline_entry::follow_symlinks).repetition),
         force_rescan = static_cast<bool>(
             cmdline.entry(cmdline_entry::force_rescan).repetition),
         verbose = static_cast<bool>(
             cmdline.entry(cmdline_entry::verbose).repetition),
         key_from_stdin = false;
    std::ostream *out;
    std::ofstream fout;

    // Check and store arguments
    {
        // Decide the algorithm
        {
            auto &content = cmdline.entry(cmdline_entry::algorithm).content;
            if (!api.set_algo(content.at(0)))
            {
                logger::ins().write(log_level::error, "Unknown algorithm: \'" +
                                                          content.at(0) +
                                                          "\'.");
                return TSUBAKI_INVALID_OPERATION;
            }
            try
            {
                auto chk_args = api.check_args(cmdline, es);
                if (chk_args)
                {
                    if (!chk_args->empty())
                    {
                        auto message = chk_args.value();
                        if (message.back() != '.')
                            message.push_back('.');
                        logger::ins().write(log_level::error, message);
                    }
                    logger::ins().write(
                        log_level::info,
                        "The argument requirement belongs to \'" + api.name() +
                            "\'. You can try \'" + program + " algo " +
                            api.name() + "\'.");
                    return TSUBAKI_INVALID_OPERATION;
                }
            }
            catch (const std::exception &e)
            {
                logger::ins().write(log_level::error,
                                    "Failed to check the arguments required by "
                                    "the dynamic provider:\nwhat(): " +
                                        std::string(e.what()));
                return TSUBAKI_FATAL;
            }
        }
        // Decide the key
        {
            auto &key_cont = cmdline.entry(cmdline_entry::key).content;
            auto &key_file_cont =
                cmdline.entry(cmdline_entry::key_file).content;
            if (!key_cont.empty() && !key_file_cont.empty())
            {
                logger::ins().write(
                    log_level::error,
                    "Specifying key and key file at the same time is not "
                    "allowed.");
                return TSUBAKI_INVALID_OPERATION;
            }
            if (!api.keyed())
            {
                if (!key_cont.empty() || !key_file_cont.empty() ||
                    cmdline.entry(cmdline_entry::text).repetition)
                {
                    logger::ins().write(log_level::warning,
                                        "\'" + api.name() +
                                            "\' doesn't need key.");
                }
            }
            else
            {
                std::string key;
                if (!key_cont.empty())
                    key = key_cont.at(0);
                else if (!key_file_cont.empty())
                {
                    const bool from_stdin = key_file_cont.at(0) == "-";
                    key_from_stdin = from_stdin;
                    std::ifstream ifs_key_file;
                    std::istream *is_key = &is;
                    if (!from_stdin)
                    {
                        ifs_key_file.open(key_file_cont.at(0),
                                          std::ios::binary);
                        is_key = &ifs_key_file;
                    }
                    auto key_read = get_file_content(
                        *is_key,
                        static_cast<bool>(
                            cmdline.entry(cmdline_entry::text).repetition));
                    if (!key_read)
                    {
                        logger::ins().write(
                            log_level::error,
                            "Cannot read a key from " +
                                (from_stdin
                                     ? std::string("stdin")
                                     : "\'" + key_file_cont.at(0) + "\'") +
                                ".");
                        return TSUBAKI_FILE_READ_FAILED;
                    }
                    key = key_read.value();
                }
                if (!api.set_key(std::move(key)))
                {
                    if (api.error() == checksum_error::missing_key)
                        logger::ins().write(log_level::error,
                                            "\'" + api.name() +
                                                "\' needs a key.");
                    else
                        logger::ins().write(
                            log_level::error,
                            "The key is not valid for algorithm \'" +
                                api.name() + "\'.");
                    return TSUBAKI_INVALID_OPERATION;
                }
            }
        }
        // Decide the thread count
        {
            int thds;
            auto &content = cmdline.entry(cmdline_entry::threads).content;
            if (!content.empty())
            {
                try
                {
                    thds = std::stoi(content.at(0));
                }
                catch (const std::exception &e)
                {
                    logger::ins().write(log_level::error,
                                        "\'" + content.at(0) +
                                            "\' is not a valid integer.");
                    return TSUBAKI_INVALID_OPERATION;
                }
                if (thds <= 0)
                {
                    logger::ins().write(
                        log_level::error,
                        "Thread count must be greater than zero.");
                    return TSUBAKI_INVALID_OPERATION;
                }
                threads = static_cast<unsigned>(thds);
            }
            else
            {
                thds = std::thread::hardware_concurrency();
                if (thds == 0)
                {
                    logger::ins().write(
                        log_level::warning,
                        "std::thread::hardware_concurrency() returned 0; "
                        "falling back to a single worker thread.");
                    threads = 1;
                }
                else
                    threads = thds;
            }
#if defined(TSUBAKI_BETA)
            const auto thd_limit = std::min<unsigned>(
                2048, std::max<unsigned>(
                          64, 8 * std::thread::hardware_concurrency()));
            if (threads > thd_limit)
            {
                logger::ins().write(
                    log_level::error,
                    "The number of worker thread must not exceed " +
                        std::to_string(thd_limit) + ".");
                return TSUBAKI_INVALID_OPERATION;
            }
#endif
        }
        // Decide where to output
        {
            auto &content = cmdline.entry(cmdline_entry::output).content;
            if (content.empty() || content.at(0) == "-")
            {
                out = &os;
#if defined(_WIN32)
                if (cmdline.entry(cmdline_entry::crlf).repetition)
                    logger::ins().write(
                        log_level::warning,
                        "--crlf has no effect when the output is stdout.");
#endif
            }
            else
            {
#if defined(_WIN32)
                if (cmdline.entry(cmdline_entry::crlf).repetition)
                    fout.open(content.at(0));
                else
#endif
                    fout.open(content.at(0), std::ios::binary);
                if (!fout.good())
                {
                    logger::ins().write(log_level::error,
                                        "Cannot open \'" + content.at(0) +
                                            "\' for writing.");
                    return TSUBAKI_FILE_WRITE_FAILED;
                }
                out = &fout;
            }
        }
        // Parse the greedy arguments
        cmdline.evaluate(cmdline_group::sum_greedy);
        if (!cmdline.fine(false))
        {
            error_prompt(es, cmdline, false);
            return TSUBAKI_INVALID_OPERATION;
        }
        // Store the excludes
        for (auto &it : cmdline.entry(cmdline_entry::excludes).content)
            excludes.emplace_back(it);
        // Parse the files ( - stands for stdin )
        for (auto &it : cmdline.entry(cmdline_entry::files).content)
        {
            if (it == "-")
            {
                // stdin is already the key source; naming it again is invalid.
                if (key_from_stdin)
                {
                    logger::ins().write(log_level::error,
                                        "stdin was used for the key.");
                    return TSUBAKI_INVALID_OPERATION;
                }
                // Add a listscanner reads stdin ( safe to multiply add )
                tasks.add_task(std::make_unique<listscanner>("stdin", is, *out,
                                                             force_rescan));
            }
            else
            {
                std::error_code ec;
                path target(it);
                if (is_directory(target, ec)) // Add a dirscanner
                    tasks.add_task(std::make_unique<dirscanner>(
                        target, excludes, follow_symlinks));
                else if (ec)
                {
                    tasks.report_error_lockbased(
                        error_entry(std::make_error_code(
                                        std::errc::no_such_file_or_directory),
                                    "accessing \'" + it + "\'"));
                    logger::ins().write(log_level::error,
                                        "Cannot access \'" + it + "\'.");
                }
                else
                    files.push(target); // Add single files
            }
        }
        tasks.add_task(std::make_unique<cached_taskstream>(files));
        // Get and check the textual file lists
        for (auto &it : cmdline.entry(cmdline_entry::lists).content)
        {
            if (it == "-") // "-l -" is also acceptable
            {
                // stdin is already the key source; naming it again is invalid.
                if (key_from_stdin)
                {
                    logger::ins().write(log_level::error,
                                        "stdin was used for the key.");
                    return TSUBAKI_INVALID_OPERATION;
                }
                // Add a listscanner reads stdin ( safe to multiply add )
                tasks.add_task(std::make_unique<listscanner>("stdin", is, *out,
                                                             force_rescan));
            }
            else if (std::error_code ec; is_directory(to_fs_path(it), ec))
            {
                tasks.report_error_lockbased(
                    error_entry(std::make_error_code(std::errc::is_a_directory),
                                "opening \'" + it + "\' as a file list"));
                logger::ins().write(log_level::error,
                                    "\'" + it + "\' is a directory.");
            }
            else if (ec)
            {
                tasks.report_error_lockbased(error_entry(
                    std::make_error_code(std::errc::no_such_file_or_directory),
                    "opening \'" + it + "\' as a file list"));
                logger::ins().write(log_level::error,
                                    "\'" + it + "\' does not exist.");
            }
            else
            {
                lists.emplace_back(std::make_unique<std::ifstream>(it));
                if (!lists.back()->good())
                {
                    tasks.report_error_lockbased(error_entry(
                        std::make_error_code(std::errc::permission_denied),
                        "opening file list \'" + it + "\'"));
                    logger::ins().write(log_level::error,
                                        "failed to read \'" + it +
                                            "\' as a file list.");
                }
                else // Add a listscanner reads ifstream
                    tasks.add_task(std::make_unique<listscanner>(
                        it, *lists.back(), *out, force_rescan));
            }
        }
    }

    // Prescan and test
#if defined(TSUBAKI_BETA)
    if (auto prescan_entry = cmdline.entry(cmdline_entry::prescan);
        prescan_entry.repetition)
    {
        logger::ins().write(log_level::info, "Pre-scanning...");
        std::queue<task_token> cache;

        bool prev_trust = basic_taskstream::trust;
        if (prescan_entry.content.at(0) == "test")
            basic_taskstream::trust = false;
        while (auto target = tasks.pop())
            cache.push(std::move(target.value()));
        basic_taskstream::trust = prev_trust;

        logger::ins().write(log_level::info,
                            std::to_string(cache.size()) + " files in total.");
        if (!prescan_entry.content.empty() &&
            prescan_entry.content.at(0) == "test")
        {
            logger::ins().write(
                log_level::info,
                "Calculation will not be started for argument: --test.");
            // Will lost all the error entries, which doesn't make sense.
            if (!tasks.take_errors().empty())
            {
                logger::ins().write(log_level::warning,
                                    "Several errors detected.");
                return TSUBAKI_HASH_ERROR;
            }
            return TSUBAKI_SUCCESS;
        }
        tasks.add_task(std::make_unique<token_pool>(std::move(cache)));
    }
    logger::ins().write(log_level::info, "Calculating...");
#endif

    // Run work
    work_result result =
        work_manager(tasks, *out, ls, api, verify_mode, verbose, true)
            .run(threads);
    *out << "#\n";
    result.print(*out, true);
    if (out != &os)
        result.print(ls, false);

    // Append
    *out << append << std::flush;

    // Return
    if (out->fail())
    {
        logger::ins().write(log_level::error,
                            "Failed to write output; it may be incomplete.");
        return TSUBAKI_FILE_WRITE_FAILED;
    }
    if (result.interrupted)
        return TSUBAKI_INTERRUPTED;
    if (!result.errors.empty())
        return TSUBAKI_HASH_ERROR;
    if (verify_mode && (!result.changed.empty() || !result.unsure.empty()))
        return TSUBAKI_VERIFY;
    return TSUBAKI_SUCCESS;
}
} // namespace tsubaki