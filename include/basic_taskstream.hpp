// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_BASIC_TASKSTREAM_HPP
#define LCPROJECTS_TSUBAKI_BASIC_TASKSTREAM_HPP

#include "utilities.hpp"

#include <mutex>
#include <optional>
#include <vector>

namespace tsubaki
{
class basic_taskstream
{
  public:
    void report_error(const error_entry &error);
    virtual std::optional<task_token> pop();
    virtual std::vector<error_entry> take_errors();
    virtual ~basic_taskstream() = default;

  protected:
    virtual std::optional<task_token> pop_raw() = 0;
    mutable std::mutex mutex_;
    std::vector<error_entry> errors;
};
} // namespace tsubaki

#endif
