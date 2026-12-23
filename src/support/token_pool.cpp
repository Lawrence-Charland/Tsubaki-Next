// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "taskstreams.hpp"
#include "utilities.hpp"

#include <optional>

namespace tsubaki
{
std::optional<task_token> token_pool::pop_lockfree()
{
    if (tokens.empty())
        return {};
    task_token result = tokens.front();
    tokens.pop();
    return result;
}
} // namespace tsubaki