// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "logger.hpp"
#include "taskstreams.hpp"
#include "utilities.hpp"

#include <filesystem>
#include <optional>
#include <stdexcept>
#include <system_error>

namespace tsubaki
{
using namespace std::filesystem;

namespace
{
const path &checked_directory(const path &dir)
{
    if (!exists(dir))
        throw std::invalid_argument("cannot access directory \'" +
                                    from_fs_path(dir) + "\'");
    if (!is_directory(dir))
        throw std::invalid_argument("\'" + from_fs_path(dir) +
                                    "\' is not a directory");
    return dir;
}
} // namespace

dirscanner::dirscanner(const std::filesystem::path &dir,
                       const std::vector<path> &excludes_, bool follow_symlink)
    : it(checked_directory(dir),
         directory_options::skip_permission_denied |
             (follow_symlink ? directory_options::follow_directory_symlink
                             : directory_options::none))
{
    std::error_code ec;
    for (auto &it : excludes_)
    {
        if (!exists(it, ec))
        {
            errors.emplace_back(
                std::make_error_code(std::errc::no_such_file_or_directory),
                "checking whether " + from_fs_path(it) + " exists");
            logger::ins().write(log_level::error,
                                "\'" + from_fs_path(it) + "\' does not exist.");
            continue;
        }
        if (ec)
        {
            errors.emplace_back(ec, "accessing " + from_fs_path(it));
            logger::ins().write(log_level::error,
                                "Cannot access \'" + from_fs_path(it) + "\'.");
            continue;
        }
        excludes.push_back(it);
    }
}

bool dirscanner::find_excludes()
{
    if (finished())
        return false;
    const auto &current = it->path();
    for (const auto &ex : excludes)
    {
        std::error_code ec;
        if (equivalent(ex, current, ec))
            return true;
        if (ec)
            errors.emplace_back(ec, "checking whether " +
                                        from_fs_path(current) +
                                        " matches exclude " + from_fs_path(ex));
    }
    return false;
}

void dirscanner::skip_if_possible()
{
    while (find_excludes())
    {
        std::error_code ec;
        if ((*it).is_directory(ec))
            it.disable_recursion_pending();
        if (ec)
            errors.emplace_back(ec, "checking whether " +
                                        from_fs_path(it->path()) +
                                        " is a directory");
        it++;
    }
}

bool dirscanner::finished() const
{
    return it == recursive_directory_iterator();
}

std::optional<task_token> dirscanner::pop_raw()
{
    skip_if_possible();
    if (finished())
        return {};
    path current = it->path();
    it++;
    return task_token(current);
}

std::optional<task_token> dirscanner::pop()
{
    for (;;)
    {
        std::optional<task_token> candidate;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            candidate = pop_raw();
        }
        if (!candidate)
            return std::nullopt;
        std::error_code ec;
        const std::filesystem::file_status status =
            std::filesystem::status(candidate->p, ec);
        if (ec)
        {
            report_error(error_entry(ec, "determining the file type of \'" +
                                             from_fs_path(candidate->p) +
                                             "\'"));
            continue;
        }
        if (std::filesystem::is_regular_file(status))
            return candidate;
    }
}
} // namespace tsubaki