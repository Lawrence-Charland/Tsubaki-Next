// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

#include "harness.hpp"
#include "support.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace tests::general
{
// ---------------------------------------------------------------- 12-15

void test_subcommands_and_exit_codes(tests::Harness &h,
                                     const std::filesystem::path &root)
{
    tests::section("12-15 Subcommands and exit codes");
    std::string name = "a missing sum subcommand is reported as unknown, exit "
                       "64";
    auto r = h.run({"sha256", "."});
    h.check("12", name,
            r.rc == 64 && tests::contains(r.err, "unknown subcommand"),
            "rc=" + std::to_string(r.rc));

    name = "--help and --version need no subcommand";
    const auto r_help = h.run({"--help"});
    const auto r_ver = h.run({"--version"});
    std::string platform;
    for (const auto &line : tests::split_lines(r_ver.out))
    {
        const auto at = line.find("Platform:");
        if (at == std::string::npos || at == 0)
            continue;
        if (line.find_first_not_of(" \t") != at)
            continue;
        platform = tests::trimmed(line.substr(at + 9));
        break;
    }
    const auto lines = tests::split_lines(r_ver.out);
    const std::string first = lines.empty() ? "" : lines.front();
    bool platform_known = false;
    for (const char *os_name :
         {"macOS", "Linux", "FreeBSD", "NetBSD", "OpenBSD", "DragonFly",
          "illumos", "Solaris", "Cygwin", "Windows"})
        platform_known = platform_known || tests::starts_with(platform, os_name);
    const bool first_ok = tests::starts_with(first, "Tsubaki ") &&
                          first.size() > 8 &&
                          first.find_first_of(" \t", 8) == std::string::npos;
    h.check("13", name,
            r_help.rc == 0 && r_ver.rc == 0 && first_ok && platform_known &&
                !tests::contains(platform, "unknown"),
            "help=" + std::to_string(r_help.rc) +
                " version=" + std::to_string(r_ver.rc) + " first=" + first +
                " platform=" + platform);

    name = "invalid argument: the thread count is not an integer, exit 64";
    r = h.sum({"sha256", "--thread=x"});
    h.check("14", name, r.rc == 64, "rc=" + std::to_string(r.rc));

    name = "the output file cannot be opened, exit 73";
    r = h.sum({"sha256", ".", "-o", tests::pstr(root / "no-such-dir" / "out.txt")});
    h.check("15", name, r.rc == 73, "rc=" + std::to_string(r.rc));
}

// ---------------------------------------------------------------- 16

void test_key_lengths(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("16 Key lengths");
    const auto fx = root / "t16";
    const auto x = tests::write(fx / "x.bin", "x\n");
    const std::string name =
        "BLAKE2 key limits: 32/64 bytes pass, 33/65 bytes exit 64";
    const auto r32s =
        h.sum({"blake2s256_mac", "-k", repeat("a", 32), tests::pstr(x)});
    const auto r33s =
        h.sum({"blake2s256_mac", "-k", repeat("a", 33), tests::pstr(x)});
    const auto r64b =
        h.sum({"blake2b512_mac", "-k", repeat("a", 64), tests::pstr(x)});
    const auto r65b =
        h.sum({"blake2b512_mac", "-k", repeat("a", 65), tests::pstr(x)});
    h.check("16", name,
            r32s.rc == 0 && tests::count_results(r32s.out) == 1 &&
                r33s.rc == 64 && tests::count_results(r33s.out) == 0 &&
                r64b.rc == 0 && r65b.rc == 64 &&
                tests::contains(
                    r33s.err,
                    "the key is not valid for algorithm \"blake2s256_mac\""),
            "rc: s32=" + std::to_string(r32s.rc) + " s33=" +
                std::to_string(r33s.rc) + " b64=" + std::to_string(r64b.rc) +
                " b65=" + std::to_string(r65b.rc));
}

// ---------------------------------------------------------------- 17-19

void test_key_files(tests::Harness &h, const std::filesystem::path &root)
{
    tests::section("17-19 Key files");
    const auto fx = root / "t17";
    const auto a = tests::write(fx / "a.txt", "hello\n");
    const auto key_lf = root / "key-lf";
    tests::write(key_lf, "secret\n");
    const auto key_crlf = root / "key-crlf";
    tests::write(key_crlf, "secret\r\n");
    const auto key_empty = tests::write(root / "key-empty", "");
    const auto keydir = root / "keydir";
    std::filesystem::create_directories(keydir);
    const auto key_too_long = root / "key-too-long";
    tests::write(key_too_long, repeat("a", 33) + "\n");

    std::string name =
        "a key file is read byte for byte: LF/CRLF/stdin/sticky all match the "
        "same -k literal, and input files are not eaten";
    const auto r_want = h.sum({"hmac_sha256", tests::pstr(a), "-k", "secret\n"});
    const auto r_want_crlf =
        h.sum({"hmac_sha256", tests::pstr(a), "-k", "secret\r\n"});
    const auto r_file =
        h.sum({"hmac_sha256", "-K", tests::pstr(key_lf), tests::pstr(a)});
    const auto r_crlf = h.sum(
        {"hmac_sha256", tests::pstr(a), "--key-file=" + tests::pstr(key_crlf)});
    const auto r_sticky =
        h.sum({"hmac_sha256", tests::pstr(a), "-K" + tests::pstr(key_lf)});
    Options stdin_key;
    stdin_key.stdin_data = std::string("secret\n");
    const auto r_stdin =
        h.sum({"hmac_sha256", tests::pstr(a), "-K", "-"}, stdin_key);
    const auto want = tests::result_lines(r_want.out);
    const auto want_crlf = tests::result_lines(r_want_crlf.out);
    h.check("17", name,
            !want.empty() && !want_crlf.empty() && want != want_crlf &&
                tests::result_lines(r_file.out) == want &&
                tests::result_lines(r_crlf.out) == want_crlf &&
                tests::result_lines(r_sticky.out) == want &&
                tests::result_lines(r_stdin.out) == want && r_stdin.rc == 0,
            "the forms disagree");

    name = "key file error paths: missing/empty/directory 66, -k with -K 64, "
           "too long 64, a plain digest ignores it";
    const auto r_missing = h.sum(
        {"hmac_sha256", tests::pstr(a), "-K", tests::pstr(root / "no-such-key")});
    const auto r_empty =
        h.sum({"hmac_sha256", tests::pstr(a), "-K", tests::pstr(key_empty)});
    const auto r_dir =
        h.sum({"hmac_sha256", tests::pstr(a), "-K", tests::pstr(keydir)});
    const auto r_both =
        h.sum({"hmac_sha256", tests::pstr(a), "-k", "x", "-K",
               tests::pstr(key_lf)});
    const auto r_long =
        h.sum({"blake2s256_mac", tests::pstr(a), "-K", tests::pstr(key_too_long)});
    const auto r_plain = h.sum(
        {"sha256", tests::pstr(a), "-K", tests::pstr(root / "no-such-key")});
    h.check("18", name,
            r_missing.rc == 66 && r_empty.rc == 66 && r_dir.rc == 66 &&
                r_both.rc == 64 && r_long.rc == 64 &&
                tests::contains(
                    r_long.err,
                    "the key is not valid for algorithm \"blake2s256_mac\"") &&
                r_plain.rc == 0 &&
                tests::contains(r_plain.err, "doesn't need key"),
            "rc: missing=" + std::to_string(r_missing.rc) +
                " empty=" + std::to_string(r_empty.rc) +
                " dir=" + std::to_string(r_dir.rc) +
                " both=" + std::to_string(r_both.rc) +
                " long=" + std::to_string(r_long.rc) +
                " plain=" + std::to_string(r_plain.rc));

    name = "stdin may be named once only: -K - with a - input exits 64, no "
           "result lines";
    const auto r =
        h.sum({"hmac_sha256", tests::pstr(a), "-K", "-", "-"}, stdin_key);
    h.check("19", name,
            r.rc == 64 && tests::result_lines(r.out).empty() &&
                tests::contains(r.err, "stdin was used for the key"),
            "rc=" + std::to_string(r.rc));
}
} // namespace tests::general
