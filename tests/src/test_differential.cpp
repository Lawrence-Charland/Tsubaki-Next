// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.
//
// Differential tests: the built-in algorithms against independent tools.
//
// Every case hashes the same bytes twice - once with tsubaki, once with a
// reference implementation - and compares the hexadecimal digests. Only
// built-in algorithms are covered, and only the digest itself is compared: the
// listing format, the report block and the option handling belong to the
// general suite.
//
// coreutils (`*sum`, `b2sum`) and `openssl` are the references. A tool that is
// not installed turns its algorithms into skips rather than failures, and so
// does an `openssl` without `EVP_MAC` (LibreSSL, 1.x); a bare machine still
// runs the rest. A build without `EVP_MAC` (TSUBAKI_NOMAC) has no keyed
// algorithms, so their cases are compiled out. When every algorithm is skipped
// the driver turns the run into exit status 2, so CTest can mark the suite
// skipped.

#include "test_harness.hpp"
#include "test_utilities.hpp"

#include <gtest/gtest.h>

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <vector>

enum class kind
{
    coresum,
    dgst,
    hmac,
    mac,
};

struct algorithm
{
    const char *name;
    const char *tool;
    const char *tool_name;
    kind how;
};

namespace
{
using tsubakit::run_options;
using tsubakit::run_result;

// The empty input, one byte, and both sides of the 64- and 128-byte block
// boundaries, then inputs larger than the 1 MiB copy chunk.
constexpr size_t sizes[] = {0,  1,   3,   55,  56,   63,   64,
                            65, 127, 128, 129, 1023, 4096, (1u << 20) | 1};

// ASCII, because `-k` uses the bytes of the argument verbatim and so does
// `openssl dgst -hmac`.
constexpr const char *text_key = "differential-test-key";

const algorithm algorithms[] = {
    {"md5", "md5sum", nullptr, kind::coresum},
    {"sha1", "sha1sum", nullptr, kind::coresum},
    {"sha224", "sha224sum", nullptr, kind::coresum},
    {"sha256", "sha256sum", nullptr, kind::coresum},
    {"sha384", "sha384sum", nullptr, kind::coresum},
    {"sha512", "sha512sum", nullptr, kind::coresum},
    {"sha512_224", "openssl", "sha512-224", kind::dgst},
    {"sha512_256", "openssl", "sha512-256", kind::dgst},
    {"blake2b512", "b2sum", nullptr, kind::coresum},
    {"sha3_224", "openssl", "sha3-224", kind::dgst},
    {"sha3_256", "openssl", "sha3-256", kind::dgst},
    {"sha3_384", "openssl", "sha3-384", kind::dgst},
    {"sha3_512", "openssl", "sha3-512", kind::dgst},
    {"blake2s256", "openssl", "blake2s256", kind::dgst},
#if !defined(TSUBAKI_NOMAC)
    {"hmac_md5", "openssl", "md5", kind::hmac},
    {"hmac_sha1", "openssl", "sha1", kind::hmac},
    {"hmac_sha224", "openssl", "sha224", kind::hmac},
    {"hmac_sha256", "openssl", "sha256", kind::hmac},
    {"hmac_sha384", "openssl", "sha384", kind::hmac},
    {"hmac_sha512", "openssl", "sha512", kind::hmac},
    {"hmac_sha512_224", "openssl", "sha512-224", kind::hmac},
    {"hmac_sha512_256", "openssl", "sha512-256", kind::hmac},
    {"hmac_sha3_256", "openssl", "sha3-256", kind::hmac},
    {"hmac_sha3_224", "openssl", "sha3-224", kind::hmac},
    {"hmac_sha3_384", "openssl", "sha3-384", kind::hmac},
    {"hmac_sha3_512", "openssl", "sha3-512", kind::hmac},
    {"blake2b512_mac", "openssl", "BLAKE2BMAC", kind::mac},
    {"blake2s256_mac", "openssl", "BLAKE2SMAC", kind::mac},
#endif
};

bool is_mac(const algorithm &algo)
{
    return algo.how == kind::mac;
}

bool is_hmac(const algorithm &algo)
{
    return algo.how == kind::hmac;
}

std::vector<std::string> search_path()
{
    std::vector<std::string> dirs;
    const char *path = std::getenv("PATH");
    if (!path)
        return dirs;
#if defined(_WIN32)
    constexpr char separator = ';';
#else
    constexpr char separator = ':';
#endif
    for (auto &dir : tsubakit::split(path, separator))
        if (!dir.empty())
            dirs.push_back(dir);
    return dirs;
}

bool on_path(const std::string &tool)
{
#if defined(_WIN32)
    const std::vector<std::string> names{tool + ".exe", tool + ".cmd", tool};
#else
    const std::vector<std::string> names{tool};
#endif
    for (const auto &dir : search_path())
    {
        for (const auto &name : names)
        {
            const auto candidate = std::filesystem::path(dir) / name;
            std::error_code error;
            const auto status = std::filesystem::status(candidate, error);
            if (error || !std::filesystem::is_regular_file(status))
                continue;
            const auto perms = status.permissions();
            if ((perms & std::filesystem::perms::owner_exec) !=
                std::filesystem::perms::none)
                return true;
        }
    }
    return false;
}

std::string first_field(const std::string &text)
{
    for (const auto &line : tsubakit::split_lines(text))
    {
        const auto fields = tsubakit::split_ws(line);
        if (!fields.empty())
            return fields.front();
    }
    return {};
}

std::string last_field(const std::string &text)
{
    std::string last;
    for (const auto &line : tsubakit::split_lines(text))
    {
        const auto fields = tsubakit::split_ws(line);
        if (!fields.empty())
            last = fields.front();
    }
    return last;
}

std::string mac_key_hex()
{
    static const char digits[] = "0123456789abcdef";
    std::string hex;
    for (unsigned int byte = 0; byte < 32; ++byte)
    {
        hex.push_back(digits[byte >> 4]);
        hex.push_back(digits[byte & 0x0f]);
    }
    return hex;
}

// The hex digest of `path` from an implementation other than tsubaki. Returns
// an empty string and fills `why` when the tool could not answer.
std::string reference(tsubakit::test_instance &test, const algorithm &algo,
                      const std::filesystem::path &path, std::string &why)
{
    std::vector<tsubakit::arg> command;
    if (algo.how == kind::coresum)
    {
        command = {algo.tool, path};
    }
    else if (algo.how == kind::dgst)
    {
        command = {"openssl", "dgst", "-r", std::string("-") + algo.tool_name,
                   path};
    }
    else if (algo.how == kind::hmac)
    {
        command = {"openssl", "dgst",   "-r", std::string("-") + algo.tool_name,
                   "-hmac",   text_key, path};
    }
    else
    {
        command = {"openssl", "mac", "-macopt",     "hexkey:" + mac_key_hex(),
                   "-in",     path,  algo.tool_name};
    }

    // Reference tools are captured rather than inherited, so their output is
    // not mistaken for a verdict line.
    const run_result result = test.process(command);
    if (result.rc != 0)
    {
        why = std::string(algo.tool) + " exited " + std::to_string(result.rc) +
              ": " +
              tsubakit::trimmed(result.err.empty() ? result.out : result.err);
        return {};
    }
    std::string digest = algo.how == kind::mac ? last_field(result.out)
                                               : first_field(result.out);
    for (auto &c : digest)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return digest;
}

// The hex digest tsubaki prints for one file, or for /dev/stdin. Only the first
// field of the single result line is read; `#` lines are the header and the
// report block.
std::string tsubaki_digest(tsubakit::test_instance &test, const algorithm &algo,
                           const std::string &source,
                           const std::filesystem::path &key_file,
                           const std::optional<std::string> &stdin_data,
                           std::string &why)
{
    std::vector<tsubakit::arg> command{"sum", algo.name};
    if (is_mac(algo))
        command.insert(command.end(), {"-K", key_file});
    if (is_hmac(algo))
        command.insert(command.end(), {"-k", text_key});
    command.push_back(source);

    run_options opts;
    opts.stdin_data = stdin_data;
    const run_result result = test.run(command, opts);
    std::vector<std::string> results;
    for (const auto &line : tsubakit::split_lines(result.out))
        if (!line.empty() && !tsubakit::starts_with(line, "#"))
            results.push_back(line);
    if (result.rc != 0 || results.size() != 1)
    {
        std::ostringstream why_text;
        why_text << result << " results=" << results.size() << ": "
                 << tsubakit::trimmed(result.err);
        why = why_text.str();
        return {};
    }
    return tsubakit::split_ws(results.front()).front();
}

// `openssl mac` needs EVP_MAC, which LibreSSL and OpenSSL 1.x do not have.
bool openssl_has_evp_mac(tsubakit::test_instance &test)
{
    const run_result result =
        test.process(std::vector<tsubakit::arg>{"openssl", "version"});
    return result.rc == 0 && !tsubakit::starts_with(result.out, "LibreSSL") &&
           !tsubakit::starts_with(result.out, "OpenSSL 1.");
}
} // namespace

