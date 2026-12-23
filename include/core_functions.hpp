// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_CORE_FUNCTIONS_HPP
#define LCPROJECTS_TSUBAKI_CORE_FUNCTIONS_HPP

#include "argparser.hpp"
#include "checksum.hpp"

#include <string>
#include <vector>

namespace tsubaki
{
int tsubaki_entrance(const std::vector<std::string> &args, std::istream &is,
                     std::ostream &os, std::ostream &es, std::ostream &ls);

int sum_main(argparser::ap_instance &cmdline, std::istream &is,
             std::ostream &os, std::ostream &es, std::ostream &ls,
             bool verify_mode = false, const std::string &append = "");

int verify_main(argparser::ap_instance &cmdline, std::istream &is,
                std::ostream &os, std::ostream &es, std::ostream &ls);

int cmp_main(argparser::ap_instance &cmdline, std::istream &is,
             std::ostream &os, std::ostream &es, std::ostream &ls);

int f__complete_main(argparser::ap_instance &cmdline, std::istream &is,
                     std::ostream &os, std::ostream &es, std::ostream &ls);

std::string_view get_info_builtin(algorithm algo);

int algo_info(argparser::ap_instance &cmdline, std::istream &is,
              std::ostream &os, std::ostream &es, std::ostream &ls);
} // namespace tsubaki

#endif
