// SPDX-License-Identifier: GPL-2.0-only
// Copyright (C) 2026 Lawrence Charland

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
// ------------------------------------------------ Special files

void test_special_files(tsubakit::test_instance &test)
{
    test_label label("SPECIAL");
    tsubakit::section("Special files");
    if (is_windows)
    {
        skip(test, ++label, "a walk yields regular files only",
             skip_reason("FIFOs"));
        skip(test, ++label, "an explicitly named FIFO is read as a stream",
             skip_reason("FIFOs"));
        return;
    }
#if !defined(_WIN32)
    const auto &root = test.root();
    const auto fx = root / "walk";
    tsubakit::write(fx / "a.txt", "a\n");
    tsubakit::write(fx / "sub" / "b.txt", "b\n");
    ::mkfifo((fx / "pipe").c_str(), 0600);
    std::filesystem::create_symlink("../pipe", fx / "sub" / "link-pipe");
    std::string name =
        "a walk yields regular files only: a FIFO and a link to it are "
        "skipped without blocking";
    run_options slow;
    slow.timeout_ms = 10000;
    auto result = test.sum({"sha256", fx}, slow);
    check(test, ++label, name,
          result.rc == 0 && tsubakit::count_results(result.out) == 2 &&
              tsubakit::field(result.out, "Errors") == "0" &&
              !tsubakit::contains(result.out, "pipe"),
          result,
          " (124 means it hung) lines=" +
              std::to_string(tsubakit::count_results(result.out)));

    const auto fx_fifo = root / "special-fifo";
    const auto fifo = fx_fifo / "pipe";
    std::filesystem::create_directories(fx_fifo);
    ::mkfifo(fifo.c_str(), 0600);
    std::thread writer([fifo] {
        std::ofstream out(fifo, std::ios::binary);
        out << "hello\n";
    });
    name = "an explicitly named FIFO is still read as a stream: the result "
           "matches what was written";
    result = test.sum({"sha256", fifo}, slow);
    writer.join();
    const std::string want =
        tsubakit::digest_bytes("hello\n") + "  " + tsubakit::pstr(fifo);
    const auto got = tsubakit::result_lines(result.out);
    check(test, ++label, name,
          result.rc == 0 && got.size() == 1 && got.front() == want, result,
          " result=" + (got.empty() ? "" : got.front()) + " want=" + want);
#endif
}
// ------------------------------------------------ Output to stdout

void test_stdout_output(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("STDOUT");
    tsubakit::section("Output to stdout");
    const auto fx = root / "o";
    std::filesystem::create_directories(fx);
    const auto file_a = fx / "a.txt";
    tsubakit::write(file_a, "hello\n");
    const auto text_digest = tsubakit::digest_bytes("hello\n");

    const std::string name =
        "-o - writes to stdout instead of a file named -";
    run_options in_fx;
    in_fx.cwd = fx;
    const auto result = test.sum({"sha256", file_a, "-o", "-"}, in_fx);
    check(test, ++label, name,
          result.rc == 0 &&
              tsubakit::contains(result.out, text_digest + "  " +
                                                 tsubakit::pstr(file_a) +
                                                 "\n") &&
              !std::filesystem::exists(fx / "-"),
          result, std::filesystem::exists(fx / "-") ? "dash=yes" : "dash=no");
}
// ------------------------------------------------ Windows line endings

void test_crlf(tsubakit::test_instance &test)
{
    const auto &root = test.root();
    test_label label("CRLF");
    tsubakit::section("Windows line endings");
    const auto fx = root / "crlf";
    const auto file_a = tsubakit::write(fx / "a.txt", "hello\n");

    std::string name = "sum --crlf writes CRLF into the file named by -o";
    if (!is_windows)
        skip(test, ++label, name, "--crlf exists in the Windows build only");
    else
    {
        const auto crlf = root / "crlf.txt";
        const auto lf = root / "lf.txt";
        const auto r_crlf = test.sum({"sha256", file_a, "-o", crlf, "--crlf"});
        const auto r_lf = test.sum({"sha256", file_a, "-o", lf});
        // Raw bytes: --crlf is about the bytes on disk, not about reading text.
        const std::string body = tsubakit::read_file(crlf);
        const std::string plain = tsubakit::read_file(lf);
        check(test, ++label, name,
              r_crlf.rc == 0 && r_lf.rc == 0 &&
                  count_of(body, "\r\n") == count_of(body, "\n") &&
                  count_of(body, "\n") > 0 && !tsubakit::contains(plain, "\r"),
              "rc=" + std::to_string(r_crlf.rc) + "/" +
                  std::to_string(r_lf.rc));
    }

    name = "--crlf is not an option on platforms that do not have it";
    if (is_windows)
        skip(test, ++label, name, "the option exists in the Windows build");
    else
    {
        const auto result = test.sum({"sha256", file_a, "--crlf"});
        check(test, ++label, name,
              result.rc == 1 &&
                  tsubakit::contains(result.out,
                                     "determining the file type of --crlf"),
              result);
    }
}
} // namespace tsubakit::general
