// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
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
// runs the rest, and the summary says how many algorithms were left out.
//
// Exit status: 0 = every comparison matched, 1 = a mismatch, 2 = nothing could
// be compared.

#include "test_harness.hpp"
#include "test_suites.hpp"
#include "test_utilities.hpp"

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace
{
using tsubakit::run_options;
using tsubakit::run_result;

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

// The empty input, one byte, and both sides of the 64- and 128-byte block
// boundaries, then inputs larger than the 1 MiB copy chunk.
constexpr size_t sizes[] = {0,  1,   3,   55,  56,   63,   64,
                            65, 127, 128, 129, 1023, 4096, (1u << 20) | 1};

// ASCII, because `-k` uses the bytes of the argument verbatim and so does
// `openssl dgst -hmac`.
constexpr const char *text_key = "differential-test-key";

constexpr const char *green = "\033[32m";
constexpr const char *red = "\033[31m";
constexpr const char *yellow = "\033[33m";
constexpr const char *reset = "\033[0m";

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

std::string version_of(tsubakit::test_instance &test, const std::string &tool)
{
    const run_result result = test.process(
        tool == "openssl" ? std::vector<tsubakit::arg>{"openssl", "version"}
                          : std::vector<tsubakit::arg>{tool, "--version"});
    const auto lines = tsubakit::split_lines(result.out);
    if (result.rc != 0 || lines.empty())
        return tool;
    std::string line = lines.front();
    if (tsubakit::contains(line, "GNU coreutils"))
        line = "coreutils " + line.substr(line.find(") ") + 2);
    else if (const auto at = line.find(" ("); at != std::string::npos)
        line = line.substr(0, at);
    return line;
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

int run_differential(const char *argv0, const std::string &)
{
    tsubakit::test_instance test(argv0);
    std::cout << "tsubaki: " << argv0 << std::endl;

    std::set<std::string> tools;
    for (const auto &algo : algorithms)
        if (on_path(algo.tool))
            tools.insert(algo.tool);
    std::set<std::string> shown;
    for (const auto &tool : tools)
    {
        const auto line = version_of(test, tool);
        if (shown.insert(line).second)
            std::cout << "reference: " << line << std::endl;
    }

    size_t matched = 0;
    size_t mismatched = 0;
    size_t skipped = 0;

    std::vector<std::pair<size_t, std::filesystem::path>> samples;
    std::mt19937 engine(0x74737562);
    for (const auto size : sizes)
    {
        std::string bytes(size, '\0');
        for (auto &byte : bytes)
            byte = static_cast<char>(engine() & 0xffu);
        const auto path =
            test.root() / ("input-" + std::to_string(size) + ".bin");
        tsubakit::write(path, bytes);
        samples.emplace_back(size, path);
    }
    const auto key_file = test.root() / "mac.key";
    std::string mac_key;
    for (unsigned int byte = 0; byte < 32; ++byte)
        mac_key.push_back(static_cast<char>(byte));
    tsubakit::write(key_file, mac_key);

    const bool openssl_usable =
        !on_path("openssl") || openssl_has_evp_mac(test);
    for (const auto &algo : algorithms)
    {
#if defined(TSUBAKI_SSL_NOMAC)
        if (is_hmac(algo) || is_mac(algo))
        {
            std::cout << "  " << yellow << "SKIP" << reset << "  " << std::left
                      << std::setw(16) << algo.name << "built without EVP_MAC"
                      << std::endl;
            ++skipped;
            continue;
        }
#endif
        const bool openssl_problem =
            std::string(algo.tool) == "openssl" && !openssl_usable;
        if (!on_path(algo.tool) || openssl_problem)
        {
            std::cout << "  " << yellow << "SKIP" << reset << "  " << std::left
                      << std::setw(16) << algo.name
                      << (openssl_problem
                              ? std::string("openssl has no EVP_MAC")
                              : std::string(algo.tool) + " not found")
                      << std::endl;
            ++skipped;
            continue;
        }
        std::string why;
        if (reference(test, algo, samples.front().second, why).empty())
        {
            std::cout << "  " << yellow << "SKIP" << reset << "  " << std::left
                      << std::setw(16) << algo.name << why << std::endl;
            ++skipped;
            continue;
        }

        struct case_entry
        {
            std::string label;
            std::filesystem::path sample;
            std::string source;
            std::optional<std::string> stdin_data;
        };
        std::vector<case_entry> cases;
        for (const auto &[size, path] : samples)
            cases.push_back({"size " + std::to_string(size), path,
                             tsubakit::pstr(path), std::nullopt});
#if !defined(_WIN32)
        // A device is read as a stream, so /dev/stdin hashes what arrives on
        // stdin; `-` would be a listing instead.
        const auto stream = test.root() / "input-4096.bin";
        cases.push_back(
            {"stream", stream, "/dev/stdin", tsubakit::read_file(stream)});
#endif

        std::vector<std::string> bad;
        for (const auto &item : cases)
        {
            std::string want_why;
            const auto want = reference(test, algo, item.sample, want_why);
            if (want.empty())
            {
                bad.push_back(item.label + ": " + want_why);
                continue;
            }
            std::string got_why;
            const auto got = tsubaki_digest(test, algo, item.source, key_file,
                                            item.stdin_data, got_why);
            if (got.empty())
            {
                bad.push_back(item.label + ": " + got_why);
                continue;
            }
            if (got != want)
                bad.push_back(item.label + ":\n            tsubaki   " + got +
                              "\n            reference " + want);
        }

        matched += cases.size() - bad.size();
        mismatched += bad.size();
        std::cout << "  " << (bad.empty() ? green : red)
                  << (bad.empty() ? "OK  " : "FAIL") << reset << "  "
                  << std::left << std::setw(16) << algo.name << cases.size()
                  << " cases, " << algo.tool << std::endl;
        for (const auto &detail : bad)
            std::cout << "        " << detail << std::endl;
    }

    std::cout << "\n--------------------------------\n";
    std::cout << matched << " matched, " << mismatched << " mismatched, "
              << skipped << " algorithms skipped" << std::endl;
    if (mismatched != 0)
        return 1;
    return matched != 0 ? 0 : 2;
}
