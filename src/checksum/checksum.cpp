// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "checksum.hpp"
#include "utilities.hpp"

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <fcntl.h>
#include <string_view>
#include <system_error>
#if defined(_WIN32)
#include <io.h>
#else
#include <unistd.h>
#endif
#include <memory>
#if !defined(TSUBAKI_NOSSL)
#include <openssl/evp.h>
#if !defined(TSUBAKI_NOMAC)
#include <openssl/core_names.h>
#include <openssl/params.h>
#endif
#endif
#include <vector>

namespace
{
#if !defined(TSUBAKI_NOSSL)
const EVP_MD *digest_for(tsubaki::algorithm algo)
{
    switch (algo)
    {
#define GEN_DIGEST_FOR(name, x, y, z)                                          \
    case tsubaki::algorithm::name:                                             \
        return EVP_##name();
        ALGORITHM_LIST_DIGEST(GEN_DIGEST_FOR)
#undef GEN_DIGEST_FOR
    default:
        return nullptr;
    }
}
#endif

// Keyed hashes all go through EVP_MAC: HMAC keeps its digest in a parameter,
// keyed BLAKE2 is a MAC algorithm of its own.
struct mac_spec
{
    const char *name;   // EVP_MAC algorithm name
    const char *digest; // digest parameter, nullptr if the MAC has none
};

mac_spec mac_for(tsubaki::algorithm algo)
{
    switch (algo)
    {
#define GEN_MAC_FOR(name, dotname, dotdigest, x)                               \
    case tsubaki::algorithm::name:                                             \
        return {dotname, dotdigest};
        ALGORITHM_LIST_MAC(GEN_MAC_FOR)
#undef GEN_MAC_FOR
    default:;
    }
    return {nullptr, nullptr};
}

std::error_code crypto_interrupted()
{
    return std::make_error_code(std::errc::interrupted);
}

std::error_code crypto_failure()
{
    return std::make_error_code(std::errc::operation_not_supported);
}

std::error_code bad_algorithm()
{
    return std::make_error_code(std::errc::invalid_argument);
}

constexpr size_t buffer_size = 64 * 1024;

template <typename Update>
std::error_code stream_file(const std::filesystem::path &path, Update &&update)
{

#if defined(_WIN32)
    // _O_BINARY keeps CRLF translation and the 0x1A EOF rule out of the read,
    // which would otherwise change the digest of any binary file.
    tsubaki::fd_guard fd(
        _wopen(path.wstring().c_str(), _O_RDONLY | _O_NOINHERIT | _O_BINARY));
#else
    tsubaki::fd_guard fd(::open(path.c_str(), O_RDONLY | O_CLOEXEC));
#endif

    if (fd.get() < 0)
        return std::error_code(errno, std::system_category());

    thread_local static std::vector<unsigned char> buffer(buffer_size);

    for (;;)
    {

#if defined(_WIN32)
        const auto read_size = _read(fd.get(), buffer.data(),
                                     static_cast<unsigned int>(buffer_size));
#else
        const ssize_t read_size = ::read(fd.get(), buffer.data(), buffer_size);
#endif

        if (read_size < 0)
        {
            if (errno == EINTR)
                continue;
            return std::error_code(errno, std::system_category());
        }
        if (read_size == 0)
            return std::error_code();
        // if (!update(buffer.data(), static_cast<size_t>(read_size)))
        //     return crypto_failure();
        auto update_result =
            update(buffer.data(), static_cast<size_t>(read_size));
        if (update_result)
            return update_result;
    }
}

size_t max_key_length(const tsubaki::algorithm &alg)
{
    switch (alg)
    {
#define GEN_MAX_KEYLEN(name, x, y, length)                                     \
    case tsubaki::algorithm::name:                                             \
        return length;
        ALGORITHM_LIST_MAC(GEN_MAX_KEYLEN)
#undef GEN_MAX_KEYLEN
    default:;
    }
    return 0;
}
} // namespace

