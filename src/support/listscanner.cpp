// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "taskstreams.hpp"
#include "utilities.hpp"

#include <optional>
#include <string>

namespace tsubaki
{
std::optional<task_token> listscanner::pop_lockfree()
{
    if (ended)
        return {};
    std::string line;
    while (std::getline(is, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t first = line.find_first_not_of(" \t");
        if (first == std::string::npos || line[first] == '#')
            continue;
        auto parsed = parse_line(line);
        if (!parsed)
        {
            report_error_lockfree(
                error_entry(std::make_error_code(std::errc::invalid_argument),
                            "not a \'<checksum> <path>\' line in " +
                                pretty_name + ": " + line));
            continue;
        }
        // "<NONE>" names a file to hash either way; a digest only matters on
        // rescan.
        if (rescan || parsed->sum.empty())
            return parsed.value();
        {
            tsubaki::osyncstream(os)
                << "# Kept: " << shown_name(from_fs_path(parsed->p)) << '\n'
                << line << '\n';
        }
    }
    if (is.fail() && !is.eof())
        report_error_lockfree(
            error_entry(std::make_error_code(std::errc::io_error),
                        "reading file list " + pretty_name));
    ended = true;
    return {};
}
} // namespace tsubaki