// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "checksum.hpp"

namespace tsubaki
{
extern "C"
{
const int tsubaki_abi_version = TSUBAKI_ABI_VERSION;
const char *const tsubaki_provider_name = "args";
const char *const tsubaki_algo_info = "Digest:     8 hex\nKey:        none";
const bool tsubaki_need_more_args = true;
const char *const tsubaki_arg_definition =
    "{ entry_name = lev; entry_type = option; short_name = L; "
    "max_value_count = 1; min_value_count = 1; }";

static unsigned g_lev = 0;

const char *tsubaki_take_args(tsubaki_pass_content *c, size_t n) noexcept
{
    if (n == 0 || c[0].contentc == 0)
        return "level missing";
    g_lev = static_cast<unsigned>(std::strtoul(c[0].contentv[0], nullptr, 10));
    return "";
}

tsubaki_checksum_result tsubaki_checksum_file(const char *path, const char *,
                                              size_t) noexcept
{
    auto result = tsubaki_test::open_checksum(path);
    if (result.errcode != 0)
        return result;
    std::snprintf(result.result, sizeof result.result, "0000abc6%04x",
                  g_lev & 0xffffu);
    return result;
}
}
} // namespace tsubaki
