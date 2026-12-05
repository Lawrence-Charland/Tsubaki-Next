// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_CHECKSUM_HPP
#define LCPROJECTS_TSUBAKI_CHECKSUM_HPP

#include "utilities.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>

namespace tsubaki
{
// enum name, EVP_MAC name, digest parameter, max key length
#define ALGORITHM_LIST_DIGEST(X)                                               \
    X(md5, , , )                                                               \
    X(sha1, , , )                                                              \
    X(sha224, , , )                                                            \
    X(sha256, , , )                                                            \
    X(sha384, , , )                                                            \
    X(sha512, , , )                                                            \
    X(sha3_256, , , )                                                          \
    X(sha3_512, , , )                                                          \
    X(blake2b512, , , )                                                        \
    X(blake2s256, , , )

#define ALGORITHM_LIST_MAC(X)                                                  \
    X(hmac_md5, "HMAC", "MD5", 0)                                              \
    X(hmac_sha1, "HMAC", "SHA1", 0)                                            \
    X(hmac_sha224, "HMAC", "SHA224", 0)                                        \
    X(hmac_sha256, "HMAC", "SHA256", 0)                                        \
    X(hmac_sha384, "HMAC", "SHA384", 0)                                        \
    X(hmac_sha512, "HMAC", "SHA512", 0)                                        \
    X(hmac_sha3_256, "HMAC", "SHA3-256", 0)                                    \
    X(hmac_sha3_512, "HMAC", "SHA3-512", 0)                                    \
    X(blake2b512_mac, "BLAKE2BMAC", nullptr, 64)                               \
    X(blake2s256_mac, "BLAKE2SMAC", nullptr, 32)

// Join the 'none', digest list and mac list into a whole list.
#if !defined(TSUBAKI_OPENSSL_NOMAC)
#define ALGORITHM_LIST(X)                                                      \
    ALGORITHM_LIST_DIGEST(X) ALGORITHM_LIST_MAC(X) X(none, , , )
#else
#define ALGORITHM_LIST(X) ALGORITHM_LIST_DIGEST(X) X(none, , , )
#endif

// Algorithm enumeration
enum class algorithm
{
#define ALGORITHM_ENUM_ITEM(name, x, y, z) name,
    ALGORITHM_LIST(ALGORITHM_ENUM_ITEM)
#undef ALGORITHM_ENUM_ITEM
    dynamic, // Marks that the algorithm is from a provider
    error,   // Marks the failure
};

// Mapper: enum -> string_view
const constexpr std::array mapper = {
#define ALGORITHM_STR_ITEM(name, x, y, z) std::string_view{#name},
    ALGORITHM_LIST(ALGORITHM_STR_ITEM)
#undef ALGORITHM_STR_ITEM
};

// string_view -> enum
inline algorithm str_to_alg(const std::string_view &literal)
{
    auto i = std::find(mapper.begin(), mapper.end(), literal);
    if (i == mapper.end())
        return algorithm::error;
    return static_cast<algorithm>(i - mapper.begin());
}

// enum -> string_view
inline std::string_view alg_to_str(const algorithm &alg)
{
    if (alg == algorithm::error)
        throw std::invalid_argument("tsubaki::alg_to_string: algorithm::error "
                                    "has no string representation.");
    return mapper.at(static_cast<size_t>(alg));
}

inline constexpr std::string_view none_checksum = "<NONE>";

checksum_result checksum_file(const std::filesystem::path &path,
                              algorithm algo);

#if !defined(TSUBAKI_OPENSSL_NOMAC)
checksum_result checksum_file_key(const std::filesystem::path &path,
                                  const std::string &key, algorithm algo);
#endif

inline bool is_keyed(const algorithm &alg)
{
#if !defined(TSUBAKI_OPENSSL_NOMAC)
    switch (alg)
    {
#define GEN_IS_KEYED(name, x, y, z) case algorithm::name:
        ALGORITHM_LIST_MAC(GEN_IS_KEYED)
#undef GEN_IS_KEYED
        return true;
    default:;
    }
#endif
    return false;
}

inline size_t max_key_length(const algorithm &alg)
{
#if !defined(TSUBAKI_OPENSSL_NOMAC)
    switch (alg)
    {
#define GEN_MAX_KEYLEN(name, x, y, length)                                     \
    case algorithm::name:                                                      \
        return length;
        ALGORITHM_LIST_MAC(GEN_MAX_KEYLEN)
#undef GEN_MAX_KEYLEN
    default:;
    }
#endif
    return 0;
}

inline bool check_key_validity(const std::string &key, const algorithm &alg)
{
    if (!is_keyed(alg))
        return true;
    const size_t limit = max_key_length(alg);
    return !key.empty() && (limit == 0 || key.size() <= limit);
}
} // namespace tsubaki

#endif
