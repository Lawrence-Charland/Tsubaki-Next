// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "taskstreams.hpp"
#include "utilities.hpp"

#include <mutex>
#include <optional>

namespace tsubaki
{
std::optional<task_token> token_pool::pop_raw()
{
    if (tokens.empty())
        return {};
    task_token result = tokens.front();
    tokens.pop();
    return result;
}

std::optional<task_token> token_pool::pop()
{
    std::lock_guard<std::mutex> lg(mutex_);
    return pop_raw();
}
} // namespace tsubaki