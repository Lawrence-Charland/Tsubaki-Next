// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.

#include "test_harness.hpp"
#include "test_support.hpp"
#include "test_utilities.hpp"

#include <filesystem>
#include <string>

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace tsubakit::general
{
TEST_F(general_test, subcommands_and_exit_codes)
{
    const auto &root = test.root();
    auto result = test.run({"sha256", "."});
    EXPECT_TRUE(result.rc == 64 &&
                tsubakit::contains(result.err, "unknown subcommand"))
        << "a missing sum subcommand is reported as unknown, exit 64 | "
        << result;

    const auto r_help = test.run({"--help"});
    const auto r_ver = test.run({"--version"});
    EXPECT_TRUE(r_help.rc == 0 && r_ver.rc == 0)
        << "--help and --version need no subcommand";

    result = test.sum({"sha256", "--thread=x"});
    EXPECT_TRUE(result.rc == 64)
        << "invalid argument: the thread count is not an integer, exit 64 | "
        << result;

    result = test.sum({"sha256", ".", "-o", root / "no-such-dir" / "out.txt"});
    EXPECT_TRUE(result.rc == 73)
        << "the output file cannot be opened, exit 73 | " << result;
}

TEST_F(general_test, key_lengths)
{
#if defined(TSUBAKI_NOMAC)
    GTEST_SKIP() << no_mac_reason;
#else
    const auto &root = test.root();
    const auto fx = root / "key-lengths";
    const auto binary = tsubakit::write(fx / "x.bin", "x\n");
    const auto r32s =
        test.sum({"blake2s256_mac", "-k", repeat("a", 32), binary});
    const auto r33s =
        test.sum({"blake2s256_mac", "-k", repeat("a", 33), binary});
    const auto r64b =
        test.sum({"blake2b512_mac", "-k", repeat("a", 64), binary});
    const auto r65b =
        test.sum({"blake2b512_mac", "-k", repeat("a", 65), binary});
    EXPECT_TRUE(
        r32s.rc == 0 && tsubakit::count_results(r32s.out) == 1 &&
        r33s.rc == 64 && tsubakit::count_results(r33s.out) == 0 &&
        r64b.rc == 0 && r65b.rc == 64 &&
        tsubakit::contains(r33s.err,
                           "the key is not valid for algorithm "
                           "\"blake2s256_mac\""))
        << "BLAKE2 key limits: 32/64 bytes pass, 33/65 bytes exit 64";
#endif
}

TEST_F(general_test, key_files)
{
#if defined(TSUBAKI_NOMAC)
    GTEST_SKIP() << no_mac_reason;
#else
    const auto &root = test.root();
    const auto fx = root / "key-files";
    const auto file_a = tsubakit::write(fx / "a.txt", "hello\n");
    const auto key_lf = root / "key-lf";
    tsubakit::write(key_lf, "secret\n");
    const auto key_crlf = root / "key-crlf";
    tsubakit::write(key_crlf, "secret\r\n");
    const auto key_empty = tsubakit::write(root / "key-empty", "");
    const auto keydir = root / "keydir";
    std::filesystem::create_directories(keydir);
    const auto key_too_long = root / "key-too-long";
    tsubakit::write(key_too_long, repeat("a", 33) + "\n");

    const auto r_want = test.sum({"hmac_sha256", file_a, "-k", "secret\n"});
    const auto r_want_crlf =
        test.sum({"hmac_sha256", file_a, "-k", "secret\r\n"});
    const auto r_file = test.sum({"hmac_sha256", "-K", key_lf, file_a});
    const auto r_crlf = test.sum(
        {"hmac_sha256", file_a, "--key-file=" + tsubakit::pstr(key_crlf)});
    const auto r_sticky =
        test.sum({"hmac_sha256", file_a, "-K" + tsubakit::pstr(key_lf)});
    run_options stdin_key;
    stdin_key.stdin_data = std::string("secret\n");
    const auto r_stdin =
        test.sum({"hmac_sha256", file_a, "-K", "-"}, stdin_key);
    const auto want = tsubakit::result_lines(r_want.out);
    const auto want_crlf = tsubakit::result_lines(r_want_crlf.out);
    EXPECT_TRUE(!want.empty() && !want_crlf.empty() &&
                want != want_crlf &&
                tsubakit::result_lines(r_file.out) == want &&
                tsubakit::result_lines(r_crlf.out) == want_crlf &&
                tsubakit::result_lines(r_sticky.out) == want &&
                tsubakit::result_lines(r_stdin.out) == want && r_stdin.rc == 0)
        << "a key file is read byte for byte: LF/CRLF/stdin/sticky all match "
           "the same -k literal, and input files are not eaten | "
        << r_stdin;

    const auto r_missing =
        test.sum({"hmac_sha256", file_a, "-K", root / "no-such-key"});
    const auto r_empty = test.sum({"hmac_sha256", file_a, "-K", key_empty});
    const auto r_dir = test.sum({"hmac_sha256", file_a, "-K", keydir});
    const auto r_both =
        test.sum({"hmac_sha256", file_a, "-k", "x", "-K", key_lf});
    const auto r_long =
        test.sum({"blake2s256_mac", file_a, "-K", key_too_long});
    const auto r_plain =
        test.sum({"sha256", file_a, "-K", root / "no-such-key"});
    EXPECT_TRUE(r_missing.rc == 66 && r_empty.rc == 66 && r_dir.rc == 66 &&
                r_both.rc == 64 && r_long.rc == 64 &&
                tsubakit::contains(r_long.err,
                                   "the key is not valid for algorithm "
                                   "\"blake2s256_mac\"") &&
                r_plain.rc == 0 &&
                tsubakit::contains(r_plain.err, "doesn't need key"))
        << "key file error paths: missing/empty/directory 66, -k with -K 64, "
           "too long 64, a plain digest ignores it | "
        << "missing=" << r_missing.rc << " empty=" << r_empty.rc
        << " dir=" << r_dir.rc << " both=" << r_both.rc
        << " long=" << r_long.rc << " plain=" << r_plain.rc;

    const auto result =
        test.sum({"hmac_sha256", file_a, "-K", "-", "-"}, stdin_key);
    EXPECT_TRUE(result.rc == 64 &&
                tsubakit::result_lines(result.out).empty() &&
                tsubakit::contains(result.err, "stdin was used for the key"))
        << "stdin may be named once only: -K - with a - input exits 64, no "
           "result lines | "
        << result;
#endif
}
} // namespace tsubakit::general
