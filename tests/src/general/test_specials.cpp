// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland
// Assisted by DeepSeek.

#include "test_harness.hpp"
#include "test_support.hpp"
#include "test_utilities.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#if !defined(_WIN32)
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace tsubakit::general
{
TEST_F(general_test, special_files)
{
    if (is_windows)
        GTEST_SKIP() << skip_reason("FIFOs");
#if !defined(_WIN32)
    const auto &root = test.root();
    const auto fx = root / "walk";
    tsubakit::write(fx / "a.txt", "a\n");
    tsubakit::write(fx / "sub" / "b.txt", "b\n");
    ::mkfifo((fx / "pipe").c_str(), 0600);
    std::filesystem::create_symlink("../pipe", fx / "sub" / "link-pipe");
    run_options slow;
    slow.timeout_ms = 10000;
    auto result = test.sum({"sha256", fx}, slow);
    EXPECT_TRUE(result.rc == 0 && tsubakit::count_results(result.out) == 2 &&
                tsubakit::field(result.out, "Errors") == "0" &&
                !tsubakit::contains(result.out, "pipe"))
        << "a walk yields regular files only: a FIFO and a link to it are "
           "skipped without blocking | "
        << result << " lines=" << tsubakit::count_results(result.out);

    const auto fx_fifo = root / "special-fifo";
    const auto fifo = fx_fifo / "pipe";
    std::filesystem::create_directories(fx_fifo);
    ::mkfifo(fifo.c_str(), 0600);
    std::thread writer([fifo] {
        std::ofstream out(fifo, std::ios::binary);
        out << "hello\n";
    });
    result = test.sum({"sha256", fifo}, slow);
    writer.join();
    const std::string want =
        tsubakit::digest_bytes("hello\n") + "  " + tsubakit::pstr(fifo);
    const auto got = tsubakit::result_lines(result.out);
    EXPECT_TRUE(result.rc == 0 && got.size() == 1 && got.front() == want)
        << "an explicitly named FIFO is still read as a stream: the result "
           "matches what was written | "
        << result << " want=" << want;
#endif
}

TEST_F(general_test, stdout_output)
{
    const auto &root = test.root();
    const auto fx = root / "o";
    std::filesystem::create_directories(fx);
    const auto file_a = fx / "a.txt";
    tsubakit::write(file_a, "hello\n");
    const auto text_digest = tsubakit::digest_bytes("hello\n");

    run_options in_fx;
    in_fx.cwd = fx;
    const auto result = test.sum({"sha256", file_a, "-o", "-"}, in_fx);
    EXPECT_TRUE(result.rc == 0 &&
                tsubakit::contains(result.out, text_digest + "  " +
                                                   tsubakit::pstr(file_a) +
                                                   "\n") &&
                !std::filesystem::exists(fx / "-"))
        << "-o - writes to stdout instead of a file named - | " << result;
}

TEST_F(general_test, crlf_output)
{
    if (!is_windows)
        GTEST_SKIP() << "--crlf exists in the Windows build only";
    const auto &root = test.root();
    const auto fx = root / "crlf";
    const auto file_a = tsubakit::write(fx / "a.txt", "hello\n");
    const auto crlf = root / "crlf.txt";
    const auto lf = root / "lf.txt";
    const auto r_crlf = test.sum({"sha256", file_a, "-o", crlf, "--crlf"});
    const auto r_lf = test.sum({"sha256", file_a, "-o", lf});
    // Raw bytes: --crlf is about the bytes on disk, not about reading text.
    const std::string body = tsubakit::read_file(crlf);
    const std::string plain = tsubakit::read_file(lf);
    EXPECT_TRUE(r_crlf.rc == 0 && r_lf.rc == 0 &&
                count_of(body, "\r\n") == count_of(body, "\n") &&
                count_of(body, "\n") > 0 && !tsubakit::contains(plain, "\r"))
        << "sum --crlf writes CRLF into the file named by -o";
}

TEST_F(general_test, crlf_option_refused_on_posix)
{
    if (is_windows)
        GTEST_SKIP() << "the option exists in the Windows build";
    const auto &root = test.root();
    const auto fx = root / "crlf";
    const auto file_a = tsubakit::write(fx / "a.txt", "hello\n");
    const auto result = test.sum({"sha256", file_a, "--crlf"});
    EXPECT_TRUE(result.rc == 1 &&
                tsubakit::contains(result.out,
                                   "determining the file type of --crlf"))
        << "--crlf is not an option on platforms that do not have it | "
        << result;
}
} // namespace tsubakit::general
