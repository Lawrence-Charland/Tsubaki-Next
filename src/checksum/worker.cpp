// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "worker.hpp"
#include "basic_taskstream.hpp"
#include "checksum.hpp"
#include "checksum_api.hpp"
#include "exit_codes.hpp"
#include "utilities.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif
#include <vector>

namespace tsubaki
{
void work_result::print(std::ostream &os, bool in_details)
{
    os << "# ---------- Summary ----------\n";
    os << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEY_WIDTH)
       << "Algorithm:" << algorithm_name << '\n';
    os << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEY_WIDTH)
       << "Processed:" << success + failed << '\n';
    os << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEY_WIDTH)
       << "Hashed:" << success << '\n';
    os << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEY_WIDTH)
       << "Failed:" << failed << '\n';
    os << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEY_WIDTH)
       << "Not hashed:" << unprocessed << '\n';
    os << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEY_WIDTH)
       << "Duration:" << std::chrono::duration<double>(duration).count()
       << " seconds" << '\n';
    if (verify)
    {
        os << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEY_WIDTH)
           << "Changed:" << changed.size() << '\n';
        if (in_details)
        {
            if (!changed.empty())
            {
                os << "#\n# Changed files:" << '\n';
                for (auto &files : changed)
                    os << "# " << shown_name(from_fs_path(files.p)) << '\n';
                os << "#\n";
            }
        }
        os << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEY_WIDTH)
           << "Unsure:" << unsure.size() << '\n';
        if (in_details)
        {
            if (!unsure.empty())
            {
                os << "#\n# Unsure files:" << '\n';
                for (auto &files : unsure)
                    os << "# " << shown_name(from_fs_path(files.p)) << '\n';
                os << "#\n";
            }
        }
    }
    os << "# " << std::left << std::setw(TSUBAKI_COMMENT_KEY_WIDTH)
       << "Errors:" << errors.size() << '\n';
    if (interrupted)
        os << "#\n# Warning: The process was interrupted halfway through."
           << '\n';
    if (!in_details || errors.empty())
        return;
    os << "#\n# Error messages:" << '\n';
    for (auto &it : errors)
        os << "# " << it << '\n';
}

namespace
{
std::atomic<bool> *volatile g_interrupt = nullptr;

std::atomic<unsigned> volatile int_count = 0;

// write_line() takes the digest as a string; the literal is a C string.
const std::string none_sum(none_checksum);

const constexpr char *term_msg = "\n\033[0mTerminated after Ctrl+C was pressed "
                                 "5 times. The manifest might be incomplete.\n";

// is_checksum() accepts uppercase input, so a listing written by another tool
// must not look changed merely because its hex digits are uppercase.
bool same_digest(const std::string &lhs, const std::string &rhs)
{
    return lhs.size() == rhs.size() &&
           std::equal(lhs.begin(), lhs.end(), rhs.begin(),
                      [](char l, char r)
                      {
                          return std::tolower(static_cast<unsigned char>(l)) ==
                                 std::tolower(static_cast<unsigned char>(r));
                      });
}

void on_interrupt(int)
{
    int_count++;
    if (g_interrupt)
        g_interrupt->store(true, std::memory_order_relaxed);
    if (int_count == 5)
    {
#if defined(_WIN32)
        _write(2, term_msg, strlen(term_msg));
#else
        ::write(2, term_msg, strlen(term_msg));
#endif
        _Exit(TSUBAKI_TERMINATED);
    }
}
} // namespace

