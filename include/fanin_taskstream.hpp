// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_FANIN_TASKSTREAM_HPP
#define LCPROJECTS_TSUBAKI_FANIN_TASKSTREAM_HPP

#include "basic_taskstream.hpp"

#include <atomic>
#include <cstddef>
#include <memory>
#include <optional>
#include <vector>

namespace tsubaki
{
class fanin_taskstream : public basic_taskstream
{
  private:
    std::vector<std::unique_ptr<basic_taskstream>> streams;
    std::atomic<size_t> cursor{0};

  protected:
    std::optional<task_token> pop_raw() override;

  public:
    void add_task(std::unique_ptr<basic_taskstream> task);
    std::vector<error_entry> take_errors() override;
    std::optional<task_token> pop() override;
};
} // namespace tsubaki

#endif