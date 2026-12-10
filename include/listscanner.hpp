// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_LISTSCANNER_HPP
#define LCPROJECTS_TSUBAKI_LISTSCANNER_HPP

#include "basic_taskstream.hpp"

#include <istream>
#include <optional>
#include <ostream>
#include <string>

namespace tsubaki
{
class listscanner : public basic_taskstream
{
  private:
    std::istream &is;
    std::ostream &os;
    std::string pretty_name;
    bool rescan;
    bool trust;
    bool ended = false;

  public:
    listscanner(const std::string &name_, std::istream &is_, std::ostream &os_,
                bool rescan_, bool trust_)
        : is(is_), os(os_), pretty_name(name_), rescan(rescan_), trust(trust_)
    {
    }

    std::optional<task_token> pop() override;

  protected:
    std::optional<task_token> pop_raw() override;
};
} // namespace tsubaki

#endif