namespace tsubaki
{
algorithm str_to_alg(const std::string_view &literal)
{
    auto i = std::find(mapper.begin(), mapper.end(), literal);
    if (i == mapper.end())
        return algorithm::error;
    return static_cast<algorithm>(i - mapper.begin());
}

std::string_view alg_to_str(const algorithm &alg)
{
    if (alg == algorithm::error)
        throw std::invalid_argument("tsubaki::alg_to_string: algorithm::error "
                                    "has no string representation.");
    return mapper.at(static_cast<size_t>(alg));
}

bool is_keyed(const algorithm &alg)
{
    switch (alg)
    {
#define GEN_IS_KEYED(name, x, y, z)                                            \
    case algorithm::name:                                                      \
        return true;
        ALGORITHM_LIST_MAC(GEN_IS_KEYED)
#undef GEN_IS_KEYED
    default:;
    }
    return false;
}

bool check_key_validity(const std::string &key, const algorithm &alg)
{
    if (!is_keyed(alg))
        return true;
    const size_t limit = max_key_length(alg);
    return !key.empty() && (limit == 0 || key.size() <= limit);
}

#if !defined(TSUBAKI_NOSSL)
checksum_result checksum_file(const std::filesystem::path &path, algorithm algo,
                              std::atomic<bool> *signal)
{
    if (algo == algorithm::none)
        return std::string(none_checksum);

    const EVP_MD *md = digest_for(algo);
    if (!md)
        return bad_algorithm();

    using ctx_ptr = std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)>;
    ctx_ptr ctx(EVP_MD_CTX_new(), &EVP_MD_CTX_free);
    if (!ctx)
        return std::make_error_code(std::errc::not_enough_memory);

    if (EVP_DigestInit_ex(ctx.get(), md, nullptr) != 1)
        return crypto_failure();

    
    const std::error_code pumped =
        stream_file(path,
                    [&ctx, &signal](const unsigned char *data, size_t len)
                    {
                        if (signal != nullptr &&
                            signal->load(std::memory_order_relaxed) == true)
                            return crypto_interrupted();
                        return (EVP_DigestUpdate(ctx.get(), data, len) == 1
                                    ? std::error_code()
                                    : crypto_failure());
                    });
    if (pumped)
        return pumped;

    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digest_len = 0;
    if (EVP_DigestFinal_ex(ctx.get(), digest, &digest_len) != 1)
        return crypto_failure();

    return to_hex(digest, digest_len);
}

#if !defined(TSUBAKI_NOMAC)
checksum_result checksum_file_key(const std::filesystem::path &path,
                                  const std::string &key, algorithm algo,
                                  std::atomic<bool> *signal)
{
    if (algo == algorithm::none)
        return std::string(none_checksum);

    const mac_spec spec = mac_for(algo);
    if (!spec.name)
        return bad_algorithm();

    using mac_ptr = std::unique_ptr<EVP_MAC, decltype(&EVP_MAC_free)>;
    mac_ptr mac(EVP_MAC_fetch(nullptr, spec.name, nullptr), &EVP_MAC_free);
    if (!mac)
        return crypto_failure();

    using mac_ctx_ptr =
        std::unique_ptr<EVP_MAC_CTX, decltype(&EVP_MAC_CTX_free)>;
    mac_ctx_ptr ctx(EVP_MAC_CTX_new(mac.get()), &EVP_MAC_CTX_free);
    if (!ctx)
        return std::make_error_code(std::errc::not_enough_memory);

    OSSL_PARAM params[2];
    size_t param_count = 0;
    if (spec.digest)
    {
        // OpenSSL only reads the name; the setter itself is not const-correct.
        params[param_count++] = OSSL_PARAM_construct_utf8_string(
            OSSL_MAC_PARAM_DIGEST, const_cast<char *>(spec.digest), 0);
    }
    params[param_count] = OSSL_PARAM_construct_end();

    if (EVP_MAC_init(ctx.get(),
                     reinterpret_cast<const unsigned char *>(key.data()),
                     key.size(), params) != 1)
        return crypto_failure();

    const std::error_code pumped =
        stream_file(path,
                    [&ctx, &signal](const unsigned char *data, size_t len)
                    {
                        if (signal != nullptr &&
                            signal->load(std::memory_order_relaxed) == true)
                            return crypto_interrupted();
                        return (EVP_MAC_update(ctx.get(), data, len) == 1
                                    ? std::error_code()
                                    : crypto_failure());
                    });
    if (pumped)
        return pumped;

    unsigned char out[EVP_MAX_MD_SIZE];
    size_t out_len = 0;
    if (EVP_MAC_final(ctx.get(), out, &out_len, sizeof out) != 1)
        return crypto_failure();

    return to_hex(out, out_len);
}
#endif
#else
checksum_result checksum_file(const std::filesystem::path &path, algorithm algo,
                              std::atomic<bool> *signal)
{
    return std::string(none_checksum);
}
#endif
} // namespace tsubaki
// The functions which interact with OpenSSL API were assisted by DeepSeek.
