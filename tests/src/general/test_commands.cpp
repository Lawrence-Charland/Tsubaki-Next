// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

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
// ------------------------------------------------ Subcommands and exit codes

void test_subcommands_and_exit_codes(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("COMMAND");
    tsubakit::section("Subcommands and exit codes");
    std::string name = "a missing sum subcommand is reported as unknown, exit "
                       "64";
    auto result = test.run({"sha256", "."});
    check(test, ++label, name,
          result.rc == 64 &&
              tsubakit::contains(result.err, "unknown subcommand"),
          result);

    name = "--help and --version need no subcommand";
    const auto r_help = test.run({"--help"});
    const auto r_ver = test.run({"--version"});
    std::string platform;
    for (const auto &line : tsubakit::split_lines(r_ver.out))
    {
        const auto at = line.find("Platform:");
        if (at == std::string::npos || at == 0)
            continue;
        if (line.find_first_not_of(" \t") != at)
            continue;
        platform = tsubakit::trimmed(line.substr(at + 9));
        break;
    }
    const auto lines = tsubakit::split_lines(r_ver.out);
    const std::string first = lines.empty() ? "" : lines.front();
    bool platform_known = false;
    for (const char *os_name :
         {"macOS", "Linux", "FreeBSD", "NetBSD", "OpenBSD", "DragonFly",
          "illumos", "Solaris", "Cygwin", "Windows"})
        platform_known =
            platform_known || tsubakit::starts_with(platform, os_name);
    const bool first_ok = tsubakit::starts_with(first, "Tsubaki ") &&
                          first.size() > 8 &&
                          first.find_first_of(" \t", 8) == std::string::npos;
    check(test, ++label, name,
          r_help.rc == 0 && r_ver.rc == 0 && first_ok && platform_known &&
              !tsubakit::contains(platform, "unknown"),
          "help=" + std::to_string(r_help.rc) +
              " version=" + std::to_string(r_ver.rc) + " first=" + first +
              " platform=" + platform);

    name = "invalid argument: the thread count is not an integer, exit 64";
    result = test.sum({"sha256", "--thread=x"});
    check(test, ++label, name, result.rc == 64, result);

    name = "the output file cannot be opened, exit 73";
    result = test.sum({"sha256", ".", "-o", root / "no-such-dir" / "out.txt"});
    check(test, ++label, name, result.rc == 73, result);
}

// ------------------------------------------------ Key lengths

void test_key_lengths(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("KEYLEN");
    tsubakit::section("Key lengths");
    const auto fx = root / "key-lengths";
    const auto binary = tsubakit::write(fx / "x.bin", "x\n");
    const std::string name =
        "BLAKE2 key limits: 32/64 bytes pass, 33/65 bytes exit 64";
    const auto r32s =
        test.sum({"blake2s256_mac", "-k", repeat("a", 32), binary});
    const auto r33s =
        test.sum({"blake2s256_mac", "-k", repeat("a", 33), binary});
    const auto r64b =
        test.sum({"blake2b512_mac", "-k", repeat("a", 64), binary});
    const auto r65b =
        test.sum({"blake2b512_mac", "-k", repeat("a", 65), binary});
    check(test, ++label, name,
          r32s.rc == 0 && tsubakit::count_results(r32s.out) == 1 &&
              r33s.rc == 64 && tsubakit::count_results(r33s.out) == 0 &&
              r64b.rc == 0 && r65b.rc == 64 &&
              tsubakit::contains(
                  r33s.err,
                  "the key is not valid for algorithm \"blake2s256_mac\""),
          "rc: s32=" + std::to_string(r32s.rc) + " s33=" +
              std::to_string(r33s.rc) + " b64=" + std::to_string(r64b.rc) +
              " b65=" + std::to_string(r65b.rc));
}

// ------------------------------------------------ Key files

void test_key_files(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("KEYFILE");
    tsubakit::section("Key files");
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

    std::string name =
        "a key file is read byte for byte: LF/CRLF/stdin/sticky all match the "
        "same -k literal, and input files are not eaten";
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
    check(test, ++label, name,
          !want.empty() && !want_crlf.empty() && want != want_crlf &&
              tsubakit::result_lines(r_file.out) == want &&
              tsubakit::result_lines(r_crlf.out) == want_crlf &&
              tsubakit::result_lines(r_sticky.out) == want &&
              tsubakit::result_lines(r_stdin.out) == want && r_stdin.rc == 0,
          "the forms disagree");

    name = "key file error paths: missing/empty/directory 66, -k with -K 64, "
           "too long 64, a plain digest ignores it";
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
    check(test, ++label, name,
          r_missing.rc == 66 && r_empty.rc == 66 && r_dir.rc == 66 &&
              r_both.rc == 64 && r_long.rc == 64 &&
              tsubakit::contains(
                  r_long.err,
                  "the key is not valid for algorithm \"blake2s256_mac\"") &&
              r_plain.rc == 0 &&
              tsubakit::contains(r_plain.err, "doesn't need key"),
          "rc: missing=" + std::to_string(r_missing.rc) + " empty=" +
              std::to_string(r_empty.rc) + " dir=" + std::to_string(r_dir.rc) +
              " both=" + std::to_string(r_both.rc) +
              " long=" + std::to_string(r_long.rc) +
              " plain=" + std::to_string(r_plain.rc));

    name = "stdin may be named once only: -K - with a - input exits 64, no "
           "result lines";
    const auto result =
        test.sum({"hmac_sha256", file_a, "-K", "-", "-"}, stdin_key);
    check(test, ++label, name,
          result.rc == 64 && tsubakit::result_lines(result.out).empty() &&
              tsubakit::contains(result.err, "stdin was used for the key"),
          result);
}
} // namespace tsubakit::general
