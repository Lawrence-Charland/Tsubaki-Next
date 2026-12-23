// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "checksum.hpp"

namespace tsubaki
{
extern "C"
{
const int tsubaki_abi_version = TSUBAKI_ABI_VERSION;
const char *const tsubaki_provider_name = "fails";

tsubaki_checksum_result tsubaki_checksum_file(const char *path, const char *,
                                              size_t) noexcept
{
    auto result = tsubaki_test::open_checksum(path);
    if (result.errcode != 0)
        return result;
    if (std::strstr(path, "bad"))
    {
        result.errcode = EACCES;
        return result;
    }
    std::snprintf(result.result, sizeof result.result, "0000abcf");
    return result;
}
}
} // namespace tsubaki