class differential_test : public ::testing::TestWithParam<algorithm>
{
  protected:
    static void SetUpTestSuite();
    static void TearDownTestSuite();

    static std::unique_ptr<tsubakit::test_instance> test;
    static std::vector<std::filesystem::path> samples;
    static std::filesystem::path key_file;
    static bool openssl_usable;
    static size_t matched;
};

std::unique_ptr<tsubakit::test_instance> differential_test::test;
std::vector<std::filesystem::path> differential_test::samples;
std::filesystem::path differential_test::key_file;
bool differential_test::openssl_usable = false;
size_t differential_test::matched = 0;

void differential_test::SetUpTestSuite()
{
    test = std::make_unique<tsubakit::test_instance>();
    samples.clear();
    matched = 0;

    std::mt19937 engine(0x74737562);
    for (const auto size : sizes)
    {
        std::string bytes(size, '\0');
        for (auto &byte : bytes)
            byte = static_cast<char>(engine() & 0xffu);
        const auto path =
            test->root() / ("input-" + std::to_string(size) + ".bin");
        tsubakit::write(path, bytes);
        samples.push_back(path);
    }
    key_file = test->root() / "mac.key";
    std::string mac_key;
    for (unsigned int byte = 0; byte < 32; ++byte)
        mac_key.push_back(static_cast<char>(byte));
    tsubakit::write(key_file, mac_key);
    openssl_usable = !on_path("openssl") || openssl_has_evp_mac(*test);
}