void work_manager::worker(bool verify, bool rend)
{
    std::optional<task_token> target;
    std::vector<task_token> changed_;
    std::vector<task_token> unsure_;
    while ((target = tasks.pop(), target))
    {
        if (interrupted.load(std::memory_order_relaxed))
        {
            {
                tsubaki::osyncstream out(os);
                write_line(none_sum, target->p, out);
            }
            unprocessed.fetch_add(1, std::memory_order_relaxed);
            if (verify)
                unsure_.push_back(target.value());
            continue;
        }

        if (rend)
        {
            std::lock_guard<std::mutex> lg(mutex_);
            rend_str = from_fs_path(target->p);
        }

        auto checksum = api.calc(target->p, g_interrupt);
        if (checksum.error() == std::errc::interrupted)
        {
            unprocessed.fetch_add(1, std::memory_order_relaxed);
            {
                tsubaki::osyncstream out(os);
                write_line(none_sum, target->p, out);
            }
            if (verify)
                unsure_.push_back(target.value());
        }
        else if (!checksum)
        {
            tasks.report_error(error_entry(checksum.error(),
                                           "calculating the checksum of \'" +
                                               from_fs_path(target->p) + "\'"));
            {
                tsubaki::osyncstream out(os);
                write_line(none_sum, target->p, out);
            }
            failed.fetch_add(1, std::memory_order_relaxed);
            if (verify)
                unsure_.push_back(target.value());
        }
        else
        {
            {
                tsubaki::osyncstream out(os);
                write_line(checksum.value(), target->p, out);
            }
            if (api.hashing())
            {
                success.fetch_add(1, std::memory_order_relaxed);
                if (verify)
                {
                    if (target->sum.empty())
                        unsure_.push_back(target.value());
                    else if (!same_digest(checksum.value(), target->sum))
                        changed_.push_back(target.value());
                }
            }
            else
            {
                unprocessed.fetch_add(1, std::memory_order_relaxed);
                if (verify)
                    unsure_.push_back(target.value());
            }
        }
    }
    std::lock_guard<std::mutex> lg(mutex_);
    if (verify)
    {
        result.changed.insert(result.changed.end(), changed_.begin(),
                              changed_.end());
        result.unsure.insert(result.unsure.end(), unsure_.begin(),
                             unsure_.end());
    }
}

void work_manager::printer()
{
    if (!verbose)
        return;
    size_t width;
    auto render = [&]() -> std::string
    {
        std::string line =
            "[" +
            std::to_string(success.load(std::memory_order_relaxed) +
                           failed.load(std::memory_order_relaxed) +
                           unprocessed.load(std::memory_order_relaxed)) +
            " files]";
        if (width > line.size() + 2)
        {
            line.push_back('[');
            bool stop_printer_ = stop_printer.load(std::memory_order_relaxed);
            bool interrupted_ = interrupted.load(std::memory_order_relaxed);
            if (stop_printer_)
                if (interrupted_)
                    line.append("Interrupted.");
                else
                    line.append("Finished.");
            else if (interrupted_)
                line.append("Completing the output manifest, press Ctrl+C " +
                            std::to_string(5 - int_count) + " more " +
                            (int_count == 4 ? "time" : "times") +
                            " to terminate...");
            else
            {
                std::lock_guard<std::mutex> lg(mutex_);
                line.append(rend_str);
            }
            line.resize(width - 1, ' ');
            line.push_back(']');
            return line;
        }
        else
            return "";
    };
    while (!stop_printer.load(std::memory_order_relaxed))
    {
        if (auto tw = terminal_width(stderr); &ls == &std::clog)
            width = (tw < 2 ? 0 : tw - 2);
        else
            width = 0;
        {
            tsubaki::osyncstream out(ls);
            out << "\r\x1b[2K" << render();
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    {
        tsubaki::osyncstream out(ls);
        out << "\r\x1b[2K" << render() << '\n';
    }
}

void work_manager::wait()
{
    for (auto &it : workers)
        if (it.joinable())
            it.join();
    stop_printer.store(true, std::memory_order_relaxed);
    progress.join();
}

work_result work_manager::run(unsigned thread_count)
{
    if (thread_count == 0)
        throw std::invalid_argument("tsubaki::work_manager::run: "
                                    "thread_count must be greater than 0");
    static_assert(std::atomic<bool>::is_always_lock_free);
    void (*previous)(int) = SIG_DFL;
    if (catch_sigint)
    {
        previous = std::signal(SIGINT, on_interrupt);
        g_interrupt = &interrupted;
    }
    workers.reserve(thread_count);
    auto steady_start = std::chrono::steady_clock::now();
    os << "# tsubaki checksum result" << '\n';
    for (unsigned i = 0; i < thread_count; ++i)
        workers.emplace_back(&work_manager::worker, this, result.verify,
                             // A lucky dog to rend the progress
                             i == 0 && verbose);
    progress = std::thread(&work_manager::printer, this);
    wait();
    auto steady_finish = std::chrono::steady_clock::now();
    auto duration = steady_finish - steady_start;
    if (catch_sigint)
    {
        g_interrupt = nullptr;
        std::signal(SIGINT, previous);
    }
    result.algorithm_name = api.name();
    result.errors = tasks.take_errors();
    result.success = success.load();
    result.failed = failed.load();
    result.unprocessed = unprocessed.load();
    result.interrupted = static_cast<bool>(int_count.load());
    result.duration = std::chrono::duration<double>(duration).count();
    return std::move(result);
}

} // namespace tsubaki
