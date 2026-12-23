// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "checksum.hpp"

namespace tsubaki
{
extern "C"
{
const int tsubaki_abi_version = TSUBAKI_ABI_VERSION;
const char *const tsubaki_provider_name = "info";
const char *const tsubaki_algo_info =
    "Digest:     8 hex\nKey:        none\nOrigin:     "
    "https://example.org/x";

tsubaki_checksum_result tsubaki_checksum_file(const char *path, const char *,
                                              size_t) noexcept
{
    return tsubaki_test::fixed_digest(path, "0000abce");
}
}
} // namespace tsubaki
