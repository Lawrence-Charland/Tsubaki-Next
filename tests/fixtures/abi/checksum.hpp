// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.
//
// Shared stubs for the provider fixtures: each module differs only in the data
// it exports, so opening the file and formatting the digest lives here.

#ifndef TSUBAKI_TESTS_FIXTURES_ABI_CHECKSUM_HPP
#define TSUBAKI_TESTS_FIXTURES_ABI_CHECKSUM_HPP

#include "dpheader.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace tsubaki_test
{
inline tsubaki::tsubaki_checksum_result open_checksum(const char *path)
{
    tsubaki::tsubaki_checksum_result result{};
    std::FILE *file = std::fopen(path, "rb");
    if (!file)
        result.errcode = errno;
    else
        std::fclose(file);
    return result;
}

inline tsubaki::tsubaki_checksum_result fixed_digest(const char *path,
                                                     const char *digest)
{
    auto result = open_checksum(path);
    if (result.errcode == 0)
        std::snprintf(result.result, sizeof result.result, "%s", digest);
    return result;
}

inline tsubaki::tsubaki_checksum_result
key_length_digest(const char *path, const char *prefix, std::size_t length)
{
    auto result = open_checksum(path);
    if (result.errcode == 0)
        std::snprintf(result.result, sizeof result.result, "%s%02x", prefix,
                      static_cast<unsigned>(length));
    return result;
}
} // namespace tsubaki_test

#endif
