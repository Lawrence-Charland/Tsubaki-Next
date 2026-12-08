// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#ifndef LCPROJECTS_TSUBAKI_CHECKSUM_HPP
#define LCPROJECTS_TSUBAKI_CHECKSUM_HPP

#include "utilities.hpp"

#include <array>
#include <atomic>
#include <filesystem>
#include <string>
#include <string_view>

namespace tsubaki
{
// enum name, EVP_MAC name, digest parameter, max key length
#if !defined(TSUBAKI_NOSSL)
#define ALGORITHM_LIST_DIGEST(X)                                               \
    X(md5, , , )                                                               \
    X(sha1, , , )                                                              \
    X(sha224, , , )                                                            \
    X(sha256, , , )                                                            \
    X(sha384, , , )                                                            \
    X(sha512, , , )                                                            \
    X(sha512_224, , , )                                                        \
    X(sha512_256, , , )                                                        \
    X(sha3_224, , , )                                                          \
    X(sha3_256, , , )                                                          \
    X(sha3_384, , , )                                                          \
    X(sha3_512, , , )                                                          \
    X(blake2b512, , , )                                                        \
    X(blake2s256, , , )
#else
#define ALGORITHM_LIST_DIGEST(X)
#endif

#if !defined(TSUBAKI_NOSSL) && !defined(TSUBAKI_NOMAC)
#define ALGORITHM_LIST_MAC(X)                                                  \
    X(hmac_md5, "HMAC", "MD5", 0)                                              \
    X(hmac_sha1, "HMAC", "SHA1", 0)                                            \
    X(hmac_sha224, "HMAC", "SHA224", 0)                                        \
    X(hmac_sha256, "HMAC", "SHA256", 0)                                        \
    X(hmac_sha384, "HMAC", "SHA384", 0)                                        \
    X(hmac_sha512, "HMAC", "SHA512", 0)                                        \
    X(hmac_sha512_224, "HMAC", "SHA512-224", 0)                                \
    X(hmac_sha512_256, "HMAC", "SHA512-256", 0)                                \
    X(hmac_sha3_224, "HMAC", "SHA3-224", 0)                                    \
    X(hmac_sha3_256, "HMAC", "SHA3-256", 0)                                    \
    X(hmac_sha3_384, "HMAC", "SHA3-384", 0)                                    \
    X(hmac_sha3_512, "HMAC", "SHA3-512", 0)                                    \
    X(blake2b512_mac, "BLAKE2BMAC", nullptr, 64)                               \
    X(blake2s256_mac, "BLAKE2SMAC", nullptr, 32)
#else
#define ALGORITHM_LIST_MAC(X)
#endif

// Join the 'none', digest list and mac list into a whole list.
#define ALGORITHM_LIST(X)                                                      \
    X(none, , , ) ALGORITHM_LIST_DIGEST(X) ALGORITHM_LIST_MAC(X)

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
algorithm str_to_alg(const std::string_view &literal);

// enum -> string_view
std::string_view alg_to_str(const algorithm &alg);

inline constexpr std::string_view none_checksum = "<NONE>";

checksum_result checksum_file(const std::filesystem::path &path, algorithm algo,
                              std::atomic<bool> *signal = nullptr);

#if !defined(TSUBAKI_NOMAC) && !defined(TSUBAKI_NOSSL)
checksum_result checksum_file_key(const std::filesystem::path &path,
                                  const std::string &key, algorithm algo,
                                  std::atomic<bool> *signal = nullptr);
#endif

bool is_keyed(const algorithm &alg);

bool check_key_validity(const std::string &key, const algorithm &alg);
} // namespace tsubaki
#endif