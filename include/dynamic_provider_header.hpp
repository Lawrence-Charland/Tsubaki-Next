// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_DYNAMIC_PROVIDER_HEADER_HPP
#define LCPROJECTS_TSUBAKI_DYNAMIC_PROVIDER_HEADER_HPP

#include <cstddef>

// See docs/PROVIDER-ABI.md for the full contract.
// 完整契约见 docs/PROVIDER-ABI.zh-cn.md

#define TSUBAKI_MAX_RESULT_LENGTH 257

// The revision of this contract: one integer, separate from the version the
// program reports. A module exports it as data; loading one that speaks another
// revision is not protected.
#define TSUBAKI_ABI_VERSION 3

namespace tsubaki
{
extern "C"
{
    struct tsubaki_checksum_result
    {
        char result[TSUBAKI_MAX_RESULT_LENGTH];
        int errcode;
    };

    // The values parsed for one entry of tsubaki_arg_definition(): `contentc`
    // of them in `contentv`, each NUL terminated. `contentv` may be null when
    // `contentc` is 0. Both belong to tsubaki and live only for the call.
    struct tsubaki_pass_content
    {
        size_t contentc;
        const char **contentv;
    };

    extern const int tsubaki_abi_version;

    // The five constants below are data, not calls: a module defines each with
    // one initializer, and nothing else may happen there. Only the name is
    // required; an optional one left out is the same as the default noted
    // beside it.
    extern const char *const tsubaki_provider_name;

    // Optional; the default is "No information provided." A published provider
    // exports it and states where the module comes from. Do not label that
    // line `Source:`; tsubaki prints its own above this text.
    extern const char *const tsubaki_algo_info;

    // Optional; the default is false, meaning unkeyed. Only a true value makes
    // the checker below required.
    extern const bool tsubaki_is_keyed;

    // `key` is a byte string of `length` bytes, not a C string. Required when
    // tsubaki_is_keyed is true.
    bool tsubaki_check_key(const char *key, size_t length) noexcept;

    // `length` is 0 for a provider that ignores the key.
    tsubaki_checksum_result tsubaki_checksum_file(const char *path,
                                                  const char *key,
                                                  size_t length) noexcept;

    // Optional; the default is false, meaning no arguments. Only a true value
    // makes the two constants and the function below required.
    extern const bool tsubaki_need_more_args;

    // Required when tsubaki_need_more_args is true; must not be null.
    extern const char *const tsubaki_arg_definition;

    // Required when tsubaki_need_more_args is true. `content` holds one
    // entry per argument the script defines, in that same order, `cnt` of them;
    // an entry that matched nothing has contentc == 0. An empty string accepts
    // the command line; anything else is printed as the error.
    const char *tsubaki_take_args(tsubaki_pass_content *content,
                                  size_t cnt) noexcept;
}
} // namespace tsubaki
#endif