void differential_test::TearDownTestSuite()
{
    if (matched == 0)
        tsubakit::mark_incomplete();
    samples.clear();
    test.reset();
}

TEST_P(differential_test, matches_reference)
{
    const auto &algo = GetParam();
    const bool openssl_problem =
        std::string(algo.tool) == "openssl" && !openssl_usable;
    if (!on_path(algo.tool) || openssl_problem)
    {
        if (openssl_problem)
            GTEST_SKIP() << "openssl has no EVP_MAC";
        GTEST_SKIP() << algo.tool << " not found";
    }
    std::string why;
    if (reference(*test, algo, samples.front(), why).empty())
        GTEST_SKIP() << why;

    for (size_t i = 0; i < samples.size(); ++i)
    {
        std::string want_why;
        const auto want = reference(*test, algo, samples[i], want_why);
        ASSERT_FALSE(want.empty()) << "size " << sizes[i] << ": " << want_why;
        std::string got_why;
        const auto got = tsubaki_digest(*test, algo, tsubakit::pstr(samples[i]),
                                        key_file, std::nullopt, got_why);
        ASSERT_FALSE(got.empty()) << "size " << sizes[i] << ": " << got_why;
        EXPECT_EQ(got, want) << "size " << sizes[i];
        if (got == want)
            ++matched;
    }

#if !defined(_WIN32)
    // A device is read as a stream, so /dev/stdin hashes what arrives on
    // stdin; `-` would be a listing instead.
    const auto stream = test->root() / "input-4096.bin";
    const auto stdin_data = tsubakit::read_file(stream);
    std::string want_why;
    const auto want = reference(*test, algo, stream, want_why);
    ASSERT_FALSE(want.empty()) << "stream: " << want_why;
    std::string got_why;
    const auto got = tsubaki_digest(*test, algo, "/dev/stdin", key_file,
                                    stdin_data, got_why);
    ASSERT_FALSE(got.empty()) << "stream: " << got_why;
    EXPECT_EQ(got, want) << "stream";
    if (got == want)
        ++matched;
#endif
}

INSTANTIATE_TEST_SUITE_P(algorithms, differential_test,
                         ::testing::ValuesIn(algorithms),
                         [](const ::testing::TestParamInfo<algorithm> &info)
                         { return std::string(info.param.name); });
