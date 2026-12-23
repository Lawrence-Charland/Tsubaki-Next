// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "checksum.hpp"

namespace tsubaki
{
extern "C"
{
const int tsubaki_abi_version = TSUBAKI_ABI_VERSION;
const char *const tsubaki_provider_name = "args_no_take";
const bool tsubaki_need_more_args = true;
const char *const tsubaki_arg_definition =
    "{ entry_name = lev; entry_type = option; short_name = L; "
    "max_value_count = 1; min_value_count = 1; }";

tsubaki_checksum_result tsubaki_checksum_file(const char *path, const char *,
                                              size_t) noexcept
{
    return tsubaki_test::fixed_digest(path, "0000abc9");
}
}
} // namespace tsubaki
