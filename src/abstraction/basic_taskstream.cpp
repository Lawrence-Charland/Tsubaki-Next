// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "logger.hpp"
#include "taskstreams.hpp"
#include "utilities.hpp"

#include <filesystem>
#include <mutex>
#include <optional>
#include <sstream>
#include <system_error>

namespace tsubaki
{
std::optional<task_token> basic_taskstream::pop_lockbased()
{
    std::lock_guard<std::mutex> lg(mutex_);
    return pop_lockfree();
}

std::optional<task_token> basic_taskstream::pop()
{
    for (;;)
    {
        std::optional<task_token> candidate = pop_lockbased();
        if (!candidate)
            return std::nullopt;

        if (trust)
            return candidate;

        std::error_code ec;
        const std::filesystem::file_status status =
            std::filesystem::status(candidate->p, ec);
        if (ec)
        {
            // report_error_lockbased locks the mutex ( safe to call here )
            report_error_lockbased(
                error_entry(ec, "determining the file type of \'" +
                                    from_fs_path(candidate->p) + "\'"));
            continue;
        }
        if (std::filesystem::is_regular_file(status))
            return candidate;
        if (std::filesystem::is_directory(status))
        {
            report_error_lockbased(error_entry(
                std::make_error_code(std::errc::operation_not_permitted),
                "calculating the checksum of \'" + from_fs_path(candidate->p) +
                    "\', which is a directory"));
            continue;
        }
        if (std::filesystem::is_socket(status))
        {
            report_error_lockbased(error_entry(
                std::make_error_code(std::errc::operation_not_permitted),
                "calculating the checksum of \'" + from_fs_path(candidate->p) +
                    "\', which is a socket"));
            continue;
        }
        return candidate;
    }
}

void basic_taskstream::report_error_lockbased(const error_entry &error)
{
    std::lock_guard<std::mutex> lock(mutex_);
    report_error_lockfree(error);
}

void basic_taskstream::report_error_lockfree(const error_entry &error)
{
    errors.push_back(error);
    if (print_error)
        logger::ins().write(log_level::error,
                            (std::ostringstream() << error).str());
}

std::vector<error_entry> basic_taskstream::take_errors()
{
    std::vector<error_entry> snapshot;
    snapshot.swap(errors);
    return snapshot;
}
} // namespace tsubaki
