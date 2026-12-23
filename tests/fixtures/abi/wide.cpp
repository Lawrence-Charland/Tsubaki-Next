// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "checksum.hpp"

namespace tsubaki
{
extern "C"
{
const int tsubaki_abi_version = TSUBAKI_ABI_VERSION;
const char *const tsubaki_provider_name = "wide";

tsubaki_checksum_result tsubaki_checksum_file(const char *, const char *,
                                              size_t) noexcept
{
    tsubaki_checksum_result result{};
    for (int i = 0; i < 256; ++i)
        result.result[i] = "0123456789abcdef"[i % 16];
    result.result[256] = 0;
    return result;
}
}
} // namespace tsubaki
