// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "taskstreams.hpp"

#include <filesystem>

namespace tsubaki
{
void cached_taskstream::push(const std::filesystem::path &new_file)
{
    cache.push(new_file);
}

std::optional<task_token> cached_taskstream::pop_lockfree()
{
    if (cache.empty())
        return {};
    std::filesystem::path result = cache.front();
    cache.pop();
    return task_token(result);
}
} // namespace tsubaki